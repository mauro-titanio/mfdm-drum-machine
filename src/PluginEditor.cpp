#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace volt10
{

Volt10AudioProcessorEditor::Volt10AudioProcessorEditor(Volt10AudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p)
{
    setLookAndFeel(&lookAndFeel);

    voicePanels = std::make_unique<ui::VoicePanels>(
        processorRef.getAPVTS(),
        [this](const juce::String& preview) { showTempDisplay(preview, 24); },
        [this](int voiceIdx)
        {
            if (voiceIdx >= 0 && voiceIdx < kNumVoices)
            {
                selectedTrack = voiceIdx;
                voicePanels->setSelectedVoice(selectedTrack);
                showTempDisplay(kVoiceShortNames[static_cast<size_t>(selectedTrack)], 24);
            }
        });

    controlBar = std::make_unique<ui::ControlBarPanel>(processorRef.getAPVTS(), processorRef.isStandalone());
    stepRow    = std::make_unique<ui::StepRowPanel>();

    addAndMakeVisible(*voicePanels);
    addAndMakeVisible(*controlBar);
    addAndMakeVisible(*stepRow);

    auto styleUtilBtn = [](juce::TextButton& b)
    {
        b.setColour(juce::TextButton::buttonColourId, ui::VoltTheme::panelDarkBg);
        b.setColour(juce::TextButton::textColourOffId, ui::VoltTheme::textSecondary);
    };
    for (auto* b : { &btnSamples, &btnBackup, &btnRestore, &btnMidiOut })
    {
        styleUtilBtn(*b);
        addAndMakeVisible(*b);
    }
    btnMidiOut.setVisible(processorRef.isStandalone());

    wireControls();
    voicePanels->setSelectedVoice(selectedTrack);

    // Scalable Retina window maintaining clean aspect ratio
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(1400.0 / 780.0);
    setResizeLimits(1050, 585, 2240, 1248);
    setSize(1400, 780);

    startTimerHz(30);
}

Volt10AudioProcessorEditor::~Volt10AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void Volt10AudioProcessorEditor::showTempDisplay(const juce::String& text, int ticks)
{
    tempDisplayText = text;
    tempDisplayTicks = ticks;
}

void Volt10AudioProcessorEditor::wireControls()
{
    auto toggleMode = [this](UiMode target)
    {
        if (mode == target)
            mode = UiMode::Step;
        else
            mode = target;
        if (mode != UiMode::Roll && liveRollMask != 0)
        {
            liveRollMask = 0;
            processorRef.setRollState(0, currentRollRate);
        }
    };

    // Function buttons
    controlBar->btnShift.onClick = [this]()
    {
        shiftLatched = !shiftLatched;
    };

    controlBar->btnTrackSelect.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::TrackSelect);
    };

    controlBar->btnShuffleRoll.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            toggleMode(UiMode::Roll);
            showTempDisplay(seq::rollRateLabel(currentRollRate), 36);
        }
        else
        {
            toggleMode(UiMode::Shuffle);
        }
    };

    controlBar->btnLast.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            toggleMode(UiMode::MasterLength);
            showTempDisplay("M" + juce::String(processorRef.getUiWorkingPattern().masterLength).paddedLeft('0', 2), 36);
        }
        else
        {
            toggleMode(UiMode::LastStep);
            const auto len = processorRef.getUiWorkingPattern().tracks[static_cast<size_t>(selectedTrack)].length;
            showTempDisplay("L" + juce::String(len).paddedLeft('0', 2), 36);
        }
    };

    controlBar->btnClear.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::Clear);
        showTempDisplay("CLR", 30);
    };

    controlBar->btnReset.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            toggleMode(UiMode::ResetTrack);
            showTempDisplay("RST", 30);
        }
        else
        {
            processorRef.resetAllTracks();
            showTempDisplay("RST", 24);
        }
    };

    controlBar->btnReload.onClick = [this]()
    {
        shiftLatched = false;
        processorRef.reloadCurrentPattern();
        showTempDisplay("RLD", 30);
    };

    controlBar->btnMuteSolo.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            toggleMode(UiMode::Solo);
            showTempDisplay("SOL", 30);
        }
        else
        {
            toggleMode(UiMode::Mute);
            showTempDisplay("MUT", 30);
        }
    };

    controlBar->btnPatternSelect.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        processorRef.setSongModeEnabled(false, processorRef.getMemory().activeSong);
        toggleMode(UiMode::PatternSelect);
    };

    controlBar->btnBankSong.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            if (mode == UiMode::SongSelect || mode == UiMode::SongEdit)
            {
                processorRef.setSongModeEnabled(false, processorRef.getMemory().activeSong);
                mode = UiMode::Step;
            }
            else
            {
                mode = UiMode::SongSelect;
                showTempDisplay("SNG", 36);
            }
        }
        else
        {
            toggleMode(UiMode::BankSelect);
        }
    };

    controlBar->btnStepTap.onClick = [this]()
    {
        shiftLatched = false;
        if (mode == UiMode::Tap)
        {
            mode = UiMode::Step;
            tapRecording = false;
            showTempDisplay("STP", 24);
        }
        else
        {
            mode = UiMode::Tap;
            showTempDisplay("TAP", 24);
        }
    };

    controlBar->btnScaleDirect.onClick = [this, toggleMode]()
    {
        if (shiftLatched)
        {
            shiftLatched = false;
            toggleMode(UiMode::Direction);
        }
        else
        {
            toggleMode(UiMode::Scale);
        }
    };

    controlBar->btnAccent.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::Accent);
        showTempDisplay("ACC", 24);
    };

    controlBar->btnRatchet.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::Ratchet);
        showTempDisplay("RAT", 24);
    };

    controlBar->btnOddsProb.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::OddsProb);
        showTempDisplay("ODD", 24);
    };

    controlBar->btnUTime.onClick = [this, toggleMode]()
    {
        shiftLatched = false;
        toggleMode(UiMode::MicroTiming);
        showTempDisplay("UTM", 24);
    };

    for (int b = 0; b < 4; ++b)
    {
        controlBar->barButtons[static_cast<size_t>(b)]->onClick = [this, b]()
        {
            selectedBar = b;
            showTempDisplay("BR" + juce::String(b + 1), 20);
        };
    }

    // DATA encoder
    controlBar->dataEncoder.onStep  = [this](int d) { handleEncoderDelta(d); };
    controlBar->dataEncoder.onPress = [this]()      { handleEncoderPress(); };

    // Sync Controls (Standalone: Link + Int/MIDI; Plugin: Host/Internal)
    controlBar->btnSyncPrimary.onClick = [this]()
    {
        if (processorRef.isStandalone())
        {
            const bool next = !processorRef.isAbletonLinkEnabled();
            processorRef.setAbletonLinkEnabled(next);
            showTempDisplay(next ? "LNK" : "INT", 30);
        }
        else
        {
            const int cur = processorRef.getSyncModeIndex();
            const int next = (cur == 0) ? 1 : 0; // Toggle Host (0) <-> Internal (1)
            processorRef.setSyncModeIndex(next);
            showTempDisplay(next == 0 ? "HST" : "INT", 30);
        }
    };

    controlBar->btnSyncSecondary.onClick = [this]()
    {
        if (processorRef.isStandalone())
        {
            const int cur = processorRef.getSyncModeIndex();
            if (cur == static_cast<int>(sync::ClockSource::Midi))
            {
                processorRef.setSyncModeIndex(static_cast<int>(sync::ClockSource::Internal));
                showTempDisplay("INT", 30);
            }
            else
            {
                processorRef.setAbletonLinkEnabled(false);
                processorRef.setSyncModeIndex(static_cast<int>(sync::ClockSource::Midi));
                showTempDisplay("MID", 30);
            }
        }
    };

    // Transport keys (START / STOP / REC)
    stepRow->btnStart.onClick = [this]()
    {
        if (mode == UiMode::SongSelect || mode == UiMode::SongEdit)
            processorRef.setSongModeEnabled(true, processorRef.getMemory().activeSong);
        processorRef.pressStartPause();
    };

    stepRow->btnStop.onClick = [this]()
    {
        processorRef.pressStopReset();
        tapRecording = false;
    };

    stepRow->btnRec.onClick = [this]()
    {
        if (mode == UiMode::Tap)
        {
            tapRecording = !tapRecording;
            showTempDisplay(tapRecording ? "REC" : "TAP", 24);
        }
        else if (mode == UiMode::SongEdit)
        {
            const int sIdx = processorRef.getMemory().activeSong;
            processorRef.saveSong(sIdx, processorRef.getMemory().songs[static_cast<size_t>(sIdx)]);
            showTempDisplay("SAV", 30);
        }
        else
        {
            const auto& mem = processorRef.getMemory();
            processorRef.saveCurrentPatternToSlot(mem.activeBank, mem.activePattern);
            showTempDisplay("SAV", 30);
        }
    };

    // 16 Step Keys
    for (int i = 0; i < 16; ++i)
    {
        stepRow->stepKeys[static_cast<size_t>(i)]->onPress   = [this, i]() { handleStepKeyPress(i); };
        stepRow->stepKeys[static_cast<size_t>(i)]->onRelease = [this, i]() { handleStepKeyRelease(i); };
    }

    // Footer utility buttons
    btnSamples.onClick = [this]() { openSamplesFolderDialog(); };
    btnBackup.onClick  = [this]() { openBackupSaveDialog(); };
    btnRestore.onClick = [this]() { openBackupLoadDialog(); };
    btnMidiOut.onClick = [this]() { openMidiOutMenu(); };
}

