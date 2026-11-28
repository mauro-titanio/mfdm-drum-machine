#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace volt10
{

juce::AudioProcessor::BusesProperties Volt10AudioProcessor::createBusProperties()
{
    auto props = BusesProperties()
        .withOutput("Master", juce::AudioChannelSet::stereo(), true);

    for (int i = 0; i < kNumVoices; ++i)
        props = props.withOutput(kVoiceBusNames[static_cast<size_t>(i)],
                                 juce::AudioChannelSet::mono(), true);

    return props;
}

Volt10AudioProcessor::Volt10AudioProcessor()
    : AudioProcessor(createBusProperties()),
      apvts(*this, nullptr, "VOLT10_STATE", createParameterLayout()),
      clockEngine(wrapperType == wrapperType_Standalone)
{
    cacheParameterPointers();

    for (int i = 0; i < kNumVoices; ++i)
        dsp::equalPowerPan(kVoicePanPositions[static_cast<size_t>(i)],
                           panL[static_cast<size_t>(i)],
                           panR[static_cast<size_t>(i)]);

    // Default Sync Mode: Standalone -> Internal (1), Plugin -> Host (0)
    if (isStandalone())
    {
        if (auto* p = apvts.getParameter(ParamIDs::syncMode))
            p->setValueNotifyingHost(p->convertTo0to1(1.0f));
    }

    // Initialize factory pattern & load standalone persisted memory if present
    seq::populateFactoryDemoPattern(memory);
    if (isStandalone())
    {
        auto memFile = seq::PatternStorage::getDefaultMemoryFile();
        if (memFile.existsAsFile())
        {
            seq::SequencerMemory loaded{};
            if (seq::PatternStorage::loadBackupFromFile(memFile, loaded) && loaded.config.lastPatternLoad)
                memory = loaded;
        }
        // Load user cymbal samples automatically if directory exists
        const auto sampleDir = dsp::CymbalSampleBank::getDefaultUserSamplesDirectory();
        if (sampleDir.isDirectory())
        {
            cymbalBank.loadUserSamplesFromFolder(sampleDir);
            cymbalBank.setUseUserSamples(memory.config.useUserSamples);
        }
    }

    uiWorkingPattern = memory.banks[memory.activeBank].patterns[memory.activePattern];
    applyConfig(memory.config);
    pushBankAndWorkingToAudio();

    if (isStandalone())
        startTimer(5); // 200 Hz flush of lock-free CoreMIDI Out queue
}

Volt10AudioProcessor::~Volt10AudioProcessor()
{
    stopTimer();
    clockEngine.getLinkBridge().setEnabled(false);

    if (isStandalone())
        seq::PatternStorage::saveBackupToFile(memory, seq::PatternStorage::getDefaultMemoryFile());
}

void Volt10AudioProcessor::cacheParameterPointers()
{
    using namespace ParamIDs;
    auto g = [this](const char* id) { return apvts.getRawParameterValue(id); };

    params.bd1Pitch       = g(bd1Pitch);
    params.bd1Decay       = g(bd1Decay);
    params.bd1PitchDecay  = g(bd1PitchDecay);
    params.bd1SubLevel    = g(bd1SubLevel);
    params.bd1DecAmt      = g(bd1DecAmt);
    params.bd1Wave        = g(bd1Wave);
    params.bd1ClickLevel  = g(bd1ClickLevel);
    params.bd1Level       = g(bd1Level);

    params.bd2Pitch       = g(bd2Pitch);
    params.bd2Decay       = g(bd2Decay);
    params.bd2Tone        = g(bd2Tone);
    params.bd2Level       = g(bd2Level);

    params.macMembrPitch  = g(macMembrPitch);
    params.macDetune      = g(macDetune);
    params.macNoisePitch  = g(macNoisePitch);
    params.macMembr1Lvl   = g(macMembr1Lvl);
    params.macMembr2Lvl   = g(macMembr2Lvl);
    params.macNoiseDecay  = g(macNoiseDecay);
    params.macPitchDecay  = g(macPitchDecay);
    params.macMembrDecay  = g(macMembrDecay);
    params.macNoiseLevel  = g(macNoiseLevel);
    params.macDecAmt      = g(macDecAmt);
    params.macClickLevel  = g(macClickLevel);
    params.macLevel       = g(macLevel);

    params.snrShellPitch  = g(snrShellPitch);
    params.snrCutoff      = g(snrCutoff);
    params.snrDecay       = g(snrDecay);
    params.snrTone        = g(snrTone);
    params.snrFilterMode  = g(snrFilterMode);
    params.snrResonance   = g(snrResonance);
    params.snrShellSnappy = g(snrShellSnappy);
    params.snrLevel       = g(snrLevel);

    params.clpPitch       = g(clpPitch);
    params.clpSustain     = g(clpSustain);
    params.clpReverbDecay = g(clpReverbDecay);
    params.clpCutoff      = g(clpCutoff);
    params.clpReverbMode  = g(clpReverbMode);
    params.clpFilterOn    = g(clpFilterOn);
    params.clpLevel       = g(clpLevel);

    params.rimPitch       = g(rimPitch);
    params.rimModDecay    = g(rimModDecay);
    params.rimCutoff      = g(rimCutoff);
    params.rimFilterMod   = g(rimFilterMod);
    params.rimFilterMode  = g(rimFilterMode);
    params.rimMode        = g(rimMode);
    params.rimResonance   = g(rimResonance);
    params.rimLevel       = g(rimLevel);

    params.hhDecay        = g(hhDecay);
    params.hhCutoff       = g(hhCutoff);
    params.hhMode         = g(hhMode);
    params.hhFilterOn     = g(hhFilterOn);
    params.hhOhLevel      = g(hhOhLevel);
    params.hhChLevel      = g(hhChLevel);

    params.cymCrashPitch  = g(cymCrashPitch);
    params.cymRidePitch   = g(cymRidePitch);
    params.cymCrashDecay  = g(cymCrashDecay);
    params.cymRideDecay   = g(cymRideDecay);
    params.cymSelect      = g(cymSelect);
    params.cymRideLoop    = g(cymRideLoop);
    params.cymCrashLevel  = g(cymCrashLevel);
    params.cymRideLevel   = g(cymRideLevel);

    params.mstCompGain    = g(mstCompGain);
    params.mstCompBlend   = g(mstCompBlend);
    params.mstCompThresh  = g(mstCompThresh);
    params.mstCompRatio   = g(mstCompRatio);
    params.mstCompResp    = g(mstCompResp);
    params.mstDrive       = g(mstDrive);
    params.mstDriveBlend  = g(mstDriveBlend);
    params.mstVolume      = g(mstVolume);

    params.syncMode       = g(syncMode);
    params.bpm            = g(bpm);
}

void Volt10AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    bd1Voice.prepare(sampleRate, samplesPerBlock);
    bd2Voice.prepare(sampleRate, samplesPerBlock);
    machineVoice.prepare(sampleRate, samplesPerBlock);
    snareVoice.prepare(sampleRate, samplesPerBlock);
    clapVoice.prepare(sampleRate, samplesPerBlock);
    rimshotVoice.prepare(sampleRate, samplesPerBlock);
    hiHatsVoice.prepare(sampleRate, samplesPerBlock);
    cymbalsVoice.prepare(sampleRate, samplesPerBlock, &cymbalBank);
    masterSection.prepare(sampleRate, samplesPerBlock);

    clockEngine.prepare(sampleRate);
    midiOutScratch.ensureSize(4096);
}

