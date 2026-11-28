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
    const bool isSilverCap = slider.getProperties().getWithDefault("silverCap", false);
    const bool isBipolar   = slider.getProperties().getWithDefault("bipolar", false);

    const float side = static_cast<float>(std::min(width, height));
    const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
    const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
    const float outerR = side * 0.46f;
    const float knobR  = outerR * 0.76f;

    // 1. Precision radial scale ticks (11 ticks around 270 deg sweep)
    constexpr int numTicks = 11;
    for (int i = 0; i < numTicks; ++i)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(numTicks - 1);
        const float ang = rotaryStartAngle + frac * (rotaryEndAngle - rotaryStartAngle) - juce::MathConstants<float>::halfPi;
        const bool isMajor = (i == 0 || i == 5 || i == 10);
        const float rIn  = knobR + outerR * 0.08f;
        const float rOut = outerR * (isMajor ? 1.02f : 0.96f);

        g.setColour(isMajor ? VoltTheme::textSecondary.withAlpha(0.85f) : VoltTheme::textMuted.withAlpha(0.65f));
        g.drawLine(cx + std::cos(ang) * rIn,  cy + std::sin(ang) * rIn,
                   cx + std::cos(ang) * rOut, cy + std::sin(ang) * rOut,
                   isMajor ? 1.3f : 0.9f);
    }

    // 2. Subtle amber value arc around bezel
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const float midAngle = 0.5f * (rotaryStartAngle + rotaryEndAngle);
    {
        juce::Path arc;
        const float arcR = knobR + outerR * 0.05f;
        if (isBipolar)
            arc.addCentredArc(cx, cy, arcR, arcR, 0.0f, std::min(midAngle, angle), std::max(midAngle, angle), true);
        else
            arc.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, angle, true);

        g.setColour(VoltTheme::accentAmber.withAlpha(0.85f));
        g.strokePath(arc, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3. Knob shadow + knurled outer skirt
    g.setColour(juce::Colours::black.withAlpha(0.50f));
    g.fillEllipse(cx - knobR + 1.0f, cy - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);

    juce::ColourGradient skirtGrad(
        isSilverCap ? VoltTheme::knobSilverRing.brighter(0.15f) : VoltTheme::knobDarkRing.brighter(0.12f),
        cx, cy - knobR,
        VoltTheme::panelDarkBg,
        cx, cy + knobR, false);
    g.setGradientFill(skirtGrad);
    g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

    // 4. Inner brushed cap
    const float capR = knobR * 0.78f;
    juce::ColourGradient capGrad(
        isSilverCap ? VoltTheme::knobSilverCap.brighter(0.18f) : VoltTheme::knobDarkCap.brighter(0.15f),
        cx - capR * 0.35f, cy - capR * 0.55f,
        isSilverCap ? VoltTheme::knobSilverCap.darker(0.35f) : VoltTheme::knobDarkCap.darker(0.45f),
        cx + capR * 0.35f, cy + capR * 0.55f, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    g.setColour(isSilverCap ? juce::Colours::white.withAlpha(0.28f) : VoltTheme::dividerLine.withAlpha(0.7f));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.9f);

    // 5. Crisp pointer line
    const float ptrAng = angle - juce::MathConstants<float>::halfPi;
    const float pIn  = capR * 0.18f;
    const float pOut = capR * 0.92f;
    g.setColour(isSilverCap ? VoltTheme::chassisBg : VoltTheme::textPrimary);
    g.drawLine(cx + std::cos(ptrAng) * pIn,  cy + std::sin(ptrAng) * pIn,
               cx + std::cos(ptrAng) * pOut, cy + std::sin(ptrAng) * pOut,
               std::max(1.8f, knobR * 0.13f));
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

} // namespace volt10::ui
