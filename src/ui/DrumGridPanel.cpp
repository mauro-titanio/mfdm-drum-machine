#include "DrumGridPanel.h"
#include <algorithm>
#include <cmath>

namespace volt10::ui
{

// =============================================================================
// DrumGridCanvas (10 rows x 32 steps vector Drum Grid with 5 functional modes)
// =============================================================================
DrumGridCanvas::DrumGridCanvas(seq::GridSequencerState& stateRef)
    : state(stateRef)
{
}

juce::Rectangle<float> DrumGridCanvas::getCellRect(int row, int col) const noexcept
{
    const float w = static_cast<float>(getWidth()) / static_cast<float>(seq::kGridMaxSteps);
    const float h = static_cast<float>(getHeight()) / static_cast<float>(kNumVoices);
    return { static_cast<float>(col) * w, static_cast<float>(row) * h, w, h };
}

bool DrumGridCanvas::hitTestCell(juce::Point<int> pt, int& outRow, int& outCol) const noexcept
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return false;
    const int col = static_cast<int>(std::floor(static_cast<float>(pt.x) * static_cast<float>(seq::kGridMaxSteps)
                                                / static_cast<float>(getWidth())));
    const int row = static_cast<int>(std::floor(static_cast<float>(pt.y) * static_cast<float>(kNumVoices)
                                                / static_cast<float>(getHeight())));
    if (row < 0 || row >= kNumVoices || col < 0 || col >= seq::kGridMaxSteps)
        return false;
    outRow = row;
    outCol = col;
    return true;
}

float DrumGridCanvas::verticalLevelInCell(int row, int yPx) const noexcept
{
    const auto rect = getCellRect(row, 0).reduced(0.0f, 3.0f);
    if (rect.getHeight() <= 1.0f)
        return 0.80f;
    const float frac = (rect.getBottom() - static_cast<float>(yPx)) / rect.getHeight();
    return std::clamp(frac, 0.01f, 1.0f);
}

