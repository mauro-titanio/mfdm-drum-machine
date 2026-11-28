#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"

namespace volt10::dsp
{

struct MachineParams
{
    float membrPitch = 0.40f; // 0..1 -> 45..600 Hz
    float detune     = 0.22f; // -1..+1 wide ratio & FM depth
    float noisePitch = 0.55f; // 0..1 -> 300..18000 Hz
    float membr1Lvl  = 0.80f; // 0..1
    float membr2Lvl  = 0.65f; // 0..1
    float noiseDecay = 0.35f; // 0..1 (>= 0.99 continuous noise drone)
    float pitchDecay = 0.35f; // 0..1 -> 8..600 ms
    float membrDecay = 0.45f; // 0..1 -> 20..2000 ms
    float noiseLevel = 0.40f; // 0..1
    float decAmt     = 0.50f; // 0..1
    float clickLevel = 0.35f; // 0..1
    float level      = 0.75f; // 0..1
};

class MachineVoice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active || droneActive; }

    float processSample(const MachineParams& p) noexcept;

private:
    float sr = 48000.0f;
    bool active = false;
    bool droneActive = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;

    float phase1 = 0.0f;
    float phase2 = 0.0f;
    float membrEnv = 0.0f;
    float pitchEnv = 0.0f;
    float noiseEnv = 0.0f;
    float clickEnv = 0.0f;

    Halfband2x oversampler;
    TptSvf noiseFilter;
    OnePoleLP clickFilter;
    DcBlocker dcBlocker;
    FastRandom rng{ 0x3AC00003u };
};

} // namespace volt10::dsp