void Volt10AudioProcessor::releaseResources()
{
    bd1Voice.reset();
    bd2Voice.reset();
    machineVoice.reset();
    snareVoice.reset();
    clapVoice.reset();
    rimshotVoice.reset();
    hiHatsVoice.reset();
    cymbalsVoice.reset();
    masterSection.reset();
}

bool Volt10AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const int numOutBuses = layouts.outputBuses.size();
    for (int bus = 1; bus < numOutBuses; ++bus)
    {
        const auto& set = layouts.outputBuses.getReference(bus);
        if (!set.isDisabled() && set != juce::AudioChannelSet::mono())
            return false;
    }

    return true;
}

void Volt10AudioProcessor::triggerVoiceInternal(int voiceIdx, float velocity, bool accented, int hhMode) noexcept
{
    switch (voiceIdx)
    {
        case VoiceBD1:     bd1Voice.trigger(velocity, accented); break;
        case VoiceBD2:     bd2Voice.trigger(velocity, accented); break;
        case VoiceMachine: machineVoice.trigger(velocity, accented); break;
        case VoiceSnare:   snareVoice.trigger(velocity, accented); break;
        case VoiceClap:    clapVoice.trigger(velocity, accented); break;
        case VoiceRimshot: rimshotVoice.trigger(velocity, accented); break;
        case VoiceOH:      hiHatsVoice.triggerOH(velocity, accented); break;
        case VoiceCH:      hiHatsVoice.triggerCH(velocity, accented, hhMode); break;
        case VoiceCrash:   cymbalsVoice.triggerCrash(velocity, accented); break;
        case VoiceRide:    cymbalsVoice.triggerRide(velocity, accented); break;
        default: break;
    }
}

