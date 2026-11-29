#include "CustomControls.h"
#include <cmath>
#include <cctype>

namespace volt10::ui
{

// =============================================================================
// VoltKnob
// =============================================================================
VoltKnob::VoltKnob(juce::AudioProcessorValueTreeState& apvts,
                   const juce::String& paramId,
                   const juce::String& labelText,
                   bool silverCap,
                   bool bipolar)
    : label(labelText)
{
    slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set("silverCap", silverCap);
    slider.getProperties().set("bipolar", bipolar);
    slider.setVelocityBasedMode(false);

    if (auto* p = apvts.getParameter(paramId))
        slider.setDoubleClickReturnValue(true, static_cast<double>(p->convertFrom0to1(p->getDefaultValue())));

    slider.onValueChange = [this]()
    {
        if (onPreview)
        {
            const double val = slider.getValue();
            if (slider.getMaximum() > 1.5)
                onPreview(juce::String(static_cast<int>(std::lround(val))));
            else if (slider.getMinimum() < -0.5)
                onPreview(juce::String(static_cast<int>(std::lround(val * 99.0))));
            else
                onPreview(juce::String(static_cast<int>(std::lround(val * 99.0))));
        }
    };

    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);
}

void VoltKnob::paint(juce::Graphics& g)
{
    auto lblArea = getLocalBounds().removeFromTop(14);
    g.setColour(VoltTheme::textSecondary);
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.drawFittedText(label, lblArea, juce::Justification::centred, 1);
}

void VoltKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop(13);
    slider.setBounds(r);
}

// =============================================================================
// VoltToggleSwitch
// =============================================================================
VoltToggleSwitch::VoltToggleSwitch(juce::AudioProcessorValueTreeState& apvts,
                                   const juce::String& paramId,
                                   const juce::String& titleText,
                                   juce::StringArray positionLabels,
                                   std::vector<int> positionValues,
                                   bool isBoolParam)
    : title(titleText),
      posLabels(std::move(positionLabels)),
      posValues(std::move(positionValues)),
      boolParam(isBoolParam)
{
    if (auto* param = apvts.getParameter(paramId))
    {
        attachment = std::make_unique<juce::ParameterAttachment>(
            *param,
            [this](float newVal)
            {
                currentValue = boolParam ? (newVal >= 0.5f ? 1 : 0) : static_cast<int>(std::lround(newVal));
                repaint();
            },
            nullptr);
        attachment->sendInitialUpdate();
    }
}

int VoltToggleSwitch::currentVisualSlot() const noexcept
{
    for (size_t i = 0; i < posValues.size(); ++i)
        if (posValues[i] == currentValue)
            return static_cast<int>(i);
    return 0;
}

void VoltToggleSwitch::selectVisualSlot(int slot)
{
    if (posValues.empty() || !attachment)
        return;

    const int safeSlot = std::clamp(slot, 0, static_cast<int>(posValues.size()) - 1);
    const int val = posValues[static_cast<size_t>(safeSlot)];
    attachment->setValueAsCompleteGesture(static_cast<float>(val));
    if (onPreview && safeSlot < posLabels.size())
        onPreview(posLabels[safeSlot]);
}

void VoltToggleSwitch::mouseDown(const juce::MouseEvent& e)
{
    const int numSlots = static_cast<int>(posValues.size());
    if (numSlots <= 1)
        return;

    // Cycle cleanly on click, or jump top/bottom for intuitive control
    const int cur = currentVisualSlot();
    if (numSlots == 2)
    {
        selectVisualSlot(cur == 0 ? 1 : 0);
    }
    else
    {
        const float relY = static_cast<float>(e.y - 14) / std::max(1.0f, static_cast<float>(getHeight() - 14));
        if (relY < 0.34f)      selectVisualSlot(0);
        else if (relY > 0.66f) selectVisualSlot(2);
        else                   selectVisualSlot((cur + 1) % 3);
    }
}

