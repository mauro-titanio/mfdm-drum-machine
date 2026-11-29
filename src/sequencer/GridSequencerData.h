#pragma once

#include "../Parameters.h"
#include "../dsp/DspUtils.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace volt10::seq
{

static constexpr int kGridMaxSteps = 32;

struct GridStep
{
    bool    active      = false;
    bool    accent      = false;
    uint8_t probability = 100;   // 10..100 (%)
    uint8_t ratchet     = 1;     // 1..8 (1x..8x)
    float   velocity    = 0.80f; // 0.01..1.00 (default 0.80)

    uint32_t pack() const noexcept
    {
        const uint32_t a = active ? 1u : 0u;
        const uint32_t c = accent ? 1u : 0u;
        const uint32_t p = static_cast<uint32_t>(std::clamp<int>(probability, 10, 100));
        const uint32_t r = static_cast<uint32_t>(std::clamp<int>(ratchet, 1, 8));
        const uint32_t v = static_cast<uint32_t>(std::clamp<int>(static_cast<int>(std::lround(velocity * 100.0f)), 1, 100));
        return a | (c << 1) | (p << 2) | (r << 9) | (v << 13);
    }

    static GridStep unpack(uint32_t raw) noexcept
    {
        GridStep s;
        s.active      = (raw & 0x1u) != 0u;
        s.accent      = (raw & 0x2u) != 0u;
        s.probability = static_cast<uint8_t>(std::clamp<int>(static_cast<int>((raw >> 2) & 0x7Fu), 10, 100));
        s.ratchet     = static_cast<uint8_t>(std::clamp<int>(static_cast<int>((raw >> 9) & 0x0Fu), 1, 8));
        const int vPct = std::clamp<int>(static_cast<int>((raw >> 13) & 0x7Fu), 1, 100);
        s.velocity    = static_cast<float>(vPct) * 0.01f;
        return s;
    }
};

struct GridTrackSnapshot
{
    std::array<GridStep, kGridMaxSteps> steps{};
    int length = 16; // 1..32
};

struct GridPatternSnapshot
{
    std::array<GridTrackSnapshot, kNumVoices> tracks{};
    uint16_t muteMask = 0;
    uint16_t soloMask = 0;
};

// 100% Lock-Free Atomic State shared between UI and Audio thread (zero locks, zero allocs)
class GridSequencerState
{
public:
    GridSequencerState()
    {
        for (int t = 0; t < kNumVoices; ++t)
        {
            trackLengths[static_cast<size_t>(t)].store(16, std::memory_order_relaxed);
            playheadSteps[static_cast<size_t>(t)].store(-1, std::memory_order_relaxed);
            const uint32_t defStep = GridStep{}.pack();
            for (int s = 0; s < kGridMaxSteps; ++s)
                steps[static_cast<size_t>(t)][static_cast<size_t>(s)].store(defStep, std::memory_order_relaxed);
        }
    }

    GridStep getStep(int track, int step) const noexcept
    {
        if (track < 0 || track >= kNumVoices || step < 0 || step >= kGridMaxSteps)
            return {};
        return GridStep::unpack(steps[static_cast<size_t>(track)][static_cast<size_t>(step)]
                                    .load(std::memory_order_acquire));
    }

    void setStep(int track, int step, const GridStep& s) noexcept
    {
        if (track < 0 || track >= kNumVoices || step < 0 || step >= kGridMaxSteps)
            return;
        steps[static_cast<size_t>(track)][static_cast<size_t>(step)]
            .store(s.pack(), std::memory_order_release);
    }

    int getTrackLength(int track) const noexcept
    {
        if (track < 0 || track >= kNumVoices)
            return 16;
        return std::clamp(trackLengths[static_cast<size_t>(track)].load(std::memory_order_acquire), 1, kGridMaxSteps);
    }

    void setTrackLength(int track, int len) noexcept
    {
        if (track < 0 || track >= kNumVoices)
            return;
        const int clamped = std::clamp(len, 1, kGridMaxSteps);
        trackLengths[static_cast<size_t>(track)].store(clamped, std::memory_order_release);

        // Wrap playhead immediately if it currently sits outside the shortened track range
        const int curPh = playheadSteps[static_cast<size_t>(track)].load(std::memory_order_relaxed);
        if (curPh >= clamped)
            playheadSteps[static_cast<size_t>(track)].store(curPh % clamped, std::memory_order_relaxed);
    }

    void clearTrack(int track) noexcept
    {
        if (track < 0 || track >= kNumVoices)
            return;
        const uint32_t empty = GridStep{}.pack();
        for (int s = 0; s < kGridMaxSteps; ++s)
            steps[static_cast<size_t>(track)][static_cast<size_t>(s)].store(empty, std::memory_order_release);
    }

    void clearAll() noexcept
    {
        for (int t = 0; t < kNumVoices; ++t)
            clearTrack(t);
    }

    bool isMuted(int track) const noexcept
    {
        return (muteMask.load(std::memory_order_acquire) & static_cast<uint16_t>(1u << track)) != 0;
    }

    bool isSoloed(int track) const noexcept
    {
        return (soloMask.load(std::memory_order_acquire) & static_cast<uint16_t>(1u << track)) != 0;
    }

    void toggleMute(int track) noexcept
    {
        if (track >= 0 && track < kNumVoices)
            muteMask.fetch_xor(static_cast<uint16_t>(1u << track), std::memory_order_acq_rel);
    }

    void toggleSolo(int track) noexcept
    {
        if (track >= 0 && track < kNumVoices)
            soloMask.fetch_xor(static_cast<uint16_t>(1u << track), std::memory_order_acq_rel);
    }

    uint16_t getMuteMask() const noexcept { return muteMask.load(std::memory_order_acquire); }
    uint16_t getSoloMask() const noexcept { return soloMask.load(std::memory_order_acquire); }
    void setMuteMask(uint16_t m) noexcept { muteMask.store(m, std::memory_order_release); }
    void setSoloMask(uint16_t s) noexcept { soloMask.store(s, std::memory_order_release); }

    bool isTrackAudible(int track) const noexcept
    {
        const uint16_t solo = soloMask.load(std::memory_order_acquire);
        const uint16_t bit  = static_cast<uint16_t>(1u << track);
        if (solo != 0)
            return (solo & bit) != 0;
        return (muteMask.load(std::memory_order_acquire) & bit) == 0;
    }

    void requestManualTrigger(int track) noexcept
    {
        if (track >= 0 && track < kNumVoices)
            pendingManualTriggers.fetch_or(static_cast<uint16_t>(1u << track), std::memory_order_acq_rel);
    }

    uint16_t consumeManualTriggers() noexcept
    {
        return pendingManualTriggers.exchange(0, std::memory_order_acq_rel);
    }

    void setPlayheadStep(int track, int step) noexcept
    {
        if (track >= 0 && track < kNumVoices)
            playheadSteps[static_cast<size_t>(track)].store(step, std::memory_order_relaxed);
    }

    int getPlayheadStep(int track) const noexcept
    {
        if (track < 0 || track >= kNumVoices)
            return -1;
        return playheadSteps[static_cast<size_t>(track)].load(std::memory_order_relaxed);
    }

    void clearAllPlayheads() noexcept
    {
        for (int t = 0; t < kNumVoices; ++t)
            playheadSteps[static_cast<size_t>(t)].store(-1, std::memory_order_relaxed);
    }

    void requestReset() noexcept { resetRequested.store(true, std::memory_order_release); }
    bool consumeReset() noexcept { return resetRequested.exchange(false, std::memory_order_acq_rel); }

    GridPatternSnapshot captureSnapshot() const noexcept
    {
        GridPatternSnapshot snap;
        snap.muteMask = getMuteMask();
        snap.soloMask = getSoloMask();
        for (int t = 0; t < kNumVoices; ++t)
        {
            snap.tracks[static_cast<size_t>(t)].length = getTrackLength(t);
            for (int s = 0; s < kGridMaxSteps; ++s)
                snap.tracks[static_cast<size_t>(t)].steps[static_cast<size_t>(s)] = getStep(t, s);
        }
        return snap;
    }

    void applySnapshot(const GridPatternSnapshot& snap) noexcept
    {
        setMuteMask(snap.muteMask);
        setSoloMask(snap.soloMask);
        for (int t = 0; t < kNumVoices; ++t)
        {
            setTrackLength(t, snap.tracks[static_cast<size_t>(t)].length);
            for (int s = 0; s < kGridMaxSteps; ++s)
                setStep(t, s, snap.tracks[static_cast<size_t>(t)].steps[static_cast<size_t>(s)]);
        }
    }

    // Subtle musical pattern generator respecting each track's current STEPS length
    void randomizeSubtle(uint32_t seed) noexcept
    {
        dsp::FastRandom rng(seed ? seed : 0x517CC1B7u);
        clearAll();

        static constexpr std::array<float, kNumVoices> kDensity = {
            0.28f, 0.14f, 0.22f, 0.18f, 0.14f, 0.20f, 0.22f, 0.52f, 0.07f, 0.24f
        };

        for (int t = 0; t < kNumVoices; ++t)
        {
            const int len = getTrackLength(t);
            for (int s = 0; s < len; ++s)
            {
                float prob = kDensity[static_cast<size_t>(t)];
                if (t == VoiceBD1 && (s % 4 == 0)) prob = 0.85f;
                if (t == VoiceSnare && (s % 8 == 4)) prob = 0.85f;
                if (t == VoiceOH && (s % 4 == 2)) prob = 0.65f;
                if (t == VoiceCrash && s == 0) prob = 0.70f;

                if (rng.nextUnipolar() < prob)
                {
                    GridStep st;
                    st.active = true;
                    st.accent = (s % 4 == 0) ? (rng.nextUnipolar() < 0.7f) : (rng.nextUnipolar() < 0.22f);
                    st.velocity = (s % 4 == 0) ? 0.90f : (0.55f + 0.35f * rng.nextUnipolar());
                    st.probability = (rng.nextUnipolar() < 0.25f)
                        ? static_cast<uint8_t>(50 + (rng.nextU32() % 5) * 10)
                        : 100;
                    if ((t == VoiceCH || t == VoiceRimshot || t == VoiceMachine) && rng.nextUnipolar() < 0.12f)
                        st.ratchet = static_cast<uint8_t>(2 + (rng.nextU32() % 3));
                    else
                        st.ratchet = 1;
                    setStep(t, s, st);
                }
            }
        }
    }

private:
    std::array<std::array<std::atomic<uint32_t>, kGridMaxSteps>, kNumVoices> steps{};
    std::array<std::atomic<int>, kNumVoices> trackLengths{};
    std::array<std::atomic<int>, kNumVoices> playheadSteps{};
    std::atomic<uint16_t> muteMask{ 0 };
    std::atomic<uint16_t> soloMask{ 0 };
    std::atomic<uint16_t> pendingManualTriggers{ 0 };
    std::atomic<bool> resetRequested{ false };
};

} // namespace volt10::seq