void Volt10AudioProcessor::enqueueStandaloneMidiOut(const juce::MidiMessage& msg) noexcept
{
    const int sz = msg.getRawDataSize();
    if (sz <= 0 || sz > 3)
        return;

    const uint32_t w = midiFifoWrite.load(std::memory_order_relaxed);
    const uint32_t nextW = (w + 1u) % kMidiOutFifoSize;
    if (nextW == midiFifoRead.load(std::memory_order_acquire))
        return;

    RawMidiMsg raw;
    raw.size = static_cast<uint8_t>(sz);
    const auto* src = msg.getRawData();
    for (int i = 0; i < sz; ++i)
        raw.data[i] = src[i];

    standaloneMidiFifo[w] = raw;
    midiFifoWrite.store(nextW, std::memory_order_release);
}

void Volt10AudioProcessor::timerCallback()
{
    if (!standaloneMidiOut)
        return;

    uint32_t r = midiFifoRead.load(std::memory_order_relaxed);
    const uint32_t w = midiFifoWrite.load(std::memory_order_acquire);
    while (r != w)
    {
        const auto& m = standaloneMidiFifo[r];
        if (m.size > 0 && m.size <= 3)
            standaloneMidiOut->sendMessageNow(juce::MidiMessage(m.data, m.size));
        r = (r + 1u) % kMidiOutFifoSize;
    }
    midiFifoRead.store(r, std::memory_order_release);
}