void VoltToggleSwitch::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    auto titleArea = b.removeFromTop(14);
    g.setColour(VoltTheme::textSecondary);
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.drawFittedText(title, titleArea, juce::Justification::centred, 1);

    const int numSlots = static_cast<int>(posLabels.size());
    const int activeSlot = currentVisualSlot();

    auto topLblArea = b.removeFromTop(11);
    auto botLblArea = b.removeFromBottom(11);

    g.setFont(juce::FontOptions(7.8f, juce::Font::bold));
    if (numSlots >= 1)
    {
        g.setColour(activeSlot == 0 ? VoltTheme::accentAmber : VoltTheme::textMuted);
        g.drawFittedText(posLabels[0], topLblArea, juce::Justification::centred, 1);
    }
    if (numSlots >= 2)
    {
        const int botIdx = (numSlots == 3) ? 2 : 1;
        g.setColour(activeSlot == botIdx ? VoltTheme::accentAmber : VoltTheme::textMuted);
        g.drawFittedText(posLabels[botIdx], botLblArea, juce::Justification::centred, 1);
    }

    const float cx = static_cast<float>(b.getCentreX());
    const float cy = static_cast<float>(b.getCentreY());
    const float nutR = static_cast<float>(std::min(b.getWidth(), b.getHeight())) * 0.36f;

    if (numSlots == 3)
    {
        auto midArea = juce::Rectangle<int>(static_cast<int>(cx + nutR + 2.0f),
                                            static_cast<int>(cy - 6.0f),
                                            std::max(16, b.getRight() - static_cast<int>(cx + nutR + 2.0f)), 12);
        g.setColour(activeSlot == 1 ? VoltTheme::accentAmber : VoltTheme::textMuted);
        g.drawFittedText(posLabels[1], midArea, juce::Justification::centredLeft, 1);
    }

    // Metallic hex nut collar
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(cx - nutR, cy - nutR + 1.0f, nutR * 2.0f, nutR * 2.0f);

    juce::ColourGradient collarGrad(VoltTheme::knobSilverCap, cx - nutR * 0.4f, cy - nutR * 0.5f,
                                    VoltTheme::panelDarkBg, cx + nutR * 0.5f, cy + nutR * 0.6f, false);
    g.setGradientFill(collarGrad);
    g.fillEllipse(cx - nutR * 0.92f, cy - nutR * 0.92f, nutR * 1.84f, nutR * 1.84f);

    g.setColour(VoltTheme::chassisBg);
    g.fillEllipse(cx - nutR * 0.52f, cy - nutR * 0.52f, nutR * 1.04f, nutR * 1.04f);

    // Metallic toggle bat lever
    float offsetY = 0.0f;
    if (numSlots == 2)
        offsetY = (activeSlot == 0) ? -nutR * 0.72f : nutR * 0.72f;
    else if (numSlots == 3)
        offsetY = (activeSlot == 0) ? -nutR * 0.78f : (activeSlot == 2 ? nutR * 0.78f : 0.0f);

    const float tipR = nutR * 0.42f;
    g.setColour(VoltTheme::knobSilverRing);
    g.drawLine(cx, cy, cx, cy + offsetY, nutR * 0.42f);

    juce::ColourGradient tipGrad(juce::Colours::white, cx - tipR * 0.3f, cy + offsetY - tipR * 0.3f,
                                 VoltTheme::knobSilverRing.darker(0.3f), cx + tipR * 0.4f, cy + offsetY + tipR * 0.5f, false);
    g.setGradientFill(tipGrad);
    g.fillEllipse(cx - tipR, cy + offsetY - tipR, tipR * 2.0f, tipR * 2.0f);
}

// =============================================================================
// LedDisplay3Digit (14-segment vector alphanumeric display)
// =============================================================================
void LedDisplay3Digit::setText(const juce::String& text)
{
    if (displayText != text)
    {
        displayText = text;
        repaint();
    }
}

void LedDisplay3Digit::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(juce::Colour(0xFF0A0B0E));
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(VoltTheme::dividerLine);
    g.drawRoundedRectangle(b.reduced(0.5f), 4.0f, 1.2f);

    // Parse up to 3 characters + optional decimal dots attached to preceding char
    char chars[3] = { ' ', ' ', ' ' };
    bool dots[3]  = { false, false, false };

    int slot = 0;
    const auto upper = displayText.toUpperCase();
    for (int i = 0; i < upper.length(); ++i)
    {
        const char ch = static_cast<char>(upper[i]);
        if (ch == '.' && slot > 0 && slot <= 3)
        {
            dots[slot - 1] = true;
        }
        else if (slot < 3)
        {
            chars[slot++] = ch;
        }
    }

    // Right-align purely numeric short strings (e.g. "95" -> " 95")
    if (slot < 3 && upper.containsOnly("0123456789."))
    {
        const int shift = 3 - slot;
        for (int i = 2; i >= 0; --i)
        {
            chars[i] = (i - shift >= 0) ? chars[i - shift] : ' ';
            dots[i]  = (i - shift >= 0) ? dots[i - shift] : false;
        }
    }

    auto inner = b.reduced(8.0f, 6.0f);
    const float cellW = inner.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        auto cell = juce::Rectangle<float>(inner.getX() + cellW * static_cast<float>(i),
                                           inner.getY(), cellW, inner.getHeight()).reduced(3.5f, 2.0f);
        drawChar14Seg(g, cell, chars[i], dots[i]);
    }
}