void Volt10AudioProcessorEditor::handleStepKeyPress(int key)
{
    // SHIFT + Step 16 = CONFIG menu
    if (shiftLatched && key == 15)
    {
        shiftLatched = false;
        mode = (mode == UiMode::Config) ? UiMode::Step : UiMode::Config;
        configEditingValue = false;
        showTempDisplay("CFG", 30);
        return;
    }

    const int absStep = selectedBar * 16 + key;
    auto& pat = processorRef.getUiWorkingPattern();
    auto& tr  = pat.tracks[static_cast<size_t>(selectedTrack)];

    switch (mode)
    {
        case UiMode::Step:
        {
            auto st = tr.steps[static_cast<size_t>(absStep)];
            const bool twoStep = processorRef.getMemory().config.globalAccentTwoStep;
            if (!twoStep)
            {
                st.active = !st.active;
                st.accented = true;
            }
            else
            {
                if (!st.active)        { st.active = true; st.accented = true; }
                else if (st.accented)  { st.accented = false; }
                else                   { st.active = false; st.accented = true; }
            }
            processorRef.updateStep(selectedTrack, absStep, st);
            break;
        }

        case UiMode::Accent:
        {
            auto st = tr.steps[static_cast<size_t>(absStep)];
            if (!st.active)       { st.active = true; st.accented = true; }
            else if (st.accented) { st.accented = false; }
            else                  { st.active = false; st.accented = true; }
            processorRef.updateStep(selectedTrack, absStep, st);
            break;
        }

        case UiMode::Ratchet:
        case UiMode::OddsProb:
        case UiMode::MicroTiming:
        {
            editedStepInBar = key;
            auto st = tr.steps[static_cast<size_t>(absStep)];
            if (!st.active)
            {
                st.active = true;
                processorRef.updateStep(selectedTrack, absStep, st);
            }
            break;
        }

        case UiMode::Tap:
        {
            if (key < kNumVoices)
            {
                selectedTrack = key;
                voicePanels->setSelectedVoice(selectedTrack);
                processorRef.triggerVoiceManual(key, !shiftLatched, tapRecording);
            }
            break;
        }

        case UiMode::TrackSelect:
        {
            if (key < kNumVoices)
            {
                selectedTrack = key;
                voicePanels->setSelectedVoice(selectedTrack);
                showTempDisplay(kVoiceShortNames[static_cast<size_t>(selectedTrack)], 24);
                mode = UiMode::Step;
            }
            break;
        }

        case UiMode::LastStep:
        {
            processorRef.setTrackLength(selectedTrack, absStep + 1);
            showTempDisplay("L" + juce::String(absStep + 1).paddedLeft('0', 2), 30);
            break;
        }

        case UiMode::MasterLength:
        {
            processorRef.setMasterLength(absStep + 1);
            showTempDisplay("M" + juce::String(absStep + 1).paddedLeft('0', 2), 30);
            break;
        }

        case UiMode::Shuffle:
        {
            processorRef.setTrackShuffle(selectedTrack, key);
            showTempDisplay("S" + juce::String(static_cast<int>(std::lround((key / 15.0) * 99.0))).paddedLeft('0', 2), 28);
            break;
        }

        case UiMode::Roll:
        {
            if (key < kNumVoices)
            {
                liveRollMask |= static_cast<uint16_t>(1u << key);
                processorRef.setRollState(liveRollMask, currentRollRate);
            }
            break;
        }

        case UiMode::Mute:
        {
            if (key < kNumVoices)
            {
                uint16_t m = processorRef.getMuteMask();
                m ^= static_cast<uint16_t>(1u << key);
                processorRef.setMuteMask(m);
            }
            break;
        }

        case UiMode::Solo:
        {
            if (key < kNumVoices)
            {
                uint16_t s = processorRef.getSoloMask();
                s ^= static_cast<uint16_t>(1u << key);
                processorRef.setSoloMask(s);
            }
            break;
        }

        case UiMode::Clear:
        {
            if (key < kNumVoices)
            {
                processorRef.clearTrack(key);
                showTempDisplay("CLR", 24);
            }
            else
            {
                processorRef.clearPattern(processorRef.getMemory().activePattern);
                showTempDisplay("CLP", 24);
            }
            mode = UiMode::Step;
            break;
        }

        case UiMode::ResetTrack:
        {
            if (key < kNumVoices)
            {
                processorRef.resetSingleTrack(key);
                showTempDisplay("RS" + juce::String(key + 1), 24);
            }
            mode = UiMode::Step;
            break;
        }

        case UiMode::BankSelect:
        {
            processorRef.selectBank(key);
            showTempDisplay("B" + juce::String(key + 1).paddedLeft('0', 2), 30);
            mode = UiMode::PatternSelect;
            break;
        }

        case UiMode::PatternSelect:
        {
            if (shiftLatched)
            {
                // Copy current pattern into target slot
                shiftLatched = false;
                processorRef.saveCurrentPatternToSlot(processorRef.getMemory().activeBank, key);
                showTempDisplay("CPY", 30);
            }
            else
            {
                processorRef.selectPattern(key, !processorRef.isTransportPlaying());
                showTempDisplay("P" + juce::String(key + 1).paddedLeft('0', 2), 30);
            }
            break;
        }

        case UiMode::SongSelect:
        {
            auto& mem = processorRef.getMemory();
            mem.activeSong = static_cast<uint8_t>(key);
            auto& song = mem.songs[static_cast<size_t>(key)];
            if (!song.parts[0].enabled)
            {
                song.bankIndex = mem.activeBank;
                song.parts[0] = { mem.activePattern, 1, true };
            }
            editedSongPart = 0;
            songEditRepeats = false;
            mode = UiMode::SongEdit;
            showTempDisplay("S" + juce::String(key + 1).paddedLeft('0', 2), 30);
            break;
        }

        case UiMode::SongEdit:
        {
            editedSongPart = key;
            songEditRepeats = false;
            auto& song = processorRef.getMemory().songs[processorRef.getMemory().activeSong];
            if (!song.parts[static_cast<size_t>(key)].enabled)
                song.parts[static_cast<size_t>(key)] = { 0, 1, true };
            break;
        }

        case UiMode::Config:
        {
            configItemIndex = std::clamp(key, 0, 12);
            configEditingValue = false;
            break;
        }

        case UiMode::Scale:
        case UiMode::Direction:
            break;
    }
}

