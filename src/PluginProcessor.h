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
#include "sequencer/SequencerEngine.h"
#include "sequencer/PatternStorage.h"
#include "sync/ClockEngine.h"

#include <array>
#include <atomic>
#include <memory>

namespace volt10
{

class Volt10AudioProcessor : public juce::AudioProcessor,
                             private juce::Timer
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

    const juce::String getName() const override { return "VOLT-10"; }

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

    // Accessors
    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }

    // Sync & Transport API (message thread)
    void pressStartPause();
    void pressStopReset();
    void setAbletonLinkEnabled(bool enabled);
    bool isAbletonLinkEnabled() const noexcept { return clockEngine.getLinkBridge().isEnabled(); }
    std::size_t getLinkPeerCount() const noexcept { return clockEngine.getLinkBridge().getNumPeers(); }
    void setSyncModeIndex(int idx);
    int getSyncModeIndex() const noexcept;
    void setBpmValue(float newBpm);
    float getEffectiveBpm() const noexcept { return static_cast<float>(clockEngine.getEffectiveBpm()); }
    bool isTransportPlaying() const noexcept { return clockEngine.isPlaying(); }
    bool isHostLocked() const noexcept { return clockEngine.isHostLocked(); }

    // Master Telemetry
    float getMasterGainReductionDb() const noexcept { return masterSection.getGainReductionDb(); }

    // Sequencer & Memory API (message thread)
    seq::SequencerMemory& getMemory() noexcept { return memory; }
    const seq::SequencerMemory& getMemory() const noexcept { return memory; }
    seq::PatternData& getUiWorkingPattern() noexcept { return uiWorkingPattern; }
    const seq::PatternData& getUiWorkingPattern() const noexcept { return uiWorkingPattern; }
    seq::SequencerEngine& getSequencerEngine() noexcept { return sequencer; }

    void selectBank(int bankIdx);
    void selectPattern(int patIdx, bool immediate = true);
    void saveCurrentPatternToSlot(int bankIdx, int patIdx);
    void reloadCurrentPattern();
    void clearTrack(int trackIdx);
    void clearPattern(int patIdx);

    void updateStep(int trackIdx, int stepIdx, const seq::StepData& st);
    void setTrackLength(int trackIdx, int length);
    void setMasterLength(int length);
    void setTrackScale(int trackIdx, seq::ScaleDivision scale);
    void setTrackDirection(int trackIdx, seq::PlayDirection dir);
    void setTrackShuffle(int trackIdx, int shuffle0To15);
    void resetAllTracks();
    void resetSingleTrack(int trackIdx);

    void setMuteMask(uint16_t mask);
    uint16_t getMuteMask() const noexcept { return uiMuteMask; }
    void setSoloMask(uint16_t mask);
    uint16_t getSoloMask() const noexcept { return uiSoloMask; }
    void setRollState(uint16_t mask, seq::RollRate rate);

    void triggerVoiceManual(int voiceIdx, bool accented, bool recordIfTap);

    // Song Mode API
    void setSongModeEnabled(bool enabled, int songIdx);
    bool isSongModeEnabled() const noexcept { return uiSongModeEnabled; }
    void saveSong(int songIdx, const seq::SongData& song);
    void clearSong(int songIdx);

    // Config, Samples & Backup API
    void applyConfig(const seq::SequencerConfig& cfg);
    dsp::CymbalSampleBank::LoadReport loadUserCymbalSamples(const juce::File& rootDir);
    bool saveBackupFile(const juce::File& file);
    bool loadBackupFile(const juce::File& file);
    void factoryResetMemory();

    // Standalone CoreMIDI Out device helper
    void openStandaloneMidiOutput(const juce::String& deviceId);
    juce::String getActiveStandaloneMidiOutputId() const { return activeMidiOutId; }

private:
    static BusesProperties createBusProperties();
    void cacheParameterPointers();
    void pushBankAndWorkingToAudio();
    void pushStepCommand(int trackIdx, int stepIdx, const seq::StepData& st);
    void triggerVoiceInternal(int voiceIdx, float velocity, bool accented, int hhMode) noexcept;
    void enqueueStandaloneMidiOut(const juce::MidiMessage& msg) noexcept;
    void timerCallback() override;

    juce::AudioProcessorValueTreeState apvts;

    // Cached atomic parameter pointers (zero lookup overhead in processBlock)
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

        std::atomic<float>* syncMode = nullptr;
        std::atomic<float>* bpm = nullptr;
    } params;

    // DSP voices & master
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

    // Sequencer & Sync
    seq::SequencerMemory memory{};
    seq::PatternData uiWorkingPattern{};
    seq::SequencerEngine sequencer;
    sync::ClockEngine clockEngine;

    uint16_t uiMuteMask = 0;
    uint16_t uiSoloMask = 0;
    bool uiSongModeEnabled = false;

    // Atomic MIDI config mirrors for RT audio thread
    std::atomic<uint8_t> rtMidiInChannel{ 1 };
    std::atomic<uint8_t> rtMidiOutChannel{ 2 };
    std::atomic<uint8_t> rtMidiClockOutMode{ 1 };

    // Pre-allocated RT scratch storage (zero heap allocs in processBlock)
    static constexpr size_t kMaxBlockEvents = 256;
    std::array<seq::TriggerEvent, kMaxBlockEvents> blockEvents{};
    juce::MidiBuffer midiOutScratch;

    // Lock-free SPSC ring buffer for Standalone CoreMIDI Out
    struct RawMidiMsg
    {
        uint8_t data[3]{ 0, 0, 0 };
        uint8_t size = 0;
    };
    static constexpr size_t kMidiOutFifoSize = 512;
    std::array<RawMidiMsg, kMidiOutFifoSize> standaloneMidiFifo{};
    std::atomic<uint32_t> midiFifoWrite{ 0 };
    std::atomic<uint32_t> midiFifoRead{ 0 };
    std::unique_ptr<juce::MidiOutput> standaloneMidiOut;
    juce::String activeMidiOutId;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Volt10AudioProcessor)
};

} // namespace volt10
