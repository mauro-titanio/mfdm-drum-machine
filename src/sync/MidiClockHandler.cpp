#include "MidiClockHandler.h"
#include <algorithm>
#include <cmath>

namespace volt10::sync
{

void MidiClockHandler::prepare(double sampleRate) noexcept
{
    sr = std::max(8000.0, sampleRate);
    reset();
}

void MidiClockHandler::reset() noexcept
{
    inPlaying = false;
    inPpq = 0.0;
    sampleCounter = 0;
    lastTickSample = -1;
    prevOutPlaying = false;
    contOutPpq = 0.0;
    lastOutTickIndex = -1;
}

MidiClockHandler::IncomingClockBlock MidiClockHandler::processIncomingClock(const juce::MidiBuffer& midiIn,
                                                                            int numSamples) noexcept
{
    IncomingClockBlock res;
    res.startPpq = inPpq;
    res.estimatedBpm = estBpm.load(std::memory_order_relaxed);

    int ticksInBlock = 0;

    for (const auto metadata : midiIn)
    {
        const auto msg = metadata.getMessage();
        const int pos = metadata.samplePosition;

        if (msg.isMidiStart())
        {
            inPlaying = true;
            inPpq = 0.0;
            res.startPpq = 0.0;
            res.jumped = true;
        }
        else if (msg.isMidiContinue())
        {
            inPlaying = true;
        }
        else if (msg.isMidiStop())
        {
            inPlaying = false;
        }
        else if (msg.isMidiClock())
        {
            const int64_t nowSample = sampleCounter + pos;
            if (lastTickSample >= 0 && nowSample > lastTickSample)
            {
                const double dtSec = static_cast<double>(nowSample - lastTickSample) / sr;
                const double instBpm = 60.0 / (dtSec * kTicksPerQuarter);
                if (instBpm >= 30.0 && instBpm <= 300.0)
                {
                    const double smoothed = res.estimatedBpm * 0.85 + instBpm * 0.15;
                    res.estimatedBpm = smoothed;
                    estBpm.store(smoothed, std::memory_order_relaxed);
                }
            }
            lastTickSample = nowSample;
            if (inPlaying)
                ++ticksInBlock;
        }
    }

    sampleCounter += numSamples;

    if (inPlaying)
    {
        if (ticksInBlock > 0)
        {
            inPpq += static_cast<double>(ticksInBlock) / kTicksPerQuarter;
        }
        else
        {
            // Smoothly interpolate between 24 PPQ ticks using PLL BPM estimate
            const double deltaPpq = (res.estimatedBpm / 60.0) * (static_cast<double>(numSamples) / sr);
            inPpq += deltaPpq;
        }
    }

    res.isPlaying = inPlaying;
    res.endPpq = inPpq;
    return res;
}

void MidiClockHandler::generateOutgoingClock(juce::MidiBuffer& midiOut,
                                             double startPpq,
                                             double endPpq,
                                             int numSamples,
                                             bool isPlaying,
                                             uint8_t clockOutMode) noexcept
{
    if (clockOutMode == 0 || numSamples <= 0)
    {
        prevOutPlaying = isPlaying;
        return;
    }

    // Start / Stop real-time messages
    if (isPlaying && !prevOutPlaying)
        midiOut.addEvent(juce::MidiMessage::midiStart(), 0);
    else if (!isPlaying && prevOutPlaying)
        midiOut.addEvent(juce::MidiMessage::midiStop(), 0);

    prevOutPlaying = isPlaying;

    const bool shouldEmitTicks = (clockOutMode == 2) || (clockOutMode == 1 && isPlaying);
    if (!shouldEmitTicks)
        return;

    const double deltaPpq = endPpq - startPpq;
    if (deltaPpq <= 0.0)
        return;

    const double tickStart = startPpq * kTicksPerQuarter;
    const double tickEnd   = endPpq * kTicksPerQuarter;
    const int64_t kFirst = static_cast<int64_t>(std::ceil(tickStart));
    const int64_t kLast  = static_cast<int64_t>(std::floor(tickEnd));

    for (int64_t k = kFirst; k <= kLast; ++k)
    {
        if (k == lastOutTickIndex)
            continue;
        const double pos = static_cast<double>(k);
        if (pos < tickStart || pos >= tickEnd)
            continue;

        const double rel = std::clamp((pos - tickStart) / (tickEnd - tickStart), 0.0, 0.999999);
        const int sampleOff = std::clamp(static_cast<int>(std::llround(rel * static_cast<double>(numSamples))),
                                         0, numSamples - 1);
        midiOut.addEvent(juce::MidiMessage::midiClock(), sampleOff);
        lastOutTickIndex = k;
    }
}

} // namespace volt10::sync
