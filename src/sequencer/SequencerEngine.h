#pragma once

#include "SequencerData.h"
#include "../dsp/DspUtils.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>

namespace volt10::seq
{

struct TriggerEvent
{
    int sampleOffset = 0;
    int voiceIndex   = 0;
    float velocity   = 1.0f;
    bool accented    = true;
};

// Lock-free SPSC command from UI / message thread to audio thread
struct SeqCommand
{
    enum class Type : uint8_t
    {
        None = 0,
        SetStep,
        SetTrackLength,
        SetMasterLength,
        SetTrackScale,
        SetTrackDirection,
        SetTrackShuffle,
        ClearTrack,
        ClearPattern,
        ResetAll,
        ResetTrack,
        SetMuteMask,
        SetSoloMask,
        SetRollState,
        SetInvertedOdds,
        SetGlobalAccentMode,
        QueuePattern,
        ImmediateReloadWorking,
        SetSongMode,
        TapRecordHit,
        ManualTrigger
    };

    Type type       = Type::None;
    uint8_t track   = 0;
    uint8_t step    = 0;
    uint8_t arg1    = 0;
    uint8_t arg2    = 0;
    int8_t  sarg    = 0;
    uint16_t mask   = 0;
    bool flag       = false;
};

class SequencerEngine
{
public:
    SequencerEngine();

    void resetPlayheadAll() noexcept;
    void resetPlayheadTrack(int track) noexcept;

    // Message-thread initialization / bank sync (updates lock-free staged bank snapshot)
    void loadBankSnapshot(const BankData& bank, int activePatternIdx, const PatternData& workingPat);
    void loadSongSnapshot(const SongData& song, bool enableSongMode);
    void setConfigSnapshot(const SequencerConfig& cfg) noexcept;

    // Enqueue single RT-safe edit from UI thread
    bool pushCommand(const SeqCommand& cmd) noexcept;

    // Audio-thread block advancement: sample-accurate trigger generation (zero allocs, zero locks)
    using TriggerCallback = std::function<void(const TriggerEvent&)>;

    void processBlock(double startPpq,
                      double endPpq,
                      int numSamples,
                      bool isPlaying,
                      bool jumpedDiscontinuously,
                      const TriggerCallback& onTrigger) noexcept;

    // Read-only telemetry for GUI (lock-free atomics)
    int getCurrentStep(int track) const noexcept
    {
        return currentStepPerTrack[static_cast<size_t>(std::clamp(track, 0, kNumVoices - 1))]
            .load(std::memory_order_relaxed);
    }

    int getCurrentMasterStep() const noexcept { return currentMasterStep.load(std::memory_order_relaxed); }
    int getActivePatternIndex() const noexcept { return activePatternIdx.load(std::memory_order_relaxed); }
    int getActiveSongPart() const noexcept { return activeSongPart.load(std::memory_order_relaxed); }
    bool isSongStopped() const noexcept { return songStoppedFlag.load(std::memory_order_relaxed); }
    uint16_t consumeVoiceActivityMask() noexcept { return voiceActivityMask.exchange(0, std::memory_order_relaxed); }

    // For unit tests & direct inspection
    const PatternData& getWorkingPattern() const noexcept { return workingPattern; }

    // Pure deterministic helper functions (also directly unit-testable)
    static int mapLogicalStep(int64_t logicalIndex, uint8_t length, PlayDirection dir, uint32_t seedSalt) noexcept;
    static bool evaluateOddsProb(uint8_t oddsProbCode, int64_t passIndex, bool invertedOdds, dsp::FastRandom& rng) noexcept;

private:
    static constexpr size_t kCmdQueueSize = 256;

    void drainCommands(const TriggerCallback& onTrigger) noexcept;
    void applyPendingSnapshots() noexcept;
    void advanceSongOrQueuedPattern() noexcept;

    // Audio-thread owned state
    PatternData workingPattern{};
    BankData audioBank{};
    SongData audioSong{};

    std::array<double, kNumVoices> trackPos{};
    double masterPos = 0.0;
    double rollPos = 0.0;
    int64_t lastMasterStepIdx = -1;

    uint16_t muteMask = 0;
    uint16_t soloMask = 0;
    uint16_t rollMask = 0;
    RollRate rollRate = RollRate::Sixteenth;

    bool invertedOdds = false;
    bool songModeEnabled = false;
    int songPartIdx = 0;
    int songRepeatCounter = 0;
    int queuedPatternIdx = -1;

    dsp::FastRandom rng{ 0x5E010101u };

    // Lock-free SPSC command ring buffer
    std::array<SeqCommand, kCmdQueueSize> cmdQueue{};
    std::atomic<uint32_t> cmdWrite{ 0 };
    std::atomic<uint32_t> cmdRead{ 0 };

    // Double-buffered snapshot staging (message thread writes, increments seq, audio thread copies)
    BankData stagedBank{};
    PatternData stagedWorking{};
    int stagedPatternIdx = 0;
    std::atomic<uint32_t> bankSnapshotVersion{ 0 };
    uint32_t consumedBankVersion = 0;

    SongData stagedSong{};
    bool stagedSongEnabled = false;
    std::atomic<uint32_t> songSnapshotVersion{ 0 };
    uint32_t consumedSongVersion = 0;

    // Telemetry atomics
    std::array<std::atomic<int>, kNumVoices> currentStepPerTrack{};
    std::atomic<int> currentMasterStep{ 0 };
    std::atomic<int> activePatternIdx{ 0 };
    std::atomic<int> activeSongPart{ 0 };
    std::atomic<bool> songStoppedFlag{ false };
    std::atomic<uint16_t> voiceActivityMask{ 0 };
};

} // namespace volt10::seq
