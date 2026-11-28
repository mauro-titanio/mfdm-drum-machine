#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"
#include <array>

namespace volt10::dsp
{

struct RimshotParams
{
    float pitch      = 0.50f; // 0..1 -> ~2 octaves on fundamental oscillator
    float modDecay   = 0.25f; // 0..1 -> 8..800 ms (drives VCA & Filter Mod)
    float cutoff     = 0.60f; // 0..1 -> 180..12000 Hz
    float filterMod  = 0.15f; // -1..+1 bipolar attenuverter
    int   filterMode = 1;     // 0 = HP, 1 = BP, 2 = LP
    int   mode       = 0;     // 0 = HI (rimshot), 1 = LOW (tom/kick), 2 = CLV (1 osc clave)
    float resonance  = 0.35f; // 0..1 -> up to self-oscillation
    float level      = 0.75f; // 0..1
};

class RimshotVoice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active; }

    float processSample(const RimshotParams& p) noexcept;

private:
    float sr = 48000.0f;
    bool active = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;
    float modEnv = 0.0f;

    std::array<BridgedTResonator, 3> oscs;
    TptSvf svf;
    Halfband2x oversampler;
    DcBlocker dcBlocker;
};

} // namespace volt10::dsp
