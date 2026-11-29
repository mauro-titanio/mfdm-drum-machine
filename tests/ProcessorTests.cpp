#include <cmath>
#include <iostream>
#include <string>
#include "PluginProcessor.h"

namespace volt10::tests
{

namespace
{
class IntegrationPlayHead : public juce::AudioPlayHead
{
public:
    double bpm = 120.0;
    double ppq = 0.0;
    bool playing = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm(bpm);
        info.setPpqPosition(ppq);
        info.setIsPlaying(playing);
        return info;
    }
};
} // namespace

bool runProcessorIntegrationTests(std::string& errOut)
{
    using namespace volt10;

    // 1. Multi-out routing & MIDI notes 36..45 across all 10 voices + Master stereo bus
    {
        Volt10AudioProcessor proc;
        proc.enableAllBuses();
        if (proc.getBusCount(false) != 11 || proc.getTotalNumOutputChannels() != 12)
        {
            errOut = "Expected 11 output buses (12 channels), got " +
                     std::to_string(proc.getBusCount(false)) + " buses / " +
                     std::to_string(proc.getTotalNumOutputChannels()) + " channels";
            return false;
        }

        proc.prepareToPlay(48000.0, 512);
        proc.setHostSyncEnabled(false);
        proc.setPlaying(false);

        for (int v = 0; v < kNumVoices; ++v)
        {
            juce::AudioBuffer<float> buf(12, 512);
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::noteOn(1, 36 + v, static_cast<juce::uint8>(115)), 16);

            float indivEnergy = 0.0f;
            float masterEnergy = 0.0f;

            for (int blk = 0; blk < 6; ++blk)
            {
                proc.processBlock(buf, midi);
                midi.clear();

                for (int i = 0; i < 512; ++i)
                {
                    const float ml = buf.getSample(0, i);
                    const float mr = buf.getSample(1, i);
                    const float iv = buf.getSample(2 + v, i);
                    if (!std::isfinite(ml) || !std::isfinite(mr) || !std::isfinite(iv))
                    {
                        errOut = "Non-finite sample on voice " + std::to_string(v);
                        return false;
                    }
                    masterEnergy += ml * ml + mr * mr;
                    indivEnergy += iv * iv;
                }
            }

            if (indivEnergy < 0.01f || masterEnergy < 0.01f)
            {
                errOut = "Voice " + std::to_string(v) + " (MIDI " + std::to_string(36 + v) +
                         ") produced insufficient energy on individual bus or Master";
                return false;
            }
        }
    }

    // 2. Internal PLAY immediately moves all 10 playheads and triggers audio
    {
        Volt10AudioProcessor proc;
        proc.enableAllBuses();
        proc.prepareToPlay(48000.0, 256);
        proc.setHostSyncEnabled(false);
        proc.setPlaying(true);

        float masterEnergy = 0.0f;
        juce::AudioBuffer<float> buf(12, 256);
        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            proc.processBlock(buf, midi);
            for (int i = 0; i < 256; ++i)
                masterEnergy += buf.getSample(0, i) * buf.getSample(0, i);
        }

        if (masterEnergy < 0.5f || proc.getSequencerState().getPlayheadStep(0) < 0)
        {
            errOut = "Internal PLAY failed to advance playhead and fire audio";
            return false;
        }
    }

    // 3. Host Sync AudioPlayHead driving the factory preset pattern in processBlock
    {
        Volt10AudioProcessor proc;
        proc.enableAllBuses();
        proc.prepareToPlay(48000.0, 256);
        proc.setHostSyncEnabled(true);

        IntegrationPlayHead ph;
        ph.bpm = 125.0;
        ph.ppq = 0.0;
        ph.playing = true;
        proc.setPlayHead(&ph);

        float bd1BusEnergy = 0.0f;
        float masterEnergy = 0.0f;
        juce::AudioBuffer<float> buf(12, 256);
        const double ppqStep = (125.0 / 60.0) * (256.0 / 48000.0);

        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            proc.processBlock(buf, midi);
            for (int i = 0; i < 256; ++i)
            {
                masterEnergy += buf.getSample(0, i) * buf.getSample(0, i);
                bd1BusEnergy += buf.getSample(2, i) * buf.getSample(2, i);
            }
            ph.ppq += ppqStep;
        }
        proc.setPlayHead(nullptr);

        if (masterEnergy < 0.5f || bd1BusEnergy < 0.1f)
        {
            errOut = "Host Sync AudioPlayHead failed to trigger factory pattern in processBlock";
            return false;
        }
    }

    // 4. DAW State serialization round-trip (APVTS + GridSequencer)
    {
        Volt10AudioProcessor p1;
        p1.setBpmValue(142.5f);
        p1.setSwingValue(28.0f);
        p1.getSequencerState().setTrackLength(3, 11);
        p1.getSequencerState().setStep(3, 9, { true, true, 75, 4, 0.42f });

        juce::MemoryBlock state;
        p1.getStateInformation(state);

        Volt10AudioProcessor p2;
        p2.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

        const auto restoredSt = p2.getSequencerState().getStep(3, 9);
        if (std::abs(p2.getBpmValue() - 142.5f) > 0.2f ||
            std::abs(p2.getSwingValue() - 28.0f) > 0.5f ||
            p2.getSequencerState().getTrackLength(3) != 11 ||
            !restoredSt.active || !restoredSt.accent ||
            restoredSt.probability != 75 || restoredSt.ratchet != 4 ||
            std::abs(restoredSt.velocity - 0.42f) > 0.02f)
        {
            errOut = "Processor state save/load round-trip failed";
            return false;
        }
    }

    // 5. Real pattern Auto-Gain & -0.5 dBFS Safety Limiter verification
    //    (canonical factory presets: 01 - Industrial Drive & 11 - Acid House)
    {
        const auto tmpDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                .getChildFile("mfdm_master_autogain_test_" + juce::String(juce::Time::currentTimeMillis()));
        presets::PresetManager factoryPm(tmpDir);
        factoryPm.ensureFactoryPresetsExist();

        auto renderPatternRmsAndPeak = [&](const juce::String& presetName,
                                           float drive, float blend, float compGainDb,
                                           float& outPeak) -> float
        {
            Volt10AudioProcessor proc;
            proc.enableAllBuses();
            proc.prepareToPlay(48000.0, 256);
            factoryPm.loadPreset(presetName, proc.getAPVTS(), proc.getSequencerState());
            proc.setHostSyncEnabled(false);

            auto setP = [&](const char* id, float plain) {
                if (auto* param = proc.getAPVTS().getParameter(id))
                    param->setValueNotifyingHost(param->convertTo0to1(plain));
            };
            setP(ParamIDs::mstDrive, drive);
            setP(ParamIDs::mstDriveBlend, blend);
            setP(ParamIDs::mstCompGain, compGainDb);

            proc.setPlaying(true);

            juce::AudioBuffer<float> buf(12, 256);
            double sumSq = 0.0;
            outPeak = 0.0f;
            constexpr int warmupBlks = 180; // ~0.96s settle
            constexpr int measBlks   = 240; // ~1.28s
            for (int b = 0; b < warmupBlks + measBlks; ++b)
            {
                juce::MidiBuffer midi;
                proc.processBlock(buf, midi);
                for (int i = 0; i < 256; ++i)
                {
                    const float l = buf.getSample(0, i);
                    const float r = buf.getSample(1, i);
                    outPeak = std::max(outPeak, std::max(std::abs(l), std::abs(r)));
                    if (b >= warmupBlks)
                        sumSq += 0.5 * (static_cast<double>(l) * l + static_cast<double>(r) * r);
                }
            }
            const double rms = std::sqrt(sumSq / static_cast<double>(measBlks * 256));
            return static_cast<float>(20.0 * std::log10(std::max(1e-7, rms)));
        };

        for (const char* presetName : { "01 - Industrial Drive", "11 - Acid House" })
        {
            float peakDry = 0.0f, peakMidBlend = 0.0f, peakWet50 = 0.0f, peakWet100 = 0.0f, peakExtreme = 0.0f;
            const float rmsDry      = renderPatternRmsAndPeak(presetName, 0.0f, 0.0f, 0.0f, peakDry);
            const float rmsMidBlend = renderPatternRmsAndPeak(presetName, 0.8f, 0.5f, 0.0f, peakMidBlend);
            const float rmsWet50    = renderPatternRmsAndPeak(presetName, 0.5f, 1.0f, 0.0f, peakWet50);
            const float rmsWet100   = renderPatternRmsAndPeak(presetName, 1.0f, 1.0f, 0.0f, peakWet100);
            (void)renderPatternRmsAndPeak(presetName, 1.0f, 1.0f, 40.0f, peakExtreme);

            if (std::abs(rmsMidBlend - rmsDry) > 1.5f ||
                std::abs(rmsWet50 - rmsDry) > 1.5f ||
                std::abs(rmsWet100 - rmsDry) > 1.5f)
            {
                tmpDir.deleteRecursively();
                errOut = std::string(presetName) + " pattern RMS drifted beyond ±1.5 dB (dry=" +
                         std::to_string(rmsDry) + ", midBlend=" + std::to_string(rmsMidBlend) +
                         ", wet50=" + std::to_string(rmsWet50) + ", wet100=" + std::to_string(rmsWet100) + ")";
                return false;
            }
            if (peakExtreme > 0.945f)
            {
                tmpDir.deleteRecursively();
                errOut = std::string(presetName) + " extreme stress exceeded -0.5 dBFS ceiling: " +
                         std::to_string(peakExtreme);
                return false;
            }
        }
        tmpDir.deleteRecursively();
    }

    return true;
}

} // namespace volt10::tests
