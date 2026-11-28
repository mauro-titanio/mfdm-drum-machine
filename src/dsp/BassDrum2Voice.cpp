#include "BassDrum2Voice.h"

namespace volt10::dsp
{

void BassDrum2Voice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    twinT.prepare(sr);
    dcBlocker.prepare(sr, 14.0f);
    reset();
}

void BassDrum2Voice::reset()
{
    active = false;
    attackClick = 0.0f;
    twinT.reset();
    toneLp1.reset();
    toneLp2.reset();
    oversampler.reset();
    dcBlocker.reset();
}

void BassDrum2Voice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.25f : 1.0f;
    // Excite damped twin-T resonator with organic initial pitch drop
    twinT.reset();
    twinT.trigger(1.35f * accentBoost, 0.95f);
    attackClick = 0.65f * accentBoost;
    active = true;
}

float BassDrum2Voice::processSample(const BassDrum2Params& p) noexcept
{
    if (!active)
        return 0.0f;

    const float baseFreq = expMap(p.pitch, 28.0f, 220.0f);
    const float decaySec = expMap(p.decay, 0.060f, 2.200f);
    const float toneHz   = expMap(p.tone, 120.0f, 12000.0f);

    const float raw = twinT.process(baseFreq, decaySec, 0.020f);

    float click = 0.0f;
    if (attackClick > 1e-4f)
    {
        click = attackClick;
        attackClick *= expDecayCoeff(0.0022f, sr);
    }

    // 2x oversampled warm analog stage
    const float driven = oversampler.process2x(raw + click * 0.45f, [](float s) noexcept {
        return softClip(s * 1.15f);
    });

    toneLp1.setCutoff(toneHz, sr);
    toneLp2.setCutoff(toneHz, sr);
    const float filtered = toneLp2.process(toneLp1.process(driven));

    if (!twinT.isActive() && attackClick < 1e-4f)
        active = false;

    return dcBlocker.process(filtered * velGain * p.level * 1.15f);
}

} // namespace volt10::dsp