void Volt10AudioProcessorEditor::handleStepKeyRelease(int key)
{
    if (mode == UiMode::Roll && key < kNumVoices)
    {
        liveRollMask &= static_cast<uint16_t>(~(1u << key));
        processorRef.setRollState(liveRollMask, currentRollRate);
    }
}

void Volt10AudioProcessorEditor::handleEncoderDelta(int delta)
{
    const int absStep = selectedBar * 16 + editedStepInBar;
    auto& pat = processorRef.getUiWorkingPattern();
    auto& tr  = pat.tracks[static_cast<size_t>(selectedTrack)];

    switch (mode)
    {
        case UiMode::LastStep:
        {
            const int nextLen = std::clamp(static_cast<int>(tr.length) + delta, 1, seq::kMaxSteps);
            processorRef.setTrackLength(selectedTrack, nextLen);
            showTempDisplay("L" + juce::String(nextLen).paddedLeft('0', 2), 28);
            break;
        }

        case UiMode::MasterLength:
        {
            const int nextLen = std::clamp(static_cast<int>(pat.masterLength) + delta, 1, seq::kMaxSteps);
            processorRef.setMasterLength(nextLen);
            showTempDisplay("M" + juce::String(nextLen).paddedLeft('0', 2), 28);
            break;
        }

        case UiMode::Scale:
        {
            const int next = std::clamp(static_cast<int>(tr.scale) + delta, 0, 7);
            processorRef.setTrackScale(selectedTrack, static_cast<seq::ScaleDivision>(next));
            showTempDisplay(seq::scaleLabel(static_cast<seq::ScaleDivision>(next)), 28);
            break;
        }

        case UiMode::Direction:
        {
            const int next = std::clamp(static_cast<int>(tr.direction) + delta, 0, 4);
            processorRef.setTrackDirection(selectedTrack, static_cast<seq::PlayDirection>(next));
            showTempDisplay(seq::directionLabel(static_cast<seq::PlayDirection>(next)), 28);
            break;
        }

        case UiMode::Ratchet:
        {
            auto st = tr.steps[static_cast<size_t>(absStep)];
            st.active = true;
            st.ratchet = static_cast<uint8_t>(std::clamp<int>(st.ratchet + delta, 1, 8));
            processorRef.updateStep(selectedTrack, absStep, st);
            showTempDisplay("R " + juce::String(st.ratchet), 28);
            break;
        }

        case UiMode::OddsProb:
        {
            auto st = tr.steps[static_cast<size_t>(absStep)];
            st.active = true;
            st.oddsProb = static_cast<uint8_t>(std::clamp<int>(st.oddsProb + delta, 0, seq::kNumOddsProbValues - 1));
            processorRef.updateStep(selectedTrack, absStep, st);
            showTempDisplay(seq::oddsProbLabel(st.oddsProb), 28);
            break;
        }

        case UiMode::MicroTiming:
        {
            auto st = tr.steps[static_cast<size_t>(absStep)];
            st.active = true;
            st.microTiming = static_cast<int8_t>(std::clamp<int>(st.microTiming + delta * 2, -50, 50));
            processorRef.updateStep(selectedTrack, absStep, st);
            showTempDisplay(juce::String(st.microTiming), 28);
            break;
        }

        case UiMode::Roll:
        {
            const int next = std::clamp(static_cast<int>(currentRollRate) + delta, 0, 3);
            currentRollRate = static_cast<seq::RollRate>(next);
            processorRef.setRollState(liveRollMask, currentRollRate);
            showTempDisplay(seq::rollRateLabel(currentRollRate), 28);
            break;
        }

        case UiMode::SongEdit:
        {
            auto& song = processorRef.getMemory().songs[processorRef.getMemory().activeSong];
            auto& part = song.parts[static_cast<size_t>(editedSongPart)];
            part.enabled = true;
            if (!songEditRepeats)
                part.patternIndex = static_cast<uint8_t>(std::clamp<int>(part.patternIndex + delta, 0, seq::kSongStopPattern));
            else
                part.repeats = static_cast<uint8_t>(std::clamp<int>(part.repeats + delta, 1, 9));
            processorRef.saveSong(processorRef.getMemory().activeSong, song);
            break;
        }

        case UiMode::Config:
        {
            if (!configEditingValue)
            {
                configItemIndex = std::clamp(configItemIndex + delta, 0, 12);
            }
            else
            {
                auto cfg = processorRef.getMemory().config;
                switch (configItemIndex)
                {
                    case 0: // CLK source
                        processorRef.setSyncModeIndex(std::clamp(processorRef.getSyncModeIndex() + delta, 0, 3));
                        break;
                    case 1: // MOT MIDI Out Ch (0=OFF, 1=THR, 2..17=1..16)
                        cfg.midiOutChannel = static_cast<uint8_t>(std::clamp<int>(cfg.midiOutChannel + delta, 0, 17));
                        break;
                    case 2: // MIN MIDI In Ch (0=OFF, 1=OMNI, 2..17=1..16)
                        cfg.midiInChannel = static_cast<uint8_t>(std::clamp<int>(cfg.midiInChannel + delta, 0, 17));
                        break;
                    case 3: // MCK MIDI Clock Out (0=OFF, 1=ON, 2=CON)
                        cfg.midiClockOutMode = static_cast<uint8_t>(std::clamp<int>(cfg.midiClockOutMode + delta, 0, 2));
                        break;
                    case 4: // GAC Global Accent (1-step / 2-step)
                        cfg.globalAccentTwoStep = !cfg.globalAccentTwoStep;
                        break;
                    case 5: // PLD Pattern load
                        cfg.lastPatternLoad = !cfg.lastPatternLoad;
                        break;
                    case 6: // USR User Samples ON/OFF
                        cfg.useUserSamples = !cfg.useUserSamples;
                        break;
                    case 7: // INV Inverted Odds
                        cfg.invertedOdds = !cfg.invertedOdds;
                        break;
                    case 8: // BRF Bar Follow
                        cfg.barFollow = !cfg.barFollow;
                        break;
                    case 9: // BPL Bank BPM Load
                        cfg.bankBpmLoad = !cfg.bankBpmLoad;
                        break;
                    default:
                        break;
                }
                processorRef.applyConfig(cfg);
            }
            break;
        }

        default:
        {
            // Default DATA encoder behavior: adjust BPM
            const float curBpm = processorRef.getEffectiveBpm();
            processorRef.setBpmValue(std::round((curBpm + static_cast<float>(delta)) * 2.0f) * 0.5f);
            break;
        }
    }
}

