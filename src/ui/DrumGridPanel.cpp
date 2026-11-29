#include "DrumGridPanel.h"
#include <algorithm>
#include <cmath>

namespace volt10::ui
{

// =============================================================================
// DrumGridCanvas (10 rows x 32 steps vector Drum Grid)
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
                const float probFrac = std::clamp(static_cast<float>(step.probability) / 100.0f, 0.10f, 1.0f);
                const float fillH = std::max(4.0f, (inner.getHeight() - 2.0f) * probFrac);
                auto fillRect = juce::Rectangle<float>(
                    inner.getX() + 1.0f,
                    inner.getBottom() - 1.0f - fillH,
                    inner.getWidth() - 2.0f,
                    fillH);

                // Bright vibrant yellow for Accent, warm industrial amber for normal
                juce::Colour fillCol = step.accent
                    ? juce::Colour(0xFFFFE047)
                    : VoltTheme::accentAmber.darker(0.08f);

                if (!inRange)
                    fillCol = fillCol.withAlpha(0.18f);
                else if (!audible)
                    fillCol = fillCol.withAlpha(0.35f);

                if (isPlayhead)
                    fillCol = fillCol.brighter(0.35f);

                g.setColour(fillCol);
                g.fillRoundedRectangle(fillRect, 2.2f);

                // Top accent cap stripe for extra visual distinction
                if (step.accent && inRange)
                {
                    g.setColour(juce::Colours::white.withAlpha(0.85f));
                    g.fillRect(inner.getX() + 2.0f, inner.getY() + 1.5f, inner.getWidth() - 4.0f, 2.2f);
                }

                // Probability numeric label when < 100% or in PROB mode
                if (inRange && (editMode == GridEditMode::Probability || step.probability < 100) && step.ratchet == 1)
                {
                    g.setColour(step.probability > 55 ? VoltTheme::chassisBg : VoltTheme::textPrimary);
                    g.setFont(juce::FontOptions(8.2f, juce::Font::bold));
                    g.drawFittedText(juce::String(step.probability), inner.toNearestInt(), juce::Justification::centred, 1);
                }

                // Ratchet badge ("2x".."8x")
                if (inRange && step.ratchet > 1)
                {
                    auto badge = inner.withSizeKeepingCentre(inner.getWidth() - 3.0f, 14.0f);
                    g.setColour(VoltTheme::chassisBg.withAlpha(0.85f));
                    g.fillRoundedRectangle(badge, 2.0f);
                    g.setColour(VoltTheme::accentAmberGlow);
                    g.setFont(juce::FontOptions(9.2f, juce::Font::bold));
                    g.drawFittedText(juce::String(step.ratchet) + "x", badge.toNearestInt(), juce::Justification::centred, 1);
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
    draggingVerticalProb = false;
    draggingVerticalRatchet = false;

    auto st = state.getStep(row, col);

    // Right-click in any mode cycles Ratchet (1x..8x)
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

    // Shift + Left Click in any mode toggles Accent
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
        state.setStep(row, col, st);
        repaint();
        return;
    }

    if (editMode == GridEditMode::Probability)
    {
        if (!st.active)
            st.active = true;
        dragStartProb = st.probability;
        draggingVerticalProb = true;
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
        draggingVerticalRatchet = true;
        state.setStep(row, col, st);
        repaint();
        return;
    }

    // Default TRIG mode: toggle active (and remember start prob if user drags vertically!)
    paintTargetActive = !st.active;
    st.active = paintTargetActive;
    if (st.active && st.probability < 10)
        st.probability = 100;
    dragStartProb = st.probability;
    state.setStep(row, col, st);
    repaint();
}

