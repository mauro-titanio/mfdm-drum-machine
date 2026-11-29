#include "GridSequencerEngine.h"
#include <algorithm>
#include <cmath>

namespace volt10::seq
{

void GridSequencerEngine::reset() noexcept
{
    currentStepPos = 0.0;
    wasPlaying = false;
    sessionSalt = sessionSalt * 1664525u + 1013904223u;
}

int GridSequencerEngine::positiveMod(int64_t n, int length) noexcept
{
    const int len = std::max(1, length);
    int64_t r = n % static_cast<int64_t>(len);
    if (r < 0)
        r += len;
    return static_cast<int>(r);
}

bool GridSequencerEngine::evaluateProbability(uint8_t probabilityPct,
                                              int track,
                                              int64_t logicalStep,
                                              uint32_t runSalt) noexcept
{
    if (probabilityPct >= 100)
        return true;
    if (probabilityPct == 0)
        return false;

    uint32_t h = static_cast<uint32_t>(logicalStep) * 2654435761u
               ^ static_cast<uint32_t>(track + 1) * 2246822519u
               ^ runSalt;
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;

    const float u = static_cast<float>(h & 0x00FFFFFFu) * (100.0f / 16777216.0f);
    return u < static_cast<float>(probabilityPct);
}

void GridSequencerEngine::processBlock(GridSequencerState& state,
                                       double startPpq,
                                       double endPpq,
                                       int numSamples,
                                       bool isPlaying,
                                       bool jumpedDiscontinuously,
                                       float globalSwingPercent,
                                       const TriggerCallback& onTrigger) noexcept
{
    // 1. Always process immediate manual audition triggers (works even when stopped)
    const uint16_t manualMask = state.consumeManualTriggers();
    if (manualMask != 0 && onTrigger)
    {
        for (int t = 0; t < kNumVoices; ++t)
        {
            if ((manualMask & static_cast<uint16_t>(1u << t)) != 0)
                onTrigger(TriggerEvent{ 0, t, 0.90f, true });
        }
    }

    // 2. Lock-free, sample-accurate RESET: snaps all 10 tracks to step 0 simultaneously
    // WITHOUT stopping playback if currently running!
    const bool liveReset = state.consumeReset();
    if (liveReset)
    {
        currentStepPos = 0.0;
        sessionSalt = sessionSalt * 1664525u + 1013904223u;
        if (!isPlaying)
        {
            state.clearAllPlayheads();
            wasPlaying = false;
            return;
        }
    }

    if (!isPlaying || numSamples <= 0)
    {
        if (wasPlaying)
        {
            state.clearAllPlayheads();
            wasPlaying = false;
        }
        return;
    }

    const double deltaPpq = endPpq - startPpq;
    if (deltaPpq <= 0.0)
        return;

    const double deltaSteps = deltaPpq * 4.0; // 1 quarter note = 4 sixteenth steps

    if (!liveReset && (!wasPlaying || jumpedDiscontinuously))
    {
        currentStepPos = startPpq * 4.0;
    }
    wasPlaying = true;

    const double pos0 = currentStepPos;
    const double pos1 = pos0 + deltaSteps;
    currentStepPos = pos1;

    // Global swing (0..75%): delays odd 16th steps up to +0.375 of a step
    const double swingShift = std::clamp(static_cast<double>(globalSwingPercent), 0.0, 75.0) * 0.005;

    const int64_t nMin = static_cast<int64_t>(std::floor(pos0)) - 1;
    const int64_t nMax = static_cast<int64_t>(std::ceil(pos1)) + 1;
    const int64_t nominalNow = static_cast<int64_t>(std::floor(pos1));

    for (int t = 0; t < kNumVoices; ++t)
    {
        const int trackLen = state.getTrackLength(t);
        // Independent polyrhythmic playhead always wrapped strictly inside [0, trackLen - 1]
        state.setPlayheadStep(t, positiveMod(nominalNow, trackLen));

        if (!state.isTrackAudible(t))
            continue;

        for (int64_t n = nMin; n <= nMax; ++n)
        {
            const int stepIdx = positiveMod(n, trackLen);
            const GridStep cell = state.getStep(t, stepIdx);
            if (!cell.active)
                continue;

            const double swingOff = ((n & 1) != 0) ? swingShift : 0.0;
            const double baseTrig = static_cast<double>(n) + swingOff;
            const int numRatchets = std::clamp<int>(cell.ratchet, 1, 8);
            const double ratchetSpan = 1.0 / static_cast<double>(numRatchets);

            if (baseTrig + 1.0 < pos0 || baseTrig >= pos1)
                continue;

            if (!evaluateProbability(cell.probability, t, n, sessionSalt))
                continue;

            const float baseVel = std::clamp(cell.velocity, 0.01f, 1.0f);
            const float outVel  = cell.accent ? std::min(1.0f, baseVel * 1.25f) : (baseVel * 0.85f);

            for (int r = 0; r < numRatchets; ++r)
            {
                const double trigPos = baseTrig + static_cast<double>(r) * ratchetSpan;
                if (trigPos >= pos0 && trigPos < pos1)
                {
                    const double rel = std::clamp((trigPos - pos0) / deltaSteps, 0.0, 0.999999);
                    const int sampleOff = std::clamp(static_cast<int>(std::llround(rel * static_cast<double>(numSamples))),
                                                     0, numSamples - 1);
                    if (onTrigger)
                        onTrigger(TriggerEvent{ sampleOff, t, outVel, cell.accent });
                }
            }
        }
    }
}

} // namespace volt10::seq
