#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace volt10::ui
{

namespace VoltTheme
{
    inline const juce::Colour chassisBg       { 0xFF14161A };
    inline const juce::Colour panelBg         { 0xFF1B1E24 };
    inline const juce::Colour panelDarkBg     { 0xFF121418 };
    inline const juce::Colour panelBorder     { 0xFF2D333E };
    inline const juce::Colour dividerLine     { 0xFF3A414F };

    inline const juce::Colour accentAmber     { 0xFFF2B705 };
    inline const juce::Colour accentAmberDim  { 0xFF6E5306 };
    inline const juce::Colour accentAmberGlow { 0xFFFFDC6B };
    inline const juce::Colour linkCyan        { 0xFF38BDF8 };
    inline const juce::Colour syncGreen       { 0xFF22C55E };
    inline const juce::Colour alertRed        { 0xFFEF4444 };

    inline const juce::Colour textPrimary     { 0xFFECEFF4 };
    inline const juce::Colour textSecondary   { 0xFF939AA8 };
    inline const juce::Colour textMuted       { 0xFF5D6472 };

    inline const juce::Colour knobDarkCap     { 0xFF22262E };
    inline const juce::Colour knobDarkRing    { 0xFF333945 };
    inline const juce::Colour knobSilverCap   { 0xFFC5CCD6 };
    inline const juce::Colour knobSilverRing  { 0xFF7D8594 };
    inline const juce::Colour keycapTop       { 0xFF323742 };
    inline const juce::Colour keycapBody      { 0xFF232730 };
    inline const juce::Colour keycapPressed   { 0xFF1A1D24 };

    inline juce::Font monoFont(float height, int styleFlags = juce::Font::plain)
    {
        return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, styleFlags));
    }
}

class VoltLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoltLookAndFeel();

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;
};

} // namespace volt10::ui