void LedDisplay3Digit::drawChar14Seg(juce::Graphics& g, juce::Rectangle<float> c, char ch, bool hasDot) const
{
    // 14-segment bitmask:
    //  0:A(top) 1:B(topR) 2:C(botR) 3:D(bot) 4:E(botL) 5:F(topL)
    //  6:G1(midL) 7:G2(midR) 8:H(diagTL) 9:J(topMid) 10:K(diagTR) 11:L(diagBL) 12:M(botMid) 13:N(diagBR)
    auto maskFor = [](char k) noexcept -> uint16_t
    {
        switch (k)
        {
            case '0': return 0x0C3Fu;
            case '1': return 0x0006u;
            case '2': return 0x00DBu;
            case '3': return 0x00CFu;
            case '4': return 0x00E6u;
            case '5': return 0x00EDu;
            case '6': return 0x00FDu;
            case '7': return 0x0007u;
            case '8': return 0x00FFu;
            case '9': return 0x00EFu;
            case '-': return 0x00C0u;
            case 'A': return 0x00F7u;
            case 'B': return 0x128Fu;
            case 'C': return 0x0039u;
            case 'D': return 0x120Fu;
            case 'E': return 0x00F9u;
            case 'F': return 0x0071u;
            case 'G': return 0x00BDu;
            case 'H': return 0x00F6u;
            case 'I': return 0x1209u;
            case 'J': return 0x001Eu;
            case 'K': return 0x2470u;
            case 'L': return 0x0038u;
            case 'M': return 0x0536u;
            case 'N': return 0x2136u;
            case 'O': return 0x003Fu;
            case 'P': return 0x00F3u;
            case 'Q': return 0x203Fu;
            case 'R': return 0x20F3u;
            case 'S': return 0x00EDu;
            case 'T': return 0x1201u;
            case 'U': return 0x003Eu;
            case 'V': return 0x0C30u;
            case 'W': return 0x2836u;
            case 'X': return 0x2D00u;
            case 'Y': return 0x1500u;
            case 'Z': return 0x0C09u;
            default:  return 0x0000u;
        }
    };

    const uint16_t m = maskFor(ch);
    const float x0 = c.getX(), x1 = c.getRight(), xm = c.getCentreX();
    const float y0 = c.getY(), y1 = c.getBottom(), ym = c.getCentreY();
    const float gap = 1.6f;
    const float stroke = std::max(2.0f, c.getWidth() * 0.11f);

    struct Seg { float ax, ay, bx, by; };
    const Seg segs[14] = {
        { x0 + gap, y0,       x1 - gap, y0       }, // 0 A
        { x1,       y0 + gap, x1,       ym - gap }, // 1 B
        { x1,       ym + gap, x1,       y1 - gap }, // 2 C
        { x0 + gap, y1,       x1 - gap, y1       }, // 3 D
        { x0,       ym + gap, x0,       y1 - gap }, // 4 E
        { x0,       y0 + gap, x0,       ym - gap }, // 5 F
        { x0 + gap, ym,       xm - gap, ym       }, // 6 G1
        { xm + gap, ym,       x1 - gap, ym       }, // 7 G2
        { x0 + gap, y0 + gap, xm - gap, ym - gap }, // 8 H
        { xm,       y0 + gap, xm,       ym - gap }, // 9 J
        { x1 - gap, y0 + gap, xm + gap, ym - gap }, // 10 K
        { x0 + gap, y1 - gap, xm - gap, ym + gap }, // 11 L
        { xm,       ym + gap, xm,       y1 - gap }, // 12 M
        { xm + gap, ym + gap, x1 - gap, y1 - gap }  // 13 N
    };

    for (int i = 0; i < 14; ++i)
    {
        const bool lit = (m & (1u << i)) != 0;
        g.setColour(lit ? ledColour : VoltTheme::textMuted.withAlpha(0.11f));
        g.drawLine(segs[i].ax, segs[i].ay, segs[i].bx, segs[i].by, lit ? stroke : stroke * 0.72f);
    }

    // Decimal dot
    const float dotR = stroke * 0.65f;
    g.setColour(hasDot ? ledColour : VoltTheme::textMuted.withAlpha(0.10f));
    g.fillEllipse(x1 + 1.5f, y1 - dotR * 1.4f, dotR * 1.6f, dotR * 1.6f);
}