void Volt10AudioProcessorEditor::handleEncoderPress()
{
    if (mode == UiMode::SongEdit)
    {
        songEditRepeats = !songEditRepeats;
    }
    else if (mode == UiMode::Config)
    {
        if (configItemIndex == 10) // BKP -> Backup dialog
        {
            openBackupSaveDialog();
        }
        else if (configItemIndex == 11) // RST -> Factory Reset
        {
            processorRef.factoryResetMemory();
            showTempDisplay("RST", 36);
        }
        else
        {
            configEditingValue = !configEditingValue;
        }
    }
}

void Volt10AudioProcessorEditor::openSamplesFolderDialog()
{
    auto defaultDir = dsp::CymbalSampleBank::getDefaultUserSamplesDirectory();
    dsp::CymbalSampleBank::ensureUserSampleFoldersExist(defaultDir);

    fileChooser = std::make_unique<juce::FileChooser>(
        "Select VOLT-10 User Samples Folder (containing CRASH/ and RIDE/ 1.wav..10.wav)",
        defaultDir);

    fileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this](const juce::FileChooser& fc)
        {
            const auto folder = fc.getResult();
            if (folder.isDirectory())
            {
                const auto rep = processorRef.loadUserCymbalSamples(folder);
                showTempDisplay(rep.crashLoaded + rep.rideLoaded > 0 ? "USR" : "ERR", 45);
            }
        });
}

