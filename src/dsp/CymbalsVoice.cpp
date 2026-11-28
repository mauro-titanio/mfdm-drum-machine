#include "CymbalsVoice.h"
#include <algorithm>
#include <cmath>

namespace volt10::dsp
{

void CymbalsVoice::prepare(double sampleRate, int /*maxBlockSize*/, const CymbalSampleBank* bankPtr)
{
    sr = std::max(8000.0, sampleRate);
    bank = bankPtr;
    crashDc.prepare(static_cast<float>(sr), 20.0f);
    rideDc.prepare(static_cast<float>(sr), 20.0f);
    reset();
}

void CymbalsVoice::reset()
{
    crashActive = false;
    rideActive = false;
    crashPos = 0.0;
    ridePos = 0.0;
    crashEnv = 0.0f;
    rideEnv = 0.0f;
    crashDc.reset();
    rideDc.reset();
}

void CymbalsVoice::triggerCrash(float velocity, bool accented) noexcept
{
    crashVel = clampf(velocity, 0.05f, 1.0f) * (accented ? 1.25f : 1.0f);
    crashPos = 0.0;
    crashEnv = 1.0f;
    crashActive = true;
}

void CymbalsVoice::triggerRide(float velocity, bool accented) noexcept
{
    rideVel = clampf(velocity, 0.05f, 1.0f) * (accented ? 1.25f : 1.0f);
    ridePos = 0.0;
    rideEnv = 1.0f;
    rideActive = true;
}

float CymbalsVoice::readHermite(const std::vector<float>& data, double pos) noexcept
{
    const size_t size = data.size();
    if (size < 4 || pos < 0.0)
        return 0.0f;

    const size_t i1 = static_cast<size_t>(pos);
    if (i1 >= size)
        return 0.0f;

    const float frac = static_cast<float>(pos - static_cast<double>(i1));
    const size_t i0 = (i1 > 0) ? (i1 - 1) : 0;
    const size_t i2 = std::min(i1 + 1, size - 1);
    const size_t i3 = std::min(i1 + 2, size - 1);

    const float y0 = data[i0];
    const float y1 = data[i1];
    const float y2 = data[i2];
    const float y3 = data[i3];

    const float c0 = y1;
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

void CymbalsVoice::processSample(const CymbalsParams& p, float& crashOut, float& rideOut) noexcept
{
    crashOut = 0.0f;
    rideOut = 0.0f;

    if (bank == nullptr || (!crashActive && !rideActive))
        return;

    const int setIdx = std::clamp(p.select - 1, 0, kNumCymbalSets - 1);

    if (crashActive)
    {
        const auto& buf = bank->getCrashSample(setIdx);
        if (!buf.isValid() || crashPos >= static_cast<double>(buf.samples.size()))
        {
            crashActive = false;
        }
        else
        {
            const float sample = readHermite(buf.samples, crashPos);
            crashOut = crashDc.process(softClip(sample * crashEnv * crashVel * p.crashLevel));

            const double rate = static_cast<double>(expMap(p.crashPitch, 0.25f, 4.0f)) * (buf.sampleRate / sr);
            crashPos += rate;

            const float decaySec = expMap(p.crashDecay, 0.020f, 7.000f);
            crashEnv *= expDecayCoeff(decaySec, static_cast<float>(sr));
            if (crashEnv < 1e-5f || crashPos >= static_cast<double>(buf.samples.size()))
            {
                crashEnv = 0.0f;
                crashActive = false;
            }
        }
    }

    if (rideActive)
    {
        const auto& buf = bank->getRideSample(setIdx);
        if (!buf.isValid())
        {
            rideActive = false;
        }
        else
        {
            const double bufLen = static_cast<double>(buf.samples.size());
            // When Ride Loop is ON, loop a rhythmic segment (up to ~180 ms of the sample or full short sample)
            // during the VCA envelope decay, creating a metallic delay-like shimmer.
            const double loopEnd = p.rideLoop
                ? std::min(bufLen - 2.0, std::max(512.0, buf.sampleRate * 0.185))
                : bufLen;
            const double loopStart = p.rideLoop ? std::min(loopEnd * 0.05, 64.0) : 0.0;

            if (!p.rideLoop && ridePos >= bufLen)
            {
                rideActive = false;
            }
            else
            {
                float sample = readHermite(buf.samples, ridePos);

                // Smooth 64-sample micro-crossfade near loop wrap boundary to avoid clicks
                if (p.rideLoop && ridePos > loopEnd - 64.0 && loopEnd > loopStart + 128.0)
                {
                    const float fade = clampf(static_cast<float>((ridePos - (loopEnd - 64.0)) / 64.0), 0.0f, 1.0f);
                    const double wrapPos = loopStart + (ridePos - (loopEnd - 64.0));
                    const float nextSample = readHermite(buf.samples, wrapPos);
                    sample = sample * (1.0f - fade) + nextSample * fade;
                }

                rideOut = rideDc.process(softClip(sample * rideEnv * rideVel * p.rideLevel));

                const double rate = static_cast<double>(expMap(p.ridePitch, 0.25f, 4.0f)) * (buf.sampleRate / sr);
                ridePos += rate;

                if (p.rideLoop && ridePos >= loopEnd)
                    ridePos = loopStart + std::fmod(ridePos - loopStart, std::max(1.0, loopEnd - loopStart));

                const float decaySec = expMap(p.rideDecay, 0.020f, 7.000f);
                rideEnv *= expDecayCoeff(decaySec, static_cast<float>(sr));
                if (rideEnv < 1e-5f || (!p.rideLoop && ridePos >= bufLen))
                {
                    rideEnv = 0.0f;
                    rideActive = false;
                }
            }
        }
    }
}

} // namespace volt10::dsp
