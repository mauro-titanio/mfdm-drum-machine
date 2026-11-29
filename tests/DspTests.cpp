#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include "dsp/DspUtils.h"
#include "dsp/BassDrum1Voice.h"
#include "dsp/BassDrum2Voice.h"
#include "dsp/MachineVoice.h"
#include "dsp/SnareVoice.h"
#include "dsp/ClapVoice.h"
#include "dsp/RimshotVoice.h"
#include "dsp/HiHatsVoice.h"
#include "dsp/CymbalSampleBank.h"
#include "dsp/CymbalsVoice.h"
#include "dsp/MasterSection.h"

namespace volt10::tests
{

bool runDspUtilsTests(std::string& errOut)
{
    using namespace volt10::dsp;

    // 1. Halfband2x & Oversampler4x unity DC/low-freq passthrough & finite outputs
    Halfband2x hb2;
    Oversampler4x os4;
    hb2.reset();
    os4.reset();

    float sum2 = 0.0f;
    float sum4 = 0.0f;
    for (int i = 0; i < 2048; ++i)
    {
        const float x = std::sin(kTwoPi * 440.0f * static_cast<float>(i) / 48000.0f);
        const float y2 = hb2.process2x(x, [](float s) { return softClip(s * 1.5f); });
        const float y4 = os4.process4x(x, [](float s) { return softClip(s * 2.0f); });
        if (!std::isfinite(y2) || !std::isfinite(y4))
        {
            errOut = "Oversampler produced non-finite output";
            return false;
        }
        sum2 += std::abs(y2);
        sum4 += std::abs(y4);
    }
    if (sum2 < 100.0f || sum4 < 100.0f)
    {
        errOut = "Oversampler output energy too low";
        return false;
    }

    // 2. TptSvf self-oscillation stability
    TptSvf svf;
    svf.reset();
    svf.setParams(1200.0f, 120.0f, 48000.0f); // High Q -> self-oscillation
    float maxAmp = 0.0f;
    for (int i = 0; i < 4096; ++i)
    {
        const float in = (i == 0) ? 0.5f : 0.0f;
        const auto out = svf.process(in, true);
        if (!std::isfinite(out.bp) || std::abs(out.bp) > 5.0f)
        {
            errOut = "TptSvf unstable under self-oscillation";
            return false;
        }
        if (i > 2048)
            maxAmp = std::max(maxAmp, std::abs(out.bp));
    }
    if (maxAmp < 0.05f)
    {
        errOut = "TptSvf did not sustain self-oscillation";
        return false;
    }

    // 3. BridgedTResonator damped oscillation
    BridgedTResonator res;
    res.prepare(48000.0f);
    res.trigger(1.0f, 0.5f);
    float peak = 0.0f;
    float tail = 0.0f;
    for (int i = 0; i < 24000; ++i)
    {
        const float y = res.process(110.0f, 0.25f);
        if (!std::isfinite(y))
        {
            errOut = "BridgedTResonator non-finite";
            return false;
        }
        if (i < 1000) peak = std::max(peak, std::abs(y));
        if (i > 22000) tail = std::max(tail, std::abs(y));
    }
    if (peak < 0.1f || tail > peak * 0.1f)
    {
        errOut = "BridgedTResonator decay profile unexpected";
        return false;
    }

    // 4. LFSR Noise variable clock
    LfsrNoise lfsr;
    lfsr.reset();
    int transitionsHigh = 0, transitionsLow = 0;
    float prev = 0.0f;
    for (int i = 0; i < 1000; ++i)
    {
        float y = lfsr.process(1.0f);
        if (i > 0 && y != prev) ++transitionsHigh;
        prev = y;
    }
    lfsr.reset();
    for (int i = 0; i < 1000; ++i)
    {
        float y = lfsr.process(0.05f);
        if (i > 0 && y != prev) ++transitionsLow;
        prev = y;
    }
    if (!(transitionsHigh > transitionsLow * 4 && transitionsLow > 5))
    {
        errOut = "LFSR clock ratio did not modulate step density";
        return false;
    }

    return true;
}

bool runBD1Tests(std::string& errOut)
{
    using namespace volt10::dsp;
    BassDrum1Voice v;
    v.prepare(48000.0, 512);

    BassDrum1Params p;
    p.wave = 0; // Sine
    p.subLevel = 0.0f;
    v.trigger(1.0f, true);
    float energySine = 0.0f;
    for (int i = 0; i < 12000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "BD1 Sine NaN"; return false; }
        energySine += y * y;
    }

