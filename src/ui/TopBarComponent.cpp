#include "TopBarComponent.h"

namespace volt10::ui
{

TopBarComponent::TopBarComponent(juce::AudioProcessorValueTreeState& apvts, bool isStandaloneApp)
    : standaloneMode(isStandaloneApp)
{
    btnTabSynth.onClick     = [this]() { setActivePage(0); if (onPageSelected) onPageSelected(0); };
    btnTabSequencer.onClick = [this]() { setActivePage(1); if (onPageSelected) onPageSelected(1); };

    btnPlayStop.onClick = [this]() { if (onPlayStopClicked) onPlayStopClicked(); };
    btnReset.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
    btnReset.setColour(juce::TextButton::textColourOffId, VoltTheme::accentAmber);
    btnReset.setTooltip("Reset all 10 polyrhythmic tracks to Step 1 simultaneously");
    btnReset.onClick = [this]() { if (onResetClicked) onResetClicked(); };
    bpmPill.onValueChanged   = [this](double v) { if (onBpmChanged) onBpmChanged(static_cast<float>(v)); };
    swingPill.onValueChanged = [this](double v) { if (onSwingChanged) onSwingChanged(static_cast<float>(v)); };

    masterVolKnob = std::make_unique<VoltKnob>(apvts, ParamIDs::mstVolume, "MASTER VOL", true, false, true);

    btnSync.onClick = [this]() { if (onSyncButtonClicked) onSyncButtonClicked(); };

    presetCombo.setTextWhenNothingSelected("Select Preset...");
    presetCombo.setColour(juce::ComboBox::backgroundColourId, VoltTheme::panelDarkBg);
    presetCombo.setColour(juce::ComboBox::textColourId, VoltTheme::textPrimary);
    presetCombo.setColour(juce::ComboBox::outlineColourId, VoltTheme::dividerLine);
    presetCombo.setColour(juce::ComboBox::arrowColourId, VoltTheme::accentAmber);
    presetCombo.onChange = [this]()
    {
        if (!suppressComboCallback && presetCombo.getSelectedId() > 0 && onPresetSelected)
            onPresetSelected(presetCombo.getText());
    };

    auto styleActionBtn = [](juce::TextButton& b, juce::Colour textCol = VoltTheme::textPrimary)
    {
        b.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
        b.setColour(juce::TextButton::textColourOffId, textCol);
    };
    styleActionBtn(btnSave, VoltTheme::accentAmber);
    styleActionBtn(btnSaveAs, VoltTheme::textPrimary);
    styleActionBtn(btnDelete, VoltTheme::alertRed.brighter(0.25f));

    btnSave.onClick   = [this]() { if (onSaveClicked) onSaveClicked(); };
    btnSaveAs.onClick = [this]() { if (onSaveAsClicked) onSaveAsClicked(); };
    btnDelete.onClick = [this]() { if (onDeleteClicked) onDeleteClicked(); };

    for (auto* c : { static_cast<juce::Component*>(&btnTabSynth),
                     static_cast<juce::Component*>(&btnTabSequencer),
                     static_cast<juce::Component*>(&btnPlayStop),
                     static_cast<juce::Component*>(&btnReset),
                     static_cast<juce::Component*>(&bpmPill),
                     static_cast<juce::Component*>(&swingPill),
                     static_cast<juce::Component*>(masterVolKnob.get()),
                     static_cast<juce::Component*>(&btnSync),
                     static_cast<juce::Component*>(&presetCombo),
                     static_cast<juce::Component*>(&btnSave),
                     static_cast<juce::Component*>(&btnSaveAs),
                     static_cast<juce::Component*>(&btnDelete) })
    {
        addAndMakeVisible(*c);
    }

    setActivePage(0);
    updateTransportVisuals(false, 120.0f, 0.0f, false, 0, true, false);
}

void TopBarComponent::setActivePage(int pageIndex)
{
    activePage = (pageIndex == 1) ? 1 : 0;

    btnTabSynth.setColour(juce::TextButton::buttonColourId,
                          activePage == 0 ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
    btnTabSynth.setColour(juce::TextButton::textColourOffId,
                          activePage == 0 ? VoltTheme::chassisBg : VoltTheme::textSecondary);

    btnTabSequencer.setColour(juce::TextButton::buttonColourId,
                              activePage == 1 ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
    btnTabSequencer.setColour(juce::TextButton::textColourOffId,
                              activePage == 1 ? VoltTheme::chassisBg : VoltTheme::textSecondary);
    repaint();
}

void TopBarComponent::updateTransportVisuals(bool isPlaying,
                                             float effectiveBpm,
                                             float swingPct,
                                             bool linkEnabled,
                                             std::size_t linkPeers,
                                             bool hostSyncEnabled,
                                             bool hostLocked)
{
    playingState = isPlaying;

    btnPlayStop.setButtonText(isPlaying ? "STOP" : "PLAY");
    btnPlayStop.setColour(juce::TextButton::buttonColourId,
                          isPlaying ? VoltTheme::syncGreen.darker(0.35f) : VoltTheme::panelDarkBg);
    btnPlayStop.setColour(juce::TextButton::textColourOffId,
                          isPlaying ? juce::Colours::white : VoltTheme::accentAmber);

    if (!bpmPill.isMouseButtonDown())
        bpmPill.setValue(static_cast<double>(effectiveBpm), false);
    if (!swingPill.isMouseButtonDown())
        swingPill.setValue(static_cast<double>(swingPct), false);

    if (standaloneMode)
    {
        const juce::String txt = linkEnabled
            ? ("LINK " + juce::String(linkPeers) + "P")
            : "LINK OFF";
        btnSync.setButtonText(txt);
        btnSync.setColour(juce::TextButton::buttonColourId,
                          linkEnabled ? VoltTheme::linkCyan.darker(0.40f) : VoltTheme::panelDarkBg);
        btnSync.setColour(juce::TextButton::textColourOffId,
                          linkEnabled ? juce::Colours::white : VoltTheme::textSecondary);
    }
    else
    {
        const juce::String txt = hostSyncEnabled
            ? (hostLocked ? "HOST LOCK" : "HOST SYNC")
            : "INT CLOCK";
        btnSync.setButtonText(txt);
        btnSync.setColour(juce::TextButton::buttonColourId,
                          hostSyncEnabled ? VoltTheme::syncGreen.darker(0.45f) : VoltTheme::accentAmberDim);
        btnSync.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
}

void TopBarComponent::refreshPresetList(const juce::StringArray& names, const juce::String& currentName)
{
    suppressComboCallback = true;
    presetCombo.clear(juce::dontSendNotification);
    int selectedId = 0;
    for (int i = 0; i < names.size(); ++i)
    {
        presetCombo.addItem(names[i], i + 1);
        if (names[i] == currentName)
            selectedId = i + 1;
    }
    if (selectedId > 0)
        presetCombo.setSelectedId(selectedId, juce::dontSendNotification);
    suppressComboCallback = false;
}

void TopBarComponent::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(VoltTheme::panelBg);
    g.fillRoundedRectangle(b, 4.0f);

    // Subtle top accent hairline
    g.setColour(VoltTheme::accentAmber.withAlpha(0.85f));
    g.fillRoundedRectangle(b.getX(), b.getY(), b.getWidth(), 3.0f, 2.0f);

    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(b, 4.0f, 1.0f);

    // Brand Logo Block: "MFDM - Drum Machine"
    auto brand = getLocalBounds().reduced(10, 8).removeFromLeft(205);
    auto badge = brand.removeFromLeft(66).reduced(0, 6).toFloat();
    g.setColour(VoltTheme::accentAmber);
    g.fillRoundedRectangle(badge, 4.0f);
    g.setColour(VoltTheme::chassisBg);
    g.setFont(VoltTheme::monoFont(16.0f, juce::Font::bold));
    g.drawText("MFDM", badge.toNearestInt(), juce::Justification::centred);

    brand.removeFromLeft(8);
    g.setColour(VoltTheme::textPrimary);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText("Drum Machine", brand.removeFromTop(brand.getHeight() / 2 + 3), juce::Justification::bottomLeft);
    g.setColour(VoltTheme::textMuted);
    g.setFont(juce::FontOptions(9.0f, juce::Font::plain));
    g.drawText("10-VOICE HYBRID SYNTH", brand, juce::Justification::topLeft);

    // Section vertical dividers
    auto drawDivider = [&](int x)
    {
        g.setColour(VoltTheme::dividerLine);
        g.drawVerticalLine(x, 12.0f, static_cast<float>(getHeight() - 12));
    };
    drawDivider(218);
    drawDivider(btnTabSequencer.getRight() + 10);
    drawDivider(btnSync.getRight() + 10);
}

void TopBarComponent::resized()
{
    auto area = getLocalBounds().reduced(10, 6);
    area.removeFromLeft(216); // Space for MFDM - Drum Machine logo

    // Unified 36px control height across tabs, transport, BPM, SWING, SYNC, and presets
    const int ctrlH = 36;

    // 1. Page Tabs: [ SYNTH ] [ SEQUENCER ]
    auto tabArea = area.removeFromLeft(184).withSizeKeepingCentre(184, ctrlH);
    btnTabSynth.setBounds(tabArea.removeFromLeft(82));
    tabArea.removeFromLeft(6);
    btnTabSequencer.setBounds(tabArea);

    area.removeFromLeft(16);

    // 2. Global Transport (PLAY/STOP + RESET) + BPM + SWING + generous MASTER VOL + SYNC
    btnPlayStop.setBounds(area.removeFromLeft(64).withSizeKeepingCentre(64, ctrlH));
    area.removeFromLeft(5);

    btnReset.setBounds(area.removeFromLeft(56).withSizeKeepingCentre(56, ctrlH));
    area.removeFromLeft(10);

    bpmPill.setBounds(area.removeFromLeft(68).withSizeKeepingCentre(68, ctrlH));
    area.removeFromLeft(6);

    swingPill.setBounds(area.removeFromLeft(62).withSizeKeepingCentre(62, ctrlH));
    area.removeFromLeft(12);

    // Generous breathing room around MASTER VOL knob
    masterVolKnob->setBounds(area.removeFromLeft(74).reduced(2, 0));
    area.removeFromLeft(12);

    btnSync.setBounds(area.removeFromLeft(88).withSizeKeepingCentre(88, ctrlH));
    area.removeFromLeft(16);

    // 3. Preset Manager (right-aligned, unified 36px height)
    auto delRect = area.removeFromRight(44).withSizeKeepingCentre(44, ctrlH);
    area.removeFromRight(4);
    auto saveAsRect = area.removeFromRight(66).withSizeKeepingCentre(66, ctrlH);
    area.removeFromRight(4);
    auto saveRect = area.removeFromRight(50).withSizeKeepingCentre(50, ctrlH);
    area.removeFromRight(6);

    btnDelete.setBounds(delRect);
    btnSaveAs.setBounds(saveAsRect);
    btnSave.setBounds(saveRect);
    presetCombo.setBounds(area.withSizeKeepingCentre(area.getWidth(), ctrlH));
}

} // namespace volt10::ui
