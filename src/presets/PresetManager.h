#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../sequencer/GridSequencerData.h"

namespace volt10::presets
{

class PresetManager
{
public:
    explicit PresetManager(juce::File customDirectory = {});

    juce::File getPresetsDirectory() const { return presetsDir; }
    void ensureFactoryPresetsExist();

    juce::StringArray listPresetNames() const;
    juce::String getCurrentPresetName() const { return currentPresetName; }
    void setCurrentPresetName(const juce::String& name) { currentPresetName = name; }

    bool savePreset(const juce::String& name,
                    juce::AudioProcessorValueTreeState& apvts,
                    const seq::GridSequencerState& seqState);

    bool loadPreset(const juce::String& name,
                    juce::AudioProcessorValueTreeState& apvts,
                    seq::GridSequencerState& seqState);

    bool deletePreset(const juce::String& name);

    // Full-state JSON serialization (APVTS synth + Master + BPM + Swing + GridSequencer)
    static juce::String serializeFullStateToJson(juce::AudioProcessorValueTreeState& apvts,
                                                 const seq::GridSequencerState& seqState,
                                                 const juce::String& presetName = {});

    static bool deserializeFullStateFromJson(const juce::String& jsonText,
                                             juce::AudioProcessorValueTreeState& apvts,
                                             seq::GridSequencerState& seqState,
                                             juce::String* outPresetName = nullptr);

    static juce::File getDefaultPresetsDirectory();

private:
    static juce::String sanitizeFileName(const juce::String& name);
    static juce::String buildFactoryPresetJson(int presetIndex);

    juce::File presetsDir;
    juce::String currentPresetName { "01 - Industrial Drive" };
};

} // namespace volt10::presets