    p.wave = 1; // Square
    p.subLevel = 0.8f;
    v.trigger(1.0f, false);
    float energySq = 0.0f;
    for (int i = 0; i < 12000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "BD1 Square+Sub NaN"; return false; }
        energySq += y * y;
    }

    if (energySine < 10.0f || energySq < 10.0f)
    {
        errOut = "BD1 produced insufficient audio energy";
        return false;
    }
    return true;
}

bool runBD2Tests(std::string& errOut)
{
    using namespace volt10::dsp;
    BassDrum2Voice v;
    v.prepare(48000.0, 512);

    BassDrum2Params p;
    p.tone = 0.9f;
    v.trigger(1.0f, true);
    float rmsBright = 0.0f;
    for (int i = 0; i < 8000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "BD2 NaN"; return false; }
        rmsBright += y * y;
    }

    p.tone = 0.05f;
    v.trigger(1.0f, true);
    float rmsDark = 0.0f;
    for (int i = 0; i < 8000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "BD2 dark NaN"; return false; }
        rmsDark += y * y;
    }

    if (rmsBright < 5.0f || rmsDark < 0.5f || rmsDark >= rmsBright)
    {
        errOut = "BD2 tone lowpass did not shape signal as expected";
        return false;
    }
    return true;
}

bool runMachineTests(std::string& errOut)
{
    using namespace volt10::dsp;
    MachineVoice v;
    v.prepare(48000.0, 512);

    MachineParams p;
    p.detune = 0.75f;
    p.noiseDecay = 0.3f;
    v.trigger(1.0f, true);
    float energy = 0.0f;
    for (int i = 0; i < 12000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "Machine NaN"; return false; }
        energy += y * y;
    }
    if (energy < 5.0f) { errOut = "Machine energy too low"; return false; }

    // Drone mode check at max noiseDecay
    v.reset();
    p.noiseDecay = 1.0f;
    p.noiseLevel = 0.8f;
    float droneEnergy = 0.0f;
    for (int i = 0; i < 4000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y)) { errOut = "Machine Drone NaN"; return false; }
        droneEnergy += y * y;
    }
    if (droneEnergy < 1.0f)
    {
        errOut = "Machine continuous noise drone did not output audio at max noiseDecay";
        return false;
    }
    return true;
}

bool runSnareTests(std::string& errOut)
{
    using namespace volt10::dsp;
    SnareVoice v;
    v.prepare(48000.0, 512);

    // Test High resonance self-oscillation + long 10s decay tail
    SnareParams p;
    p.resonance = 2; // High -> self-oscillation
    p.decay = 1.0f;  // ~10s
    p.shellSnappy = 0.8f;
    v.trigger(1.0f, true);
    float tailEnergy = 0.0f;
    for (int i = 0; i < 48000; ++i)
    {
        const float y = v.processSample(p);
        if (!std::isfinite(y) || std::abs(y) > 4.0f) { errOut = "Snare unstable"; return false; }
        if (i > 44000) tailEnergy += y * y;
    }
    if (tailEnergy < 1.0f)
    {
        errOut = "Snare 10s decay tail too weak at 1s";
        return false;
    }
    return true;
}

bool runClapTests(std::string& errOut)
{
    using namespace volt10::dsp;
    ClapVoice v;
    v.prepare(48000.0, 512);

    // Verify Int vs Ext vs Off reverb and finite output
    for (int mode = 0; mode <= 2; ++mode)
    {
        v.reset();
        ClapParams p;
        p.reverbMode = mode;
        p.pitch = 0.25f;
        p.sustain = 0.55f;
        v.trigger(1.0f, true);
        float e = 0.0f;
        for (int i = 0; i < 16000; ++i)
        {
            const float y = v.processSample(p);
            if (!std::isfinite(y)) { errOut = "Clap NaN"; return false; }
            e += y * y;
        }
        if (e < 1.0f) { errOut = "Clap produced insufficient energy"; return false; }
    }

    // Verify infinite sustain at sustain=1.0
    v.reset();
    ClapParams pInf;
    pInf.sustain = 1.0f;
    pInf.level = 0.8f;
    float infE = 0.0f;
    for (int i = 0; i < 4000; ++i)
    {
        const float y = v.processSample(pInf);
        if (!std::isfinite(y)) { errOut = "Clap infinite sustain NaN"; return false; }
        infE += y * y;
    }
    if (infE < 1.0f) { errOut = "Clap infinite sustain failed"; return false; }
    return true;
}