void DrumGridCanvas::paint(juce::Graphics& g)
{
    g.fillAll(VoltTheme::panelDarkBg);

    for (int row = 0; row < kNumVoices; ++row)
    {
        const int trackLen = state.getTrackLength(row);
        const int playhead = state.getPlayheadStep(row);
        const bool audible = state.isTrackAudible(row);

        for (int col = 0; col < seq::kGridMaxSteps; ++col)
        {
            const auto cellBounds = getCellRect(row, col);
            const auto inner = cellBounds.reduced(1.5f, 2.0f);
            const bool inRange = (col < trackLen);
            const bool altBeat = ((col / 4) % 2) == 1;
            const bool isPlayhead = inRange && (col == playhead);

            // Base cell background (dimmed beyond track STEPS length)
            juce::Colour bg = inRange
                ? (altBeat ? juce::Colour(0xFF1D2129) : juce::Colour(0xFF171A21))
                : juce::Colour(0xFF0E1014);
            if (!audible && inRange)
                bg = bg.darker(0.35f);

            g.setColour(bg);
            g.fillRoundedRectangle(inner, 3.0f);

            const auto step = state.getStep(row, col);
            if (step.active)
            {
                // Mode-specific visual encoding inside each active cell
                float barFrac = 1.0f;
                juce::Colour fillCol = step.accent
                    ? juce::Colour(0xFFFFE047)
                    : VoltTheme::accentAmber.darker(0.06f);

                if (editMode == GridEditMode::Velocity)
                {
                    barFrac = std::clamp(step.velocity, 0.05f, 1.0f);
                    // Subtle warm gradient tint from low vel (deep amber) to high vel (bright gold)
                    fillCol = VoltTheme::accentAmberDim.interpolatedWith(
                        step.accent ? juce::Colour(0xFFFFE047) : VoltTheme::accentAmberGlow,
                        barFrac);
                }
                else if (editMode == GridEditMode::Probability)
                {
                    barFrac = std::clamp(static_cast<float>(step.probability) / 100.0f, 0.10f, 1.0f);
                    fillCol = VoltTheme::accentAmber;
                }
                else if (editMode == GridEditMode::Accent)
                {
                    barFrac = 1.0f;
                    fillCol = step.accent ? juce::Colour(0xFFFFE047) : VoltTheme::accentAmberDim.darker(0.25f);
                }
                else if (editMode == GridEditMode::Ratchet)
                {
                    barFrac = 1.0f;
                    fillCol = (step.ratchet > 1) ? VoltTheme::accentAmber : VoltTheme::accentAmberDim;
                }
                else // GridEditMode::Trigger
                {
                    // Show velocity height subtly (65%..100%) so dynamics remain readable in TRIG mode too
                    barFrac = 0.35f + 0.65f * std::clamp(step.velocity, 0.01f, 1.0f);
                }

                if (!inRange)
                    fillCol = fillCol.withAlpha(0.18f);
                else if (!audible)
                    fillCol = fillCol.withAlpha(0.32f);

                if (isPlayhead)
                    fillCol = fillCol.brighter(0.32f);

                const float fillH = std::max(4.0f, (inner.getHeight() - 2.0f) * barFrac);
                auto fillRect = juce::Rectangle<float>(
                    inner.getX() + 1.0f,
                    inner.getBottom() - 1.0f - fillH,
                    inner.getWidth() - 2.0f,
                    fillH);

                if (editMode == GridEditMode::Ratchet && inRange && step.ratchet > 1)
                {
                    // Draw subdivided vertical pulse bars corresponding to ratchet count (2x..8x)
                    const int rCount = std::clamp<int>(step.ratchet, 1, 8);
                    const float subW = (fillRect.getWidth() - static_cast<float>(rCount - 1)) / static_cast<float>(rCount);
                    g.setColour(fillCol);
                    for (int r = 0; r < rCount; ++r)
                    {
                        g.fillRoundedRectangle(fillRect.getX() + static_cast<float>(r) * (subW + 1.0f),
                                               fillRect.getY(),
                                               std::max(1.2f, subW),
                                               fillRect.getHeight(), 1.0f);
                    }
                }
                else
                {
                    g.setColour(fillCol);
                    g.fillRoundedRectangle(fillRect, 2.2f);
                }

                // Bright top accent cap stripe on accented steps
                if (step.accent && inRange && editMode != GridEditMode::Probability)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.90f));
                    g.fillRect(inner.getX() + 2.0f, inner.getY() + 1.5f, inner.getWidth() - 4.0f, 2.4f);
                }

                // Mode-specific crisp text overlay
                if (inRange)
                {
                    if (editMode == GridEditMode::Velocity)
                    {
                        const int vPct = static_cast<int>(std::lround(step.velocity * 100.0f));
                        g.setColour(vPct > 55 ? VoltTheme::chassisBg : VoltTheme::textPrimary);
                        g.setFont(VoltTheme::monoFont(8.4f, juce::Font::bold));
                        g.drawFittedText(juce::String(vPct), inner.toNearestInt(), juce::Justification::centred, 1);
                    }
                    else if (editMode == GridEditMode::Probability)
                    {
                        g.setColour(step.probability > 55 ? VoltTheme::chassisBg : VoltTheme::textPrimary);
                        g.setFont(VoltTheme::monoFont(8.4f, juce::Font::bold));
                        g.drawFittedText(juce::String(step.probability), inner.toNearestInt(), juce::Justification::centred, 1);
                    }
                    else if (editMode == GridEditMode::Accent && step.accent)
                    {
                        g.setColour(VoltTheme::chassisBg);
                        g.setFont(VoltTheme::monoFont(9.5f, juce::Font::bold));
                        g.drawFittedText("A", inner.toNearestInt(), juce::Justification::centred, 1);
                    }
                    else if (editMode == GridEditMode::Ratchet || step.ratchet > 1)
                    {
                        auto badge = inner.withSizeKeepingCentre(inner.getWidth() - 3.0f, 14.0f);
                        g.setColour(VoltTheme::chassisBg.withAlpha(0.84f));
                        g.fillRoundedRectangle(badge, 2.0f);
                        g.setColour(step.ratchet > 1 ? VoltTheme::accentAmberGlow : VoltTheme::textSecondary);
                        g.setFont(VoltTheme::monoFont(8.8f, juce::Font::bold));
                        g.drawFittedText(juce::String(step.ratchet) + "x", badge.toNearestInt(), juce::Justification::centred, 1);
                    }
                    else if (editMode == GridEditMode::Trigger && step.probability < 100)
                    {
                        g.setColour(VoltTheme::chassisBg);
                        g.setFont(VoltTheme::monoFont(7.8f, juce::Font::bold));
                        g.drawFittedText(juce::String(step.probability) + "%", inner.toNearestInt(), juce::Justification::centred, 1);
                    }
                }
            }

            // Independent per-row playhead overlay
            if (isPlayhead)
            {
                g.setColour(VoltTheme::accentAmberGlow.withAlpha(step.active ? 0.35f : 0.24f));
                g.fillRoundedRectangle(inner, 3.0f);
                g.setColour(VoltTheme::accentAmberGlow);
                g.drawRoundedRectangle(inner, 3.0f, 1.8f);
            }
            else
            {
                g.setColour(inRange ? VoltTheme::panelBorder.withAlpha(0.75f) : VoltTheme::panelBorder.withAlpha(0.25f));
                g.drawRoundedRectangle(inner, 3.0f, 0.8f);
            }
        }

        // Crisp vertical end-of-loop marker after trackLen when trackLen < 32
        if (trackLen < seq::kGridMaxSteps)
        {
            const auto endCell = getCellRect(row, trackLen);
            g.setColour(VoltTheme::accentAmber.withAlpha(0.85f));
            g.fillRect(endCell.getX() - 1.0f, endCell.getY() + 2.0f, 2.2f, endCell.getHeight() - 4.0f);
        }
    }

    // Subtle vertical bar markers every 4 steps
    for (int col = 4; col < seq::kGridMaxSteps; col += 4)
    {
        const float x = getCellRect(0, col).getX();
        const bool isBar = (col % 16 == 0);
        g.setColour(isBar ? VoltTheme::accentAmber.withAlpha(0.35f) : VoltTheme::dividerLine.withAlpha(0.45f));
        g.drawVerticalLine(static_cast<int>(std::round(x)), 0.0f, static_cast<float>(getHeight()));
    }
}

