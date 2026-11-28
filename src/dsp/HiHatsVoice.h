#pragma once

#include "DspUtils.h"
#include <array>

namespace volt10::dsp
{

struct HiHatsParams
{
    float decay    = 0.45f; // 0..1 -> OH decay (25 ms..2500 ms); CH decay is fixed
    float cutoff   = 0.60f; // 0..1 -> 1 kHz..16 kHz BP
    int   mode     = 1;     // 0 = EXCL, 1 = FADE, 2 = IND
    bool  filterOn = true;
    float ohLevel  = 0.75f; // 0..1
    float chLevel  = 0.78f; // 0..1
};

class HiHatsVoice
{
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void triggerOH(float velocity, bool accented) noexcept;
    void triggerCH(float velocity, bool accented, int mode) noexcept;

    void processSample(const HiHatsParams& p, float& ohOut, float& chOut) noexcept;

    bool isOHActive() const noexcept { return ohActive; }
    bool isCHActive() const noexcept { return chActive; }

private:
    static constexpr std::array<float, 6> kMetalFreqs = {
        205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f
    };

    float sr = 48000.0f;
    std::array<float, 6> phases{};

    bool ohActive = false;
    bool chActive = false;
    bool ohChokedFade = false;
    bool ohChokedExcl = false;

    float ohEnv = 0.0f;
    float chEnv = 0.0f;
    float ohVel = 1.0f;
    float chVel = 1.0f;

    TptSvf sharedHp;
    TptSvf ohBp;
    TptSvf chBp;
    Halfband2x ohOs;
    Halfband2x chOs;
    DcBlocker ohDc;
    DcBlocker chDc;
    FastRandom rng{ 0x80844A75u };
};

} // namespace volt10::dsp