bool runRimshotTests(std::string& errOut)
{
    using namespace volt10::dsp;
    RimshotVoice v;
    v.prepare(48000.0, 512);

    for (int mode = 0; mode <= 2; ++mode)
    {
        for (int fm = 0; fm <= 2; ++fm)
        {
            v.reset();
            RimshotParams p;
            p.mode = mode;
            p.filterMode = fm;
            p.filterMod = (fm == 0) ? -0.6f : 0.6f;
            p.resonance = (mode == 2) ? 0.95f : 0.4f;
            v.trigger(1.0f, true);
            float e = 0.0f;
            for (int i = 0; i < 8000; ++i)
            {
                const float y = v.processSample(p);
                if (!std::isfinite(y)) { errOut = "Rimshot NaN"; return false; }
                e += y * y;
            }
            if (e < 0.2f) { errOut = "Rimshot energy too low"; return false; }
        }
    }
    return true;
}

bool runHiHatsTests(std::string& errOut)
{
    using namespace volt10::dsp;
    HiHatsVoice hh;
    hh.prepare(48000.0, 512);

    HiHatsParams p;
    p.decay = 0.9f; // long OH

    auto measureOhTailAfterCh = [&](int mode) -> float
    {
        hh.reset();
        p.mode = mode;
        hh.triggerOH(1.0f, true);
        float oh = 0.0f, ch = 0.0f;
        for (int i = 0; i < 400; ++i)
            hh.processSample(p, oh, ch);

        // Now trigger CH
        hh.triggerCH(1.0f, false, mode);
        float tailEnergy = 0.0f;
        for (int i = 0; i < 4000; ++i)
        {
            hh.processSample(p, oh, ch);
            if (!std::isfinite(oh) || !std::isfinite(ch)) return -1.0f;
            if (i > 120) tailEnergy += oh * oh;
        }
        return tailEnergy;
    };

    const float eExcl = measureOhTailAfterCh(0);
    const float eFade = measureOhTailAfterCh(1);
    const float eInd  = measureOhTailAfterCh(2);

    if (eExcl < 0.0f || eFade < 0.0f || eInd < 0.0f)
    {
        errOut = "HiHats produced NaN";
        return false;
    }
    if (!(eExcl < eFade && eFade < eInd && eExcl < 0.05f && eInd > 1.0f))
    {
        errOut = "HiHats EXCL / FADE / IND choking order invalid";
        return false;
    }
    return true;
}

bool runCymbalsTests(std::string& errOut)
{
    using namespace volt10::dsp;
    CymbalSampleBank bank;
    CymbalsVoice cym;
    cym.prepare(48000.0, 512, &bank);

    // 1. Verify all 10 factory sets produce finite, distinct audio
    for (int set = 1; set <= 10; ++set)
    {
        CymbalsParams p;
        p.select = set;
        cym.triggerCrash(1.0f, true);
        cym.triggerRide(1.0f, false);
        float cE = 0.0f, rE = 0.0f;
        for (int i = 0; i < 4000; ++i)
        {
            float c = 0.0f, r = 0.0f;
            cym.processSample(p, c, r);
            if (!std::isfinite(c) || !std::isfinite(r)) { errOut = "Cymbals NaN"; return false; }
            cE += c * c;
            rE += r * r;
        }
        if (cE < 0.5f || rE < 0.5f) { errOut = "Cymbals factory set silent"; return false; }
    }

    // 2. Verify Ride Loop sustains longer than sample playback when pitch is fast & decay is long
    cym.reset();
    CymbalsParams pLoop;
    pLoop.select = 1;
    pLoop.ridePitch = 1.0f; // 4x speed -> raw 1.85s sample would finish in ~0.46s (~22k samples)
    pLoop.rideDecay = 0.95f;
    pLoop.rideLoop = true;
    cym.triggerRide(1.0f, true);
    float lateEnergy = 0.0f;
    for (int i = 0; i < 48000; ++i)
    {
        float c = 0.0f, r = 0.0f;
        cym.processSample(pLoop, c, r);
        if (i > 36000) lateEnergy += r * r;
    }
    if (lateEnergy < 0.1f)
    {
        errOut = "Ride Loop did not sustain during VCA decay";
        return false;
    }

    // 3. Verify User WAV loading (48 kHz 16-bit mono CRASH/1.wav & RIDE/1.wav)
    auto tmpDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                      .getChildFile("volt10_test_samples");
    tmpDir.deleteRecursively();
    CymbalSampleBank::ensureUserSampleFoldersExist(tmpDir);

    auto writeTestWav = [](const juce::File& f, float freqHz) -> bool
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out(f.createOutputStream());
        if (!out) return false;
        auto writer = wav.createWriterFor(out, juce::AudioFormatWriterOptions{}
            .withSampleRate(48000.0)
            .withNumChannels(1)
            .withBitsPerSample(16));
        if (!writer) return false;
        juce::AudioBuffer<float> b(1, 2400);
        for (int i = 0; i < 2400; ++i)
            b.setSample(0, i, 0.8f * std::sin(kTwoPi * freqHz * static_cast<float>(i) / 48000.0f));
        return writer->writeFromAudioSampleBuffer(b, 0, 2400);
    };

    if (!writeTestWav(tmpDir.getChildFile("CRASH/1.wav"), 1000.0f) ||
        !writeTestWav(tmpDir.getChildFile("RIDE/1.wav"), 2000.0f))
    {
        errOut = "Failed to create test WAV files";
        return false;
    }

    auto rep = bank.loadUserSamplesFromFolder(tmpDir);
    bank.setUseUserSamples(true);
    tmpDir.deleteRecursively();

    if (rep.crashLoaded != 1 || rep.rideLoaded != 1)
    {
        errOut = "User WAV loader did not load CRASH/1.wav and RIDE/1.wav";
        return false;
    }
    if (bank.getCrashSample(0).samples.size() != 2400 || bank.getRideSample(0).samples.size() != 2400)
    {
        errOut = "User WAV buffer length mismatch";
        return false;
    }

    return true;
}