void Volt10AudioProcessorEditor::openBackupSaveDialog()
{
    auto defaultFile = seq::PatternStorage::getDefaultMemoryFile().getParentDirectory()
                           .getChildFile("VOLT-10-backup.json");
    fileChooser = std::make_unique<juce::FileChooser>("Save VOLT-10 Memory Backup (JSON)", defaultFile, "*.json");
    fileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != juce::File{})
            {
                const bool ok = processorRef.saveBackupFile(f.withFileExtension(".json"));
                showTempDisplay(ok ? "SAV" : "ERR", 45);
            }
        });
}

void Volt10AudioProcessorEditor::openBackupLoadDialog()
{
    auto defaultDir = seq::PatternStorage::getDefaultMemoryFile().getParentDirectory();
    fileChooser = std::make_unique<juce::FileChooser>("Restore VOLT-10 Memory Backup (JSON)", defaultDir, "*.json");
    fileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile())
            {
                const bool ok = processorRef.loadBackupFile(f);
                showTempDisplay(ok ? "LOD" : "ERR", 45);
            }
        });
}

void Volt10AudioProcessorEditor::openMidiOutMenu()
{
    juce::PopupMenu menu;
    const auto devices = juce::MidiOutput::getAvailableDevices();
    const auto activeId = processorRef.getActiveStandaloneMidiOutputId();

    menu.addItem(1, "None (Disabled)", true, activeId.isEmpty());
    for (int i = 0; i < devices.size(); ++i)
        menu.addItem(i + 2, devices[i].name, true, devices[i].identifier == activeId);

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&btnMidiOut),
                       [this, devices](int chosen)
    {
        if (chosen == 1)
            processorRef.openStandaloneMidiOutput({});
        else if (chosen >= 2 && (chosen - 2) < devices.size())
            processorRef.openStandaloneMidiOutput(devices[chosen - 2].identifier);
    });
}