void Volt10AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    buffer.clear();

    // -------------------------------------------------------------------------
    // 1. Read APVTS parameters atomically (zero allocations / locks)
    // -------------------------------------------------------------------------
    auto loadF = [](const std::atomic<float>* p, float fb) noexcept {
        return p ? p->load(std::memory_order_relaxed) : fb;
    };

    dsp::BassDrum1Params pBd1 {
        loadF(params.bd1Pitch, 0.30f),
        loadF(params.bd1Decay, 0.45f),
        loadF(params.bd1PitchDecay, 0.33f),
        loadF(params.bd1SubLevel, 0.25f),
        loadF(params.bd1DecAmt, 0.70f),
        static_cast<int>(std::lround(loadF(params.bd1Wave, 0.0f))),
        loadF(params.bd1ClickLevel, 0.45f),
        loadF(params.bd1Level, 0.85f)
    };

    dsp::BassDrum2Params pBd2 {
        loadF(params.bd2Pitch, 0.28f),
        loadF(params.bd2Decay, 0.55f),
        loadF(params.bd2Tone, 0.65f),
        loadF(params.bd2Level, 0.80f)
    };

    dsp::MachineParams pMac {
        loadF(params.macMembrPitch, 0.40f),
        loadF(params.macDetune, 0.22f),
        loadF(params.macNoisePitch, 0.55f),
        loadF(params.macMembr1Lvl, 0.80f),
        loadF(params.macMembr2Lvl, 0.65f),
        loadF(params.macNoiseDecay, 0.35f),
        loadF(params.macPitchDecay, 0.35f),
        loadF(params.macMembrDecay, 0.45f),
        loadF(params.macNoiseLevel, 0.40f),
        loadF(params.macDecAmt, 0.50f),
        loadF(params.macClickLevel, 0.35f),
        loadF(params.macLevel, 0.75f)
    };

    dsp::SnareParams pSnr {
        loadF(params.snrShellPitch, 0.45f),
        loadF(params.snrCutoff, 0.55f),
        loadF(params.snrDecay, 0.35f),
        loadF(params.snrTone, 0.40f),
        static_cast<int>(std::lround(loadF(params.snrFilterMode, 0.0f))),
        static_cast<int>(std::lround(loadF(params.snrResonance, 0.0f))),
        loadF(params.snrShellSnappy, 0.55f),
        loadF(params.snrLevel, 0.80f)
    };

    dsp::ClapParams pClp {
        loadF(params.clpPitch, 0.85f),
        loadF(params.clpSustain, 0.45f),
        loadF(params.clpReverbDecay, 0.45f),
        loadF(params.clpCutoff, 0.55f),
        static_cast<int>(std::lround(loadF(params.clpReverbMode, 1.0f))),
        loadF(params.clpFilterOn, 1.0f) >= 0.5f,
        loadF(params.clpLevel, 0.80f)
    };

    dsp::RimshotParams pRim {
        loadF(params.rimPitch, 0.50f),
        loadF(params.rimModDecay, 0.25f),
        loadF(params.rimCutoff, 0.60f),
        loadF(params.rimFilterMod, 0.15f),
        static_cast<int>(std::lround(loadF(params.rimFilterMode, 1.0f))),
        static_cast<int>(std::lround(loadF(params.rimMode, 0.0f))),
        loadF(params.rimResonance, 0.35f),
        loadF(params.rimLevel, 0.75f)
    };

    dsp::HiHatsParams pHh {
        loadF(params.hhDecay, 0.45f),
        loadF(params.hhCutoff, 0.60f),
        static_cast<int>(std::lround(loadF(params.hhMode, 1.0f))),
        loadF(params.hhFilterOn, 1.0f) >= 0.5f,
        loadF(params.hhOhLevel, 0.75f),
        loadF(params.hhChLevel, 0.78f)
    };

    dsp::CymbalsParams pCym {
        loadF(params.cymCrashPitch, 0.50f),
        loadF(params.cymRidePitch, 0.50f),
        loadF(params.cymCrashDecay, 0.65f),
        loadF(params.cymRideDecay, 0.55f),
        static_cast<int>(std::lround(loadF(params.cymSelect, 1.0f))),
        loadF(params.cymRideLoop, 0.0f) >= 0.5f,
        loadF(params.cymCrashLevel, 0.72f),
        loadF(params.cymRideLevel, 0.72f)
    };

    dsp::MasterParams pMst {
        loadF(params.mstCompGain, 0.0f),
        loadF(params.mstCompBlend, 0.35f),
        loadF(params.mstCompThresh, -14.0f),
        loadF(params.mstCompRatio, 4.0f),
        static_cast<int>(std::lround(loadF(params.mstCompResp, 1.0f))),
        loadF(params.mstDrive, 0.20f),
        loadF(params.mstDriveBlend, 0.25f),
        loadF(params.mstVolume, 0.80f)
    };

    const int rawSyncIdx = std::clamp(static_cast<int>(std::lround(loadF(params.syncMode, 0.0f))), 0, 3);
    sync::ClockSource clkSource = static_cast<sync::ClockSource>(rawSyncIdx);
    if (isStandalone() && clkSource == sync::ClockSource::Host)
        clkSource = clockEngine.getLinkBridge().isEnabled() ? sync::ClockSource::Link : sync::ClockSource::Internal;
    else if (!isStandalone() && (clkSource == sync::ClockSource::Link || clkSource == sync::ClockSource::Midi))
        clkSource = sync::ClockSource::Host;

    const double internalBpm = static_cast<double>(loadF(params.bpm, 120.0f));

    // -------------------------------------------------------------------------
    // 2. Collect Triggers from Incoming MIDI (36..45) & Sequencer (Sample-Accurate)
    // -------------------------------------------------------------------------
    size_t numEvents = 0;
    const uint8_t midiInCh  = rtMidiInChannel.load(std::memory_order_relaxed);
    const uint8_t midiOutCh = rtMidiOutChannel.load(std::memory_order_relaxed);
    const uint8_t midiClkOut = rtMidiClockOutMode.load(std::memory_order_relaxed);

    midiOutScratch.clear();

    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        if (midiOutCh == 1) // THRU
            midiOutScratch.addEvent(msg, meta.samplePosition);

        if (midiInCh != 0 && msg.isNoteOn())
        {
            const bool chMatch = (midiInCh == 1) || (msg.getChannel() == static_cast<int>(midiInCh - 1));
            if (chMatch)
            {
                const int note = msg.getNoteNumber();
                if (note >= 36 && note <= 45 && numEvents < kMaxBlockEvents)
                {
                    const int vIdx = note - 36;
                    const uint8_t rawVel = msg.getVelocity();
                    const float normVel = 0.35f + 0.65f * (static_cast<float>(rawVel) / 127.0f);
                    const bool accented = (rawVel >= 100);
                    blockEvents[numEvents++] = {
                        std::clamp(meta.samplePosition, 0, numSamples - 1),
                        vIdx, normVel, accented
                    };
                }
            }
        }
    }

    const auto clk = clockEngine.advanceBlock(clkSource, internalBpm, getPlayHead(), midiMessages, numSamples);

    sequencer.processBlock(clk.startPpq, clk.endPpq, numSamples, clk.isPlaying, clk.jumped,
                           [&](const seq::TriggerEvent& ev) noexcept
    {
        if (numEvents < kMaxBlockEvents)
            blockEvents[numEvents++] = ev;

        // Emit MIDI Note Out if enabled on channel 1..16
        if (midiOutCh >= 2 && midiOutCh <= 17 && ev.voiceIndex >= 0 && ev.voiceIndex < kNumVoices)
        {
            const int ch = static_cast<int>(midiOutCh - 1);
            const int note = kVoiceMidiNotes[static_cast<size_t>(ev.voiceIndex)];
            const uint8_t vel = static_cast<uint8_t>(ev.accented ? 120 : 80);
            const auto noteOn = juce::MidiMessage::noteOn(ch, note, vel);
            midiOutScratch.addEvent(noteOn, ev.sampleOffset);
            if (isStandalone())
                enqueueStandaloneMidiOut(noteOn);
        }
    });

    // Emit outgoing MIDI Clock (24 PPQ)
    if (midiClkOut != 0)
    {
        const int prevCount = midiOutScratch.getNumEvents();
        clockEngine.getMidiClockHandler().generateOutgoingClock(
            midiOutScratch, clk.startPpq, clk.endPpq, numSamples, clk.isPlaying, midiClkOut);
        if (isStandalone() && midiOutScratch.getNumEvents() > prevCount)
        {
            for (const auto meta : midiOutScratch)
            {
                const auto msg = meta.getMessage();
                if (msg.isMidiClock() || msg.isMidiStart() || msg.isMidiStop() || msg.isMidiContinue())
                    enqueueStandaloneMidiOut(msg);
            }
        }
    }

    // Insertion sort fixed-size event array by sampleOffset (O(N), zero allocs)
    for (size_t i = 1; i < numEvents; ++i)
    {
        const auto key = blockEvents[i];
        size_t j = i;
        while (j > 0 && blockEvents[j - 1].sampleOffset > key.sampleOffset)
        {
            blockEvents[j] = blockEvents[j - 1];
            --j;
        }
        blockEvents[j] = key;
    }

    // -------------------------------------------------------------------------
    // 3. Resolve Bus Pointers (Main Stereo Master + up to 10 Individual Mono Outs)
    // -------------------------------------------------------------------------
    auto masterBuf = getBusBuffer(buffer, false, 0);
    float* masterL = masterBuf.getNumChannels() > 0 ? masterBuf.getWritePointer(0) : nullptr;
    float* masterR = masterBuf.getNumChannels() > 1 ? masterBuf.getWritePointer(1) : nullptr;

    std::array<float*, kNumVoices> indivOut{};
    const int numOutBuses = getBusCount(false);
    for (int v = 0; v < kNumVoices; ++v)
    {
        const int busIdx = v + 1;
        if (busIdx < numOutBuses)
        {
            if (auto* bus = getBus(false, busIdx); bus != nullptr && bus->isEnabled())
            {
                auto b = getBusBuffer(buffer, false, busIdx);
                if (b.getNumChannels() > 0)
                    indivOut[static_cast<size_t>(v)] = b.getWritePointer(0);
            }
        }
    }

    // -------------------------------------------------------------------------
    // 4. Sample-Accurate DSP Render Loop
    // -------------------------------------------------------------------------
    size_t evCursor = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        while (evCursor < numEvents && blockEvents[evCursor].sampleOffset == i)
        {
            const auto& ev = blockEvents[evCursor++];
            triggerVoiceInternal(ev.voiceIndex, ev.velocity, ev.accented, pHh.mode);
        }

        std::array<float, kNumVoices> vOut{};
        vOut[VoiceBD1]     = bd1Voice.processSample(pBd1);
        vOut[VoiceBD2]     = bd2Voice.processSample(pBd2);
        vOut[VoiceMachine] = machineVoice.processSample(pMac);
        vOut[VoiceSnare]   = snareVoice.processSample(pSnr);
        vOut[VoiceClap]    = clapVoice.processSample(pClp);
        vOut[VoiceRimshot] = rimshotVoice.processSample(pRim);
        hiHatsVoice.processSample(pHh, vOut[VoiceOH], vOut[VoiceCH]);
        cymbalsVoice.processSample(pCym, vOut[VoiceCrash], vOut[VoiceRide]);

        float sumL = 0.0f;
        float sumR = 0.0f;
        for (int v = 0; v < kNumVoices; ++v)
        {
            const float s = vOut[static_cast<size_t>(v)];
            if (indivOut[static_cast<size_t>(v)] != nullptr)
                indivOut[static_cast<size_t>(v)][i] = s;

            sumL += s * panL[static_cast<size_t>(v)];
            sumR += s * panR[static_cast<size_t>(v)];
        }

        // Gentle summing headroom before Master compressor/drive
        sumL *= 0.65f;
        sumR *= 0.65f;
        masterSection.processStereoSample(pMst, sumL, sumR);

        if (masterL != nullptr) masterL[i] = sumL;
        if (masterR != nullptr) masterR[i] = sumR;
    }

    midiMessages.swapWith(midiOutScratch);
}

