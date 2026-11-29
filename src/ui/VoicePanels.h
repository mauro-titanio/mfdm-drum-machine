#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "CustomControls.h"
#include "../Parameters.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace volt10::ui
{

class VoiceModulePanel : public juce::Component
{
public:
    VoiceModulePanel(const juce::String& titleText, int numColumns, int voiceIdx = -1, bool alternateTint = false);

    void setCell(int col, int row, std::unique_ptr<juce::Component> comp);
    void setSelected(bool sel) { if (selected != sel) { selected = sel; repaint(); } }

    std::function<void(int voiceIdx)> onHeaderClicked;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    struct CellEntry
    {
        int col = 0;
        int row = 0;
        std::unique_ptr<juce::Component> comp;
    };

    juce::String title;
    int cols = 2;
    int voiceIndex = -1;
    bool altBackground = false;
    bool selected = false;
    std::vector<CellEntry> cells;
};

class VoicePanels : public juce::Component
{
public:
    explicit VoicePanels(juce::AudioProcessorValueTreeState& apvts,
                         std::function<void(const juce::String&)> onParamPreview,
                         std::function<void(int voiceIdx)> onVoiceSelected);

    void setMasterGainReductionDb(float db);
    void setSelectedVoice(int voiceIdx);

    void resized() override;

private:
    std::array<std::unique_ptr<VoiceModulePanel>, 9> modules;
    GainReductionLed* grLed = nullptr;
};

} // namespace volt10::ui
