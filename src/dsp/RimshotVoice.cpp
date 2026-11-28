#include "RimshotVoice.h"

namespace volt10::dsp
{

void RimshotVoice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    for (auto& o : oscs)
        o.prepare(sr);
    dcBlocker.prepare(sr, 20.0f);
    reset();
}

void RimshotVoice::reset()
{
    active = false;
    modEnv = 0.0f;
    for (auto& o : oscs)
        o.reset();
    svf.reset();
    oversampler.reset();
    dcBlocker.reset();
}

void RimshotVoice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.25f : 1.0f;
    for (auto& o : oscs)
    {
        o.reset();
        o.trigger(1.15f * accentBoost, 0.15f);
    }
    modEnv = 1.0f;
    active = true;
}

float RimshotVoice::processSample(const RimshotParams& p) noexcept
{
    if (!active)
        return 0.0f;

    const float modDecaySec = expMap(p.modDecay, 0.008f, 0.800f);
    const float oscDecaySec = std::max(0.035f, modDecaySec * 1.15f);

    float coreSig = 0.0f;
    if (p.mode == 0)
    {
        // HI: Classic triple bridged-T rimshot (~2 octave fundamental)
        const float f0 = expMap(p.pitch, 320.0f, 1280.0f);
        const float o0 = oscs[0].process(f0, oscDecaySec, 0.008f);
        const float o1 = oscs[1].process(f0 * 1.78f, oscDecaySec * 0.8f, 0.006f);
        const float o2 = oscs[2].process(f0 * 2.74f, oscDecaySec * 0.65f, 0.005f);
        coreSig = (o0 * 0.55f + o1 * 0.35f + o2 * 0.25f);
    }
    else if (p.mode == 1)
    {
        // LOW: Lower tom/kick pitch range
        const float f0 = expMap(p.pitch, 68.0f, 272.0f);
        const float o0 = oscs[0].process(f0, oscDecaySec * 1.4f, 0.015f);
        const float o1 = oscs[1].process(f0 * 1.52f, oscDecaySec * 0.9f, 0.010f);
        const float o2 = oscs[2].process(f0 * 2.21f, oscDecaySec * 0.65f, 0.008f);
        coreSig = (o0 * 0.65f + o1 * 0.25f + o2 * 0.18f);
    }
    else
    {
        // CLV: Single bright wooden clave oscillator
        const float f0 = expMap(p.pitch, 750.0f, 3000.0f);
        coreSig = oscs[0].process(f0, oscDecaySec * 0.85f, 0.004f) * 0.95f;
    }

    // Filter cutoff modulated by Mod Decay via bipolar attenuverter Filter Mod
    const float baseCutoff = expMap(p.cutoff, 180.0f, 12000.0f);
    const float modOcts = p.filterMod * 4.0f * modEnv;
    const float effCutoff = clampf(baseCutoff * std::pow(2.0f, modOcts), 30.0f, sr * 0.44f);

    // Resonance: 0..0.92 maps Q=0.7..22; >=0.93 enters stable self-oscillation
    const float q = (p.resonance >= 0.93f) ? 80.0f : expMap(p.resonance / 0.93f, 0.75f, 22.0f);

    svf.setParams(effCutoff, q, sr * 2.0f);
    const float filtered = oversampler.process2x(coreSig, [&](float s) noexcept {
        const auto out = svf.process(s, true);
        if (p.filterMode == 0) return out.hp;
        if (p.filterMode == 1) return out.bp * 1.6f;
        return out.lp;
    });

    // Mod Decay envelope controls VCA amplitude
    const float shaped = filtered * modEnv;
    modEnv *= expDecayCoeff(modDecaySec, sr);
    if (modEnv < 1e-5f)
    {
        modEnv = 0.0f;
        active = false;
    }

    return dcBlocker.process(softClip(shaped * velGain * accentBoost * p.level * 1.35f));
}

} // namespace volt10::dsp
