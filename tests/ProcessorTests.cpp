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

    return true;
}

} // namespace volt10::tests
