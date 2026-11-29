#include "VoltLookAndFeel.h"
#include <cmath>

namespace volt10::ui
{

VoltLookAndFeel::VoltLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, VoltTheme::chassisBg);
    setColour(juce::Label::textColourId, VoltTheme::textPrimary);
    setColour(juce::TextButton::buttonColourId, VoltTheme::panelBg);
    setColour(juce::TextButton::textColourOffId, VoltTheme::textPrimary);
    setColour(juce::PopupMenu::backgroundColourId, VoltTheme::panelBg);
    setColour(juce::PopupMenu::textColourId, VoltTheme::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, VoltTheme::accentAmber);
    setColour(juce::PopupMenu::highlightedTextColourId, VoltTheme::chassisBg);
}

void VoltLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                       int x, int y, int width, int height,
                                       float sliderPosProportional,
                                       float rotaryStartAngle,
                                       float rotaryEndAngle,
                                       juce::Slider& slider)
{
    const bool isSilverCap   = slider.getProperties().getWithDefault("silverCap", false);
    const bool isBipolar     = slider.getProperties().getWithDefault("bipolar", false);
    const bool isLevelKnob   = slider.getProperties().getWithDefault("levelKnob", false);

    const float side = static_cast<float>(std::min(width, height));
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float outerR = side * 0.485f;
    const float knobR  = outerR * 0.77f;

    const float angle    = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const float midAngle = 0.5f * (rotaryStartAngle + rotaryEndAngle);

    // 1. Subtle dark recessed track arc
    const float arcR = knobR + outerR * 0.075f;
    {
        juce::Path track;
        track.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(VoltTheme::panelDarkBg.brighter(0.12f));
        g.strokePath(track, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 2. Precision radial scale ticks (11 ticks around 270 deg sweep, lit along active range)
    constexpr int numTicks = 11;
    for (int i = 0; i < numTicks; ++i)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(numTicks - 1);
        const float tickAngle = rotaryStartAngle + frac * (rotaryEndAngle - rotaryStartAngle);
        const float ang = tickAngle - juce::MathConstants<float>::halfPi;
        const bool isMajor = (i == 0 || i == 5 || i == 10);

        bool isLit = false;
        if (isBipolar)
            isLit = (tickAngle >= std::min(midAngle, angle) - 0.02f && tickAngle <= std::max(midAngle, angle) + 0.02f);
        else
            isLit = (frac <= sliderPosProportional + 0.02f && sliderPosProportional > 0.01f);

        const float rIn  = arcR + 2.2f;
        const float rOut = outerR * (isMajor ? 1.01f : 0.96f);

        if (isLit)
            g.setColour(VoltTheme::accentAmber.withAlpha(isMajor ? 0.95f : 0.75f));
        else
            g.setColour(isMajor ? VoltTheme::textSecondary.withAlpha(0.65f) : VoltTheme::textMuted.withAlpha(0.45f));

        g.drawLine(cx + std::cos(ang) * rIn,  cy + std::sin(ang) * rIn,
                   cx + std::cos(ang) * rOut, cy + std::sin(ang) * rOut,
                   isMajor ? 1.35f : 0.95f);
    }

    // 3. Crisp glowing amber value arc
    {
        juce::Path arc;
        if (isBipolar)
            arc.addCentredArc(cx, cy, arcR, arcR, 0.0f, std::min(midAngle, angle), std::max(midAngle, angle), true);
        else
            arc.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, angle, true);

        g.setColour(VoltTheme::accentAmber.withAlpha(0.25f));
        g.strokePath(arc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(isLevelKnob ? VoltTheme::accentAmberGlow : VoltTheme::accentAmber);
        g.strokePath(arc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 4. Knob drop shadow + knurled outer skirt
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(cx - knobR + 0.8f, cy - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient skirtGrad(
        isSilverCap ? VoltTheme::knobSilverRing.brighter(0.18f) : VoltTheme::knobDarkRing.brighter(0.14f),
        cx, cy - knobR,
        VoltTheme::panelDarkBg,
        cx, cy + knobR, false);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

    // Subtle amber outer rim on voice LEVEL knobs for instant visual hierarchy
    if (isLevelKnob)
    {
        g.setColour(VoltTheme::accentAmber.withAlpha(0.75f));
        g.drawEllipse(cx - knobR + 0.6f, cy - knobR + 0.6f, (knobR - 0.6f) * 2.0f, (knobR - 0.6f) * 2.0f, 1.3f);
    }

    // 5. Inner brushed cap
    const float capR = knobR * 0.78f;
    juce::ColourGradient capGrad(
        isSilverCap ? VoltTheme::knobSilverCap.brighter(0.22f) : VoltTheme::knobDarkCap.brighter(0.16f),
        cx - capR * 0.35f, cy - capR * 0.55f,
        isSilverCap ? VoltTheme::knobSilverCap.darker(0.32f) : VoltTheme::knobDarkCap.darker(0.45f),
        cx + capR * 0.35f, cy + capR * 0.55f, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    g.setColour(isSilverCap ? juce::Colours::white.withAlpha(0.35f) : VoltTheme::dividerLine.withAlpha(0.75f));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.95f);

    // 6. Crisp pointer bar
    const float ptrAng = angle - juce::MathConstants<float>::halfPi;
    const float pIn  = capR * 0.16f;
    const float pOut = capR * 0.92f;
    g.setColour(isSilverCap ? VoltTheme::chassisBg : VoltTheme::textPrimary);
    g.drawLine(cx + std::cos(ptrAng) * pIn,  cy + std::sin(ptrAng) * pIn,
               cx + std::cos(ptrAng) * pOut, cy + std::sin(ptrAng) * pOut,
               std::max(2.0f, knobR * 0.14f));
}

void VoltLookAndFeel::drawButtonBackground(juce::Graphics& g,
                                           juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    auto r = button.getLocalBounds().toFloat().reduced(0.5f);
    auto c = backgroundColour;
    if (shouldDrawButtonAsDown) c = c.darker(0.2f);
    else if (shouldDrawButtonAsHighlighted) c = c.brighter(0.1f);

    g.setColour(c);
    g.fillRoundedRectangle(r, 3.0f);
    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
}

void VoltLookAndFeel::drawButtonText(juce::Graphics& g,
                                     juce::TextButton& button,
                                     bool /*shouldDrawButtonAsHighlighted*/,
                                     bool /*shouldDrawButtonAsDown*/)
{
    const auto textCol = button.findColour(button.getToggleState()
                                               ? juce::TextButton::textColourOnId
                                               : juce::TextButton::textColourOffId)
                             .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.45f);
    g.setColour(textCol);

    const float fontH = std::clamp(static_cast<float>(button.getHeight()) * 0.46f, 10.0f, 13.0f);
    g.setFont(juce::FontOptions(fontH, juce::Font::bold));

    // Tight 2px padding prevents JUCE's default ellipsis truncation on compact M / S / X buttons
    auto textBounds = button.getLocalBounds().reduced(2, 1);
    g.drawFittedText(button.getButtonText(), textBounds, juce::Justification::centred, 1, 0.80f);
}

} // namespace volt10::ui
