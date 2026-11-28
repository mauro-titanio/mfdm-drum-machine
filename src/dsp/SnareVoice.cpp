#include "SnareVoice.h"

namespace volt10::dsp
{

void SnareVoice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    shellOsc1.prepare(sr);
    shellOsc2.prepare(sr);
    dcBlocker.prepare(sr, 20.0f);
    reset();
}

void SnareVoice::reset()
{
    active = false;
    snappyEnv = 0.0f;
    shellOsc1.reset();
    shellOsc2.reset();
    snappySvf.reset();
    oversampler.reset();
    dcBlocker.reset();
}

void SnareVoice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.25f : 1.0f;
    shellOsc1.reset();
    shellOsc2.reset();
    shellOsc1.trigger(1.25f * accentBoost, 0.35f);
    shellOsc2.trigger(1.10f * accentBoost, 0.25f);
    snappyEnv = 1.0f;
    active = true;
}

float SnareVoice::processSample(const SnareParams& p) noexcept
{
    if (!active)
        return 0.0f;

    // Shell: 2 bridged-T sine oscillators (primary tunable ~2 oct, secondary fixed ~330 Hz)
    const float osc1Freq = expMap(p.shellPitch, 95.0f, 380.0f);
    const float osc2Freq = 330.0f;
    const float s1 = shellOsc1.process(osc1Freq, 0.14f, 0.015f);
    const float s2 = shellOsc2.process(osc2Freq, 0.11f, 0.012f);
    const float shellSig = s1 * (1.0f - p.tone) + s2 * p.tone;

    // Snappy: noise -> 12 dB/oct SVF (HP/BP) with resonance Mid (mild) / Low (med) / High (self-osc)
    const float cutoffHz = expMap(p.cutoff, 250.0f, 14000.0f);
    float q = 1.25f;
    if (p.resonance == 1)      q = 4.8f;   // Low position = medium resonance
    else if (p.resonance == 2) q = 100.0f; // High position = self-oscillation

    const float osSr = sr * 2.0f;
    snappySvf.setParams(cutoffHz, q, osSr);

    const float noise = rng.nextBipolar();
    const float filteredSnappy = oversampler.process2x(noise, [&](float x) noexcept {
        const auto out = snappySvf.process(x, true);
        return (p.filterMode == 0) ? out.hp : out.bp;
    });

    const float snappySig = filteredSnappy * snappyEnv * 0.95f;

    // Snappy decay from ~10 ms up to ~10 seconds
    const float decaySec = expMap(p.decay, 0.010f, 10.0f);
    snappyEnv *= expDecayCoeff(decaySec, sr);
    if (snappyEnv < 1e-5f)
        snappyEnv = 0.0f;

    if (!shellOsc1.isActive() && !shellOsc2.isActive() && snappyEnv == 0.0f)
        active = false;

    const float mix = shellSig * (1.0f - p.shellSnappy) + snappySig * p.shellSnappy;
    return dcBlocker.process(softClip(mix * velGain * accentBoost * p.level * 1.25f));
}

} // namespace volt10::dsp
