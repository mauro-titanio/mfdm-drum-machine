#include "ClapVoice.h"

namespace volt10::dsp
{

void ClapVoice::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = static_cast<float>(std::max(8000.0, sampleRate));
    const float scale = sr / 48000.0f;
    // Prime-ratio short diffusion taps (~11ms, ~17ms, ~24ms, ~32ms)
    delayLen[0] = std::clamp(static_cast<int>(541.0f * scale), 64, kMaxDelayLen - 1);
    delayLen[1] = std::clamp(static_cast<int>(827.0f * scale), 64, kMaxDelayLen - 1);
    delayLen[2] = std::clamp(static_cast<int>(1151.0f * scale), 64, kMaxDelayLen - 1);
    delayLen[3] = std::clamp(static_cast<int>(1523.0f * scale), 64, kMaxDelayLen - 1);

    for (auto& lp : dampLp)
        lp.setCutoff(4200.0f, sr);

    dcBlocker.prepare(sr, 25.0f);
    reset();
}

void ClapVoice::reset()
{
    active = false;
    sustainOpen = false;
    samplesSinceTrig = 0;
    pulseEnv = 0.0f;
    tailEnv = 0.0f;
    reverbEnergy = 0.0f;
    lfsr.reset(0xC1A924u);
    bpFilter.reset();
    oversampler.reset();
    dcBlocker.reset();
    for (auto& buf : delayBuf)
        buf.fill(0.0f);
    writeIdx.fill(0);
    for (auto& lp : dampLp)
        lp.reset();
}

void ClapVoice::trigger(float velocity, bool accented)
{
    velGain = clampf(velocity, 0.05f, 1.0f);
    accentBoost = accented ? 1.25f : 1.0f;
    samplesSinceTrig = 0;
    pulseEnv = 1.0f;
    tailEnv = 1.0f;
    active = true;
}

float ClapVoice::processReverb(float input, float decayNorm) noexcept
{
    const float decaySec = expMap(decayNorm, 0.045f, 2.500f);
    // Hadamard 4x4 feedback matrix with per-line decay gain
    std::array<float, 4> tap{};
    for (size_t i = 0; i < 4; ++i)
    {
        const int rIdx = (writeIdx[i] - delayLen[i] + kMaxDelayLen) % kMaxDelayLen;
        tap[i] = dampLp[i].process(delayBuf[i][static_cast<size_t>(rIdx)]);
    }

    const float g = clampf(std::pow(0.001f, (0.022f / decaySec)), 0.15f, 0.94f);
    const float s0 = 0.5f * ( tap[0] + tap[1] + tap[2] + tap[3]);
    const float s1 = 0.5f * ( tap[0] - tap[1] + tap[2] - tap[3]);
    const float s2 = 0.5f * ( tap[0] + tap[1] - tap[2] - tap[3]);
    const float s3 = 0.5f * ( tap[0] - tap[1] - tap[2] + tap[3]);

    const std::array<float, 4> fb = { s0, s1, s2, s3 };
    for (size_t i = 0; i < 4; ++i)
    {
        delayBuf[i][static_cast<size_t>(writeIdx[i])] = softClip(input * 0.45f + fb[i] * g);
        writeIdx[i] = (writeIdx[i] + 1) % kMaxDelayLen;
    }

    const float wet = (tap[0] - tap[1] + tap[2] - tap[3]) * 0.42f;
    reverbEnergy = reverbEnergy * 0.999f + std::abs(wet) * 0.001f;
    return wet;
}

float ClapVoice::processSample(const ClapParams& p) noexcept
{
    // Sustain = 1.0 biases VCA open indefinitely; Sustain = 0.0 mutes output
    const bool infiniteSustain = (p.sustain >= 0.99f && p.level > 0.001f);
    sustainOpen = infiniteSustain;

    if (!active && !infiniteSustain)
        return 0.0f;

    if (p.sustain <= 0.002f)
    {
        if (active && reverbEnergy < 1e-5f && tailEnv < 1e-5f)
            active = false;
        return 0.0f;
    }

    // Variable-clock LFSR noise: 0.0 -> ~600 Hz crunchy 8-bit, 1.0 -> full Fs white noise
    const float clockRatio = expMap(p.pitch, 600.0f / sr, 1.0f);
    const float rawNoise = lfsr.process(clockRatio);

    // Multi-pulse clap burst spacing (~10.5 ms between 3 initial claps + final tail burst)
    const int spacing = std::max(1, static_cast<int>(0.0105f * sr));
    if (samplesSinceTrig == spacing || samplesSinceTrig == spacing * 2 || samplesSinceTrig == spacing * 3)
        pulseEnv = 1.0f;

    const float burstDecaySec = 0.012f;
    const float tailDecaySec  = expMap(p.sustain, 0.025f, 1.400f);

    float env = 0.0f;
    if (infiniteSustain)
    {
        env = std::max(0.75f, pulseEnv);
    }
    else
    {
        // Bias scales envelope depth smoothly from 0 (inaudible) to full
        const float biasGain = clampf(p.sustain * 2.2f, 0.0f, 1.15f);
        env = std::min(1.25f, (pulseEnv * 0.95f + tailEnv * 0.55f) * biasGain);
    }

    pulseEnv *= expDecayCoeff(burstDecaySec, sr);
    tailEnv  *= expDecayCoeff(tailDecaySec, sr);
    if (pulseEnv < 1e-5f) pulseEnv = 0.0f;
    if (tailEnv < 1e-5f)  tailEnv  = 0.0f;
    if (samplesSinceTrig < spacing * 5)
        ++samplesSinceTrig;

    const float vcaOut = rawNoise * env;

    // Optional resonant BP filter (2x oversampled saturation)
    auto applyFilter = [&](float x) noexcept -> float
    {
        if (!p.filterOn)
            return x;
        const float cutoffHz = expMap(p.cutoff, 300.0f, 8000.0f);
        bpFilter.setParams(cutoffHz, 2.8f, sr * 2.0f);
        return oversampler.process2x(x, [&](float s) noexcept {
            return bpFilter.process(s, true).bp * 2.1f;
        });
    };

    float out = 0.0f;
    if (p.reverbMode == 0)
    {
        // Reverb OFF
        out = applyFilter(vcaOut);
    }
    else if (p.reverbMode == 1)
    {
        // INT: Reverb tapped before filter (reverb + dry pass through filter)
        const float rev = processReverb(vcaOut, p.reverbDecay);
        out = applyFilter(vcaOut + rev * 0.85f);
    }
    else
    {
        // EXT: Reverb tapped after filter
        const float filt = applyFilter(vcaOut);
        const float rev = processReverb(filt, p.reverbDecay);
        out = filt + rev * 0.85f;
    }

    if (!infiniteSustain && pulseEnv == 0.0f && tailEnv == 0.0f && samplesSinceTrig > spacing * 4)
    {
        if (p.reverbMode == 0 || reverbEnergy < 1e-4f)
            active = false;
    }

    const float gain = (infiniteSustain ? 1.0f : velGain * accentBoost) * p.level;
    return dcBlocker.process(softClip(out * gain * 1.1f));
}

} // namespace volt10::dsp
