#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"

namespace volt10::dsp
{

struct SnareParams
{
    float shellPitch  = 0.45f; // 0..1 -> ~2 octaves (95..380 Hz)
    float cutoff      = 0.55f; // 0..1 -> 250..14000 Hz
    float decay       = 0.35f; // 0..1 -> 10 ms..10 s
    float tone        = 0.40f; // 0..1 -> primary osc .. fixed osc
    int   filterMode  = 0;     // 0 = HP, 1 = BP
    int   resonance   = 0;     // 0 = Mid (mild), 1 = Low (medium), 2 = High (self-osc)
    float shellSnappy = 0.55f; // 0 = shell only, 1 = snappy only
    float level       = 0.80f; // 0..1
};

class SnareVoice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active; }

    float processSample(const SnareParams& p) noexcept;

private:
    float sr = 48000.0f;
    bool active = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;
    float snappyEnv = 0.0f;

    BridgedTResonator shellOsc1;
    BridgedTResonator shellOsc2;
    TptSvf snappySvf;
    Halfband2x oversampler;
    DcBlocker dcBlocker;
    FastRandom rng{ 0x5AA00004u };
};

} // namespace volt10::dsp
