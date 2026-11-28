#include "BassDrum1Voice.h"

namespace volt10::dsp
{

void BassDrum1Voice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    dcBlocker.prepare(sr, 16.0f);
    clickFilter.setCutoff(3200.0f, sr);
    reset();
}

void BassDrum1Voice::reset()
{
    active = false;
    vcoPhase = 0.0f;
    subPhase = 0.0f;
    ampEnv = 0.0f;
    pitchEnv = 0.0f;
    clickEnv = 0.0f;
    oversampler.reset();
    dcBlocker.reset();
    clickFilter.reset();
}

void BassDrum1Voice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.28f : 1.0f;
    // Reset phase to zero-crossing peak onset for tight, consistent low-end punch
    vcoPhase = 0.25f;
    subPhase = 0.0f;
    ampEnv = 1.0f;
    pitchEnv = 1.0f;
    clickEnv = 1.0f;
    active = true;
}

float BassDrum1Voice::processSample(const BassDrum1Params& p) noexcept
{
    if (!active)
        return 0.0f;

    const float baseFreq    = expMap(p.pitch, 28.0f, 240.0f);
    const float ampDecaySec = expMap(p.decay, 0.040f, 1.800f);
    const float pitDecaySec = expMap(p.pitchDecay, 0.008f, 0.450f);
    const float sweepOcts   = p.decAmt * 4.8f * (accentBoost > 1.0f ? 1.12f : 1.0f);

    const float instFreq = clampf(baseFreq * std::pow(2.0f, pitchEnv * sweepOcts), 20.0f, sr * 0.42f);
    const float osSr = sr * 2.0f;
    const float phaseInc = instFreq / osSr;

    auto renderCore2x = [&]() noexcept -> float
    {
        vcoPhase += phaseInc;
        if (vcoPhase >= 1.0f)
        {
            vcoPhase -= 1.0f;
            subPhase = (subPhase < 0.5f) ? 0.75f : 0.25f;
        }
        // Triangle core in [-1, 1]
        const float tri = 4.0f * std::abs(vcoPhase - 0.5f) - 1.0f;

        float mainOsc = 0.0f;
        if (p.wave == 0)
        {
            // Sine waveshaper from triangle core with subtle analog saturation
            mainOsc = softClip(std::sin(tri * (kPi * 0.5f)) * 1.18f);
        }
        else
        {
            // Harmonically rich square waveshaper from triangle core
            mainOsc = softClip(tri * 7.5f) * 0.85f;
        }

        // -1 octave square sub-oscillator
        const float subOsc = (subPhase < 0.5f) ? -1.0f : 1.0f;
        const float mixed = mainOsc + subOsc * (p.subLevel * 0.65f);
        return softClip(mixed * 1.05f);
    };

    const float s0 = renderCore2x();
    const float s1 = renderCore2x();
    const float coreOut = oversampler.downsample(s0, s1);

    // Transient click generator (crisp damped burst)
    float clickSig = 0.0f;
    if (clickEnv > 1e-4f)
    {
        const float impulse = clickEnv * (0.65f + 0.35f * rng.nextBipolar());
        clickSig = clickFilter.process(impulse) * p.clickLevel * 0.9f * accentBoost;
        clickEnv *= expDecayCoeff(0.0045f, sr);
    }

    const float shaped = (coreOut * ampEnv + clickSig) * velGain * accentBoost * p.level;

    ampEnv   *= expDecayCoeff(ampDecaySec, sr);
    pitchEnv *= expDecayCoeff(pitDecaySec, sr);

    if (ampEnv < 1e-5f && clickEnv < 1e-4f)
    {
        ampEnv = 0.0f;
        pitchEnv = 0.0f;
        clickEnv = 0.0f;
        active = false;
    }

    return dcBlocker.process(shaped);
}

} // namespace volt10::dsp
