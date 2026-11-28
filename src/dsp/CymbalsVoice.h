#pragma once

#include "CymbalSampleBank.h"
#include "DspUtils.h"

namespace volt10::dsp
{

struct CymbalsParams
{
    float crashPitch = 0.50f; // 0..1 -> 0.25x..4.0x playback rate
    float ridePitch  = 0.50f; // 0..1 -> 0.25x..4.0x playback rate
    float crashDecay = 0.65f; // 0..1 -> 20 ms..7000 ms
    float rideDecay  = 0.55f; // 0..1 -> 20 ms..7000 ms
    int   select     = 1;     // 1..10
    bool  rideLoop   = false; // On: loops Ride sample while VCA decays
    float crashLevel = 0.72f; // 0..1
    float rideLevel  = 0.72f; // 0..1
};

class CymbalsVoice
{
public:
    void prepare(double sampleRate, int maxBlockSize, const CymbalSampleBank* bankPtr);
    void reset();

    void triggerCrash(float velocity, bool accented) noexcept;
    void triggerRide(float velocity, bool accented) noexcept;

    void processSample(const CymbalsParams& p, float& crashOut, float& rideOut) noexcept;

    bool isCrashActive() const noexcept { return crashActive; }
    bool isRideActive() const noexcept { return rideActive; }

private:
    static float readHermite(const std::vector<float>& data, double pos) noexcept;

    double sr = 48000.0;
    const CymbalSampleBank* bank = nullptr;

    bool crashActive = false;
    bool rideActive = false;
    double crashPos = 0.0;
    double ridePos = 0.0;
    float crashEnv = 0.0f;
    float rideEnv = 0.0f;
    float crashVel = 1.0f;
    float rideVel = 1.0f;

    DcBlocker crashDc;
    DcBlocker rideDc;
};

} // namespace volt10::dsp
