#include "StepRowPanel.h"

namespace volt10::ui
{

StepRowPanel::StepRowPanel()
{
    addAndMakeVisible(btnStart);
    addAndMakeVisible(btnStop);
    addAndMakeVisible(btnRec);

    for (int i = 0; i < 16; ++i)
    {
        juce::String tag;
        if (i < kNumVoices)
            tag = kVoiceShortNames[static_cast<size_t>(i)];
        else if (i == 15)
            tag = "CONFIG";

        stepKeys[static_cast<size_t>(i)] = std::make_unique<StepKeyButton>(i + 1, tag);
        addAndMakeVisible(*stepKeys[static_cast<size_t>(i)]);
    }
}

void StepRowPanel::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(VoltTheme::panelBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(b, 4.0f, 1.0f);
}

void StepRowPanel::resized()
{
    auto area = getLocalBounds().reduced(8, 6);
    // 3 transport keys + small gap + 16 step keys = 19.4 key slots
    const float keyW = static_cast<float>(area.getWidth() - 14) / 19.0f;

    float x = static_cast<float>(area.getX());
    TransportKeyButton* tr[3] = { &btnStart, &btnStop, &btnRec };
    for (int i = 0; i < 3; ++i)
    {
        const int ix = static_cast<int>(std::round(x));
        const int nx = static_cast<int>(std::round(x + keyW));
        tr[i]->setBounds(ix, area.getY(), nx - ix, area.getHeight());
        x += keyW;
    }

    x += 14.0f; // Divider gap between Transport and Step Keys 1..16

    for (int i = 0; i < 16; ++i)
    {
        const int ix = static_cast<int>(std::round(x));
        const int nx = (i == 15) ? area.getRight() : static_cast<int>(std::round(x + keyW));
        stepKeys[static_cast<size_t>(i)]->setBounds(ix, area.getY(), nx - ix, area.getHeight());
        x += keyW;
    }
}

} // namespace volt10::ui