// =============================================================================
// Sync & Transport Controls
// =============================================================================

void Volt10AudioProcessor::pressStartPause()
{
    clockEngine.pressStartPause();
}

void Volt10AudioProcessor::pressStopReset()
{
    clockEngine.pressStopReset();
    resetAllTracks();
}

void Volt10AudioProcessor::setAbletonLinkEnabled(bool enabled)
{
    clockEngine.getLinkBridge().setEnabled(enabled);
    if (enabled)
    {
        const float curBpm = params.bpm ? params.bpm->load(std::memory_order_relaxed) : 120.0f;
        clockEngine.getLinkBridge().setTempo(curBpm);
        setSyncModeIndex(static_cast<int>(sync::ClockSource::Link));
    }
    else if (getSyncModeIndex() == static_cast<int>(sync::ClockSource::Link))
    {
        setSyncModeIndex(static_cast<int>(sync::ClockSource::Internal));
    }
}

void Volt10AudioProcessor::setSyncModeIndex(int idx)
{
    if (auto* p = apvts.getParameter(ParamIDs::syncMode))
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(std::clamp(idx, 0, 3))));
}

int Volt10AudioProcessor::getSyncModeIndex() const noexcept
{
    return params.syncMode ? static_cast<int>(std::lround(params.syncMode->load(std::memory_order_relaxed))) : 0;
}

