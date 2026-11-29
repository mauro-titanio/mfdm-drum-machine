#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include "Parameters.h"
#include "dsp/BassDrum1Voice.h"
#include "dsp/BassDrum2Voice.h"
#include "dsp/MachineVoice.h"
#include "dsp/SnareVoice.h"
#include "dsp/ClapVoice.h"
#include "dsp/RimshotVoice.h"
#include "dsp/HiHatsVoice.h"
#include "dsp/CymbalSampleBank.h"
#include "dsp/CymbalsVoice.h"
#include "dsp/MasterSection.h"
#include "sequencer/GridSequencerEngine.h"
#include "presets/PresetManager.h"
#include "sync/ClockEngine.h"

#include <array>
#include <atomic>
#include <memory>

namespace volt10
{

class Volt10AudioProcessor : public juce::AudioProcessor
{
public:
    Volt10AudioProcessor();
    ~Volt10AudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MFDM - Drum Machine"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Init"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Core Accessors
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    seq::GridSequencerState& getSequencerState() noexcept { return sequencerState; }
    const seq::GridSequencerState& getSequencerState() const noexcept { return sequencerState; }
    presets::PresetManager& getPresetManager() noexcept { return presetManager; }

    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }

    // Global Transport & Sync API (RT-safe via atomics)
    void pressPlayStop();
    void setPlaying(bool playing);
    void resetAllTrackPlayheads() noexcept { sequencerState.requestReset(); }
    bool isTransportPlaying() const noexcept { return clockEngine.isPlaying(); }

    void setAbletonLinkEnabled(bool enabled);
    bool isAbletonLinkEnabled() const noexcept { return clockEngine.getLinkBridge().isEnabled(); }
    std::size_t getLinkPeerCount() const noexcept { return clockEngine.getLinkBridge().getNumPeers(); }

    void setHostSyncEnabled(bool enabled);
    bool isHostSyncEnabled() const noexcept;
    bool isHostLocked() const noexcept { return clockEngine.isHostLocked(); }

    void setBpmValue(float newBpm);
    float getBpmValue() const noexcept;
    float getEffectiveBpm() const noexcept { return static_cast<float>(clockEngine.getEffectiveBpm()); }

    void setSwingValue(float newSwingPct);
    float getSwingValue() const noexcept;

    // Master Telemetry
    float getMasterGainReductionDb() const noexcept { return masterSection.getGainReductionDb(); }

    // User Cymbal Samples
    dsp::CymbalSampleBank::LoadReport loadUserCymbalSamples(const juce::File& rootDir);

    // Preset Helpers
    bool saveCurrentPreset();
    bool savePresetAs(const juce::String& name);
    bool loadPresetByName(const juce::String& name);
    bool deletePresetByName(const juce::String& name);

private:
    static BusesProperties createBusProperties();
    void cacheParameterPointers();
    void triggerVoiceInternal(int voiceIdx, float velocity, bool accented, int hhMode) noexcept;

    juce::AudioProcessorValueTreeState apvts;

    // Cached raw atomic parameter pointers (zero lookup overhead in processBlock)
    struct CachedParams
    {
        std::atomic<float>* bd1Pitch = nullptr;
        std::atomic<float>* bd1Decay = nullptr;
        std::atomic<float>* bd1PitchDecay = nullptr;
        std::atomic<float>* bd1SubLevel = nullptr;
        std::atomic<float>* bd1DecAmt = nullptr;
        std::atomic<float>* bd1Wave = nullptr;
        std::atomic<float>* bd1ClickLevel = nullptr;
        std::atomic<float>* bd1Level = nullptr;

        std::atomic<float>* bd2Pitch = nullptr;
        std::atomic<float>* bd2Decay = nullptr;
        std::atomic<float>* bd2Tone = nullptr;
        std::atomic<float>* bd2Level = nullptr;

        std::atomic<float>* macMembrPitch = nullptr;
        std::atomic<float>* macDetune = nullptr;
        std::atomic<float>* macNoisePitch = nullptr;
        std::atomic<float>* macMembr1Lvl = nullptr;
        std::atomic<float>* macMembr2Lvl = nullptr;
        std::atomic<float>* macNoiseDecay = nullptr;
        std::atomic<float>* macPitchDecay = nullptr;
        std::atomic<float>* macMembrDecay = nullptr;
        std::atomic<float>* macNoiseLevel = nullptr;
        std::atomic<float>* macDecAmt = nullptr;
        std::atomic<float>* macClickLevel = nullptr;
        std::atomic<float>* macLevel = nullptr;

