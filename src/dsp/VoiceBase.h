#pragma once

namespace volt10::dsp
{

class VoiceBase
{
public:
    virtual ~VoiceBase() = default;

    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;
    virtual void trigger(float velocity, bool accented) = 0;
    virtual bool isActive() const noexcept = 0;
};

} // namespace volt10::dsp