// =============================================================================
// DataEncoder
// =============================================================================
void DataEncoder::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    auto lbl = b.removeFromTop(13);
    g.setColour(VoltTheme::textSecondary);
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.drawFittedText("DATA", lbl, juce::Justification::centred, 1);

    const float side = static_cast<float>(std::min(b.getWidth(), b.getHeight()));
    const float cx = static_cast<float>(b.getCentreX());
    const float cy = static_cast<float>(b.getCentreY());
    const float outerR = side * 0.46f;
    const float knobR  = outerR * 0.80f;

    // 24 radial encoder ticks
    for (int i = 0; i < 24; ++i)
    {
        const float a = static_cast<float>(i) * (juce::MathConstants<float>::twoPi / 24.0f);
        g.setColour(VoltTheme::textMuted.withAlpha(0.55f));
        g.drawLine(cx + std::cos(a) * (knobR + 2.0f), cy + std::sin(a) * (knobR + 2.0f),
                   cx + std::cos(a) * outerR,         cy + std::sin(a) * outerR, 1.0f);
    }

    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(cx - knobR + 1.0f, cy - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient grad(VoltTheme::knobDarkRing.brighter(isDown ? 0.0f : 0.16f), cx, cy - knobR,
                              VoltTheme::panelDarkBg, cx, cy + knobR, false);
    g.setGradientFill(grad);
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

    const float innerR = knobR * 0.74f;
    g.setColour(isDown ? VoltTheme::panelDarkBg : VoltTheme::knobDarkCap);
    g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);
    g.setColour(VoltTheme::accentAmber.withAlpha(0.65f));
    g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

    // Rotating dimple indicator
    const float dx = cx + std::cos(visualAngle) * (innerR * 0.58f);
    const float dy = cy + std::sin(visualAngle) * (innerR * 0.58f);
    g.setColour(VoltTheme::accentAmber);
    g.fillEllipse(dx - 2.8f, dy - 2.8f, 5.6f, 5.6f);
}

void DataEncoder::mouseDown(const juce::MouseEvent& e)
{
    lastDragY = e.y;
    dragAccum = 0.0f;
    didDrag = false;
    isDown = true;
    repaint();
}

void DataEncoder::mouseDrag(const juce::MouseEvent& e)
{
    const int dy = lastDragY - e.y;
    lastDragY = e.y;
    dragAccum += static_cast<float>(dy);
    const float pixelsPerDetent = e.mods.isShiftDown() ? 14.0f : 6.0f;
    while (std::abs(dragAccum) >= pixelsPerDetent)
    {
        const int step = (dragAccum > 0.0f) ? 1 : -1;
        dragAccum -= static_cast<float>(step) * pixelsPerDetent;
        visualAngle += static_cast<float>(step) * 0.28f;
        didDrag = true;
        if (onStep)
            onStep(step);
        repaint();
    }
}

void DataEncoder::mouseUp(const juce::MouseEvent&)
{
    isDown = false;
    repaint();
    if (!didDrag && onPress)
        onPress();
}

void DataEncoder::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (std::abs(wheel.deltaY) > 0.001f)
    {
        const int step = (wheel.deltaY > 0.0f) ? 1 : -1;
        visualAngle += static_cast<float>(step) * 0.28f;
        if (onStep)
            onStep(step);
        repaint();
    }
}

// =============================================================================
// FunctionButton
// =============================================================================
FunctionButton::FunctionButton(const juce::String& primaryLbl,
                               const juce::String& shiftLbl,
                               bool isShiftButton)
    : primaryLabel(primaryLbl), shiftLabel(shiftLbl), shiftStyle(isShiftButton)
{
}

