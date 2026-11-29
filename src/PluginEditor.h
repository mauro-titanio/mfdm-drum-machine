#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "ui/VoltLookAndFeel.h"
#include "ui/TopBarComponent.h"
#include "ui/VoicePanels.h"
#include "ui/DrumGridPanel.h"
#include <memory>

namespace volt10
{

class Volt10AudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit Volt10AudioProcessorEditor(Volt10AudioProcessor& p);
    ~Volt10AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void wireTopBar();
    void showPage(int pageIndex);
    void refreshPresetCombo();
    void promptSavePresetAs();
    void timerCallback() override;

    Volt10AudioProcessor& processorRef;
    ui::VoltLookAndFeel lookAndFeel;

    std::unique_ptr<ui::TopBarComponent> topBar;
    std::unique_ptr<ui::VoicePanels> voicePanels;      // Page 1: SYNTH
    std::unique_ptr<ui::DrumGridPanel> drumGridPanel;  // Page 2: SEQUENCER

    int activePage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Volt10AudioProcessorEditor)
};

} // namespace volt10
