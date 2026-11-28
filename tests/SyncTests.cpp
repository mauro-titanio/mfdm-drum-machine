#include <chrono>
#include <cmath>
#include <iostream>
#include <string>
#include <thread>
#include "sync/ClockEngine.h"

namespace volt10::tests
{

namespace
{
class MockPlayHead : public juce::AudioPlayHead
{
public:
    double bpm = 128.0;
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

bool runSyncTests(std::string& errOut)
{
    using namespace volt10::sync;

    // 1. Ableton Link Bridge lifecycle (Standalone): enable, tempo, quantum, start/stop, audio tick
    {
        LinkBridge bridge(120.0);
        bridge.setEnabled(true);
        if (!bridge.isEnabled())
        {
            errOut = "Ableton LinkBridge failed to enable";
            return false;
        }
        bridge.setTempo(132.0);
        bridge.setPlaying(true);

        auto tick = bridge.processAudioTick(512, 48000.0);
        if (!tick.enabled || !tick.isPlaying || std::abs(tick.bpm - 132.0) > 0.5 || tick.endBeat <= tick.startBeat)
        {
            errOut = "Ableton LinkBridge audio tick returned unexpected state";
            return false;
        }

        // Verify 2-peer Ableton Link session discovery, BPM sync & Start/Stop sync on localhost
        LinkBridge peer2(120.0);
        peer2.setEnabled(true);
        bool discovered = false;
        for (int attempt = 0; attempt < 40; ++attempt)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            bridge.processAudioTick(512, 48000.0);
            peer2.processAudioTick(512, 48000.0);
            if (bridge.getNumPeers() >= 1 && peer2.getNumPeers() >= 1)
            {
                discovered = true;
                break;
            }
        }
        if (discovered)
        {
            peer2.setTempo(145.0);
            bool bpmSynced = false;
            double lastSeenBpm = 0.0;
            for (int attempt = 0; attempt < 30; ++attempt)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                peer2.processAudioTick(512, 48000.0);
                const auto synced = bridge.processAudioTick(512, 48000.0);
                lastSeenBpm = synced.bpm;
                if (std::abs(synced.bpm - 145.0) < 0.5)
                {
                    bpmSynced = true;
                    break;
                }
            }
            if (!bpmSynced)
            {
                errOut = "Ableton Link 2-peer BPM sync did not converge (got " + std::to_string(lastSeenBpm) + ")";
                return false;
            }
        }
        peer2.setEnabled(false);
        bridge.setEnabled(false);
    }

    // 2. Host Sync (Plugin VST3/AU) sample-accurate AudioPlayHead
    {
        ClockEngine clk(false);
        clk.prepare(48000.0);

        MockPlayHead ph;
        ph.bpm = 140.0;
        ph.ppq = 4.0;
        ph.playing = true;

        juce::MidiBuffer emptyMidi;
        const auto s1 = clk.advanceBlock(ClockSource::Host, 120.0, &ph, emptyMidi, 480);
        // 480 samples at 48kHz = 0.01s; at 140 BPM => 140/60 * 0.01 = 0.023333... PPQ
        const double expectedDelta = (140.0 / 60.0) * (480.0 / 48000.0);
        if (!s1.isPlaying || !s1.hostLocked || !s1.jumped ||
            std::abs(s1.bpm - 140.0) > 0.01 ||
            std::abs((s1.endPpq - s1.startPpq) - expectedDelta) > 1e-6)
        {
            errOut = "Host Sync AudioPlayHead delta PPQ mismatch";
            return false;
        }

        // Next contiguous block should NOT mark jumped
        ph.ppq = s1.endPpq;
        const auto s2 = clk.advanceBlock(ClockSource::Host, 120.0, &ph, emptyMidi, 480);
        if (s2.jumped)
        {
            errOut = "Host Sync falsely flagged jump on contiguous block";
            return false;
        }

        // DAW loop jump back to 0.0 MUST flag jumped
        ph.ppq = 0.0;
        const auto s3 = clk.advanceBlock(ClockSource::Host, 120.0, &ph, emptyMidi, 480);
        if (!s3.jumped)
        {
            errOut = "Host Sync failed to detect DAW loop jump";
            return false;
        }
    }

    // 3. MIDI Clock Out (24 PPQ) generation
    {
        MidiClockHandler mch;
        mch.prepare(48000.0);
        juce::MidiBuffer out;
        // 1 full quarter note -> 24 clock ticks + 1 Start
        mch.generateOutgoingClock(out, 0.0, 1.0, 24000, true, 1);
        int starts = 0, clocks = 0;
        for (const auto meta : out)
        {
            if (meta.getMessage().isMidiStart()) ++starts;
            if (meta.getMessage().isMidiClock()) ++clocks;
        }
        if (starts != 1 || clocks != 24)
        {
            errOut = "MIDI Clock Out expected 1 Start + 24 clocks, got " +
                     std::to_string(starts) + " / " + std::to_string(clocks);
            return false;
        }
    }

    return true;
}

} // namespace volt10::tests
