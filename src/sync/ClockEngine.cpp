#include "ClockEngine.h"
#include <algorithm>
#include <cmath>

namespace volt10::sync
{

ClockEngine::ClockEngine(bool isStandaloneApp)
    : standalone(isStandaloneApp), linkBridge(120.0)
{
}

void ClockEngine::prepare(double sampleRate) noexcept
{
    sr = std::max(8000.0, sampleRate);
    midiClock.prepare(sr);
    reset();
}

void ClockEngine::reset() noexcept
{
    internalPpq = 0.0;
    prevHostPlaying = false;
    lastHostEndPpq = 0.0;
    midiClock.reset();
}

void ClockEngine::pressStartPause() noexcept
{
    const bool next = !internalPlaying.load(std::memory_order_acquire);
    internalPlaying.store(next, std::memory_order_release);
    if (standalone && linkBridge.isEnabled())
        linkBridge.setPlaying(next);
}

void ClockEngine::pressStopReset() noexcept
{
    internalPlaying.store(false, std::memory_order_release);
    internalResetRequested.store(true, std::memory_order_release);
    if (standalone && linkBridge.isEnabled())
        linkBridge.setPlaying(false);
}

void ClockEngine::setInternalPlaying(bool playing) noexcept
{
    internalPlaying.store(playing, std::memory_order_release);
    if (standalone && linkBridge.isEnabled())
        linkBridge.setPlaying(playing);
}

ClockBlockState ClockEngine::advanceBlock(ClockSource source,
                                          double internalBpm,
                                          juce::AudioPlayHead* playHead,
                                          const juce::MidiBuffer& midiIn,
                                          int numSamples) noexcept
{
    ClockBlockState state;
    const double safeBpm = std::clamp(internalBpm, 30.0, 300.0);

    // Handle internal stop+reset request
    if (internalResetRequested.exchange(false, std::memory_order_acq_rel))
    {
        internalPpq = 0.0;
        state.jumped = true;
    }

    // 1. Standalone Ableton Link Mode
    if (source == ClockSource::Link && linkBridge.isEnabled())
    {
        const auto tick = linkBridge.processAudioTick(numSamples, sr);
        state.bpm = tick.bpm;
        state.isPlaying = tick.isPlaying;
        state.startPpq = tick.startBeat;
        state.endPpq = tick.endBeat;
        state.jumped = tick.transportEdgeStarted;
        state.hostLocked = (linkBridge.getNumPeers() > 0);

        internalPlaying.store(state.isPlaying, std::memory_order_relaxed);
        currentPlaying.store(state.isPlaying, std::memory_order_relaxed);
        currentHostLocked.store(state.hostLocked, std::memory_order_relaxed);
        effectiveBpm.store(state.bpm, std::memory_order_relaxed);
        return state;
    }

    // 2. Standalone MIDI Clock Slave Mode
    if (source == ClockSource::Midi)
    {
        const auto mTick = midiClock.processIncomingClock(midiIn, numSamples);
        state.bpm = mTick.estimatedBpm;
        state.isPlaying = mTick.isPlaying;
        state.startPpq = mTick.startPpq;
        state.endPpq = mTick.endPpq;
        state.jumped = mTick.jumped;
        state.hostLocked = mTick.isPlaying;

        currentPlaying.store(state.isPlaying, std::memory_order_relaxed);
        currentHostLocked.store(state.hostLocked, std::memory_order_relaxed);
        effectiveBpm.store(state.bpm, std::memory_order_relaxed);
        return state;
    }

    // 3. Plugin DAW Host Sync (sample-accurate AudioPlayHead)
    if (source == ClockSource::Host && !standalone && playHead != nullptr)
    {
        if (const auto pos = playHead->getPosition())
        {
            const bool hostPlaying = pos->getIsPlaying();
            const double hostBpm = pos->getBpm().hasValue()
                ? std::clamp(*pos->getBpm(), 30.0, 300.0)
                : safeBpm;
            const double hostPpq = pos->getPpqPosition().hasValue()
                ? std::max(0.0, *pos->getPpqPosition())
                : lastHostEndPpq;

            const double blockPpq = (hostBpm / 60.0) * (static_cast<double>(numSamples) / sr);
            const bool jumped = (hostPlaying && !prevHostPlaying)
                             || (hostPlaying && std::abs(hostPpq - lastHostEndPpq) > 0.025);

            state.bpm = hostBpm;
            state.isPlaying = hostPlaying;
            state.startPpq = hostPpq;
            state.endPpq = hostPlaying ? (hostPpq + blockPpq) : hostPpq;
            state.jumped = jumped;
            state.hostLocked = true;

            prevHostPlaying = hostPlaying;
            lastHostEndPpq = state.endPpq;

            currentPlaying.store(state.isPlaying, std::memory_order_relaxed);
            currentHostLocked.store(true, std::memory_order_relaxed);
            effectiveBpm.store(state.bpm, std::memory_order_relaxed);
            return state;
        }
    }

    // 4. Internal Clock (default fallback & explicit INT mode)
    const bool playing = internalPlaying.load(std::memory_order_acquire);
    const double blockPpq = (safeBpm / 60.0) * (static_cast<double>(numSamples) / sr);

    state.bpm = safeBpm;
    state.isPlaying = playing;
    state.startPpq = internalPpq;
    if (playing)
        internalPpq += blockPpq;
    state.endPpq = internalPpq;
    state.hostLocked = false;

    currentPlaying.store(playing, std::memory_order_relaxed);
    currentHostLocked.store(false, std::memory_order_relaxed);
    effectiveBpm.store(safeBpm, std::memory_order_relaxed);
    return state;
}

} // namespace volt10::sync