void Volt10AudioProcessorEditor::updateLedDisplayAndButtons()
{
    using Led = ui::FunctionButton::LedState;

    const bool playing = processorRef.isTransportPlaying();
    const auto& pat = processorRef.getUiWorkingPattern();
    const auto& tr  = pat.tracks[static_cast<size_t>(selectedTrack)];
    const auto& mem = processorRef.getMemory();

    // Bar Follow auto-tracks current playing bar if track > 16 steps
    if (playing && mem.config.barFollow && mode == UiMode::Step)
    {
        const int curStep = processorRef.getSequencerEngine().getCurrentStep(selectedTrack);
        if (tr.length > 16)
            selectedBar = std::clamp(curStep / 16, 0, 3);
    }

    // Update 3-digit LED Display
    juce::String disp;
    if (tempDisplayTicks > 0)
    {
        disp = tempDisplayText;
        --tempDisplayTicks;
    }
    else
    {
        switch (mode)
        {
            case UiMode::LastStep:
                disp = "L" + juce::String(tr.length).paddedLeft('0', 2);
                break;
            case UiMode::MasterLength:
                disp = "M" + juce::String(pat.masterLength).paddedLeft('0', 2);
                break;
            case UiMode::Scale:
                disp = seq::scaleLabel(tr.scale);
                break;
            case UiMode::Direction:
                disp = seq::directionLabel(tr.direction);
                break;
            case UiMode::Ratchet:
                disp = "R " + juce::String(tr.steps[static_cast<size_t>(selectedBar * 16 + editedStepInBar)].ratchet);
                break;
            case UiMode::OddsProb:
                disp = seq::oddsProbLabel(tr.steps[static_cast<size_t>(selectedBar * 16 + editedStepInBar)].oddsProb);
                break;
            case UiMode::MicroTiming:
                disp = juce::String(tr.steps[static_cast<size_t>(selectedBar * 16 + editedStepInBar)].microTiming);
                break;
            case UiMode::Roll:
                disp = seq::rollRateLabel(currentRollRate);
                break;
            case UiMode::BankSelect:
                disp = "B" + juce::String(mem.activeBank + 1).paddedLeft('0', 2);
                break;
            case UiMode::PatternSelect:
                disp = "P" + juce::String(mem.activePattern + 1).paddedLeft('0', 2);
                break;
            case UiMode::SongSelect:
                disp = "SNG";
                break;
            case UiMode::SongEdit:
            {
                const auto& part = mem.songs[mem.activeSong].parts[static_cast<size_t>(editedSongPart)];
                if (!part.enabled) disp = "---";
                else if (part.patternIndex >= seq::kSongStopPattern) disp = "STP";
                else disp = juce::String(part.patternIndex + 1) + "." + juce::String(part.repeats);
                break;
            }
            case UiMode::Config:
            {
                static constexpr const char* kCfgLabels[13] = {
                    "CLK", "MOT", "MIN", "MCK", "GAC", "PLD", "USR", "INV", "BRF", "BPL", "BKP", "RST", "VER"
                };
                if (!configEditingValue)
                {
                    disp = kCfgLabels[std::clamp(configItemIndex, 0, 12)];
                }
                else
                {
                    const auto& c = mem.config;
                    switch (configItemIndex)
                    {
                        case 0: disp = (processorRef.getSyncModeIndex() == 0 ? "HST" : processorRef.getSyncModeIndex() == 2 ? "LNK" : processorRef.getSyncModeIndex() == 3 ? "MID" : "INT"); break;
                        case 1: disp = (c.midiOutChannel == 0 ? "OFF" : c.midiOutChannel == 1 ? "THR" : juce::String(c.midiOutChannel - 1)); break;
                        case 2: disp = (c.midiInChannel == 0 ? "OFF" : c.midiInChannel == 1 ? "OMN" : juce::String(c.midiInChannel - 1)); break;
                        case 3: disp = (c.midiClockOutMode == 0 ? "OFF" : c.midiClockOutMode == 1 ? "ON " : "CON"); break;
                        case 4: disp = c.globalAccentTwoStep ? " 2S" : " 1S"; break;
                        case 5: disp = c.lastPatternLoad ? "ON " : "OFF"; break;
                        case 6: disp = c.useUserSamples ? "ON " : "OFF"; break;
                        case 7: disp = c.invertedOdds ? "ON " : "OFF"; break;
                        case 8: disp = c.barFollow ? "ON " : "OFF"; break;
                        case 9: disp = c.bankBpmLoad ? "ON " : "OFF"; break;
                        case 12: disp = "1.0"; break;
                        default: disp = "OK "; break;
                    }
                }
                break;
            }
            default:
            {
                const int bpmInt = static_cast<int>(std::lround(processorRef.getEffectiveBpm()));
                disp = juce::String(bpmInt);
                break;
            }
        }
    }
    controlBar->ledDisplay.setText(disp);

    // Function button LEDs
    controlBar->btnShift.setLedState(shiftLatched ? Led::On : Led::Off);
    controlBar->btnTrackSelect.setLedState(mode == UiMode::TrackSelect ? Led::On : Led::Off);
    controlBar->btnShuffleRoll.setLedState(mode == UiMode::Shuffle ? Led::On : (mode == UiMode::Roll ? Led::Blink : Led::Off));
    controlBar->btnLast.setLedState(mode == UiMode::LastStep ? Led::On : (mode == UiMode::MasterLength ? Led::Blink : Led::Off));
    controlBar->btnClear.setLedState(mode == UiMode::Clear ? Led::On : Led::Off);
    controlBar->btnReset.setLedState(mode == UiMode::ResetTrack ? Led::Blink : Led::Off);
    controlBar->btnMuteSolo.setLedState(mode == UiMode::Mute ? Led::On : (mode == UiMode::Solo ? Led::Blink : Led::Off));
    controlBar->btnPatternSelect.setLedState(mode == UiMode::PatternSelect ? Led::On : Led::Off);
    controlBar->btnBankSong.setLedState(mode == UiMode::BankSelect ? Led::On : ((mode == UiMode::SongSelect || mode == UiMode::SongEdit) ? Led::Blink : Led::Off));
    controlBar->btnStepTap.setLedState(mode == UiMode::Tap ? Led::On : Led::Off);
    controlBar->btnScaleDirect.setLedState(mode == UiMode::Scale ? Led::On : (mode == UiMode::Direction ? Led::Blink : Led::Off));
    controlBar->btnAccent.setLedState(mode == UiMode::Accent ? Led::On : Led::Off);
    controlBar->btnRatchet.setLedState(mode == UiMode::Ratchet ? Led::On : Led::Off);
    controlBar->btnOddsProb.setLedState(mode == UiMode::OddsProb ? Led::On : Led::Off);
    controlBar->btnUTime.setLedState(mode == UiMode::MicroTiming ? Led::On : Led::Off);

    const int curTrackStep = processorRef.getSequencerEngine().getCurrentStep(selectedTrack);
    const int playingBar = std::clamp(curTrackStep / 16, 0, 3);
    for (int b = 0; b < 4; ++b)
    {
        Led st = Led::Off;
        if (b == selectedBar) st = Led::On;
        else if (playing && b == playingBar && tr.length > 16) st = Led::Blink;
        controlBar->barButtons[static_cast<size_t>(b)]->setLedState(st);
    }

    // Transport LEDs
    stepRow->btnStart.setActive(playing);
    stepRow->btnStop.setActive(!playing);
    stepRow->btnRec.setActive(tapRecording);

    // Step Keys 1..16 dual-intensity LEDs
    const uint16_t actMask = processorRef.getSequencerEngine().consumeVoiceActivityMask();
    if (actMask != 0)
    {
        recentVoiceFlashMask |= actMask;
        voiceFlashDecayTicks = 4;
    }
    else if (voiceFlashDecayTicks > 0 && --voiceFlashDecayTicks == 0)
    {
        recentVoiceFlashMask = 0;
    }

    using KeyLed = ui::StepKeyButton::LedLevel;
    for (int k = 0; k < 16; ++k)
    {
        auto& keyBtn = *stepRow->stepKeys[static_cast<size_t>(k)];
        KeyLed lv = KeyLed::Off;
        bool ph = false;

        switch (mode)
        {
            case UiMode::Mute:
                if (k < kNumVoices)
                {
                    const bool muted = (processorRef.getMuteMask() & (1u << k)) != 0;
                    lv = muted ? KeyLed::Bright : KeyLed::Off;
                    ph = (recentVoiceFlashMask & (1u << k)) != 0;
                }
                break;

            case UiMode::Solo:
                if (k < kNumVoices)
                {
                    const bool soloed = (processorRef.getSoloMask() & (1u << k)) != 0;
                    lv = soloed ? KeyLed::Bright : KeyLed::Off;
                    ph = (recentVoiceFlashMask & (1u << k)) != 0;
                }
                break;

            case UiMode::Shuffle:
                lv = (k <= tr.shuffle) ? KeyLed::Bright : KeyLed::Off;
                break;

            case UiMode::BankSelect:
                lv = (k == mem.activeBank) ? KeyLed::Bright : KeyLed::Off;
                break;

            case UiMode::PatternSelect:
                lv = (k == mem.activePattern) ? KeyLed::Bright : KeyLed::Off;
                break;

            case UiMode::SongSelect:
                lv = mem.songs[static_cast<size_t>(k)].parts[0].enabled ? KeyLed::Dim : KeyLed::Off;
                if (k == mem.activeSong) lv = KeyLed::Bright;
                break;

            case UiMode::SongEdit:
            {
                const auto& song = mem.songs[mem.activeSong];
                lv = song.parts[static_cast<size_t>(k)].enabled ? KeyLed::Dim : KeyLed::Off;
                if (k == editedSongPart) lv = KeyLed::Bright;
                ph = processorRef.isSongModeEnabled() && playing && (k == processorRef.getSequencerEngine().getActiveSongPart());
                break;
            }

            case UiMode::LastStep:
                lv = (selectedBar * 16 + k < tr.length) ? KeyLed::Bright : KeyLed::Off;
                break;

            case UiMode::MasterLength:
                lv = (selectedBar * 16 + k < pat.masterLength) ? KeyLed::Bright : KeyLed::Off;
                break;

            case UiMode::Tap:
            case UiMode::Roll:
            case UiMode::TrackSelect:
                if (k < kNumVoices)
                {
                    lv = (k == selectedTrack) ? KeyLed::Bright : KeyLed::Off;
                    ph = (recentVoiceFlashMask & (1u << k)) != 0;
                }
                break;

            case UiMode::Config:
                lv = (k == configItemIndex) ? KeyLed::Bright : KeyLed::Off;
                break;

            default:
            {
                const int absStep = selectedBar * 16 + k;
                const auto& st = tr.steps[static_cast<size_t>(absStep)];
                if (st.active)
                    lv = st.accented ? KeyLed::Bright : KeyLed::Dim;
                ph = playing && (absStep == curTrackStep);
                break;
            }
        }

        keyBtn.setLedLevel(lv);
        keyBtn.setPlayheadActive(ph);
        keyBtn.setSelectedTrackHighlight(k == selectedTrack);
    }
}

