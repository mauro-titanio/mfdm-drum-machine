#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace volt10::dsp
{

static constexpr int kNumCymbalSets = 10;
static constexpr double kCymbalSampleRate = 48000.0;

struct CymbalBuffer
{
    std::vector<float> samples;
    double sampleRate = kCymbalSampleRate;

    bool isValid() const noexcept { return samples.size() > 64; }
};

struct CymbalSampleSet
{
    std::array<CymbalBuffer, kNumCymbalSets> crash;
    std::array<CymbalBuffer, kNumCymbalSets> ride;
};

class CymbalSampleBank
{
public:
    CymbalSampleBank();
    ~CymbalSampleBank() = default;

    // Called from message thread only (never audio thread)
    struct LoadReport
    {
        int crashLoaded = 0;
        int rideLoaded = 0;
        juce::String message;
    };

    LoadReport loadUserSamplesFromFolder(const juce::File& rootFolder);
    void setUseUserSamples(bool enabled) noexcept { useUserSamples.store(enabled, std::memory_order_release); }
    bool isUsingUserSamples() const noexcept { return useUserSamples.load(std::memory_order_acquire); }

    static juce::File getDefaultUserSamplesDirectory();
    static void ensureUserSampleFoldersExist(const juce::File& rootFolder);

    // Wait-free, lock-free audio-thread accessors
    const CymbalBuffer& getCrashSample(int index0To9) const noexcept;
    const CymbalBuffer& getRideSample(int index0To9) const noexcept;

private:
    void generateFactorySamples();
    static CymbalBuffer synthesizeCymbal(int setIndex, bool isRide);
    static bool loadSingleWav(const juce::File& file, CymbalBuffer& outBuf, juce::AudioFormatManager& fm);

    CymbalSampleSet factorySet;
    std::atomic<const CymbalSampleSet*> activeUserSet{ nullptr };
    std::atomic<bool> useUserSamples{ false };

    // Message-thread owned storage keeping previous snapshots alive until destruction (RT-safe)
    std::vector<std::unique_ptr<CymbalSampleSet>> userSetHistory;
};

} // namespace volt10::dsp