void DrumGridCanvas::mouseDown(const juce::MouseEvent& e)
{
    int row = -1, col = -1;
    if (!hitTestCell(e.getPosition(), row, col))
        return;

    dragRow = row;
    dragCol = col;
    dragStartY = e.y;
    draggingVerticalValue = false;

    auto st = state.getStep(row, col);

    // Right-click in ANY mode cycles Ratchet (1x..8x)
    if (e.mods.isRightButtonDown())
    {
        if (!st.active)
        {
            st.active = true;
            st.ratchet = 2;
        }
        else
        {
            st.ratchet = static_cast<uint8_t>((st.ratchet % 8) + 1);
        }
        state.setStep(row, col, st);
        repaint();
        return;
    }

    // Shift + Left Click shortcut always toggles Accent
    if (e.mods.isShiftDown() || editMode == GridEditMode::Accent)
    {
        if (!st.active)
        {
            st.active = true;
            st.accent = true;
        }
        else
        {
            st.accent = !st.accent;
        }
        paintTargetAccent = st.accent;
        state.setStep(row, col, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Velocity)
    {
        st.active = true;
        st.velocity = verticalLevelInCell(row, e.y);
        dragStartVel = st.velocity;
        draggingVerticalValue = true;
        state.setStep(row, col, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Probability)
    {
        st.active = true;
        const int rawPct = static_cast<int>(std::lround(verticalLevelInCell(row, e.y) * 100.0f));
        st.probability = static_cast<uint8_t>(std::clamp(((rawPct + 2) / 5) * 5, 10, 100));
        dragStartProb = st.probability;
        draggingVerticalValue = true;
        state.setStep(row, col, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Ratchet)
    {
        if (!st.active)
        {
            st.active = true;
            st.ratchet = 2;
        }
        else
        {
            st.ratchet = static_cast<uint8_t>((st.ratchet % 8) + 1);
        }
        dragStartRatchet = st.ratchet;
        draggingVerticalValue = true;
        state.setStep(row, col, st);
        repaint();
        return;
    }

    // Default TRIG mode: toggle active/inactive; horizontal drag paints/erases
    paintTargetActive = !st.active;
    st.active = paintTargetActive;
    if (st.active)
    {
        if (st.probability < 10) st.probability = 100;
        if (st.velocity < 0.01f) st.velocity = 0.80f;
    }
    dragStartProb = st.probability;
    state.setStep(row, col, st);
    repaint();
}

void DrumGridCanvas::mouseDrag(const juce::MouseEvent& e)
{
    if (dragRow < 0 || dragCol < 0 || e.mods.isRightButtonDown())
        return;

    const int dy = dragStartY - e.y;

    if (editMode == GridEditMode::Velocity)
    {
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        st.velocity = std::clamp(dragStartVel + static_cast<float>(dy) * 0.012f, 0.01f, 1.0f);
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Probability)
    {
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        const int nextProb = std::clamp(static_cast<int>(dragStartProb) + dy * 2, 10, 100);
        st.probability = static_cast<uint8_t>(std::clamp(((nextProb + 2) / 5) * 5, 10, 100));
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Ratchet)
    {
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        const int nextR = std::clamp(static_cast<int>(dragStartRatchet) + dy / 10, 1, 8);
        st.ratchet = static_cast<uint8_t>(nextR);
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Accent)
    {
        int row = -1, col = -1;
        if (hitTestCell(e.getPosition(), row, col))
        {
            auto st = state.getStep(row, col);
            if (st.active && st.accent != paintTargetAccent)
            {
                st.accent = paintTargetAccent;
                state.setStep(row, col, st);
                repaint();
            }
        }
        return;
    }

    // TRIG mode: vertical drag adjusts probability shortcut if moving straight up/down, else horizontal paint
    if (draggingVerticalValue || (paintTargetActive && std::abs(dy) > 12 && std::abs(e.getDistanceFromDragStartX()) < 10))
    {
        draggingVerticalValue = true;
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        const int nextProb = std::clamp(static_cast<int>(dragStartProb) + dy * 2, 10, 100);
        st.probability = static_cast<uint8_t>(std::clamp(((nextProb + 2) / 5) * 5, 10, 100));
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    if (!e.mods.isShiftDown())
    {
        int row = -1, col = -1;
        if (hitTestCell(e.getPosition(), row, col))
        {
            auto st = state.getStep(row, col);
            if (st.active != paintTargetActive)
            {
                st.active = paintTargetActive;
                state.setStep(row, col, st);
                repaint();
            }
        }
    }
}

void DrumGridCanvas::mouseUp(const juce::MouseEvent&)
{
    dragRow = -1;
    dragCol = -1;
    draggingVerticalValue = false;
}

void DrumGridCanvas::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    int row = -1, col = -1;
    if (!hitTestCell(e.getPosition(), row, col) || std::abs(wheel.deltaY) < 0.001f)
        return;

    auto st = state.getStep(row, col);
    if (!st.active)
        st.active = true;

    const int dir = (wheel.deltaY > 0.0f) ? 1 : -1;
    if (editMode == GridEditMode::Velocity)
    {
        st.velocity = std::clamp(st.velocity + static_cast<float>(dir) * 0.05f, 0.01f, 1.0f);
    }
    else if (editMode == GridEditMode::Probability || e.mods.isShiftDown())
    {
        st.probability = static_cast<uint8_t>(std::clamp(static_cast<int>(st.probability) + dir * 5, 10, 100));
    }
    else
    {
        st.ratchet = static_cast<uint8_t>(std::clamp(static_cast<int>(st.ratchet) + dir, 1, 8));
    }
    state.setStep(row, col, st);
    repaint();
}

// =============================================================================
// DrumGridPanel (Page 2: SEQUENCER)
// =============================================================================
DrumGridPanel::DrumGridPanel(seq::GridSequencerState& stateRef)
    : state(stateRef), gridCanvas(stateRef)
{
    btnModeTrig.onClick    = [this]() { setEditMode(GridEditMode::Trigger); };
    btnModeVel.onClick     = [this]() { setEditMode(GridEditMode::Velocity); };
    btnModeAccent.onClick  = [this]() { setEditMode(GridEditMode::Accent); };
    btnModeProb.onClick    = [this]() { setEditMode(GridEditMode::Probability); };
    btnModeRatchet.onClick = [this]() { setEditMode(GridEditMode::Ratchet); };

    btnRandomize.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
    btnRandomize.setColour(juce::TextButton::textColourOffId, VoltTheme::accentAmber);
    btnRandomize.onClick = [this]()
    {
        randomSeedCounter = randomSeedCounter * 1664525u + 1013904223u;
        state.randomizeSubtle(randomSeedCounter);
        gridCanvas.repaint();
    };

    btnClearAll.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
    btnClearAll.setColour(juce::TextButton::textColourOffId, VoltTheme::alertRed.brighter(0.25f));
    btnClearAll.onClick = [this]()
    {
        state.clearAll();
        gridCanvas.repaint();
    };

    for (auto* b : { &btnModeTrig, &btnModeVel, &btnModeAccent, &btnModeProb, &btnModeRatchet, &btnRandomize, &btnClearAll })
        addAndMakeVisible(*b);

    for (int t = 0; t < kNumVoices; ++t)
    {
        auto& r = rows[static_cast<size_t>(t)];
        r.btnName.setButtonText(kVoiceShortNames[static_cast<size_t>(t)]);
        r.btnName.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
        r.btnName.setColour(juce::TextButton::textColourOffId, VoltTheme::textPrimary);
        r.btnName.onClick = [this, t]()
        {
            state.requestManualTrigger(t);
            rows[static_cast<size_t>(t)].auditionFlashTicks = 5;
        };

        r.btnMute.setTooltip("Mute track");
        r.btnMute.onClick = [this, t]() { state.toggleMute(t); refreshFromState(); };

        r.btnSolo.setTooltip("Solo track");
        r.btnSolo.onClick = [this, t]() { state.toggleSolo(t); refreshFromState(); };

        r.stepsPill = std::make_unique<DraggableValuePill>("", 1.0, 32.0, 1.0, 16.0, "", 0, true);
        r.stepsPill->setTooltip("Track step length (1-32): click -/+, drag vertically, or scroll wheel");
        r.stepsPill->onValueChanged = [this, t](double v)
        {
            state.setTrackLength(t, static_cast<int>(std::lround(v)));
            gridCanvas.repaint();
        };

        r.btnClear.setTooltip("Clear track steps");
        r.btnClear.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
        r.btnClear.setColour(juce::TextButton::textColourOffId, VoltTheme::textSecondary);
        r.btnClear.onClick = [this, t]()
        {
            state.clearTrack(t);
            gridCanvas.repaint();
        };

        addAndMakeVisible(r.btnName);
        addAndMakeVisible(r.btnMute);
        addAndMakeVisible(r.btnSolo);
        addAndMakeVisible(*r.stepsPill);
        addAndMakeVisible(r.btnClear);
    }

    addAndMakeVisible(gridCanvas);
    setEditMode(GridEditMode::Trigger);
    refreshFromState();
}

void DrumGridPanel::setEditMode(GridEditMode m)
{
    currentMode = m;
    gridCanvas.setEditMode(m);

    auto styleTab = [&](juce::TextButton& b, GridEditMode target)
    {
        const bool active = (m == target);
        b.setColour(juce::TextButton::buttonColourId, active ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
        b.setColour(juce::TextButton::textColourOffId, active ? VoltTheme::chassisBg : VoltTheme::textSecondary);
    };
    styleTab(btnModeTrig,    GridEditMode::Trigger);
    styleTab(btnModeVel,     GridEditMode::Velocity);
    styleTab(btnModeAccent,  GridEditMode::Accent);
    styleTab(btnModeProb,    GridEditMode::Probability);
    styleTab(btnModeRatchet, GridEditMode::Ratchet);
    repaint();
}

juce::String DrumGridPanel::getModeHelpText() const
{
    switch (currentMode)
    {
        case GridEditMode::Trigger:
            return "TRIG: Click toggles step  |  Drag horizontally paints  |  Shift+Click: Accent  |  Right-Click: Ratchet";
        case GridEditMode::Velocity:
            return "VEL: Click or drag vertically on any step to set velocity (1%-100%)  |  Wheel adjusts +/-5%";
        case GridEditMode::Accent:
            return "ACCENT: Click or drag across steps to toggle Accent (bright highlight + dynamic boost)";
        case GridEditMode::Probability:
            return "PROB: Click or drag vertically on any step to set trigger probability (10%-100%)  |  Wheel +/-5%";
        case GridEditMode::Ratchet:
            return "RATCHET: Click, drag vertically, or scroll wheel on any step to set repeats (1x-8x)";
    }
    return {};
}

void DrumGridPanel::refreshFromState()
{
    for (int t = 0; t < kNumVoices; ++t)
    {
        auto& r = rows[static_cast<size_t>(t)];
        const bool muted = state.isMuted(t);
        const bool soloed = state.isSoloed(t);
        const int len = state.getTrackLength(t);

        if (r.auditionFlashTicks > 0)
        {
            --r.auditionFlashTicks;
            r.btnName.setColour(juce::TextButton::buttonColourId, VoltTheme::accentAmber);
            r.btnName.setColour(juce::TextButton::textColourOffId, VoltTheme::chassisBg);
        }
        else
        {
            r.btnName.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
            r.btnName.setColour(juce::TextButton::textColourOffId,
                                state.isTrackAudible(t) ? VoltTheme::textPrimary : VoltTheme::textMuted);
        }

        r.btnMute.setColour(juce::TextButton::buttonColourId,
                            muted ? VoltTheme::alertRed.darker(0.20f) : VoltTheme::panelDarkBg);
        r.btnMute.setColour(juce::TextButton::textColourOffId,
                            muted ? juce::Colours::white : VoltTheme::textPrimary);

        r.btnSolo.setColour(juce::TextButton::buttonColourId,
                            soloed ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
        r.btnSolo.setColour(juce::TextButton::textColourOffId,
                            soloed ? VoltTheme::chassisBg : VoltTheme::textPrimary);

        if (!r.stepsPill->isMouseButtonDown())
            r.stepsPill->setValue(static_cast<double>(len), false);
        r.stepsPill->setHighlight(len != 16);
    }

    gridCanvas.repaint();
}

void DrumGridPanel::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);
    g.setColour(VoltTheme::panelBg);
    g.fillRoundedRectangle(b, 4.0f);
    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(b, 4.0f, 1.0f);

    // Dynamic context-sensitive help bar
    auto subArea = getLocalBounds().reduced(8, 4).removeFromTop(kSubBarHeight);
    g.setColour(VoltTheme::textSecondary);
    g.setFont(juce::FontOptions(10.5f, juce::Font::plain));
    g.drawFittedText(getModeHelpText(),
                     subArea.withTrimmedLeft(352).withTrimmedRight(195),
                     juce::Justification::centred, 1);

    // Header ruler above track rows
    auto rulerArea = getLocalBounds().reduced(8, 4);
    rulerArea.removeFromTop(kSubBarHeight + 2);
    auto ruler = rulerArea.removeFromTop(kRulerHeight);

    auto leftHeader = ruler.removeFromLeft(kLeftControlsWidth);
    g.setColour(VoltTheme::textMuted);
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("TRACK", leftHeader.removeFromLeft(76), juce::Justification::centredLeft);
    g.drawText("M / S", leftHeader.removeFromLeft(56), juce::Justification::centred);
    g.drawText("STEPS", leftHeader.removeFromLeft(84), juce::Justification::centred);
    g.drawText("CLR",   leftHeader,                  juce::Justification::centred);

    ruler.removeFromLeft(6);
    const float stepW = static_cast<float>(ruler.getWidth()) / static_cast<float>(seq::kGridMaxSteps);
    for (int col = 0; col < seq::kGridMaxSteps; ++col)
    {
        const bool isBeatStart = (col % 4 == 0);
        g.setColour(isBeatStart ? VoltTheme::accentAmber : VoltTheme::textMuted);
        g.setFont(VoltTheme::monoFont(isBeatStart ? 9.5f : 8.2f, isBeatStart ? juce::Font::bold : juce::Font::plain));
        auto cell = juce::Rectangle<int>(
            ruler.getX() + static_cast<int>(std::round(static_cast<float>(col) * stepW)),
            ruler.getY(),
            static_cast<int>(std::round(stepW)),
            ruler.getHeight());
        g.drawFittedText(juce::String(col + 1), cell, juce::Justification::centred, 1);
    }
}

void DrumGridPanel::resized()
{
    auto area = getLocalBounds().reduced(8, 4);

    // Sub-toolbar: 5 mode buttons left + RANDOMIZE & CLEAR ALL right
    auto sub = area.removeFromTop(kSubBarHeight).reduced(0, 4);
    btnModeTrig.setBounds(sub.removeFromLeft(58));
    sub.removeFromLeft(4);
    btnModeVel.setBounds(sub.removeFromLeft(52));
    sub.removeFromLeft(4);
    btnModeAccent.setBounds(sub.removeFromLeft(68));
    sub.removeFromLeft(4);
    btnModeProb.setBounds(sub.removeFromLeft(58));
    sub.removeFromLeft(4);
    btnModeRatchet.setBounds(sub.removeFromLeft(74));

    btnClearAll.setBounds(sub.removeFromRight(86));
    sub.removeFromRight(6);
    btnRandomize.setBounds(sub.removeFromRight(94));

    area.removeFromTop(kRulerHeight + 2);

    auto leftCol = area.removeFromLeft(kLeftControlsWidth);
    area.removeFromLeft(6);
    gridCanvas.setBounds(area);

    const float rowH = static_cast<float>(leftCol.getHeight()) / static_cast<float>(kNumVoices);
    for (int t = 0; t < kNumVoices; ++t)
    {
        const int y0 = leftCol.getY() + static_cast<int>(std::round(static_cast<float>(t) * rowH));
        const int y1 = (t + 1 == kNumVoices)
            ? leftCol.getBottom()
            : (leftCol.getY() + static_cast<int>(std::round(static_cast<float>(t + 1) * rowH)));

        auto rArea = juce::Rectangle<int>(leftCol.getX(), y0, leftCol.getWidth(), y1 - y0).reduced(0, 3);
        auto& r = rows[static_cast<size_t>(t)];

        r.btnName.setBounds(rArea.removeFromLeft(74));
        rArea.removeFromLeft(4);
        r.btnMute.setBounds(rArea.removeFromLeft(26));
        rArea.removeFromLeft(3);
        r.btnSolo.setBounds(rArea.removeFromLeft(26));
        rArea.removeFromLeft(4);
        r.stepsPill->setBounds(rArea.removeFromLeft(80));
        rArea.removeFromLeft(4);
        r.btnClear.setBounds(rArea); // ~31px wide -> crisp centered "X"
    }
}

} // namespace volt10::ui