void Volt10AudioProcessorEditor::timerCallback()
{
    ++blinkCounter;
    controlBar->setBlinkPhase((blinkCounter / 8) % 2 == 0);

    voicePanels->setMasterGainReductionDb(processorRef.getMasterGainReductionDb());
    controlBar->updateSyncVisuals(
        processorRef.isStandalone(),
        processorRef.isAbletonLinkEnabled(),
        processorRef.getLinkPeerCount(),
        processorRef.getSyncModeIndex(),
        processorRef.isHostLocked());

    updateLedDisplayAndButtons();
    repaint(getLocalBounds().removeFromBottom(26)); // refresh footer status strip
}

void Volt10AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::VoltTheme::chassisBg);

    // Outer subtle industrial chassis frame
    g.setColour(ui::VoltTheme::accentAmber.withAlpha(0.55f));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(4.0f), 8.0f, 1.2f);

    // Zone 4: Bottom brand & status strip (100% original VOLT-10 identity)
    auto footer = getLocalBounds().reduced(12, 6).removeFromBottom(22);

    g.setColour(ui::VoltTheme::accentAmber);
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    g.drawText("VOLT-10", footer.removeFromLeft(95), juce::Justification::centredLeft);

    const auto& mem = processorRef.getMemory();
    const auto& pat = processorRef.getUiWorkingPattern();
    const auto& tr  = pat.tracks[static_cast<size_t>(selectedTrack)];

    juce::String status = "B" + juce::String(mem.activeBank + 1).paddedLeft('0', 2)
                        + " P" + juce::String(mem.activePattern + 1).paddedLeft('0', 2)
                        + "  |  TRACK: " + juce::String(kVoiceShortNames[static_cast<size_t>(selectedTrack)])
                        + "  |  LEN " + juce::String(tr.length) + " / M" + juce::String(pat.masterLength)
                        + "  |  " + juce::String(seq::directionLabel(tr.direction)).trim()
                        + "  |  " + (mem.config.useUserSamples ? "CYM: USER" : "CYM: FACTORY");

    g.setColour(ui::VoltTheme::textSecondary);
    g.setFont(juce::FontOptions(10.5f, juce::Font::plain));
    g.drawText(status, footer.withTrimmedRight(310), juce::Justification::centredLeft);
}

