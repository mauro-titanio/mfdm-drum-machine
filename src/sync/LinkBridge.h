#pragma once

#include <atomic>
#include <cstddef>
#include <memory>

namespace ableton
{
class Link;
}

namespace volt10::sync
{

struct LinkAudioTick
{
    bool enabled   = false;
    bool isPlaying = false;
    double bpm     = 120.0;
    double startBeat = 0.0;
    double endBeat   = 0.0;
    double phase     = 0.0; // within [0, quantum)
    bool transportEdgeStarted = false;
};

class LinkBridge
{
public:
    explicit LinkBridge(double initialBpm = 120.0);
    ~LinkBridge();

    void setEnabled(bool enabled);
    bool isEnabled() const noexcept { return enabledFlag.load(std::memory_order_acquire); }

    void setQuantum(double q) noexcept { quantum.store(q > 0.0 ? q : 4.0, std::memory_order_relaxed); }
    double getQuantum() const noexcept { return quantum.load(std::memory_order_relaxed); }

    // Safe to call from GUI / message thread; applied cleanly in Link session
    void setTempo(double bpm) noexcept;
    void setPlaying(bool playing) noexcept;

    std::size_t getNumPeers() const noexcept { return numPeers.load(std::memory_order_relaxed); }
    double getCurrentTempo() const noexcept { return currentTempo.load(std::memory_order_relaxed); }
    bool isLinkPlaying() const noexcept { return currentPlaying.load(std::memory_order_relaxed); }
    double getCurrentPhase() const noexcept { return currentPhase.load(std::memory_order_relaxed); }

    // 100% RT-safe audio-thread tick (uses ableton::Link::captureAudioSessionState)
    LinkAudioTick processAudioTick(int numSamples, double sampleRate) noexcept;

private:
    std::unique_ptr<ableton::Link> link;

    std::atomic<bool> enabledFlag{ false };
    std::atomic<double> quantum{ 4.0 };
    std::atomic<std::size_t> numPeers{ 0 };
    std::atomic<double> currentTempo{ 120.0 };
    std::atomic<bool> currentPlaying{ false };
    std::atomic<double> currentPhase{ 0.0 };

    // Pending UI requests applied atomically on audio thread (or immediately if audio stopped)
    std::atomic<double> pendingTempo{ 0.0 };
    std::atomic<int> pendingPlayRequest{ -1 }; // -1 none, 0 stop, 1 start

    bool prevPlaying = false;
};

} // namespace volt10::sync
