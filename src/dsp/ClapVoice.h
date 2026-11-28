#pragma once

#include "VoiceBase.h"
#include "DspUtils.h"
#include <array>

namespace volt10::dsp
{

struct ClapParams
{
    float pitch       = 0.85f; // 0..1 -> 8-bit crunchy LFSR to full white noise
    float sustain     = 0.45f; // 0..1 -> VCA bias (0 = silent, 1 = infinite)
    float reverbDecay = 0.45f; // 0..1 -> 40 ms..2.5 s
    float cutoff      = 0.55f; // 0..1 -> 300..8000 Hz BP
    int   reverbMode  = 1;     // 0 = Off, 1 = Int (pre-filter), 2 = Ext (post-filter)
    bool  filterOn    = true;
    float level       = 0.80f; // 0..1
};

class ClapVoice : public VoiceBase
{
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void reset() override;
    void trigger(float velocity, bool accented) override;
    bool isActive() const noexcept override { return active || sustainOpen; }

    float processSample(const ClapParams& p) noexcept;

private:
    static constexpr int kMaxDelayLen = 4096;

    float sr = 48000.0f;
    bool active = false;
    bool sustainOpen = false;
    float velGain = 1.0f;
    float accentBoost = 1.0f;

    // Multi-pulse clap generator
    int samplesSinceTrig = 0;
    float pulseEnv = 0.0f;
    float tailEnv = 0.0f;
    float reverbEnergy = 0.0f;

    LfsrNoise lfsr;
    TptSvf bpFilter;
    Halfband2x oversampler;
    DcBlocker dcBlocker;

    // Compact RT-safe 4-line FDN diffuser for simulated analog clap reverb
    std::array<std::array<float, kMaxDelayLen>, 4> delayBuf{};
    std::array<int, 4> delayLen{ 541, 827, 1151, 1523 };
    std::array<int, 4> writeIdx{ 0, 0, 0, 0 };
    std::array<OnePoleLP, 4> dampLp{};

    float processReverb(float input, float decayNorm) noexcept;
};

} // namespace volt10::dsp
