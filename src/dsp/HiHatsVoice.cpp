#include "HiHatsVoice.h"

namespace volt10::dsp
{

void HiHatsVoice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    ohDc.prepare(sr, 30.0f);
    chDc.prepare(sr, 30.0f);
    sharedHp.setParams(6200.0f, 0.85f, sr);
    reset();
}

void HiHatsVoice::reset()
{
    phases.fill(0.0f);
    ohActive = false;
    chActive = false;
    ohChokedFade = false;
    ohChokedExcl = false;
    ohEnv = 0.0f;
    chEnv = 0.0f;
    sharedHp.reset();
    ohBp.reset();
    chBp.reset();
    ohOs.reset();
    chOs.reset();
    ohDc.reset();
    chDc.reset();
}

void HiHatsVoice::triggerOH(float velocity, bool accented) noexcept
{
    ohVel = clampf(velocity, 0.05f, 1.0f) * (accented ? 1.25f : 1.0f);
    ohEnv = 1.0f;
    ohChokedFade = false;
    ohChokedExcl = false;
    ohActive = true;
}

void HiHatsVoice::triggerCH(float velocity, bool accented, int mode) noexcept
{
    chVel = clampf(velocity, 0.05f, 1.0f) * (accented ? 1.25f : 1.0f);
    chEnv = 1.0f;
    chActive = true;

    if (ohActive)
    {
        if (mode == 0) // EXCL: immediate choke of OH
        {
            ohChokedExcl = true;
            ohChokedFade = false;
        }
        else if (mode == 1) // FADE: classic 808 shortened OH tail
        {
            ohChokedFade = true;
            ohChokedExcl = false;
        }
        // mode == 2 (IND): no interaction
    }
}

void HiHatsVoice::processSample(const HiHatsParams& p, float& ohOut, float& chOut) noexcept
{
    ohOut = 0.0f;
    chOut = 0.0f;

    if (!ohActive && !chActive)
        return;

    // Shared metallic 6-square oscillator bank + subtle crisp noise
    float metalSum = 0.0f;
    for (size_t i = 0; i < 6; ++i)
    {
        phases[i] += kMetalFreqs[i] / sr;
        if (phases[i] >= 1.0f)
            phases[i] -= 1.0f;
        metalSum += (phases[i] < 0.5f) ? 1.0f : -1.0f;
    }
    const float rawSource = (metalSum * (1.0f / 6.0f)) * 0.82f + rng.nextBipolar() * 0.28f;
    const float metallic = sharedHp.process(rawSource, false).hp * 1.35f;

    const float cutoffHz = expMap(p.cutoff, 1000.0f, 16000.0f);

    if (ohActive)
    {
        float sig = metallic * ohEnv;
        if (p.filterOn)
        {
            ohBp.setParams(cutoffHz, 2.6f, sr * 2.0f);
            sig = ohOs.process2x(sig, [&](float s) noexcept {
                return ohBp.process(s, true).bp * 2.2f;
            });
        }
        ohOut = ohDc.process(softClip(sig * ohVel * p.ohLevel));

        float ohDecaySec = expMap(p.decay, 0.025f, 2.500f);
        if (ohChokedExcl)      ohDecaySec = 0.0012f; // immediate cut (~1.2 ms anti-click)
        else if (ohChokedFade) ohDecaySec = 0.028f;  // classic smooth fade cut

        ohEnv *= expDecayCoeff(ohDecaySec, sr);
        if (ohEnv < 1e-5f)
        {
            ohEnv = 0.0f;
            ohActive = false;
            ohChokedExcl = false;
            ohChokedFade = false;
        }
    }

    if (chActive)
    {
        float sig = metallic * chEnv;
        if (p.filterOn)
        {
            chBp.setParams(cutoffHz, 2.6f, sr * 2.0f);
            sig = chOs.process2x(sig, [&](float s) noexcept {
                return chBp.process(s, true).bp * 2.2f;
            });
        }
        chOut = chDc.process(softClip(sig * chVel * p.chLevel));

        // Closed hihat has fixed tight decay (~42 ms)
        chEnv *= expDecayCoeff(0.042f, sr);
        if (chEnv < 1e-5f)
        {
            chEnv = 0.0f;
            chActive = false;
        }
    }
}

} // namespace volt10::dsp