void FunctionButton::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    auto lblArea = b.removeFromTop(shiftLabel.isNotEmpty() ? 20 : 12);

    g.setFont(juce::FontOptions(7.6f, juce::Font::bold));
    if (shiftLabel.isNotEmpty())
    {
        g.setColour(VoltTheme::textPrimary);
        g.drawFittedText(primaryLabel, lblArea.removeFromTop(10), juce::Justification::centred, 1);
        g.setColour(VoltTheme::accentAmber);
        g.drawFittedText(shiftLabel, lblArea, juce::Justification::centred, 1);
    }
    else
    {
        g.setColour(shiftStyle ? VoltTheme::accentAmber : VoltTheme::textPrimary);
        g.drawFittedText(primaryLabel, lblArea, juce::Justification::centred, 1);
    }

    const int btnSide = std::min(b.getWidth() - 4, b.getHeight() - 2);
    auto sq = b.withSizeKeepingCentre(std::max(14, btnSide), std::max(14, btnSide)).toFloat();

    const bool lit = (ledState == LedState::On) || (ledState == LedState::Blink && blinkHi);

    if (shiftStyle)
    {
        g.setColour(lit ? VoltTheme::accentAmber : VoltTheme::accentAmber.withAlpha(0.75f));
        g.fillRoundedRectangle(sq, 3.0f);
        g.setColour(held ? juce::Colours::white : VoltTheme::chassisBg);
        g.drawRoundedRectangle(sq.reduced(1.5f), 2.0f, 1.2f);
    }
    else
    {
        g.setColour(held ? VoltTheme::keycapPressed : VoltTheme::keycapBody);
        g.fillRoundedRectangle(sq, 3.0f);
        g.setColour(lit ? VoltTheme::accentAmber : VoltTheme::dividerLine);
        g.drawRoundedRectangle(sq.reduced(0.5f), 3.0f, lit ? 1.5f : 1.0f);

        // Translucent centered LED bar
        auto ledRect = sq.withSizeKeepingCentre(sq.getWidth() * 0.56f, sq.getHeight() * 0.56f);
        g.setColour(lit ? VoltTheme::accentAmberGlow : VoltTheme::panelBg.brighter(0.15f));
        g.fillRoundedRectangle(ledRect, 2.0f);
    }
}

void FunctionButton::mouseDown(const juce::MouseEvent&)
{
    held = true;
    repaint();
    if (onHoldChanged)
        onHoldChanged(true);
    if (onClick)
        onClick();
}

void FunctionButton::mouseUp(const juce::MouseEvent&)
{
    held = false;
    repaint();
    if (onHoldChanged)
        onHoldChanged(false);
}

// =============================================================================
// StepKeyButton
// =============================================================================
StepKeyButton::StepKeyButton(int stepNum1To16, const juce::String& bottomLbl)
    : stepNumber(stepNum1To16), bottomLabel(bottomLbl)
{
}

void StepKeyButton::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    auto topNum = b.removeFromTop(12);
    auto botLbl = b.removeFromBottom(14);

    // Step index number
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.setColour(selectedTrack ? VoltTheme::accentAmber : VoltTheme::textSecondary);
    g.drawFittedText(juce::String(stepNumber), topNum, juce::Justification::centred, 1);

    // Mechanical keycap body
    auto keyRect = b.reduced(2, 1).toFloat();
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(keyRect.translated(0.0f, 1.5f), 4.0f);

    g.setColour(held ? VoltTheme::keycapPressed : VoltTheme::keycapBody);
    g.fillRoundedRectangle(keyRect, 4.0f);

    auto capInner = keyRect.reduced(3.5f, 3.5f);
    g.setColour(held ? VoltTheme::keycapBody : VoltTheme::keycapTop);
    g.fillRoundedRectangle(capInner, 3.0f);

    g.setColour(playhead ? VoltTheme::accentAmberGlow : (selectedTrack ? VoltTheme::accentAmber.withAlpha(0.75f) : VoltTheme::dividerLine));
    g.drawRoundedRectangle(keyRect.reduced(0.5f), 4.0f, playhead ? 1.8f : 1.0f);

    // Dual-intensity LED indicator slot near upper center of keycap
    auto ledRect = juce::Rectangle<float>(capInner.getCentreX() - 4.5f, capInner.getY() + 4.0f, 9.0f, 5.5f);
    juce::Colour ledCol = VoltTheme::panelDarkBg;
    if (playhead)
        ledCol = VoltTheme::accentAmberGlow;
    else if (ledLevel == LedLevel::Bright)
        ledCol = VoltTheme::accentAmber;
    else if (ledLevel == LedLevel::Dim)
        ledCol = VoltTheme::accentAmberDim;

    if (playhead || ledLevel == LedLevel::Bright)
    {
        g.setColour(ledCol.withAlpha(0.32f));
        g.fillRoundedRectangle(ledRect.expanded(3.0f, 2.5f), 3.0f);
    }
    g.setColour(ledCol);
    g.fillRoundedRectangle(ledRect, 1.5f);

    // Bottom voice/config tag pill
    if (bottomLabel.isNotEmpty())
    {
        auto tagRect = botLbl.reduced(2, 1).toFloat();
        g.setColour(selectedTrack ? VoltTheme::accentAmber : VoltTheme::accentAmber.withAlpha(0.85f));
        g.fillRoundedRectangle(tagRect, 2.0f);
        g.setColour(VoltTheme::chassisBg);
        g.setFont(juce::FontOptions(7.8f, juce::Font::bold));
        g.drawFittedText(bottomLabel, tagRect.toNearestInt(), juce::Justification::centred, 1);
    }
}

