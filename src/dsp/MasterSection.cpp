#include "MasterSection.h"
#include <cmath>

namespace volt10::dsp
{

void MasterSection::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));

    optoCoeff   = std::exp(-1.0f / std::max(1.0f, 0.018f * sr));
    rmsCoeff    = std::exp(-1.0f / std::max(1.0f, 0.800f * sr));   // ~800 ms true program RMS (spans >1 beat, zero pumping)
    trimCoeff   = std::exp(-1.0f / std::max(1.0f, 0.180f * sr));   // ~180 ms smooth auto-gain trim
    limAttCoeff = std::exp(-1.0f / std::max(1.0f, 0.00015f * sr)); // 0.15 ms ultra-fast attack
    limRelCoeff = std::exp(-1.0f / std::max(1.0f, 0.065f * sr));   // 65 ms musical release

    wetDcL.prepare(sr, 18.0f);
    wetDcR.prepare(sr, 18.0f);
    dcL.prepare(sr, 12.0f);
    dcR.prepare(sr, 12.0f);
    reset();
}

void MasterSection::reset()
{
    compEnvDb = -96.0f;
    optoEnvL = 0.0f;
    optoEnvR = 0.0f;
    dryRmsSq = 0.0f;
    wetRmsSq = 0.0f;
    wetTrimGain = 1.0f;
    limGain = 1.0f;

    driveOsL.reset();
    driveOsR.reset();
    wetDcL.reset();
    wetDcR.reset();
    dcL.reset();
    dcR.reset();
    gainReductionDb.store(0.0f, std::memory_order_relaxed);
}

float MasterSection::applyCeilingGuard(float x) noexcept
{
    // 100% transparent linear below -1.5 dBFS; smooth C1 tanh shoulder asymptotically capped at -0.5 dBFS
    constexpr float kKneeStart = 0.84139514f; // -1.5 dBFS
    constexpr float kCeiling   = 0.94406088f; // -0.5 dBFS
    constexpr float kSpan      = kCeiling - kKneeStart;

    const float ax = std::abs(x);
    if (ax <= kKneeStart)
        return x;

    const float excess = (ax - kKneeStart) / kSpan;
    const float shaped = kKneeStart + kSpan * std::tanh(excess);
    return (x >= 0.0f) ? shaped : -shaped;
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
    // 2. Classic Optical Distortion (4x OS) + Wet Auto-Gain Compensation
    // -------------------------------------------------------------------------
    const float dryPower = 0.5f * (postCompL * postCompL + postCompR * postCompR);
    const float blend = clampf(p.driveBlend, 0.0f, 1.0f);

    if (blend > 0.0005f)
    {
        const float driveGain = expMap(p.drive, 1.0f, 18.0f);
        optoEnvL = optoCoeff * optoEnvL + (1.0f - optoCoeff) * std::abs(postCompL);
        optoEnvR = optoCoeff * optoEnvR + (1.0f - optoCoeff) * std::abs(postCompR);

        // Opto-cell sags high peaks asymmetrically for warm analog clipping character
        const float sagL = 1.0f / (1.0f + optoEnvL * p.drive * 1.4f);
        const float sagR = 1.0f / (1.0f + optoEnvR * p.drive * 1.4f);

        auto optoShape = [](float x, float gain, float sag) noexcept -> float
        {
            const float d = x * gain * sag;
            // Subtle even-harmonic asymmetry characteristic of LED/LDR optical clippers
            const float asym = d + 0.14f * d * d * (d > 0.0f ? 1.0f : -0.4f);
            return softClip(asym);
        };

        const float drvRawL = driveOsL.process4x(postCompL, [&](float s) noexcept {
            return optoShape(s, driveGain, sagL);
        });
        const float drvRawR = driveOsR.process4x(postCompR, [&](float s) noexcept {
            return optoShape(s, driveGain, sagR);
        });

        // Remove asymmetric DC offset from wet branch before auto-gain & blending
        const float staticComp = 1.0f / std::pow(driveGain, 0.48f);
        float wetL = wetDcL.process(drvRawL) * staticComp;
        float wetR = wetDcR.process(drvRawR) * staticComp;

        // True program-level RMS matcher: integrates ALL audio energy (transients + bodies + tails)
        // over ~800 ms so wetTrimGain stays steady across beats and matches perceived RMS within ±1.5 dB.
        const float wetPower = 0.5f * (wetL * wetL + wetR * wetR);
        dryRmsSq = rmsCoeff * dryRmsSq + (1.0f - rmsCoeff) * dryPower;
        wetRmsSq = rmsCoeff * wetRmsSq + (1.0f - rmsCoeff) * wetPower;

        if (dryRmsSq > 1e-7f && wetRmsSq > 1e-7f)
        {
            const float targetTrim = clampf(std::sqrt((dryRmsSq + 1e-12f) / (wetRmsSq + 1e-12f)), 0.06f, 2.25f);
            wetTrimGain = trimCoeff * wetTrimGain + (1.0f - trimCoeff) * targetTrim;
        }

        wetL *= wetTrimGain;
        wetR *= wetTrimGain;

        // Clean crossfade with tiny (+0.34 dB) mid-point decorrelation compensation (0 dB at 0% & 100%)
        const float midBoost = 1.0f + 0.04f * (4.0f * blend * (1.0f - blend));
        postCompL = (postCompL * (1.0f - blend) + wetL * blend) * midBoost;
        postCompR = (postCompR * (1.0f - blend) + wetR * blend) * midBoost;
    }
    else
    {
        // Keep RMS reference warm and neutral while dry-bypassed so raising BLEND never spikes
        dryRmsSq = rmsCoeff * dryRmsSq + (1.0f - rmsCoeff) * dryPower;
        wetRmsSq = dryRmsSq;
        wetTrimGain = trimCoeff * wetTrimGain + (1.0f - trimCoeff) * 1.0f;
    }

    // -------------------------------------------------------------------------
    // 3. Master Volume + Output DC Block + Hidden Transparent Safety Limiter (-0.5 dBFS)
    // -------------------------------------------------------------------------
    const float volGain = (p.volume <= 0.001f) ? 0.0f : (p.volume * p.volume * 1.6f);
    float outL = dcL.process(postCompL * volGain);
    float outR = dcR.process(postCompR * volGain);

    constexpr float kLimiterCeiling = 0.94406088f; // -0.5 dBFS
    const float outPeak = std::max(std::abs(outL), std::abs(outR));
    const float desiredLimGain = (outPeak > kLimiterCeiling) ? (kLimiterCeiling / outPeak) : 1.0f;

    if (desiredLimGain < limGain)
        limGain = limAttCoeff * limGain + (1.0f - limAttCoeff) * desiredLimGain;
    else
        limGain = limRelCoeff * limGain + (1.0f - limRelCoeff) * desiredLimGain;

    outL *= limGain;
    outR *= limGain;

    left  = applyCeilingGuard(outL);
    right = applyCeilingGuard(outR);
}

} // namespace volt10::dsp
