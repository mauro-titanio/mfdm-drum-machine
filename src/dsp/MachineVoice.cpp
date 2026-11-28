#include "MachineVoice.h"

namespace volt10::dsp
{

void MachineVoice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    dcBlocker.prepare(sr, 18.0f);
    clickFilter.setCutoff(4500.0f, sr);
    reset();
}

void MachineVoice::reset()
{
    active = false;
    droneActive = false;
    phase1 = 0.0f;
    phase2 = 0.0f;
    membrEnv = 0.0f;
    pitchEnv = 0.0f;
    noiseEnv = 0.0f;
    clickEnv = 0.0f;
    oversampler.reset();
    noiseFilter.reset();
    clickFilter.reset();
    dcBlocker.reset();
}

void MachineVoice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.25f : 1.0f;
    phase1 = 0.0f;
    phase2 = 0.0f;
    membrEnv = 1.0f;
    pitchEnv = 1.0f;
    noiseEnv = 1.0f;
    clickEnv = 1.0f;
    active = true;
}

float MachineVoice::processSample(const MachineParams& p) noexcept
{
    const bool isDrone = (p.noiseDecay >= 0.99f && p.noiseLevel > 0.001f && p.level > 0.001f);
    droneActive = isDrone;

    if (!active && !isDrone)
        return 0.0f;

    const float baseFreq = expMap(p.membrPitch, 45.0f, 600.0f);
    const float sweepOct = p.decAmt * 3.8f;
    const float pitchMod = std::pow(2.0f, pitchEnv * sweepOct);

    // Wide bipolar detune: ratio from 0.25x (-2 oct) to 4.0x (+2 oct) + FM interaction
    const float ratio2 = std::pow(2.0f, p.detune * 2.0f);
    const float fmIndex = std::abs(p.detune) * 1.45f;

    const float osSr = sr * 2.0f;
    const float f1 = clampf(baseFreq * pitchMod, 20.0f, osSr * 0.40f);
    const float f2 = clampf(baseFreq * ratio2 * pitchMod, 20.0f, osSr * 0.40f);

    float membrOut = 0.0f;
    if (membrEnv > 1e-5f)
    {
        auto renderMembr2x = [&]() noexcept -> float
        {
            phase2 += f2 / osSr;
            if (phase2 >= 1.0f) phase2 -= 1.0f;
            const float tri2 = 4.0f * std::abs(phase2 - 0.5f) - 1.0f;

            // Cross-FM modulation from VCO2 into VCO1 phase increment
            const float f1Mod = clampf(f1 * (1.0f + tri2 * fmIndex * 0.55f), 15.0f, osSr * 0.42f);
            phase1 += f1Mod / osSr;
            if (phase1 >= 1.0f) phase1 -= 1.0f;
            const float tri1 = 4.0f * std::abs(phase1 - 0.5f) - 1.0f;

            const float sum = tri1 * p.membr1Lvl + tri2 * p.membr2Lvl;
            return softClip(sum * 0.85f);
        };

        const float s0 = renderMembr2x();
        const float s1 = renderMembr2x();
        membrOut = oversampler.downsample(s0, s1) * membrEnv;
    }

    // Snappy / Noise section with continuous drone at max noiseDecay
    float noiseOut = 0.0f;
    const float effNoiseEnv = isDrone ? std::max(noiseEnv, 0.85f) : noiseEnv;
    if (effNoiseEnv > 1e-5f && p.noiseLevel > 0.0005f)
    {
        const float nFreq = expMap(p.noisePitch, 300.0f, 16000.0f);
        noiseFilter.setParams(nFreq, 2.2f, sr);
        const float n = rng.nextBipolar();
        const auto filt = noiseFilter.process(n, false);
        noiseOut = (filt.bp * 1.4f + filt.hp * 0.35f) * effNoiseEnv * p.noiseLevel;
    }

    // Independent noisy click transient at start of snappy
    float clickOut = 0.0f;
    if (clickEnv > 1e-4f && p.clickLevel > 0.0005f)
    {
        const float burst = rng.nextBipolar() * clickEnv;
        clickOut = clickFilter.process(burst) * p.clickLevel * 1.1f;
        clickEnv *= expDecayCoeff(0.0040f, sr);
    }

    // Advance envelopes
    const float membrDecSec = expMap(p.membrDecay, 0.020f, 2.000f);
    const float pitchDecSec = expMap(p.pitchDecay, 0.008f, 0.600f);
    const float noiseDecSec = expMap(p.noiseDecay, 0.010f, 4.000f);

    if (membrEnv > 1e-5f) membrEnv *= expDecayCoeff(membrDecSec, sr); else membrEnv = 0.0f;
    if (pitchEnv > 1e-5f) pitchEnv *= expDecayCoeff(pitchDecSec, sr); else pitchEnv = 0.0f;
    if (!isDrone)
    {
        if (noiseEnv > 1e-5f) noiseEnv *= expDecayCoeff(noiseDecSec, sr); else noiseEnv = 0.0f;
    }

    if (!isDrone && membrEnv == 0.0f && noiseEnv == 0.0f && clickEnv < 1e-4f)
        active = false;

    const float total = (membrOut + noiseOut + clickOut) * (isDrone ? 1.0f : velGain * accentBoost) * p.level;
    return dcBlocker.process(softClip(total));
}

} // namespace volt10::dsp
