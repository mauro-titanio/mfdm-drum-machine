#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "CustomControls.h"
#include "../sequencer/GridSequencerData.h"
#include <array>
#include <memory>

namespace volt10::ui
{

enum class GridEditMode
{
    Trigger = 0,
    Velocity,
    Accent,
    Probability,
    Ratchet
};

// High-performance Retina vector canvas rendering all 10 tracks x 32 steps + live playheads
class DrumGridCanvas : public juce::Component
{
public:
    explicit DrumGridCanvas(seq::GridSequencerState& stateRef);

    void setEditMode(GridEditMode m) noexcept { editMode = m; repaint(); }
    GridEditMode getEditMode() const noexcept { return editMode; }

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    bool hitTestCell(juce::Point<int> pt, int& outRow, int& outCol) const noexcept;
    juce::Rectangle<float> getCellRect(int row, int col) const noexcept;
    float verticalLevelInCell(int row, int yPx) const noexcept;

    seq::GridSequencerState& state;
    GridEditMode editMode = GridEditMode::Trigger;

    int dragRow = -1;
    int dragCol = -1;
    int dragStartY = 0;
    uint8_t dragStartProb = 100;
    uint8_t dragStartRatchet = 1;
    float   dragStartVel = 0.80f;
    bool paintTargetActive = true;
    bool paintTargetAccent = true;
    bool draggingVerticalValue = false;
};

// Complete Page 2 (SEQUENCER): Sub-toolbar + 10 Track Rows (Controls + 32-Step Polyrhythmic Grid)
class DrumGridPanel : public juce::Component
{
public:
    explicit DrumGridPanel(seq::GridSequencerState& stateRef);

    void refreshFromState();

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct TrackRowControls
    {
        juce::TextButton btnName;
        juce::TextButton btnMute  { "M" };
        juce::TextButton btnSolo  { "S" };
        std::unique_ptr<DraggableValuePill> stepsPill;
        juce::TextButton btnClear { "X" };
        int auditionFlashTicks = 0;
    };

    void setEditMode(GridEditMode m);
    juce::String getModeHelpText() const;

    seq::GridSequencerState& state;
    GridEditMode currentMode = GridEditMode::Trigger;

    // Sub-toolbar: 5 functional edit modes + Randomize + Clear All
    juce::TextButton btnModeTrig    { "TRIG" };
    juce::TextButton btnModeVel     { "VEL" };
    juce::TextButton btnModeAccent  { "ACCENT" };
    juce::TextButton btnModeProb    { "PROB" };
    juce::TextButton btnModeRatchet { "RATCHET" };
    juce::TextButton btnRandomize   { "RANDOMIZE" };
    juce::TextButton btnClearAll    { "CLEAR ALL" };

    std::array<TrackRowControls, kNumVoices> rows;
    DrumGridCanvas gridCanvas;

    uint32_t randomSeedCounter = 0x13572468u;
    static constexpr int kLeftControlsWidth = 252;
    static constexpr int kSubBarHeight      = 36;
    static constexpr int kRulerHeight       = 22;
};

} // namespace volt10::ui
