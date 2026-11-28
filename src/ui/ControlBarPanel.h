#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "CustomControls.h"
#include "../Parameters.h"
#include <array>
#include <functional>
#include <memory>

namespace volt10::ui
{

class ControlBarPanel : public juce::Component
{
public:
    ControlBarPanel(juce::AudioProcessorValueTreeState& apvts, bool isStandaloneApp);

    // Public buttons & widgets for PluginEditor controller wiring
    FunctionButton btnTrackSelect { "TRACK",   "SELECT" };
    FunctionButton btnShuffleRoll { "SHUFFLE", "ROLL"   };
    FunctionButton btnLast        { "LAST",    "M.LEN"  };
    FunctionButton btnClear       { "CLEAR"             };
    FunctionButton btnShift       { "SHIFT",   {}, true };
    FunctionButton btnReset       { "RESET"             };
    FunctionButton btnReload      { "RELOAD"            };
    FunctionButton btnMuteSolo    { "MUTE",    "SOLO"   };

    LedDisplay3Digit ledDisplay;
    DataEncoder dataEncoder;

    // Sync controls (Standalone: Ableton Link + Peer badge + Clock src; Plugin: Host/Internal toggle)
    juce::TextButton btnSyncPrimary;   // Standalone: "LINK OFF/ON" | Plugin: "HOST SYNC" / "INT CLOCK"
    juce::TextButton btnSyncSecondary; // Standalone: "INT/MIDI"    | Plugin: status pill
    juce::Label lblSyncStatus;

    // Setup cluster (4 buttons)
    FunctionButton btnPatternSelect { "PATTERN", "SELECT" };
    FunctionButton btnBankSong      { "BANK",    "SONG"   };
    FunctionButton btnStepTap       { "STEP",    "TAP"    };
    FunctionButton btnScaleDirect   { "SCALE",   "DIRECT" };

    // Per-step cluster (4 buttons)
    FunctionButton btnAccent   { "ACCENT"         };
    FunctionButton btnRatchet  { "RATCHET"        };
    FunctionButton btnOddsProb { "ODDS",   "PROB" };
    FunctionButton btnUTime    { "uTIME"          };

    // Bar selectors (BAR1..BAR4)
    std::array<std::unique_ptr<FunctionButton>, 4> barButtons;

    // Master output volume knob
    std::unique_ptr<VoltKnob> volumeKnob;

    void updateSyncVisuals(bool standalone, bool linkEnabled, std::size_t linkPeers, int syncModeIdx, bool hostLocked);
    void setBlinkPhase(bool hi);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    bool standaloneMode = false;
};

} // namespace volt10::ui
