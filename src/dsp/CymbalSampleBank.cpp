#include "CymbalSampleBank.h"
#include "DspUtils.h"
#include <cmath>

namespace volt10::dsp
{

CymbalSampleBank::CymbalSampleBank()
{
    generateFactorySamples();
}

void CymbalSampleBank::generateFactorySamples()
{
    for (int i = 0; i < kNumCymbalSets; ++i)
    {
        factorySet.crash[static_cast<size_t>(i)] = synthesizeCymbal(i, false);
        factorySet.ride[static_cast<size_t>(i)]  = synthesizeCymbal(i, true);
    }
}

CymbalBuffer CymbalSampleBank::synthesizeCymbal(int setIndex, bool isRide)
{
    const double sr = kCymbalSampleRate;
    const float durationSec = isRide ? 1.85f : 2.20f;
    const size_t numSamples = static_cast<size_t>(sr * durationSec);

    CymbalBuffer buf;
    buf.sampleRate = sr;
    buf.samples.resize(numSamples, 0.0f);

    // 10 distinct timbral profiles spanning classic analog drums to industrial metallic textures
    static constexpr std::array<float, 10> kBaseFreqs = {
        310.0f, 420.0f, 235.0f, 520.0f, 365.0f, 280.0f, 475.0f, 195.0f, 610.0f, 260.0f
    };
    static constexpr std::array<float, 10> kFilterHz = {
        7200.0f, 9500.0f, 4800.0f, 6100.0f, 5400.0f, 8400.0f, 10500.0f, 3900.0f, 7800.0f, 5000.0f
    };
    static constexpr std::array<float, 10> kNoiseMix = {
        0.55f, 0.48f, 0.68f, 0.35f, 0.58f, 0.62f, 0.42f, 0.72f, 0.30f, 0.65f
    };
    static constexpr std::array<float, 10> kBitCrush = {
        0.0f, 0.0f, 0.0f, 0.15f, 0.65f, 0.0f, 0.0f, 0.10f, 0.25f, 0.55f
    };

    const size_t idx = static_cast<size_t>(std::clamp(setIndex, 0, 9));
    const float fBase = kBaseFreqs[idx] * (isRide ? 1.28f : 1.0f);
    const float filtFreq = kFilterHz[idx] * (isRide ? 1.12f : 0.96f);
    const float nMix = kNoiseMix[idx] * (isRide ? 0.65f : 1.0f);
    const float crush = kBitCrush[idx];

    // 8 inharmonic metallic partials
    std::array<float, 8> ratios = { 1.0f, 1.47f, 1.93f, 2.58f, 3.17f, 4.09f, 5.43f, 7.11f };
    for (size_t k = 0; k < ratios.size(); ++k)
        ratios[k] *= (1.0f + 0.03f * static_cast<float>((setIndex * 3 + static_cast<int>(k)) % 5));

    std::array<float, 8> phases{};
    FastRandom rng(0xC7B40001u + static_cast<uint32_t>(setIndex) * 97u + (isRide ? 31u : 0u));

    TptSvf hp, bp, bellBp;
    hp.setParams(isRide ? 2400.0f : 1800.0f, 0.9f, static_cast<float>(sr));
    bp.setParams(filtFreq, isRide ? 2.4f : 1.5f, static_cast<float>(sr));
    bellBp.setParams(clampf(fBase * 5.2f, 1200.0f, 11000.0f), 6.5f, static_cast<float>(sr));

    float peak = 1e-6f;
    float holdSample = 0.0f;
    const int holdStep = (crush > 0.3f) ? 3 : 1;

    for (size_t n = 0; n < numSamples; ++n)
    {
        const float t = static_cast<float>(n) / static_cast<float>(sr);

        // Metallic square/FM partial cluster
        float metal = 0.0f;
        for (size_t k = 0; k < ratios.size(); ++k)
        {
            const float f = clampf(fBase * ratios[k], 80.0f, 19000.0f);
            phases[k] += f / static_cast<float>(sr);
            if (phases[k] >= 1.0f) phases[k] -= 1.0f;
            const float sq = (phases[k] < 0.5f) ? 1.0f : -1.0f;
            const float partialWeight = 1.0f / (1.0f + 0.22f * static_cast<float>(k));
            metal += sq * partialWeight;
        }
        metal *= 0.28f;

        // Optional ring modulation for industrial sets (sets 3, 8, 9)
        if (setIndex == 3 || setIndex == 8 || setIndex == 9)
        {
            const float mod = std::sin(kTwoPi * (fBase * 2.13f) * t);
            metal = metal * (0.55f + 0.65f * mod);
        }

        const float noise = rng.nextBipolar();
        const float raw = metal * (1.0f - nMix) + noise * nMix;

        const float hpOut = hp.process(raw, false).hp;
        const float bpOut = bp.process(hpOut, false).bp;
        const float bellOut = isRide ? (bellBp.process(metal, false).bp * std::exp(-t * 4.5f) * 1.4f) : 0.0f;

        // Crisp stick attack + long natural wash decay
        const float stickEnv = std::exp(-t / (isRide ? 0.008f : 0.015f));
        const float bodyEnv  = std::exp(-t / (isRide ? 0.65f : 0.85f));
        const float attackClick = noise * stickEnv * (isRide ? 0.55f : 0.70f);

        float sample = (bpOut * 1.25f + hpOut * 0.40f) * bodyEnv + bellOut + attackClick;

        // Optional 12-bit/lo-fi quantization & sample-rate hold for vintage/industrial sets
        if (crush > 0.01f)
        {
            if (static_cast<int>(n) % holdStep == 0)
            {
                const float levels = (crush > 0.4f) ? 64.0f : 256.0f;
                holdSample = std::round(sample * levels) / levels;
            }
            sample = sample * (1.0f - crush) + holdSample * crush;
        }

        // Smooth fade-out at end of buffer to prevent clicks
        const size_t fadeLen = 1024;
        if (n + fadeLen > numSamples)
            sample *= static_cast<float>(numSamples - n) / static_cast<float>(fadeLen);

        sample = softClip(sample);
        buf.samples[n] = sample;
        peak = std::max(peak, std::abs(sample));
    }

    // Normalize peak to 0.92
    const float norm = 0.92f / peak;
    for (float& s : buf.samples)
        s *= norm;

    return buf;
}

juce::File CymbalSampleBank::getDefaultUserSamplesDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("MFDM - Drum Machine")
        .getChildFile("SAMPLES");
}

