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
      apvts(*this, nullptr, "MFDM_STATE", createParameterLayout()),
      clockEngine(wrapperType == wrapperType_Standalone)
{
    cacheParameterPointers();

    for (int i = 0; i < kNumVoices; ++i)
        dsp::equalPowerPan(kVoicePanPositions[static_cast<size_t>(i)],
                           panL[static_cast<size_t>(i)],
                           panR[static_cast<size_t>(i)]);

    // Seed factory presets (including 00 - Init) and load 01 - Industrial Drive if available
    presetManager.ensureFactoryPresetsExist();
    const auto available = presetManager.listPresetNames();
    if (available.contains("01 - Industrial Drive"))
        presetManager.loadPreset("01 - Industrial Drive", apvts, sequencerState);
    else if (!available.isEmpty())
        presetManager.loadPreset(available[0], apvts, sequencerState);

    // Load user cymbal samples automatically if directory exists
    const auto sampleDir = dsp::CymbalSampleBank::getDefaultUserSamplesDirectory();
    if (sampleDir.isDirectory())
    {
        auto rep = cymbalBank.loadUserSamplesFromFolder(sampleDir);
        if (rep.crashLoaded > 0 || rep.rideLoaded > 0)
            cymbalBank.setUseUserSamples(true);
    }
}

Volt10AudioProcessor::~Volt10AudioProcessor()
{
    clockEngine.getLinkBridge().setEnabled(false);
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

    params.hostSync       = g(hostSync);
    params.bpm            = g(bpm);
    params.swing          = g(swing);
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
    sequencerEngine.reset();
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
    sequencerState.clearAllPlayheads();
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

    const bool hostSyncOn  = loadF(params.hostSync, 1.0f) >= 0.5f;
    const double internalBpm = static_cast<double>(loadF(params.bpm, 120.0f));
    const float globalSwing = loadF(params.swing, 0.0f);

    // -------------------------------------------------------------------------
    // 2. Collect Sample-Accurate Triggers: Incoming MIDI (36..45) + GridSequencer
    // -------------------------------------------------------------------------
    size_t numEvents = 0;
    midiOutScratch.clear();

    for (const auto meta : midiMessages)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn())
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

    const auto clk = clockEngine.advanceBlock(hostSyncOn, internalBpm, getPlayHead(), numSamples);

    sequencerEngine.processBlock(
        sequencerState,
        clk.startPpq,
        clk.endPpq,
        numSamples,
        clk.isPlaying,
        clk.jumped,
        globalSwing,
        [&](const seq::TriggerEvent& ev) noexcept
        {
            if (numEvents < kMaxBlockEvents)
                blockEvents[numEvents++] = ev;

            if (ev.voiceIndex >= 0 && ev.voiceIndex < kNumVoices)
            {
                const int note = kVoiceMidiNotes[static_cast<size_t>(ev.voiceIndex)];
                const uint8_t vel = static_cast<uint8_t>(std::clamp(std::lround(ev.velocity * 127.0f), 1L, 127L));
                midiOutScratch.addEvent(juce::MidiMessage::noteOn(1, note, vel), ev.sampleOffset);
            }
        });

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
    // 3. Resolve Output Bus Pointers (Main Stereo Master + up to 10 Mono Outs)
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
    // 4. Sample-Accurate DSP Render Loop (All 10 Voices + Master untouched)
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

        sumL *= 0.65f;
        sumR *= 0.65f;
        masterSection.processStereoSample(pMst, sumL, sumR);

        if (masterL != nullptr) masterL[i] = sumL;
        if (masterR != nullptr) masterR[i] = sumR;
    }

    midiMessages.swapWith(midiOutScratch);
}

// =============================================================================
// Global Transport & Sync Controls
// =============================================================================

void Volt10AudioProcessor::pressPlayStop()
{
    clockEngine.pressPlayStop();
    if (!clockEngine.isPlaying())
        sequencerState.requestReset();
}

void Volt10AudioProcessor::setPlaying(bool playing)
{
    clockEngine.setPlaying(playing);
    if (!playing)
        sequencerState.requestReset();
}

void Volt10AudioProcessor::setAbletonLinkEnabled(bool enabled)
{
    clockEngine.getLinkBridge().setEnabled(enabled);
    if (enabled)
        clockEngine.getLinkBridge().setTempo(static_cast<double>(getBpmValue()));
}