void Volt10AudioProcessorEditor::resized()
{
    auto b = getLocalBounds().reduced(10, 8);

    // Zone 4: Bottom identity + utility bar (24 px)
    auto footer = b.removeFromBottom(24);
    b.removeFromBottom(4);

    // Footer buttons right-aligned
    auto utilArea = footer.removeFromRight(processorRef.isStandalone() ? 316 : 236);
    const int btnW = 74;
    if (processorRef.isStandalone())
    {
        btnMidiOut.setBounds(utilArea.removeFromLeft(btnW).reduced(2, 2));
        utilArea.removeFromLeft(4);
    }
    btnSamples.setBounds(utilArea.removeFromLeft(btnW).reduced(2, 2));
    utilArea.removeFromLeft(4);
    btnBackup.setBounds(utilArea.removeFromLeft(btnW).reduced(2, 2));
    utilArea.removeFromLeft(4);
    btnRestore.setBounds(utilArea.removeFromLeft(btnW).reduced(2, 2));

    // Proportional 3 main zones: Top Voices (58%) | Middle Control Bar (21%) | Bottom Step Row (21%)
    const int totalH = b.getHeight();
    const int topH = static_cast<int>(static_cast<float>(totalH) * 0.58f);
    const int midH = static_cast<int>(static_cast<float>(totalH) * 0.21f);

    voicePanels->setBounds(b.removeFromTop(topH));
    b.removeFromTop(4);
    controlBar->setBounds(b.removeFromTop(midH));
    b.removeFromTop(4);
    stepRow->setBounds(b);
}

} // namespace volt10