void CymbalSampleBank::ensureUserSampleFoldersExist(const juce::File& rootFolder)
{
    rootFolder.getChildFile("CRASH").createDirectory();
    rootFolder.getChildFile("RIDE").createDirectory();
}

bool CymbalSampleBank::loadSingleWav(const juce::File& file, CymbalBuffer& outBuf, juce::AudioFormatManager& fm)
{
    if (!file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->numChannels == 0)
        return false;

    const int maxSamples = static_cast<int>(std::min<juce::int64>(reader->lengthInSamples, 48000 * 15));
    juce::AudioBuffer<float> temp(static_cast<int>(reader->numChannels), maxSamples);
    reader->read(&temp, 0, maxSamples, 0, true, true);

    outBuf.sampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : kCymbalSampleRate;
    outBuf.samples.resize(static_cast<size_t>(maxSamples));

    const int chCount = temp.getNumChannels();
    const float invCh = 1.0f / static_cast<float>(chCount);
    for (int i = 0; i < maxSamples; ++i)
    {
        float sum = 0.0f;
        for (int c = 0; c < chCount; ++c)
            sum += temp.getSample(c, i);
        outBuf.samples[static_cast<size_t>(i)] = sum * invCh;
    }
    return outBuf.isValid();
}

CymbalSampleBank::LoadReport CymbalSampleBank::loadUserSamplesFromFolder(const juce::File& rootFolder)
{
    LoadReport report;
    if (!rootFolder.isDirectory())
    {
        report.message = "Folder not found";
        return report;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    auto newSet = std::make_unique<CymbalSampleSet>();

    const auto crashDir = rootFolder.getChildFile("CRASH");
    const auto rideDir  = rootFolder.getChildFile("RIDE");

    for (int i = 0; i < kNumCymbalSets; ++i)
    {
        const juce::String fname = juce::String(i + 1) + ".wav";
        if (loadSingleWav(crashDir.getChildFile(fname), newSet->crash[static_cast<size_t>(i)], fm))
            ++report.crashLoaded;
        if (loadSingleWav(rideDir.getChildFile(fname), newSet->ride[static_cast<size_t>(i)], fm))
            ++report.rideLoaded;
    }

    const CymbalSampleSet* ptr = newSet.get();
    userSetHistory.push_back(std::move(newSet));
    activeUserSet.store(ptr, std::memory_order_release);

    report.message = "Loaded " + juce::String(report.crashLoaded) + " Crash, " +
                     juce::String(report.rideLoaded) + " Ride WAVs";
    return report;
}

const CymbalBuffer& CymbalSampleBank::getCrashSample(int index0To9) const noexcept
{
    const size_t idx = static_cast<size_t>(std::clamp(index0To9, 0, kNumCymbalSets - 1));
    if (useUserSamples.load(std::memory_order_acquire))
    {
        if (const auto* u = activeUserSet.load(std::memory_order_acquire))
            if (u->crash[idx].isValid())
                return u->crash[idx];
    }
    return factorySet.crash[idx];
}

const CymbalBuffer& CymbalSampleBank::getRideSample(int index0To9) const noexcept
{
    const size_t idx = static_cast<size_t>(std::clamp(index0To9, 0, kNumCymbalSets - 1));
    if (useUserSamples.load(std::memory_order_acquire))
    {
        if (const auto* u = activeUserSet.load(std::memory_order_acquire))
            if (u->ride[idx].isValid())
                return u->ride[idx];
    }
    return factorySet.ride[idx];
}

} // namespace volt10::dsp
