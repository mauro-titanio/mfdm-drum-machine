#pragma once

#include "DspUtils.h"
#include <atomic>

namespace volt10::dsp
{

struct MasterParams
{
    float compGainDb   = 0.0f;   // 0..+40 dB make-up gain
    float compBlend    = 0.35f;  // 0..1 wet/dry
    float compThreshDb = -14.0f; // -40..0 dB
    float compRatio    = 4.0f;   // 1..20
    int   compResponse = 1;      // 0 = Fast, 1 = Mid, 2 = Slow
    float drive        = 0.20f;  // 0..1 optical distortion
    float driveBlend   = 0.25f;  // 0..1 wet/dry
    float volume       = 0.80f;  // 0..1 master volume
};

class MasterSection
{
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void processStereoSample(const MasterParams& p, float& left, float& right) noexcept;

    // Atomic telemetry for GUI Gain Reduction LED (positive dB of reduction, e.g. 0..24 dB)
    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

private:
    static float applyCeilingGuard(float x) noexcept;

    float sr = 48000.0f;
    float compEnvDb = -96.0f;
    float optoEnvL = 0.0f;
    float optoEnvR = 0.0f;

    // Auto-gain RMS level matcher state (wet branch of Master Drive)
    float dryRmsSq = 0.0f;
    float wetRmsSq = 0.0f;
    float wetTrimGain = 1.0f;

    // Hidden safety limiter state (-0.5 dBFS ceiling)
    float limGain = 1.0f;

    // Precomputed filter time-constant coefficients (updated in prepare)
    float optoCoeff = 0.999f;
    float rmsCoeff  = 0.9999f;
    float trimCoeff = 0.9998f;
    float limAttCoeff = 0.85f;
    float limRelCoeff = 0.9997f;

    Oversampler4x driveOsL;
    Oversampler4x driveOsR;
    DcBlocker wetDcL;
    DcBlocker wetDcR;
    DcBlocker dcL;
    DcBlocker dcR;

    std::atomic<float> gainReductionDb{ 0.0f };
};

} // namespace volt10::dsp