void StepKeyButton::mouseDown(const juce::MouseEvent&)
{
    held = true;
    repaint();
    if (onPress)
        onPress();
}

void StepKeyButton::mouseUp(const juce::MouseEvent&)
{
    held = false;
    repaint();
    if (onRelease)
        onRelease();
}

// =============================================================================
// TransportKeyButton
// =============================================================================
TransportKeyButton::TransportKeyButton(const juce::String& labelText, juce::Colour activeLedColour)
    : label(labelText), ledCol(activeLedColour)
{
}

void TransportKeyButton::paint(juce::Graphics& g)
{
    auto b = getLocalBounds();
    b.removeFromTop(12);
    auto botLbl = b.removeFromBottom(14);

    auto keyRect = b.reduced(2, 1).toFloat();
    g.setColour(down ? VoltTheme::keycapPressed : VoltTheme::keycapBody);
    g.fillRoundedRectangle(keyRect, 4.0f);
    g.setColour(down ? VoltTheme::keycapBody : VoltTheme::keycapTop);
    g.fillRoundedRectangle(keyRect.reduced(3.5f), 3.0f);
    g.setColour(active ? ledCol : VoltTheme::dividerLine);
    g.drawRoundedRectangle(keyRect.reduced(0.5f), 4.0f, active ? 1.6f : 1.0f);

    auto ledRect = juce::Rectangle<float>(keyRect.getCentreX() - 5.5f, keyRect.getY() + 7.5f, 11.0f, 5.5f);
    if (active)
    {
        g.setColour(ledCol.withAlpha(0.32f));
        g.fillRoundedRectangle(ledRect.expanded(3.0f), 3.0f);
        g.setColour(ledCol);
    }
    else
    {
        g.setColour(VoltTheme::panelDarkBg);
    }
    g.fillRoundedRectangle(ledRect, 1.5f);

    auto tagRect = botLbl.reduced(2, 1).toFloat();
    g.setColour(VoltTheme::accentAmber);
    g.fillRoundedRectangle(tagRect, 2.0f);
    g.setColour(VoltTheme::chassisBg);
    g.setFont(juce::FontOptions(8.0f, juce::Font::bold));
    g.drawFittedText(label, tagRect.toNearestInt(), juce::Justification::centred, 1);
}

void TransportKeyButton::mouseDown(const juce::MouseEvent&)
{
    down = true;
    repaint();
    if (onClick)
        onClick();
}

void TransportKeyButton::mouseUp(const juce::MouseEvent&)
{
    down = false;
    repaint();
}

// =============================================================================
// GainReductionLed
// =============================================================================
void GainReductionLed::setGainReductionDb(float db)
{
    const float next = std::clamp(db / 14.0f, 0.0f, 1.0f);
    if (std::abs(next - intensity) > 0.015f)
    {
        intensity = next;
        repaint();
    }
}