void Volt10AudioProcessor::setBpmValue(float newBpm)
{
    const float clamped = std::clamp(newBpm, 30.0f, 300.0f);
    if (auto* p = apvts.getParameter(ParamIDs::bpm))
        p->setValueNotifyingHost(p->convertTo0to1(clamped));
    memory.banks[memory.activeBank].bpm = clamped;
    if (clockEngine.getLinkBridge().isEnabled())
        clockEngine.getLinkBridge().setTempo(clamped);
}

// =============================================================================
// Sequencer & Memory API
// =============================================================================

void Volt10AudioProcessor::pushBankAndWorkingToAudio()
{
    sequencer.loadBankSnapshot(memory.banks[memory.activeBank], memory.activePattern, uiWorkingPattern);
}

void Volt10AudioProcessor::pushStepCommand(int trackIdx, int stepIdx, const seq::StepData& st)
{
    seq::SeqCommand cmd;
    cmd.type  = seq::SeqCommand::Type::SetStep;
    cmd.track = static_cast<uint8_t>(std::clamp(trackIdx, 0, kNumVoices - 1));
    cmd.step  = static_cast<uint8_t>(std::clamp(stepIdx, 0, seq::kMaxSteps - 1));
    cmd.arg1  = static_cast<uint8_t>((st.active ? 0x01u : 0u)
                                   | (st.accented ? 0x02u : 0u)
                                   | ((std::clamp<uint8_t>(st.ratchet, 1, 8) & 0x0Fu) << 2));
    cmd.arg2  = st.oddsProb;
    cmd.sarg  = st.microTiming;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::selectBank(int bankIdx)
{
    memory.activeBank = static_cast<uint8_t>(std::clamp(bankIdx, 0, seq::kNumBanks - 1));
    uiWorkingPattern = memory.banks[memory.activeBank].patterns[memory.activePattern];
    if (memory.config.bankBpmLoad)
        setBpmValue(memory.banks[memory.activeBank].bpm);
    pushBankAndWorkingToAudio();
}

void Volt10AudioProcessor::selectPattern(int patIdx, bool immediate)
{
    const int p = std::clamp(patIdx, 0, seq::kNumPatterns - 1);
    memory.activePattern = static_cast<uint8_t>(p);
    uiWorkingPattern = memory.banks[memory.activeBank].patterns[static_cast<size_t>(p)];
    if (immediate || !clockEngine.isPlaying())
    {
        pushBankAndWorkingToAudio();
    }
    else
    {
        seq::SeqCommand cmd;
        cmd.type = seq::SeqCommand::Type::QueuePattern;
        cmd.arg1 = static_cast<uint8_t>(p);
        sequencer.pushCommand(cmd);
    }
}

void Volt10AudioProcessor::saveCurrentPatternToSlot(int bankIdx, int patIdx)
{
    const int b = std::clamp(bankIdx, 0, seq::kNumBanks - 1);
    const int p = std::clamp(patIdx, 0, seq::kNumPatterns - 1);
    memory.banks[static_cast<size_t>(b)].patterns[static_cast<size_t>(p)] = uiWorkingPattern;
    memory.banks[static_cast<size_t>(b)].bpm = params.bpm ? params.bpm->load(std::memory_order_relaxed) : 120.0f;
    if (b == memory.activeBank)
        pushBankAndWorkingToAudio();
}

void Volt10AudioProcessor::reloadCurrentPattern()
{
    uiWorkingPattern = memory.banks[memory.activeBank].patterns[memory.activePattern];
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::ImmediateReloadWorking;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::clearTrack(int trackIdx)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    for (auto& st : uiWorkingPattern.tracks[static_cast<size_t>(t)].steps)
        st = seq::StepData{};
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::ClearTrack;
    cmd.track = static_cast<uint8_t>(t);
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::clearPattern(int patIdx)
{
    const int p = std::clamp(patIdx, 0, seq::kNumPatterns - 1);
    memory.banks[memory.activeBank].patterns[static_cast<size_t>(p)] = seq::PatternData{};
    if (p == memory.activePattern)
    {
        uiWorkingPattern = seq::PatternData{};
        seq::SeqCommand cmd;
        cmd.type = seq::SeqCommand::Type::ClearPattern;
        sequencer.pushCommand(cmd);
    }
    pushBankAndWorkingToAudio();
}

void Volt10AudioProcessor::updateStep(int trackIdx, int stepIdx, const seq::StepData& st)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    const int s = std::clamp(stepIdx, 0, seq::kMaxSteps - 1);
    uiWorkingPattern.tracks[static_cast<size_t>(t)].steps[static_cast<size_t>(s)] = st;
    pushStepCommand(t, s, st);
}

void Volt10AudioProcessor::setTrackLength(int trackIdx, int length)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    const uint8_t len = static_cast<uint8_t>(std::clamp(length, 1, seq::kMaxSteps));
    uiWorkingPattern.tracks[static_cast<size_t>(t)].length = len;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetTrackLength;
    cmd.track = static_cast<uint8_t>(t);
    cmd.arg1 = len;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setMasterLength(int length)
{
    const uint8_t len = static_cast<uint8_t>(std::clamp(length, 1, seq::kMaxSteps));
    uiWorkingPattern.masterLength = len;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetMasterLength;
    cmd.arg1 = len;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setTrackScale(int trackIdx, seq::ScaleDivision scale)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    uiWorkingPattern.tracks[static_cast<size_t>(t)].scale = scale;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetTrackScale;
    cmd.track = static_cast<uint8_t>(t);
    cmd.arg1 = static_cast<uint8_t>(scale);
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setTrackDirection(int trackIdx, seq::PlayDirection dir)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    uiWorkingPattern.tracks[static_cast<size_t>(t)].direction = dir;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetTrackDirection;
    cmd.track = static_cast<uint8_t>(t);
    cmd.arg1 = static_cast<uint8_t>(dir);
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setTrackShuffle(int trackIdx, int shuffle0To15)
{
    const int t = std::clamp(trackIdx, 0, kNumVoices - 1);
    const uint8_t sh = static_cast<uint8_t>(std::clamp(shuffle0To15, 0, 15));
    uiWorkingPattern.tracks[static_cast<size_t>(t)].shuffle = sh;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetTrackShuffle;
    cmd.track = static_cast<uint8_t>(t);
    cmd.arg1 = sh;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::resetAllTracks()
{
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::ResetAll;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::resetSingleTrack(int trackIdx)
{
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::ResetTrack;
    cmd.track = static_cast<uint8_t>(std::clamp(trackIdx, 0, kNumVoices - 1));
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setMuteMask(uint16_t mask)
{
    uiMuteMask = mask;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetMuteMask;
    cmd.mask = mask;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setSoloMask(uint16_t mask)
{
    uiSoloMask = mask;
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetSoloMask;
    cmd.mask = mask;
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::setRollState(uint16_t mask, seq::RollRate rate)
{
    seq::SeqCommand cmd;
    cmd.type = seq::SeqCommand::Type::SetRollState;
    cmd.mask = mask;
    cmd.arg1 = static_cast<uint8_t>(rate);
    sequencer.pushCommand(cmd);
}

void Volt10AudioProcessor::triggerVoiceManual(int voiceIdx, bool accented, bool recordIfTap)
{
    const int v = std::clamp(voiceIdx, 0, kNumVoices - 1);
    seq::SeqCommand cmd;
    cmd.type = recordIfTap ? seq::SeqCommand::Type::TapRecordHit : seq::SeqCommand::Type::ManualTrigger;
    cmd.track = static_cast<uint8_t>(v);
    cmd.flag = accented;
    sequencer.pushCommand(cmd);

    if (recordIfTap && clockEngine.isPlaying())
    {
        const int curStep = sequencer.getCurrentStep(v);
        if (curStep >= 0 && curStep < uiWorkingPattern.tracks[static_cast<size_t>(v)].length)
        {
            auto& st = uiWorkingPattern.tracks[static_cast<size_t>(v)].steps[static_cast<size_t>(curStep)];
            st.active = true;
            st.accented = accented;
        }
    }
}

void Volt10AudioProcessor::setSongModeEnabled(bool enabled, int songIdx)
{
    uiSongModeEnabled = enabled;
    memory.activeSong = static_cast<uint8_t>(std::clamp(songIdx, 0, seq::kNumSongs - 1));
    if (enabled)
    {
        const auto& sng = memory.songs[memory.activeSong];
        memory.activeBank = sng.bankIndex;
        pushBankAndWorkingToAudio();
        sequencer.loadSongSnapshot(sng, true);
    }
    else
    {
        sequencer.loadSongSnapshot(memory.songs[memory.activeSong], false);
    }
}

void Volt10AudioProcessor::saveSong(int songIdx, const seq::SongData& song)
{
    const int s = std::clamp(songIdx, 0, seq::kNumSongs - 1);
    memory.songs[static_cast<size_t>(s)] = song;
    if (uiSongModeEnabled && s == memory.activeSong)
        sequencer.loadSongSnapshot(song, true);
}

void Volt10AudioProcessor::clearSong(int songIdx)
{
    const int s = std::clamp(songIdx, 0, seq::kNumSongs - 1);
    memory.songs[static_cast<size_t>(s)] = seq::SongData{};
    if (uiSongModeEnabled && s == memory.activeSong)
        sequencer.loadSongSnapshot(memory.songs[static_cast<size_t>(s)], false);
}

void Volt10AudioProcessor::applyConfig(const seq::SequencerConfig& cfg)
{
    memory.config = cfg;
    rtMidiInChannel.store(cfg.midiInChannel, std::memory_order_relaxed);
    rtMidiOutChannel.store(cfg.midiOutChannel, std::memory_order_relaxed);
    rtMidiClockOutMode.store(cfg.midiClockOutMode, std::memory_order_relaxed);
    cymbalBank.setUseUserSamples(cfg.useUserSamples);
    sequencer.setConfigSnapshot(cfg);
}

dsp::CymbalSampleBank::LoadReport Volt10AudioProcessor::loadUserCymbalSamples(const juce::File& rootDir)
{
    auto rep = cymbalBank.loadUserSamplesFromFolder(rootDir);
    if (rep.crashLoaded > 0 || rep.rideLoaded > 0)
    {
        memory.config.useUserSamples = true;
        cymbalBank.setUseUserSamples(true);
    }
    return rep;
}

bool Volt10AudioProcessor::saveBackupFile(const juce::File& file)
{
    return seq::PatternStorage::saveBackupToFile(memory, file);
}

bool Volt10AudioProcessor::loadBackupFile(const juce::File& file)
{
    seq::SequencerMemory loaded{};
    if (!seq::PatternStorage::loadBackupFromFile(file, loaded))
        return false;

    memory = loaded;
    uiWorkingPattern = memory.banks[memory.activeBank].patterns[memory.activePattern];
    applyConfig(memory.config);
    pushBankAndWorkingToAudio();
    return true;
}

void Volt10AudioProcessor::factoryResetMemory()
{
    memory = seq::SequencerMemory{};
    seq::populateFactoryDemoPattern(memory);
    uiWorkingPattern = memory.banks[0].patterns[0];
    applyConfig(memory.config);
    pushBankAndWorkingToAudio();
}

void Volt10AudioProcessor::openStandaloneMidiOutput(const juce::String& deviceId)
{
    standaloneMidiOut.reset();
    activeMidiOutId = {};
    if (deviceId.isNotEmpty())
    {
        standaloneMidiOut = juce::MidiOutput::openDevice(deviceId);
        if (standaloneMidiOut != nullptr)
            activeMidiOutId = deviceId;
    }
}

// =============================================================================
// Editor & DAW State Serialization
// =============================================================================

juce::AudioProcessorEditor* Volt10AudioProcessor::createEditor()
{
    return new Volt10AudioProcessorEditor(*this);
}

void Volt10AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // Save working edits into active slot snapshot for DAW recall consistency
    auto memCopy = memory;
    memCopy.banks[memCopy.activeBank].patterns[memCopy.activePattern] = uiWorkingPattern;

    juce::XmlElement root("VOLT10_BUNDLE");
    if (auto apvtsXml = apvts.copyState().createXml())
        root.addChildElement(apvtsXml.release());

    auto* seqElem = root.createNewChildElement("SEQUENCER_MEMORY");
    seqElem->addTextElement(seq::PatternStorage::toJsonString(memCopy));

    copyXmlToBinary(root, destData);
}

void Volt10AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml)
        return;

    if (xml->hasTagName("VOLT10_BUNDLE"))
    {
        if (auto* apvtsXml = xml->getChildByName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*apvtsXml));

        if (auto* seqElem = xml->getChildByName("SEQUENCER_MEMORY"))
        {
            seq::SequencerMemory loaded{};
            if (seq::PatternStorage::fromJsonString(seqElem->getAllSubText(), loaded))
            {
                memory = loaded;
                uiWorkingPattern = memory.banks[memory.activeBank].patterns[memory.activePattern];
                applyConfig(memory.config);
                pushBankAndWorkingToAudio();
            }
        }
    }
    else if (xml->hasTagName(apvts.state.getType()))
    {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
    }
}

} // namespace volt10

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new volt10::Volt10AudioProcessor();
}
