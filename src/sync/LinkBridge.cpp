#include "LinkBridge.h"

#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
  #include <ableton/Link.hpp>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>

namespace volt10::sync
{

LinkBridge::LinkBridge(double initialBpm)
{
    const double clampedBpm = std::clamp(initialBpm, 30.0, 300.0);
    currentTempo.store(clampedBpm, std::memory_order_relaxed);

#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    link = std::make_unique<ableton::Link>(clampedBpm);
    link->enableStartStopSync(true);

    link->setNumPeersCallback([this](std::size_t peers) {
        numPeers.store(peers, std::memory_order_relaxed);
    });
    link->setTempoCallback([this](double bpm) {
        currentTempo.store(bpm, std::memory_order_relaxed);
    });
    link->setStartStopCallback([this](bool isPlaying) {
        currentPlaying.store(isPlaying, std::memory_order_relaxed);
    });
#endif
}

LinkBridge::~LinkBridge()
{
#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    if (link)
        link->enable(false);
#endif
}

void LinkBridge::setEnabled(bool enabled)
{
    enabledFlag.store(enabled, std::memory_order_release);
#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    if (link)
    {
        link->enable(enabled);
        if (!enabled)
            numPeers.store(0, std::memory_order_relaxed);
        else
            numPeers.store(link->numPeers(), std::memory_order_relaxed);
    }
#endif
}

void LinkBridge::setTempo(double bpm) noexcept
{
    const double clamped = std::clamp(bpm, 30.0, 300.0);
    currentTempo.store(clamped, std::memory_order_relaxed);
    pendingTempo.store(clamped, std::memory_order_release);

#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    if (link && enabledFlag.load(std::memory_order_acquire))
    {
        auto state = link->captureAppSessionState();
        state.setTempo(clamped, link->clock().micros());
        link->commitAppSessionState(state);
    }
#endif
}

void LinkBridge::setPlaying(bool playing) noexcept
{
    currentPlaying.store(playing, std::memory_order_relaxed);
    pendingPlayRequest.store(playing ? 1 : 0, std::memory_order_release);

#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    if (link && enabledFlag.load(std::memory_order_acquire))
    {
        const auto now = link->clock().micros();
        auto state = link->captureAppSessionState();
        const double q = quantum.load(std::memory_order_relaxed);
        if (playing)
        {
            if (link->numPeers() == 0)
            {
                state.forceBeatAtTime(0.0, now, q);
                state.setIsPlaying(true, now);
            }
            else
            {
                state.setIsPlayingAndRequestBeatAtTime(true, now, 0.0, q);
            }
        }
        else
        {
            state.setIsPlaying(false, now);
        }
        link->commitAppSessionState(state);
    }
#endif
}

LinkAudioTick LinkBridge::processAudioTick(int numSamples, double sampleRate) noexcept
{
    LinkAudioTick out;
    const bool enabled = enabledFlag.load(std::memory_order_acquire);
    out.enabled = enabled;

#if defined(VOLT10_HAS_ABLETON_LINK) && VOLT10_HAS_ABLETON_LINK
    if (!link || !enabled || sampleRate <= 0.0)
        return out;

    const auto now = link->clock().micros();
    auto state = link->captureAudioSessionState();
    const double q = quantum.load(std::memory_order_relaxed);

    bool dirty = false;
    const double reqTempo = pendingTempo.exchange(0.0, std::memory_order_acq_rel);
    if (reqTempo >= 30.0)
    {
        state.setTempo(reqTempo, now);
        dirty = true;
    }

    const int reqPlay = pendingPlayRequest.exchange(-1, std::memory_order_acq_rel);
    if (reqPlay >= 0)
    {
        const bool wantPlay = (reqPlay == 1);
        if (wantPlay)
        {
            if (link->numPeers() == 0)
            {
                state.forceBeatAtTime(0.0, now, q);
                state.setIsPlaying(true, now);
            }
            else
            {
                state.setIsPlayingAndRequestBeatAtTime(true, now, 0.0, q);
            }
        }
        else
        {
            state.setIsPlaying(false, now);
        }
        dirty = true;
    }

    if (dirty)
        link->commitAudioSessionState(state);

    const double blockSec = static_cast<double>(numSamples) / sampleRate;
    const auto blockMicros = std::chrono::microseconds(static_cast<int64_t>(std::llround(blockSec * 1e6)));

    out.bpm       = state.tempo();
    out.isPlaying = state.isPlaying();
    out.startBeat = state.beatAtTime(now, q);
    out.endBeat   = state.beatAtTime(now + blockMicros, q);
    out.phase     = state.phaseAtTime(now, q);
    out.transportEdgeStarted = (out.isPlaying && !prevPlaying);
    prevPlaying = out.isPlaying;

    currentTempo.store(out.bpm, std::memory_order_relaxed);
    currentPlaying.store(out.isPlaying, std::memory_order_relaxed);
    currentPhase.store(out.phase, std::memory_order_relaxed);
    numPeers.store(link->numPeers(), std::memory_order_relaxed);
#else
    (void)numSamples;
    (void)sampleRate;
#endif

    return out;
}

} // namespace volt10::sync