void GainReductionLed::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float r = std::min(b.getWidth(), b.getHeight()) * 0.30f;
    const float cx = b.getCentreX();
    const float cy = b.getCentreY();

    if (intensity > 0.02f)
    {
        g.setColour(VoltTheme::accentAmber.withAlpha(0.38f * intensity));
        g.fillEllipse(cx - r * 1.9f, cy - r * 1.9f, r * 3.8f, r * 3.8f);
    }

    g.setColour(VoltTheme::panelDarkBg);
    g.fillEllipse(cx - r - 1.5f, cy - r - 1.5f, (r + 1.5f) * 2.0f, (r + 1.5f) * 2.0f);

    const auto col = VoltTheme::accentAmberDim.darker(0.55f).interpolatedWith(VoltTheme::accentAmberGlow, intensity);
    g.setColour(col);
    g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

    g.setColour(VoltTheme::textMuted);
    g.setFont(juce::FontOptions(7.2f, juce::Font::bold));
    g.drawFittedText("GR", getLocalBounds().removeFromBottom(10), juce::Justification::centred, 1);
}

// =============================================================================
// DraggableValuePill
// =============================================================================
DraggableValuePill::DraggableValuePill(const juce::String& labelText,
                                       double minVal,
                                       double maxVal,
                                       double stepVal,
                                       double defaultVal,
                                       const juce::String& suffixText,
                                       int decimalPlaces,
                                       bool showStepButtons)
    : label(labelText),
      suffix(suffixText),
      minValue(minVal),
      maxValue(maxVal),
      stepSize(std::max(0.01, stepVal)),
      defaultValue(defaultVal),
      value(std::clamp(defaultVal, minVal, maxVal)),
      decimals(decimalPlaces),
      stepButtons(showStepButtons)
{
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
}

void DraggableValuePill::setValue(double newVal, bool notify)
{
    const double snapped = std::round(std::clamp(newVal, minValue, maxValue) / stepSize) * stepSize;
    const double clamped = std::clamp(snapped, minValue, maxValue);
    if (std::abs(clamped - value) > 1e-6)
    {
        value = clamped;
        repaint();
        if (notify && onValueChanged)
            onValueChanged(value);
    }
}

void DraggableValuePill::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(VoltTheme::panelDarkBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(highlighted ? VoltTheme::accentAmber : VoltTheme::dividerLine);
    g.drawRoundedRectangle(b, 4.0f, highlighted ? 1.3f : 1.0f);

    if (label.isNotEmpty())
    {
        auto lblArea = getLocalBounds().removeFromTop(12);
        g.setColour(VoltTheme::textMuted);
        g.setFont(juce::FontOptions(8.0f, juce::Font::bold));
        g.drawFittedText(label, lblArea, juce::Justification::centred, 1);
    }

    auto valArea = getLocalBounds();
    if (label.isNotEmpty())
        valArea.removeFromTop(10);

    if (stepButtons)
    {
        auto leftZone = valArea.removeFromLeft(16);
        auto rightZone = valArea.removeFromRight(16);
        g.setColour(VoltTheme::textSecondary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText("-", leftZone, juce::Justification::centred);
        g.drawText("+", rightZone, juce::Justification::centred);
    }

    const juce::String txt = (decimals > 0 ? juce::String(value, decimals) : juce::String(static_cast<int>(std::lround(value)))) + suffix;
    g.setColour(highlighted ? VoltTheme::accentAmberGlow : VoltTheme::accentAmber);
    g.setFont(juce::FontOptions(stepButtons ? 11.5f : 13.0f, juce::Font::bold));
    g.drawFittedText(txt, valArea, juce::Justification::centred, 1);
}

void DraggableValuePill::mouseDown(const juce::MouseEvent& e)
{
    if (stepButtons)
    {
        if (e.x <= 16)
        {
            setValue(value - stepSize, true);
            return;
        }
        if (e.x >= getWidth() - 16)
        {
            setValue(value + stepSize, true);
            return;
        }
    }
    dragStartValue = value;
    dragStartY = e.y;
}

void DraggableValuePill::mouseDrag(const juce::MouseEvent& e)
{
    const int dy = dragStartY - e.y;
    const double sens = e.mods.isShiftDown() ? 0.15 : 0.45;
    const double delta = static_cast<double>(dy) * stepSize * sens;
    setValue(dragStartValue + delta, true);
}

void DraggableValuePill::mouseDoubleClick(const juce::MouseEvent&)
{
    setValue(defaultValue, true);
}

void DraggableValuePill::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (std::abs(wheel.deltaY) > 0.001f)
        setValue(value + (wheel.deltaY > 0.0f ? stepSize : -stepSize), true);
}

} // namespace volt10::ui
