#pragma once

#include "LinkBridge.h"
#include "MidiClockHandler.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace volt10::sync
{

enum class ClockSource : int
{
    Host     = 0, // DAW AudioPlayHead (VST3/AU)
    Internal = 1, // Internal clock
    Link     = 2, // Ableton Link (Standalone)
    Midi     = 3  // MIDI Clock In 24 PPQ (Standalone)
};

struct ClockBlockState
{
    bool isPlaying     = false;
    bool jumped        = false;
    double bpm         = 120.0;
    double startPpq    = 0.0;
    double endPpq      = 0.0;
    bool hostLocked    = false;
};

class ClockEngine
{
public:
    explicit ClockEngine(bool isStandaloneApp);

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // UI transport commands (RT-safe via atomics)
    void pressStartPause() noexcept;
    void pressStopReset() noexcept;
    void setInternalPlaying(bool playing) noexcept;

    // Ableton Link access (Standalone)
    LinkBridge& getLinkBridge() noexcept { return linkBridge; }
    const LinkBridge& getLinkBridge() const noexcept { return linkBridge; }

    MidiClockHandler& getMidiClockHandler() noexcept { return midiClock; }

    ClockBlockState advanceBlock(ClockSource source,
                                 double internalBpm,
                                 juce::AudioPlayHead* playHead,
                                 const juce::MidiBuffer& midiIn,
                                 int numSamples) noexcept;

    bool isPlaying() const noexcept { return currentPlaying.load(std::memory_order_relaxed); }
    bool isHostLocked() const noexcept { return currentHostLocked.load(std::memory_order_relaxed); }
    double getEffectiveBpm() const noexcept { return effectiveBpm.load(std::memory_order_relaxed); }

private:
    bool standalone = false;
    double sr = 48000.0;

    LinkBridge linkBridge;
    MidiClockHandler midiClock;

    // Internal transport state
    std::atomic<bool> internalPlaying{ false };
    std::atomic<bool> internalResetRequested{ false };
    double internalPpq = 0.0;

    // Host sync tracking
    bool prevHostPlaying = false;
    double lastHostEndPpq = 0.0;

    // Telemetry
    std::atomic<bool> currentPlaying{ false };
    std::atomic<bool> currentHostLocked{ false };
    std::atomic<double> effectiveBpm{ 120.0 };
};

} // namespace volt10::sync
