#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "CustomControls.h"
#include "../Parameters.h"
#include <array>
#include <memory>

namespace volt10::ui
{

class StepRowPanel : public juce::Component
{
public:
    StepRowPanel();

    TransportKeyButton btnStart { "START", VoltTheme::syncGreen   };
    TransportKeyButton btnStop  { "STOP",  VoltTheme::accentAmber };
    TransportKeyButton btnRec   { "REC",   VoltTheme::alertRed    };

    std::array<std::unique_ptr<StepKeyButton>, 16> stepKeys;

    void paint(juce::Graphics& g) override;
    void resized() override;
};

} // namespace volt10::ui
