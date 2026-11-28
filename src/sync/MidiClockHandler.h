#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cstdint>

namespace volt10::sync
{

// Handles 24 PPQ MIDI Clock In (slave) and MIDI Clock Out (master) sample-accurately in RT audio thread
class MidiClockHandler
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    struct IncomingClockBlock
    {
        bool isPlaying = false;
        bool jumped    = false;
        double startPpq = 0.0;
        double endPpq   = 0.0;
        double estimatedBpm = 120.0;
    };

    // Parse incoming MIDI clock (0xF8, 0xFA, 0xFB, 0xFC) for MIDI slave sync
    IncomingClockBlock processIncomingClock(const juce::MidiBuffer& midiIn, int numSamples) noexcept;

    // Emit outgoing MIDI clock (0xF8, 0xFA, 0xFB, 0xFC) according to mode: 0=OFF, 1=ON(playing), 2=CON(continuous)
    void generateOutgoingClock(juce::MidiBuffer& midiOut,
                               double startPpq,
                               double endPpq,
                               int numSamples,
                               bool isPlaying,
                               uint8_t clockOutMode) noexcept;

    double getEstimatedInBpm() const noexcept { return estBpm.load(std::memory_order_relaxed); }

private:
    static constexpr double kTicksPerQuarter = 24.0;

    double sr = 48000.0;
    // Slave state
    bool inPlaying = false;
    double inPpq = 0.0;
    int64_t sampleCounter = 0;
    int64_t lastTickSample = -1;
    std::atomic<double> estBpm{ 120.0 };

    // Master out state
    bool prevOutPlaying = false;
    double contOutPpq = 0.0;
    int64_t lastOutTickIndex = -1;
};

} // namespace volt10::sync
