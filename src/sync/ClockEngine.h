#pragma once

#include "LinkBridge.h"
#include "MidiClockHandler.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

namespace volt10::sync
{

struct ClockBlockState
{
    bool   isPlaying  = false;
    bool   jumped     = false;
    double bpm        = 120.0;
    double startPpq   = 0.0;
    double endPpq     = 0.0;
    bool   hostLocked = false;
};

class ClockEngine
{
public:
    explicit ClockEngine(bool isStandaloneApp);

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // UI transport commands (100% RT-safe via atomics)
    void pressPlayStop() noexcept;
    void setPlaying(bool playing) noexcept;

    LinkBridge& getLinkBridge() noexcept { return linkBridge; }
    const LinkBridge& getLinkBridge() const noexcept { return linkBridge; }

    MidiClockHandler& getMidiClockHandler() noexcept { return midiClock; }

    // Called exclusively inside processBlock (zero locks, zero allocs)
    ClockBlockState advanceBlock(bool hostSyncEnabled,
                                 double internalBpm,
                                 juce::AudioPlayHead* playHead,
                                 int numSamples) noexcept;

    bool isPlaying() const noexcept { return currentPlaying.load(std::memory_order_relaxed); }
    bool isHostLocked() const noexcept { return currentHostLocked.load(std::memory_order_relaxed); }
    double getEffectiveBpm() const noexcept { return effectiveBpm.load(std::memory_order_relaxed); }

private:
    bool standalone = false;
    double sr = 48000.0;

    LinkBridge linkBridge;
    MidiClockHandler midiClock;

    std::atomic<bool> internalPlaying{ false };
    std::atomic<bool> internalResetRequested{ false };
    double internalPpq = 0.0;

    bool prevHostPlaying = false;
    double lastHostEndPpq = 0.0;

    std::atomic<bool> currentPlaying{ false };
    std::atomic<bool> currentHostLocked{ false };
    std::atomic<double> effectiveBpm{ 120.0 };
};

} // namespace volt10::sync
