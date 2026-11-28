#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"

namespace volt10::dsp
{

struct BassDrum2Params
{
    float pitch = 0.28f; // 0..1 -> 28..220 Hz (sub-sonic to tom range)
    float decay = 0.55f; // 0..1 -> 60..2200 ms
    float tone  = 0.65f; // 0..1 -> lowpass filter 120 Hz..12 kHz
    float level = 0.80f; // 0..1
};

class BassDrum2Voice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active; }

    float processSample(const BassDrum2Params& p) noexcept;

private:
    float sr = 48000.0f;
    bool active = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;
    float attackClick = 0.0f;

    BridgedTResonator twinT;
    OnePoleLP toneLp1;
    OnePoleLP toneLp2;
    Halfband2x oversampler;
    DcBlocker dcBlocker;
};

} // namespace volt10::dsp
