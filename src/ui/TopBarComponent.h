#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "CustomControls.h"
#include "../Parameters.h"
#include <functional>
#include <memory>

namespace volt10::ui
{

class TopBarComponent : public juce::Component
{
public:
    TopBarComponent(juce::AudioProcessorValueTreeState& apvts, bool isStandaloneApp);

    // Callbacks wired by PluginEditor
    std::function<void(int pageIndex)> onPageSelected; // 0 = SYNTH, 1 = SEQUENCER
    std::function<void()> onPlayStopClicked;
    std::function<void()> onResetClicked;
    std::function<void(float bpm)> onBpmChanged;
    std::function<void(float swingPct)> onSwingChanged;
    std::function<void()> onSyncButtonClicked;
    std::function<void(const juce::String& name)> onPresetSelected;
    std::function<void()> onSaveClicked;
    std::function<void()> onSaveAsClicked;
    std::function<void()> onDeleteClicked;

    void setActivePage(int pageIndex);
    void updateTransportVisuals(bool isPlaying,
                                float effectiveBpm,
                                float swingPct,
                                bool linkEnabled,
                                std::size_t linkPeers,
                                bool hostSyncEnabled,
                                bool hostLocked);

    void refreshPresetList(const juce::StringArray& names, const juce::String& currentName);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    bool standaloneMode = false;
    int activePage = 0;
    bool playingState = false;

    // View tabs
    juce::TextButton btnTabSynth     { "SYNTH" };
    juce::TextButton btnTabSequencer { "SEQUENCER" };

    // Global transport
    juce::TextButton btnPlayStop { "PLAY" };
    juce::TextButton btnReset    { "RESET" };
    DraggableValuePill bpmPill   { "BPM", 30.0, 300.0, 0.5, 120.0, {}, 1, false };
    DraggableValuePill swingPill { "SWING", 0.0, 75.0, 1.0, 0.0, "%", 0, false };
    std::unique_ptr<VoltKnob> masterVolKnob;

    // Sync (LINK + peers in Standalone; HOST SYNC / INT in VST3/AU)
    juce::TextButton btnSync { "LINK" };

    // Preset Manager
    juce::ComboBox presetCombo;
    juce::TextButton btnSave   { "SAVE" };
    juce::TextButton btnSaveAs { "SAVE AS" };
    juce::TextButton btnDelete { "DEL" };

    bool suppressComboCallback = false;
};

} // namespace volt10::ui
