#include "MasterSection.h"
#include <cmath>

namespace volt10::dsp
{

void MasterSection::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    dcL.prepare(sr, 12.0f);
    dcR.prepare(sr, 12.0f);
    reset();
}

void MasterSection::reset()
{
    compEnvDb = -96.0f;
    optoEnvL = 0.0f;
    optoEnvR = 0.0f;
    driveOsL.reset();
    driveOsR.reset();
    dcL.reset();
    dcR.reset();
    gainReductionDb.store(0.0f, std::memory_order_relaxed);
}

void MasterSection::processStereoSample(const MasterParams& p, float& left, float& right) noexcept
{
    // -------------------------------------------------------------------------
    // 1. Stereo Soft-Knee Compressor (linked detector, 6 dB knee, up to +40 dB make-up)
    // -------------------------------------------------------------------------
    const float dryL = left;
    const float dryR = right;

    const float linkedPeak = std::max(std::abs(dryL), std::abs(dryR));
    const float inputDb = (linkedPeak > 1e-6f) ? (20.0f * std::log10(linkedPeak)) : -120.0f;

    float attackSec = 0.010f;
    float releaseSec = 0.130f;
    if (p.compResponse == 0)      { attackSec = 0.0015f; releaseSec = 0.045f; } // Fast
    else if (p.compResponse == 2) { attackSec = 0.030f;  releaseSec = 0.360f; } // Slow

    const float attCoeff = std::exp(-1.0f / std::max(1.0f, attackSec * sr));
    const float relCoeff = std::exp(-1.0f / std::max(1.0f, releaseSec * sr));

    if (inputDb > compEnvDb)
        compEnvDb = attCoeff * compEnvDb + (1.0f - attCoeff) * inputDb;
    else
        compEnvDb = relCoeff * compEnvDb + (1.0f - relCoeff) * inputDb;

    // Soft-knee gain computer (kneeWidth = 6 dB)
    constexpr float kneeWidth = 6.0f;
    constexpr float halfKnee = kneeWidth * 0.5f;
    const float ratio = std::max(1.0f, p.compRatio);
    const float overDb = compEnvDb - p.compThreshDb;

    float grDb = 0.0f;
    if (overDb > halfKnee)
    {
        grDb = overDb * (1.0f - 1.0f / ratio);
    }
    else if (overDb > -halfKnee)
    {
        const float x = overDb + halfKnee;
        grDb = (1.0f - 1.0f / ratio) * (x * x) / (2.0f * kneeWidth);
    }

    gainReductionDb.store(clampf(grDb, 0.0f, 36.0f), std::memory_order_relaxed);

    const float compLinear = std::pow(10.0f, (-grDb + clampf(p.compGainDb, 0.0f, 40.0f)) * 0.05f);
    // Soft-limit compressed wet path before blending so +40 dB stays musical and punchy
    const float wetCompL = softClip(dryL * compLinear * 0.5f) * 2.0f;
    const float wetCompR = softClip(dryR * compLinear * 0.5f) * 2.0f;

    float postCompL = dryL * (1.0f - p.compBlend) + wetCompL * p.compBlend;
    float postCompR = dryR * (1.0f - p.compBlend) + wetCompR * p.compBlend;

    // -------------------------------------------------------------------------
    // 2. Classic Optical Distortion (4x oversampled asymmetric opto-coupled saturator)
    // -------------------------------------------------------------------------
    if (p.driveBlend > 0.0005f)
    {
        const float driveGain = expMap(p.drive, 1.0f, 18.0f);
        const float optoCoeff = std::exp(-1.0f / std::max(1.0f, 0.018f * sr));
        optoEnvL = optoCoeff * optoEnvL + (1.0f - optoCoeff) * std::abs(postCompL);
        optoEnvR = optoCoeff * optoEnvR + (1.0f - optoCoeff) * std::abs(postCompR);

        // Opto-cell slightly sags high peaks asymmetrically for warm analog clipping
        const float sagL = 1.0f / (1.0f + optoEnvL * p.drive * 1.4f);
        const float sagR = 1.0f / (1.0f + optoEnvR * p.drive * 1.4f);

        auto optoShape = [](float x, float gain, float sag) noexcept -> float
        {
            const float d = x * gain * sag;
            // Subtle even-harmonic asymmetry characteristic of LED/LDR optical clippers
            const float asym = d + 0.14f * d * d * (d > 0.0f ? 1.0f : -0.4f);
            return softClip(asym) * 0.92f;
        };

        const float drvL = driveOsL.process4x(postCompL, [&](float s) noexcept {
            return optoShape(s, driveGain, sagL);
        });
        const float drvR = driveOsR.process4x(postCompR, [&](float s) noexcept {
            return optoShape(s, driveGain, sagR);
        });

        postCompL = postCompL * (1.0f - p.driveBlend) + drvL * p.driveBlend;
        postCompR = postCompR * (1.0f - p.driveBlend) + drvR * p.driveBlend;
    }

    // -------------------------------------------------------------------------
    // 3. Master Volume + DC block + safety soft ceiling (-0.1 dBFS)
    // -------------------------------------------------------------------------
    const float volGain = (p.volume <= 0.001f) ? 0.0f : (p.volume * p.volume * 1.6f);
    left  = softClip(dcL.process(postCompL * volGain) * 0.95f);
    right = softClip(dcR.process(postCompR * volGain) * 0.95f);
}

} // namespace volt10::dsp