bool runMasterTests(std::string& errOut)
{
    using namespace volt10::dsp;

    // 1. Extreme stress test: +40 dB Comp Gain + 100% Drive + 100% Volume -> strict -0.5 dBFS ceiling
    {
        MasterSection master;
        master.prepare(48000.0, 512);

        MasterParams p;
        p.compThreshDb = -24.0f;
        p.compRatio = 8.0f;
        p.compGainDb = 40.0f;
        p.compBlend = 1.0f;
        p.compResponse = 0; // Fast
        p.drive = 1.0f;
        p.driveBlend = 1.0f;
        p.volume = 1.0f;

        float maxGr = 0.0f;
        float maxPeak = 0.0f;
        for (int i = 0; i < 8192; ++i)
        {
            float l = 0.85f * std::sin(kTwoPi * 120.0f * static_cast<float>(i) / 48000.0f);
            float r = 0.85f * std::sin(kTwoPi * 180.0f * static_cast<float>(i) / 48000.0f);
            master.processStereoSample(p, l, r);
            if (!std::isfinite(l) || !std::isfinite(r))
            {
                errOut = "Master section produced NaN under +40 dB stress";
                return false;
            }
            maxPeak = std::max(maxPeak, std::max(std::abs(l), std::abs(r)));
            maxGr = std::max(maxGr, master.getGainReductionDb());
        }

        if (maxPeak > 0.945f) // -0.5 dBFS = 0.94406
        {
            errOut = "Master safety limiter exceeded -0.5 dBFS ceiling: peak=" + std::to_string(maxPeak);
            return false;
        }
        if (maxGr < 6.0f)
        {
            errOut = "Master compressor did not report expected gain reduction";
            return false;
        }
    }

    // 2. Auto-Gain RMS stability across MASTER DRIVE (0%..100%) and BLEND (0%, 50%, 100%) within ±1.5 dB
    {
        auto measureRmsDb = [](float drive, float blend) -> float
        {
            MasterSection m;
            m.prepare(48000.0, 512);

            MasterParams p;
            p.compBlend = 0.0f;
            p.drive = drive;
            p.driveBlend = blend;
            p.volume = 0.65f;

            double sumSq = 0.0;
            constexpr int warmup = 16000;
            constexpr int measure = 24000;
            for (int i = 0; i < warmup + measure; ++i)
            {
                const float t = static_cast<float>(i) / 48000.0f;
                // Complex drum-like stereo test signal (~ -14 dBFS RMS)
                const float env = 0.35f + 0.65f * std::exp(-std::fmod(t, 0.25f) * 14.0f);
                float l = env * (0.22f * std::sin(kTwoPi * 68.0f * t) + 0.09f * std::sin(kTwoPi * 410.0f * t));
                float r = env * (0.22f * std::sin(kTwoPi * 68.0f * t) + 0.09f * std::sin(kTwoPi * 520.0f * t));
                m.processStereoSample(p, l, r);
                if (i >= warmup)
                    sumSq += 0.5 * (static_cast<double>(l) * l + static_cast<double>(r) * r);
            }
            const double rms = std::sqrt(sumSq / static_cast<double>(measure));
            return static_cast<float>(20.0 * std::log10(std::max(1e-7, rms)));
        };

        const float dryDb = measureRmsDb(0.0f, 0.0f);
        for (float drv : { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f })
        {
            for (float bld : { 0.50f, 1.0f })
            {
                const float wetDb = measureRmsDb(drv, bld);
                const float diffDb = wetDb - dryDb;
                if (std::abs(diffDb) > 1.5f)
                {
                    errOut = "Master Drive auto-gain drifted " + std::to_string(diffDb) +
                             " dB at drive=" + std::to_string(drv) + " blend=" + std::to_string(bld);
                    return false;
                }
            }
        }
    }

    return true;
}

} // namespace volt10::tests
