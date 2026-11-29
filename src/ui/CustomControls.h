#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "VoltLookAndFeel.h"
#include <functional>
#include <memory>

namespace volt10::ui
{

// =============================================================================
// VoltKnob: Compact label+knob unit bound to APVTS with live formatted readout
// =============================================================================
class VoltKnob : public juce::Component
{
public:
    VoltKnob(juce::AudioProcessorValueTreeState& apvts,
             const juce::String& paramId,
             const juce::String& labelText,
             bool silverCap = false,
             bool bipolar = false,
             bool levelHighlight = false);
    ~VoltKnob() override;

    void setOnValuePreview(std::function<void(const juce::String&)> cb) { onPreview = std::move(cb); }
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseEnter(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

private:
    juce::String formatCurrentValue() const;

    juce::String parameterId;
    juce::String label;
    bool isLevelStyle = false;
    bool isHovered = false;
    bool isDragging = false;
    juce::Rectangle<int> labelRect;

    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::function<void(const juce::String&)> onPreview;
};

// =============================================================================
// VoltToggleSwitch: Compact vertical segmented selector (2 or 3 positions)
// =============================================================================
class VoltToggleSwitch : public juce::Component
{
public:
    VoltToggleSwitch(juce::AudioProcessorValueTreeState& apvts,
                     const juce::String& paramId,
                     const juce::String& titleText,
                     juce::StringArray positionLabels,
                     std::vector<int> positionValues,
                     bool isBoolParam = false);

    void setOnValuePreview(std::function<void(const juce::String&)> cb) { onPreview = std::move(cb); }

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

private:
    int currentVisualSlot() const noexcept;
    void selectVisualSlot(int slot);
    juce::Rectangle<float> getHousingRect() const noexcept;

    juce::String title;
    juce::StringArray posLabels;
    std::vector<int> posValues;
    bool boolParam = false;
    int currentValue = 0;

    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<void(const juce::String&)> onPreview;
};

// =============================================================================
// LedDisplay3Digit: Crisp 3-character vector 14-segment alphanumeric LED display
// =============================================================================
class LedDisplay3Digit : public juce::Component
{
public:
    void setText(const juce::String& text);
    juce::String getText() const { return displayText; }
    void setAccentColour(juce::Colour c) { ledColour = c; repaint(); }

    void paint(juce::Graphics& g) override;

private:
    void drawChar14Seg(juce::Graphics& g, juce::Rectangle<float> cell, char ch, bool hasDot) const;

    juce::String displayText { "120" };
    juce::Colour ledColour { VoltTheme::accentAmber };
};

// =============================================================================
// DataEncoder: Detented endless encoder with drag, scroll wheel, and push click
// =============================================================================
class DataEncoder : public juce::Component
{
public:
    std::function<void(int delta)> onStep;
    std::function<void()> onPress;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    float visualAngle = 0.0f;
    float dragAccum = 0.0f;
    int lastDragY = 0;
    bool didDrag = false;
    bool isDown = false;
};

// =============================================================================
// FunctionButton: Square tactile performance button with primary & shift labels
// =============================================================================
class FunctionButton : public juce::Component
{
public:
    FunctionButton(const juce::String& primaryLbl,
                   const juce::String& shiftLbl = {},
                   bool isShiftButton = false);

    enum class LedState { Off, On, Blink };

    void setLedState(LedState s) { if (ledState != s) { ledState = s; repaint(); } }
    void setBlinkPhase(bool hi) { if (ledState == LedState::Blink && blinkHi != hi) { blinkHi = hi; repaint(); } }
    bool isButtonHeld() const noexcept { return held; }

    std::function<void()> onClick;
    std::function<void(bool isDown)> onHoldChanged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::String primaryLabel;
    juce::String shiftLabel;
    bool shiftStyle = false;
    LedState ledState = LedState::Off;
    bool blinkHi = true;
    bool held = false;
};

// =============================================================================
// StepKeyButton: Tactile step key (1..16) with dual-intensity LED & voice label
// =============================================================================
class StepKeyButton : public juce::Component
{
public:
    StepKeyButton(int stepNum1To16, const juce::String& bottomLbl);

    enum class LedLevel { Off, Dim, Bright, Playhead };

    void setLedLevel(LedLevel lv) { if (ledLevel != lv) { ledLevel = lv; repaint(); } }
    void setPlayheadActive(bool active) { if (playhead != active) { playhead = active; repaint(); } }
    void setSelectedTrackHighlight(bool sel) { if (selectedTrack != sel) { selectedTrack = sel; repaint(); } }
    bool isKeyHeld() const noexcept { return held; }

    std::function<void()> onPress;
    std::function<void()> onRelease;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    int stepNumber = 1;
    juce::String bottomLabel;
    LedLevel ledLevel = LedLevel::Off;
    bool playhead = false;
    bool selectedTrack = false;
    bool held = false;
};

// =============================================================================
// TransportKeyButton: START / STOP / REC mechanical transport button
// =============================================================================
class TransportKeyButton : public juce::Component
{
public:
    TransportKeyButton(const juce::String& labelText, juce::Colour activeLedColour);

    void setActive(bool a) { if (active != a) { active = a; repaint(); } }
    std::function<void()> onClick;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::String label;
    juce::Colour ledCol;
    bool active = false;
    bool down = false;
};

// =============================================================================
// GainReductionLed: Master compressor gain reduction visual indicator
// =============================================================================
class GainReductionLed : public juce::Component
{
public:
    void setGainReductionDb(float db);
    void paint(juce::Graphics& g) override;

private:
    float intensity = 0.0f;
};

// =============================================================================
// DraggableValuePill: Compact dark industrial numeric control (BPM, SWING, STEPS)
// =============================================================================
class DraggableValuePill : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    DraggableValuePill(const juce::String& labelText,
                       double minVal,
                       double maxVal,
                       double stepVal,
                       double defaultVal,
                       const juce::String& suffixText = {},
                       int decimalPlaces = 0,
                       bool showStepButtons = false);

    void setValue(double newVal, bool notify = false);
    double getValue() const noexcept { return value; }
    void setHighlight(bool hi) { if (highlighted != hi) { highlighted = hi; repaint(); } }

    std::function<void(double)> onValueChanged;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    static constexpr int kStepButtonZoneW = 22;

    juce::String label;
    juce::String suffix;
    double minValue = 0.0;
    double maxValue = 100.0;
    double stepSize = 1.0;
    double defaultValue = 0.0;
    double value = 0.0;
    int decimals = 0;
    bool stepButtons = false;
    bool highlighted = false;

    double dragStartValue = 0.0;
    int dragStartY = 0;
    bool isDraggingNumber = false;
    int pressedStepSide = 0; // -1 left (-), +1 right (+), 0 none
};

} // namespace volt10::ui