void DrumGridCanvas::mouseDrag(const juce::MouseEvent& e)
{
    if (dragRow < 0 || dragCol < 0 || e.mods.isRightButtonDown())
        return;

    const int dy = dragStartY - e.y;

    // Vertical drag on a cell adjusts Probability (in PROB mode, or in TRIG mode when dragging > 8px vertically on active cell)
    if (draggingVerticalProb || (editMode == GridEditMode::Trigger && paintTargetActive && std::abs(dy) > 10 && std::abs(e.getDistanceFromDragStartX()) < 14))
    {
        draggingVerticalProb = true;
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        const int nextProb = std::clamp(static_cast<int>(dragStartProb) + dy * 2, 10, 100);
        // Snap cleanly to multiples of 5%
        st.probability = static_cast<uint8_t>(std::clamp(((nextProb + 2) / 5) * 5, 10, 100));
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    if (draggingVerticalRatchet)
    {
        auto st = state.getStep(dragRow, dragCol);
        st.active = true;
        const int nextR = std::clamp(static_cast<int>(dragStartRatchet) + dy / 10, 1, 8);
        st.ratchet = static_cast<uint8_t>(nextR);
        state.setStep(dragRow, dragCol, st);
        repaint();
        return;
    }

    // Horizontal stroke painting in TRIG mode
    if (editMode == GridEditMode::Trigger && !e.mods.isShiftDown())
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
    draggingVerticalProb = false;
    draggingVerticalRatchet = false;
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
    if (e.mods.isShiftDown() || editMode == GridEditMode::Probability)
    {
        st.probability = static_cast<uint8_t>(std::clamp(static_cast<int>(st.probability) + dir * 10, 10, 100));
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

    for (auto* b : { &btnModeTrig, &btnModeAccent, &btnModeProb, &btnModeRatchet, &btnRandomize, &btnClearAll })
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

        r.btnMute.onClick = [this, t]() { state.toggleMute(t); refreshFromState(); };
        r.btnSolo.onClick = [this, t]() { state.toggleSolo(t); refreshFromState(); };

        r.stepsPill = std::make_unique<DraggableValuePill>("", 1.0, 32.0, 1.0, 16.0, "", 0, true);
        r.stepsPill->onValueChanged = [this, t](double v)
        {
            state.setTrackLength(t, static_cast<int>(std::lround(v)));
            gridCanvas.repaint();
        };

        r.btnClear.setColour(juce::TextButton::buttonColourId, VoltTheme::panelDarkBg);
        r.btnClear.setColour(juce::TextButton::textColourOffId, VoltTheme::textMuted);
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
    gridCanvas.setEditMode(m);
    auto styleTab = [&](juce::TextButton& b, GridEditMode target)
    {
        const bool active = (m == target);
        b.setColour(juce::TextButton::buttonColourId, active ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
        b.setColour(juce::TextButton::textColourOffId, active ? VoltTheme::chassisBg : VoltTheme::textSecondary);
    };
    styleTab(btnModeTrig,    GridEditMode::Trigger);
    styleTab(btnModeAccent,  GridEditMode::Accent);
    styleTab(btnModeProb,    GridEditMode::Probability);
    styleTab(btnModeRatchet, GridEditMode::Ratchet);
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
                            muted ? VoltTheme::alertRed.darker(0.25f) : VoltTheme::panelDarkBg);
        r.btnMute.setColour(juce::TextButton::textColourOffId,
                            muted ? juce::Colours::white : VoltTheme::textSecondary);

        r.btnSolo.setColour(juce::TextButton::buttonColourId,
                            soloed ? VoltTheme::accentAmber : VoltTheme::panelDarkBg);
        r.btnSolo.setColour(juce::TextButton::textColourOffId,
                            soloed ? VoltTheme::chassisBg : VoltTheme::textSecondary);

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
    g.fillRoundedRectangle(b, 5.0f);
    g.setColour(VoltTheme::panelBorder);
    g.drawRoundedRectangle(b, 5.0f, 1.0f);

    // Sub-toolbar interactive hint
    auto subArea = getLocalBounds().reduced(8, 4).removeFromTop(kSubBarHeight);
    g.setColour(VoltTheme::textMuted);
    g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
    g.drawText("Click: Step   |   Shift+Click: Accent   |   Drag Y: Probability (10-100%)   |   Right-Click / Wheel: Ratchet (1x-8x)",
               subArea.withTrimmedLeft(315).withTrimmedRight(195),
               juce::Justification::centred);

    // Header ruler above track rows
    auto rulerArea = getLocalBounds().reduced(8, 4);
    rulerArea.removeFromTop(kSubBarHeight + 2);
    auto ruler = rulerArea.removeFromTop(kRulerHeight);

    auto leftHeader = ruler.removeFromLeft(kLeftControlsWidth);
    g.setColour(VoltTheme::textMuted);
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("TRACK (CLICK = PLAY)", leftHeader.removeFromLeft(116), juce::Justification::centredLeft);
    g.drawText("STEPS", leftHeader.withTrimmedLeft(18).removeFromLeft(56), juce::Justification::centred);

    ruler.removeFromLeft(6);
    const float stepW = static_cast<float>(ruler.getWidth()) / static_cast<float>(seq::kGridMaxSteps);
    for (int col = 0; col < seq::kGridMaxSteps; ++col)
    {
        const bool isBeatStart = (col % 4 == 0);
        g.setColour(isBeatStart ? VoltTheme::accentAmber : VoltTheme::textMuted);
        g.setFont(juce::FontOptions(isBeatStart ? 9.5f : 8.2f, isBeatStart ? juce::Font::bold : juce::Font::plain));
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

    // Sub-toolbar
    auto sub = area.removeFromTop(kSubBarHeight).reduced(0, 4);
    btnModeTrig.setBounds(sub.removeFromLeft(68));
    sub.removeFromLeft(4);
    btnModeAccent.setBounds(sub.removeFromLeft(74));
    sub.removeFromLeft(4);
    btnModeProb.setBounds(sub.removeFromLeft(68));
    sub.removeFromLeft(4);
    btnModeRatchet.setBounds(sub.removeFromLeft(80));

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

        r.btnName.setBounds(rArea.removeFromLeft(76));
        rArea.removeFromLeft(4);
        r.btnMute.setBounds(rArea.removeFromLeft(24));
        rArea.removeFromLeft(2);
        r.btnSolo.setBounds(rArea.removeFromLeft(24));
        rArea.removeFromLeft(4);
        r.stepsPill->setBounds(rArea.removeFromLeft(60));
        rArea.removeFromLeft(4);
        r.btnClear.setBounds(rArea);
    }
}

} // namespace volt10::ui
