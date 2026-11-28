#include "ControlBarPanel.h"

namespace volt10::ui
{

ControlBarPanel::ControlBarPanel(juce::AudioProcessorValueTreeState& apvts, bool isStandaloneApp)
    : standaloneMode(isStandaloneApp)
{
    for (auto* b : { &btnTrackSelect, &btnShuffleRoll, &btnLast, &btnClear,
                     &btnShift, &btnReset, &btnReload, &btnMuteSolo,
                     &btnPatternSelect, &btnBankSong, &btnStepTap, &btnScaleDirect,
                     &btnAccent, &btnRatchet, &btnOddsProb, &btnUTime })
    {
        addAndMakeVisible(*b);
    }

    addAndMakeVisible(ledDisplay);
    addAndMakeVisible(dataEncoder);

    btnSyncPrimary.setClickingTogglesState(false);
    btnSyncSecondary.setClickingTogglesState(false);
    addAndMakeVisible(btnSyncPrimary);
    addAndMakeVisible(btnSyncSecondary);

    lblSyncStatus.setJustificationType(juce::Justification::centred);
    lblSyncStatus.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    lblSyncStatus.setColour(juce::Label::textColourId, VoltTheme::textSecondary);
    addAndMakeVisible(lblSyncStatus);

    for (int i = 0; i < 4; ++i)
    {
        barButtons[static_cast<size_t>(i)] = std::make_unique<FunctionButton>("BAR" + juce::String(i + 1));
        addAndMakeVisible(*barButtons[static_cast<size_t>(i)]);
    }

    volumeKnob = std::make_unique<VoltKnob>(apvts, ParamIDs::mstVolume, "VOLUME", false, false);
    addAndMakeVisible(*volumeKnob);

    updateSyncVisuals(standaloneMode, false, 0, standaloneMode ? 1 : 0, false);
}

void ControlBarPanel::updateSyncVisuals(bool standalone,
                                        bool linkEnabled,
                                        std::size_t linkPeers,
                                        int syncModeIdx,
                                        bool hostLocked)
{
    if (standalone)
    {
        btnSyncPrimary.setButtonText(linkEnabled ? "LINK ON" : "LINK OFF");
        btnSyncPrimary.setColour(juce::TextButton::buttonColourId,
                                 linkEnabled ? VoltTheme::linkCyan.darker(0.35f) : VoltTheme::panelDarkBg);
        btnSyncPrimary.setColour(juce::TextButton::textColourOffId,
                                 linkEnabled ? juce::Colours::white : VoltTheme::textSecondary);

        const juce::String clkTxt = (syncModeIdx == 3) ? "CLK: MIDI" : (linkEnabled ? "CLK: LINK" : "CLK: INT");
        btnSyncSecondary.setButtonText(clkTxt);
        btnSyncSecondary.setColour(juce::TextButton::buttonColourId,
                                   syncModeIdx == 3 ? VoltTheme::accentAmberDim : VoltTheme::panelDarkBg);
        btnSyncSecondary.setColour(juce::TextButton::textColourOffId, VoltTheme::textPrimary);

        if (linkEnabled)
        {
            lblSyncStatus.setText(juce::String(linkPeers) + (linkPeers == 1 ? " PEER" : " PEERS"),
                                  juce::dontSendNotification);
            lblSyncStatus.setColour(juce::Label::textColourId,
                                    linkPeers > 0 ? VoltTheme::linkCyan : VoltTheme::textSecondary);
        }
        else
        {
            lblSyncStatus.setText(syncModeIdx == 3 ? "MIDI SLAVE" : "INTERNAL", juce::dontSendNotification);
            lblSyncStatus.setColour(juce::Label::textColourId, VoltTheme::textMuted);
        }
    }
    else
    {
        const bool isHost = (syncModeIdx == 0);
        btnSyncPrimary.setButtonText(isHost ? "HOST SYNC" : "INT CLOCK");
        btnSyncPrimary.setColour(juce::TextButton::buttonColourId,
                                 isHost ? VoltTheme::syncGreen.darker(0.45f) : VoltTheme::accentAmberDim);
        btnSyncPrimary.setColour(juce::TextButton::textColourOffId, juce::Colours::white);

        btnSyncSecondary.setButtonText(isHost ? "DAW PPQ" : "FREE RUN");
        btnSyncSecondary.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
        btnSyncSecondary.setColour(juce::TextButton::textColourOffId,
                                   (isHost && hostLocked) ? VoltTheme::syncGreen : VoltTheme::textSecondary);

        lblSyncStatus.setText(isHost ? (hostLocked ? "LOCKED" : "WAIT DAW") : "INTERNAL",
                              juce::dontSendNotification);
        lblSyncStatus.setColour(juce::Label::textColourId,
                                (isHost && hostLocked) ? VoltTheme::syncGreen : VoltTheme::accentAmber);
    }
}

void ControlBarPanel::setBlinkPhase(bool hi)
{
    for (auto* b : { &btnTrackSelect, &btnShuffleRoll, &btnLast, &btnClear,
                     &btnReset, &btnReload, &btnMuteSolo,
                     &btnPatternSelect, &btnBankSong, &btnStepTap, &btnScaleDirect,
                     &btnAccent, &btnRatchet, &btnOddsProb, &btnUTime })
    {
        b->setBlinkPhase(hi);
    }
    for (auto& bar : barButtons)
        bar->setBlinkPhase(hi);
}

void ControlBarPanel::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(VoltTheme::panelBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(b, 4.0f, 1.0f);

    // Subtle engraved group frames matching hardware clusters
    auto drawClusterBox = [&](juce::Rectangle<int> r)
    {
        if (r.isEmpty()) return;
        g.setColour(VoltTheme::dividerLine.withAlpha(0.75f));
        g.drawRoundedRectangle(r.toFloat().expanded(2.0f, 2.0f), 3.0f, 1.0f);
    };

    drawClusterBox(btnPatternSelect.getBounds().getUnion(btnScaleDirect.getBounds()));
    drawClusterBox(btnAccent.getBounds().getUnion(btnUTime.getBounds()));
    drawClusterBox(barButtons[0]->getBounds().getUnion(barButtons[3]->getBounds()));
}

void ControlBarPanel::resized()
{
    auto area = getLocalBounds().reduced(8, 6);
    const int totalW = area.getWidth();
    const int h = area.getHeight();

    // 1. Left 4x2 Function Cluster (~18% width)
    auto leftCluster = area.removeFromLeft(static_cast<int>(static_cast<float>(totalW) * 0.175f));
    {
        const int colW = leftCluster.getWidth() / 4;
        const int rowH = leftCluster.getHeight() / 2;
        FunctionButton* row0[4] = { &btnTrackSelect, &btnShuffleRoll, &btnLast, &btnClear };
        FunctionButton* row1[4] = { &btnShift, &btnReset, &btnReload, &btnMuteSolo };
        for (int c = 0; c < 4; ++c)
        {
            row0[c]->setBounds(leftCluster.getX() + c * colW, leftCluster.getY(), colW, rowH);
            row1[c]->setBounds(leftCluster.getX() + c * colW, leftCluster.getY() + rowH, colW, rowH);
        }
    }

    area.removeFromLeft(10);

    // 2. Display + DATA Encoder + Sync Module (~24% width)
    auto midLeft = area.removeFromLeft(static_cast<int>(static_cast<float>(totalW) * 0.245f));
    {
        const int dispW = static_cast<int>(static_cast<float>(midLeft.getWidth()) * 0.34f);
        ledDisplay.setBounds(midLeft.removeFromLeft(dispW).withSizeKeepingCentre(dispW, std::min(56, h - 10)));
        midLeft.removeFromLeft(6);

        const int encW = std::min(h - 2, static_cast<int>(static_cast<float>(midLeft.getWidth()) * 0.44f));
        dataEncoder.setBounds(midLeft.removeFromLeft(encW).withSizeKeepingCentre(encW, std::min(encW, h - 2)));
        midLeft.removeFromLeft(8);

        // Visible Sync Control Stack (Link + Peers / Host Sync)
        auto syncCol = midLeft.reduced(0, 6);
        const int rowH = syncCol.getHeight() / 3;
        btnSyncPrimary.setBounds(syncCol.removeFromTop(rowH).reduced(0, 2));
        btnSyncSecondary.setBounds(syncCol.removeFromTop(rowH).reduced(0, 2));
        lblSyncStatus.setBounds(syncCol.reduced(0, 1));
    }

    area.removeFromLeft(10);

    // 3. Right Master VOLUME knob (~8% width)
    const int volW = std::min(h + 8, static_cast<int>(static_cast<float>(totalW) * 0.085f));
    auto volArea = area.removeFromRight(volW);
    volumeKnob->setBounds(volArea.reduced(4, 2));
    area.removeFromRight(10);

    // 4. Three horizontal 4-button clusters across remaining width (Setup | Per-Step | BAR1-4)
    const int gap = 14;
    const int groupW = (area.getWidth() - gap * 2) / 3;
    const int btnH = std::min(58, h - 14);
    const int btnY = area.getCentreY() - btnH / 2;

    auto layoutRow4 = [&](int startX, FunctionButton* btns[4])
    {
        const int bw = groupW / 4;
        for (int i = 0; i < 4; ++i)
            btns[i]->setBounds(startX + i * bw, btnY, bw, btnH);
    };

    FunctionButton* g1[4] = { &btnPatternSelect, &btnBankSong, &btnStepTap, &btnScaleDirect };
    FunctionButton* g2[4] = { &btnAccent, &btnRatchet, &btnOddsProb, &btnUTime };
    FunctionButton* g3[4] = { barButtons[0].get(), barButtons[1].get(), barButtons[2].get(), barButtons[3].get() };

    layoutRow4(area.getX(), g1);
    layoutRow4(area.getX() + groupW + gap, g2);
    layoutRow4(area.getX() + (groupW + gap) * 2, g3);
}

} // namespace volt10::ui