        std::atomic<float>* snrShellPitch = nullptr;
        std::atomic<float>* snrCutoff = nullptr;
        std::atomic<float>* snrDecay = nullptr;
        std::atomic<float>* snrTone = nullptr;
        std::atomic<float>* snrFilterMode = nullptr;
        std::atomic<float>* snrResonance = nullptr;
        std::atomic<float>* snrShellSnappy = nullptr;
        std::atomic<float>* snrLevel = nullptr;

        std::atomic<float>* clpPitch = nullptr;
        std::atomic<float>* clpSustain = nullptr;
        std::atomic<float>* clpReverbDecay = nullptr;
        std::atomic<float>* clpCutoff = nullptr;
        std::atomic<float>* clpReverbMode = nullptr;
        std::atomic<float>* clpFilterOn = nullptr;
        std::atomic<float>* clpLevel = nullptr;

        std::atomic<float>* rimPitch = nullptr;
        std::atomic<float>* rimModDecay = nullptr;
        std::atomic<float>* rimCutoff = nullptr;
        std::atomic<float>* rimFilterMod = nullptr;
        std::atomic<float>* rimFilterMode = nullptr;
        std::atomic<float>* rimMode = nullptr;
        std::atomic<float>* rimResonance = nullptr;
        std::atomic<float>* rimLevel = nullptr;

        std::atomic<float>* hhDecay = nullptr;
        std::atomic<float>* hhCutoff = nullptr;
        std::atomic<float>* hhMode = nullptr;
        std::atomic<float>* hhFilterOn = nullptr;
        std::atomic<float>* hhOhLevel = nullptr;
        std::atomic<float>* hhChLevel = nullptr;

        std::atomic<float>* cymCrashPitch = nullptr;
        std::atomic<float>* cymRidePitch = nullptr;
        std::atomic<float>* cymCrashDecay = nullptr;
        std::atomic<float>* cymRideDecay = nullptr;
        std::atomic<float>* cymSelect = nullptr;
        std::atomic<float>* cymRideLoop = nullptr;
        std::atomic<float>* cymCrashLevel = nullptr;
        std::atomic<float>* cymRideLevel = nullptr;

        std::atomic<float>* mstCompGain = nullptr;
        std::atomic<float>* mstCompBlend = nullptr;
        std::atomic<float>* mstCompThresh = nullptr;
        std::atomic<float>* mstCompRatio = nullptr;
        std::atomic<float>* mstCompResp = nullptr;
        std::atomic<float>* mstDrive = nullptr;
        std::atomic<float>* mstDriveBlend = nullptr;
        std::atomic<float>* mstVolume = nullptr;

        std::atomic<float>* hostSync = nullptr;
        std::atomic<float>* bpm = nullptr;
        std::atomic<float>* swing = nullptr;
    } params;

    // 10 DSP Voices + Master Section (untouched synthesis core)
    dsp::BassDrum1Voice bd1Voice;
    dsp::BassDrum2Voice bd2Voice;
    dsp::MachineVoice   machineVoice;
    dsp::SnareVoice     snareVoice;
    dsp::ClapVoice      clapVoice;
    dsp::RimshotVoice   rimshotVoice;
    dsp::HiHatsVoice    hiHatsVoice;
    dsp::CymbalSampleBank cymbalBank;
    dsp::CymbalsVoice   cymbalsVoice;
    dsp::MasterSection  masterSection;

    std::array<float, kNumVoices> panL{};
    std::array<float, kNumVoices> panR{};

    // Lock-free Sequencer, Clock, and Preset Manager
    seq::GridSequencerState sequencerState;
    seq::GridSequencerEngine sequencerEngine;
    sync::ClockEngine clockEngine;
    presets::PresetManager presetManager;

    // Pre-allocated RT scratch storage (zero heap allocs in processBlock)
    static constexpr size_t kMaxBlockEvents = 256;
    std::array<seq::TriggerEvent, kMaxBlockEvents> blockEvents{};
    juce::MidiBuffer midiOutScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Volt10AudioProcessor)
};

} // namespace volt10
