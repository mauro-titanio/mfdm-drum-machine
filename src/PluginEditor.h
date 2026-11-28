#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "ui/VoltLookAndFeel.h"
#include "ui/VoicePanels.h"
#include "ui/ControlBarPanel.h"
#include "ui/StepRowPanel.h"
#include <memory>

namespace volt10
{

class Volt10AudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit Volt10AudioProcessorEditor(Volt10AudioProcessor& p);
    ~Volt10AudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    enum class UiMode
    {
        Step = 0,
        Tap,
        TrackSelect,
        PatternSelect,
        BankSelect,
        SongSelect,
        SongEdit,
        LastStep,
        MasterLength,
        Scale,
        Direction,
        Accent,
        Ratchet,
        OddsProb,
        MicroTiming,
        Shuffle,
        Roll,
        Mute,
        Solo,
        Clear,
        ResetTrack,
        Config
    };

    void wireControls();
    void handleStepKeyPress(int key0To15);
    void handleStepKeyRelease(int key0To15);
    void handleEncoderDelta(int delta);
    void handleEncoderPress();
    void showTempDisplay(const juce::String& text, int ticks = 36);
    void updateLedDisplayAndButtons();
    void openSamplesFolderDialog();
    void openBackupSaveDialog();
    void openBackupLoadDialog();
    void openMidiOutMenu();

    void timerCallback() override;

    Volt10AudioProcessor& processorRef;
    ui::VoltLookAndFeel lookAndFeel;

    std::unique_ptr<ui::VoicePanels> voicePanels;
    std::unique_ptr<ui::ControlBarPanel> controlBar;
    std::unique_ptr<ui::StepRowPanel> stepRow;

    // Footer utility buttons (Zone 4)
    juce::TextButton btnSamples { "SAMPLES" };
    juce::TextButton btnBackup  { "BACKUP"  };
    juce::TextButton btnRestore { "RESTORE" };
    juce::TextButton btnMidiOut { "MIDI OUT" };

    std::unique_ptr<juce::FileChooser> fileChooser;

    // Interactive X0X UI state
    UiMode mode = UiMode::Step;
    bool shiftLatched = false;
    bool tapRecording = false;
    int selectedTrack = 0;       // 0..9
    int selectedBar   = 0;       // 0..3
    int editedStepInBar = 0;     // 0..15 (used for RATCHET / ODDS / uTIME)
    int editedSongPart = 0;      // 0..15
    bool songEditRepeats = false;
    int configItemIndex = 0;     // 0..11
    bool configEditingValue = false;

    seq::RollRate currentRollRate = seq::RollRate::Sixteenth;
    uint16_t liveRollMask = 0;
    uint16_t recentVoiceFlashMask = 0;
    int voiceFlashDecayTicks = 0;

    juce::String tempDisplayText;
    int tempDisplayTicks = 0;
    int blinkCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Volt10AudioProcessorEditor)
};

} // namespace volt10
