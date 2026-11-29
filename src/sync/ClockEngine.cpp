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

void ClockEngine::pressPlayStop() noexcept
{
    const bool next = !internalPlaying.load(std::memory_order_acquire);
    setPlaying(next);
}

void ClockEngine::setPlaying(bool playing) noexcept
{
    internalPlaying.store(playing, std::memory_order_release);
    internalResetRequested.store(true, std::memory_order_release);
    if (standalone && linkBridge.isEnabled())
        linkBridge.setPlaying(playing);
}

ClockBlockState ClockEngine::advanceBlock(bool hostSyncEnabled,
                                          double internalBpm,
                                          juce::AudioPlayHead* playHead,
                                          int numSamples) noexcept
{
    ClockBlockState state;
    const double safeBpm = std::clamp(internalBpm, 30.0, 300.0);

    if (internalResetRequested.exchange(false, std::memory_order_acq_rel))
    {
        internalPpq = 0.0;
        state.jumped = true;
    }

    // 1. Standalone + Ableton Link active
    if (standalone && linkBridge.isEnabled())
    {
        const auto tick = linkBridge.processAudioTick(numSamples, sr);
        state.bpm        = tick.bpm;
        state.isPlaying  = tick.isPlaying;
        state.startPpq   = tick.startBeat;
        state.endPpq     = tick.endBeat;
        state.jumped     = tick.transportEdgeStarted || state.jumped;
        state.hostLocked = (linkBridge.getNumPeers() > 0);

        internalPlaying.store(state.isPlaying, std::memory_order_relaxed);
        currentPlaying.store(state.isPlaying, std::memory_order_relaxed);
        currentHostLocked.store(state.hostLocked, std::memory_order_relaxed);
        effectiveBpm.store(state.bpm, std::memory_order_relaxed);
        return state;
    }

    // 2. Plugin (VST3 / AU) + HOST SYNC enabled -> sample-accurate AudioPlayHead
    if (!standalone && hostSyncEnabled && playHead != nullptr)
    {
        if (const auto pos = playHead->getPosition())
        {
            const bool hostPlaying = pos->getIsPlaying();
            const double hostBpm = pos->getBpm().hasValue()
                ? std::clamp(*pos->getBpm(), 30.0, 300.0)
                : safeBpm;
            const double hostPpq = pos->getPpqPosition().hasValue()
                ? *pos->getPpqPosition()
                : lastHostEndPpq;

            const double blockPpq = (hostBpm / 60.0) * (static_cast<double>(numSamples) / sr);
            const bool jumped = (hostPlaying && !prevHostPlaying)
                             || (hostPlaying && std::abs(hostPpq - lastHostEndPpq) > 0.025);

            state.bpm        = hostBpm;
            state.isPlaying  = hostPlaying;
            state.startPpq   = hostPpq;
            state.endPpq     = hostPlaying ? (hostPpq + blockPpq) : hostPpq;
            state.jumped     = jumped;
            state.hostLocked = true;

            prevHostPlaying = hostPlaying;
            lastHostEndPpq  = state.endPpq;

            currentPlaying.store(state.isPlaying, std::memory_order_relaxed);
            currentHostLocked.store(true, std::memory_order_relaxed);
            effectiveBpm.store(state.bpm, std::memory_order_relaxed);
            return state;
        }
    }

    // 3. Internal Clock (Standalone default when Link OFF, or Plugin when HOST SYNC OFF)
    const bool playing = internalPlaying.load(std::memory_order_acquire);
    const double blockPpq = (safeBpm / 60.0) * (static_cast<double>(numSamples) / sr);

    state.bpm       = safeBpm;
    state.isPlaying = playing;
    state.startPpq  = internalPpq;
    if (playing)
        internalPpq += blockPpq;
    state.endPpq    = internalPpq;
    state.hostLocked = false;

    currentPlaying.store(playing, std::memory_order_relaxed);
    currentHostLocked.store(false, std::memory_order_relaxed);
    effectiveBpm.store(safeBpm, std::memory_order_relaxed);
    return state;
}

} // namespace volt10::sync
