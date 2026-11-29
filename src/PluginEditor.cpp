#include "PluginEditor.h"

namespace volt10
{

Volt10AudioProcessorEditor::Volt10AudioProcessorEditor(Volt10AudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&lookAndFeel);

    topBar = std::make_unique<ui::TopBarComponent>(processorRef.getAPVTS(), processorRef.isStandalone());

    // Page 1 (SYNTH): Exact existing 10-voice + Master hardware panels intact
    voicePanels = std::make_unique<ui::VoicePanels>(
        processorRef.getAPVTS(),
        [](const juce::String&) {},
        [this](int voiceIdx)
        {
            if (voiceIdx >= 0 && voiceIdx < kNumVoices)
                processorRef.getSequencerState().requestManualTrigger(voiceIdx);
        });

    // Page 2 (SEQUENCER): New full-screen 10-track polyrhythmic Drum Grid
    drumGridPanel = std::make_unique<ui::DrumGridPanel>(processorRef.getSequencerState());

    addAndMakeVisible(*topBar);
    addAndMakeVisible(*voicePanels);
    addChildComponent(*drumGridPanel); // Hidden initially until SEQUENCER tab selected

    wireTopBar();
    refreshPresetCombo();
    showPage(0);

    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(1360.0 / 740.0);
    setResizeLimits(1060, 580, 2240, 1220);
    setSize(1360, 740);

    startTimerHz(30);
}

Volt10AudioProcessorEditor::~Volt10AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void Volt10AudioProcessorEditor::wireTopBar()
{
    topBar->onPageSelected = [this](int idx) { showPage(idx); };

    topBar->onPlayStopClicked = [this]() { processorRef.pressPlayStop(); };
    topBar->onResetClicked    = [this]()
    {
        processorRef.resetAllTrackPlayheads();
        if (activePage == 1)
            drumGridPanel->refreshFromState();
    };
    topBar->onBpmChanged      = [this](float bpm) { processorRef.setBpmValue(bpm); };
    topBar->onSwingChanged    = [this](float sw)  { processorRef.setSwingValue(sw); };

    topBar->onSyncButtonClicked = [this]()
    {
        if (processorRef.isStandalone())
            processorRef.setAbletonLinkEnabled(!processorRef.isAbletonLinkEnabled());
        else
            processorRef.setHostSyncEnabled(!processorRef.isHostSyncEnabled());
    };

    topBar->onPresetSelected = [this](const juce::String& name)
    {
        if (processorRef.loadPresetByName(name))
            drumGridPanel->refreshFromState();
    };

    topBar->onSaveClicked = [this]()
    {
        if (processorRef.saveCurrentPreset())
            refreshPresetCombo();
    };

    topBar->onSaveAsClicked = [this]() { promptSavePresetAs(); };

    topBar->onDeleteClicked = [this]()
    {
        const auto cur = processorRef.getPresetManager().getCurrentPresetName();
        if (cur.isNotEmpty() && processorRef.deletePresetByName(cur))
            refreshPresetCombo();
    };
}

void Volt10AudioProcessorEditor::showPage(int pageIndex)
{
    activePage = (pageIndex == 1) ? 1 : 0;
    voicePanels->setVisible(activePage == 0);
    drumGridPanel->setVisible(activePage == 1);
    topBar->setActivePage(activePage);
    if (activePage == 1)
        drumGridPanel->refreshFromState();
}

void Volt10AudioProcessorEditor::refreshPresetCombo()
{
    const auto& pm = processorRef.getPresetManager();
    topBar->refreshPresetList(pm.listPresetNames(), pm.getCurrentPresetName());
}

void Volt10AudioProcessorEditor::promptSavePresetAs()
{
    auto* aw = new juce::AlertWindow("Save Preset As",
                                     "Enter a name for this MFDM - Drum Machine preset:",
                                     juce::MessageBoxIconType::NoIcon,
                                     this);
    aw->addTextEditor("presetName", processorRef.getPresetManager().getCurrentPresetName(), "Preset Name:");
    aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

    juce::Component::SafePointer<Volt10AudioProcessorEditor> safeThis(this);
    aw->enterModalState(true,
                        juce::ModalCallbackFunction::create([safeThis, aw](int result)
                        {
                            if (result == 1 && safeThis != nullptr)
                            {
                                const auto name = aw->getTextEditorContents("presetName").trim();
                                if (name.isNotEmpty())
                                {
                                    safeThis->processorRef.savePresetAs(name);
                                    safeThis->refreshPresetCombo();
                                }
                            }
                        }),
                        true);
}

void Volt10AudioProcessorEditor::timerCallback()
{
    topBar->updateTransportVisuals(
        processorRef.isTransportPlaying(),
        processorRef.getEffectiveBpm(),
        processorRef.getSwingValue(),
        processorRef.isAbletonLinkEnabled(),
        processorRef.getLinkPeerCount(),
        processorRef.isHostSyncEnabled(),
        processorRef.isHostLocked());

    if (activePage == 0)
        voicePanels->setMasterGainReductionDb(processorRef.getMasterGainReductionDb());
    else
        drumGridPanel->refreshFromState();
}

void Volt10AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::VoltTheme::chassisBg);
    g.setColour(ui::VoltTheme::accentAmber.withAlpha(0.45f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(3.0f), 7.0f, 1.2f);
}

void Volt10AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(8, 8);
    topBar->setBounds(area.removeFromTop(68));
    area.removeFromTop(6);

    // Both pages share the exact full main content region cleanly
    voicePanels->setBounds(area);
    drumGridPanel->setBounds(area);
}

} // namespace volt10
