#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"

namespace volt10::dsp
{

struct BassDrum1Params
{
    float pitch      = 0.30f; // 0..1 -> 28..240 Hz
    float decay      = 0.45f; // 0..1 -> 40..1800 ms
    float pitchDecay = 0.33f; // 0..1 -> 8..450 ms
    float subLevel   = 0.25f; // 0..1
    float decAmt     = 0.70f; // 0..1
    int   wave       = 0;     // 0 = Sine, 1 = Square
    float clickLevel = 0.45f; // 0..1
    float level      = 0.85f; // 0..1
};

class BassDrum1Voice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active; }

    float processSample(const BassDrum1Params& p) noexcept;

private:
    float sr = 48000.0f;
    bool active = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;

    float vcoPhase = 0.0f;
    float subPhase = 0.0f;
    float ampEnv = 0.0f;
    float pitchEnv = 0.0f;
    float clickEnv = 0.0f;

    Halfband2x oversampler;
    DcBlocker dcBlocker;
    OnePoleLP clickFilter;
    FastRandom rng{ 0xBD100001u };
};

} // namespace volt10::dsp