void Volt10AudioProcessor::setHostSyncEnabled(bool enabled)
{
    if (auto* p = apvts.getParameter(ParamIDs::hostSync))
        p->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
}

bool Volt10AudioProcessor::isHostSyncEnabled() const noexcept
{
    return params.hostSync ? (params.hostSync->load(std::memory_order_relaxed) >= 0.5f) : true;
}

void Volt10AudioProcessor::setBpmValue(float newBpm)
{
    const float clamped = std::clamp(newBpm, 30.0f, 300.0f);
    if (auto* p = apvts.getParameter(ParamIDs::bpm))
        p->setValueNotifyingHost(p->convertTo0to1(clamped));
    if (clockEngine.getLinkBridge().isEnabled())
        clockEngine.getLinkBridge().setTempo(static_cast<double>(clamped));
}

float Volt10AudioProcessor::getBpmValue() const noexcept
{
    return params.bpm ? params.bpm->load(std::memory_order_relaxed) : 120.0f;
}

void Volt10AudioProcessor::setSwingValue(float newSwingPct)
{
    const float clamped = std::clamp(newSwingPct, 0.0f, 75.0f);
    if (auto* p = apvts.getParameter(ParamIDs::swing))
        p->setValueNotifyingHost(p->convertTo0to1(clamped));
}

float Volt10AudioProcessor::getSwingValue() const noexcept
{
    return params.swing ? params.swing->load(std::memory_order_relaxed) : 0.0f;
}

// =============================================================================
// User Samples & Preset Management
// =============================================================================

dsp::CymbalSampleBank::LoadReport Volt10AudioProcessor::loadUserCymbalSamples(const juce::File& rootDir)
{
    auto rep = cymbalBank.loadUserSamplesFromFolder(rootDir);
    cymbalBank.setUseUserSamples(rep.crashLoaded > 0 || rep.rideLoaded > 0);
    return rep;
}

bool Volt10AudioProcessor::saveCurrentPreset()
{
    auto name = presetManager.getCurrentPresetName();
    if (name.isEmpty())
        name = "User Preset";
    return presetManager.savePreset(name, apvts, sequencerState);
}

bool Volt10AudioProcessor::savePresetAs(const juce::String& name)
{
    return presetManager.savePreset(name, apvts, sequencerState);
}

bool Volt10AudioProcessor::loadPresetByName(const juce::String& name)
{
    const bool ok = presetManager.loadPreset(name, apvts, sequencerState);
    if (ok && clockEngine.getLinkBridge().isEnabled())
        clockEngine.getLinkBridge().setTempo(static_cast<double>(getBpmValue()));
    return ok;
}

bool Volt10AudioProcessor::deletePresetByName(const juce::String& name)
{
    return presetManager.deletePreset(name);
}

// =============================================================================
// Editor & DAW Full State Persistence
// =============================================================================

juce::AudioProcessorEditor* Volt10AudioProcessor::createEditor()
{
    return new Volt10AudioProcessorEditor(*this);
}

void Volt10AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::XmlElement root("MFDM_BUNDLE");
    root.setAttribute("presetName", presetManager.getCurrentPresetName());
    root.setAttribute("hostSync", isHostSyncEnabled());

    auto* jsonElem = root.createNewChildElement("FULL_STATE_JSON");
    jsonElem->addTextElement(presets::PresetManager::serializeFullStateToJson(
        apvts, sequencerState, presetManager.getCurrentPresetName()));

    copyXmlToBinary(root, destData);
}

void Volt10AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml)
        return;

    if (xml->hasTagName("MFDM_BUNDLE"))
    {
        if (xml->hasAttribute("hostSync"))
            setHostSyncEnabled(xml->getBoolAttribute("hostSync", true));

        if (auto* jsonElem = xml->getChildByName("FULL_STATE_JSON"))
        {
            juce::String loadedName;
            if (presets::PresetManager::deserializeFullStateFromJson(
                    jsonElem->getAllSubText(), apvts, sequencerState, &loadedName))
            {
                if (loadedName.isNotEmpty())
                    presetManager.setCurrentPresetName(loadedName);
                else if (xml->hasAttribute("presetName"))
                    presetManager.setCurrentPresetName(xml->getStringAttribute("presetName"));
            }
        }
    }
}

} // namespace volt10

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new volt10::Volt10AudioProcessor();
}
