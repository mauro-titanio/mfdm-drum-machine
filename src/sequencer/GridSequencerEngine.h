#pragma once

#include "GridSequencerData.h"
#include <cstdint>
#include <functional>

namespace volt10::seq
{

struct TriggerEvent
{
    int   sampleOffset = 0;
    int   voiceIndex   = 0;
    float velocity     = 1.0f;
    bool  accented     = false;
};

// 100% Real-Time Safe, Sample-Accurate Polyrhythmic Grid Sequencer Engine
class GridSequencerEngine
{
public:
    GridSequencerEngine() = default;

    void reset() noexcept;

    using TriggerCallback = std::function<void(const TriggerEvent&)>;

    // Executes exclusively inside processBlock (zero locks, zero heap allocations)
    void processBlock(GridSequencerState& state,
                      double startPpq,
                      double endPpq,
                      int numSamples,
                      bool isPlaying,
                      bool jumpedDiscontinuously,
                      float globalSwingPercent,
                      const TriggerCallback& onTrigger) noexcept;

private:
    // Positive Euclidean modulo supporting negative or arbitrarily large step indices (e.g. Ableton Link)
    static int positiveMod(int64_t n, int length) noexcept;

    // Deterministic per-step-pass PRNG so ratchets within the same step share the probability outcome
    static bool evaluateProbability(uint8_t probabilityPct, int track, int64_t logicalStep, uint32_t runSalt) noexcept;

    double currentStepPos = 0.0;
    bool wasPlaying = false;
    uint32_t sessionSalt = 0x9E3779B9u;
};

} // namespace volt10::seq
