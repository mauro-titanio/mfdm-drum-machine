#include "VoicePanels.h"

namespace volt10::ui
{

// =============================================================================
// VoiceModulePanel
// =============================================================================
VoiceModulePanel::VoiceModulePanel(const juce::String& titleText, int numColumns, int voiceIdx, bool alternateTint)
    : title(titleText), cols(std::max(1, numColumns)), voiceIndex(voiceIdx), altBackground(alternateTint)
{
}

void VoiceModulePanel::setCell(int col, int row, std::unique_ptr<juce::Component> comp)
{
    if (!comp)
        return;
    addAndMakeVisible(*comp);
    cells.push_back({ col, row, std::move(comp) });
}

void VoiceModulePanel::mouseDown(const juce::MouseEvent& e)
{
    if (voiceIndex >= 0 && e.y <= 28 && onHeaderClicked)
        onHeaderClicked(voiceIndex);
}

void VoiceModulePanel::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(1.5f);

    // Subtle alternating industrial backgrounds (#181A1F vs #1D2026) reinforce module separation
    g.setColour(altBackground ? juce::Colour(0xFF1D2026) : juce::Colour(0xFF181A1F));
    g.fillRoundedRectangle(b, 4.0f);

    // Top amber accent stripe
    auto topBar = b.removeFromTop(4.5f);
    g.setColour(selected ? VoltTheme::accentAmberGlow : VoltTheme::accentAmber);
    g.fillRoundedRectangle(topBar, 2.0f);

    // Header title
    auto titleArea = b.removeFromTop(22.0f);
    g.setColour(selected ? VoltTheme::accentAmberGlow : VoltTheme::accentAmber);
    juce::Font hf(juce::FontOptions(10.5f, juce::Font::bold));
    hf.setExtraKerningFactor(0.06f);
    g.setFont(hf);
    g.drawFittedText(title, titleArea.toNearestInt(), juce::Justification::centred, 1);

    // Subtle separator under header
    g.setColour(VoltTheme::panelBorder.withAlpha(0.75f));
    g.drawHorizontalLine(static_cast<int>(titleArea.getBottom()), b.getX() + 6.0f, b.getRight() - 6.0f);

    // Crisp outer border
    g.setColour(selected ? VoltTheme::accentAmber.withAlpha(0.85f) : VoltTheme::panelBorder);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 4.0f, selected ? 1.4f : 1.0f);
}

void VoiceModulePanel::resized()
{
    auto area = getLocalBounds().reduced(4, 6);
    area.removeFromTop(26); // accent bar + title

    const int cellW = area.getWidth() / cols;
    const int cellH = area.getHeight() / 4;

    for (auto& c : cells)
    {
        auto cellBounds = juce::Rectangle<int>(
            area.getX() + c.col * cellW,
            area.getY() + c.row * cellH,
            cellW, cellH).reduced(2, 2);
        c.comp->setBounds(cellBounds);
    }
}

// =============================================================================
// VoicePanels (All 10 Voices + Master Section in 9 proportional hardware strips)
// =============================================================================
VoicePanels::VoicePanels(juce::AudioProcessorValueTreeState& apvts,
                         std::function<void(const juce::String&)> onParamPreview,
                         std::function<void(int voiceIdx)> onVoiceSelected)
{
    using namespace ParamIDs;

    auto mkKnob = [&](const char* id, const char* lbl, bool silver = false, bool bipolar = false, bool levelHl = false)
    {
        auto k = std::make_unique<VoltKnob>(apvts, id, lbl, silver, bipolar, levelHl);
        k->setOnValuePreview(onParamPreview);
        return k;
    };

    auto mkSw = [&](const char* id, const char* lbl, juce::StringArray posLabels, std::vector<int> vals, bool isBool = false)
    {
        auto s = std::make_unique<VoltToggleSwitch>(apvts, id, lbl, std::move(posLabels), std::move(vals), isBool);
        s->setOnValuePreview(onParamPreview);
        return s;
    };

    // 0: BASS DRUM 1 (2 cols) — even tint
    {
        auto m = std::make_unique<VoiceModulePanel>("BASS DRUM 1", 2, VoiceBD1, false);
        m->setCell(0, 0, mkKnob(bd1Pitch,      "PITCH", true));
        m->setCell(1, 0, mkKnob(bd1Decay,      "DECAY"));
        m->setCell(0, 1, mkKnob(bd1PitchDecay, "PITCH DECAY"));
        m->setCell(1, 1, mkKnob(bd1SubLevel,   "SUB LEVEL"));
        m->setCell(0, 2, mkKnob(bd1DecAmt,     "DEC AMT"));
        m->setCell(1, 2, mkSw  (bd1Wave,       "WAVE", { "SINE", "SQR" }, { 0, 1 }));
        m->setCell(0, 3, mkKnob(bd1ClickLevel, "CLICK LEVEL"));
        m->setCell(1, 3, mkKnob(bd1Level,      "LEVEL", true, false, true));
        modules[0] = std::move(m);
    }

    // 1: BD 2 (1 col) — odd tint
    {
        auto m = std::make_unique<VoiceModulePanel>("BD 2", 1, VoiceBD2, true);
        m->setCell(0, 0, mkKnob(bd2Pitch, "PITCH", true));
        m->setCell(0, 1, mkKnob(bd2Decay, "DECAY"));
        m->setCell(0, 2, mkKnob(bd2Tone,  "TONE"));
        m->setCell(0, 3, mkKnob(bd2Level, "LEVEL", true, false, true));
        modules[1] = std::move(m);
    }

    // 2: MACHINE (3 cols) — even tint
    {
        auto m = std::make_unique<VoiceModulePanel>("MACHINE", 3, VoiceMachine, false);
        m->setCell(0, 0, mkKnob(macMembrPitch, "MEMBR. PITCH", true));
        m->setCell(1, 0, mkKnob(macDetune,     "DETUNE", false, true));
        m->setCell(2, 0, mkKnob(macNoisePitch, "NOISE PITCH", true));
        m->setCell(0, 1, mkKnob(macMembr1Lvl,  "MEMBR 1 LVL"));
        m->setCell(1, 1, mkKnob(macMembr2Lvl,  "MEMBR 2 LVL"));
        m->setCell(2, 1, mkKnob(macNoiseDecay, "NOISE DECAY"));
        m->setCell(0, 2, mkKnob(macPitchDecay, "PITCH DECAY"));
        m->setCell(1, 2, mkKnob(macMembrDecay, "MEMBR DECAY"));
        m->setCell(2, 2, mkKnob(macNoiseLevel, "NOISE LEVEL", true));
        m->setCell(0, 3, mkKnob(macDecAmt,     "DEC AMT"));
        m->setCell(1, 3, mkKnob(macClickLevel, "CLICK LEVEL"));
        m->setCell(2, 3, mkKnob(macLevel,      "LEVEL", true, false, true));
        modules[2] = std::move(m);
    }

    // 3: SNARE DRUM (2 cols) — odd tint
    {
        auto m = std::make_unique<VoiceModulePanel>("SNARE DRUM", 2, VoiceSnare, true);
        m->setCell(0, 0, mkKnob(snrShellPitch,  "SHELL PITCH", true));
        m->setCell(1, 0, mkKnob(snrCutoff,      "CUTOFF"));
        m->setCell(0, 1, mkKnob(snrDecay,       "DECAY"));
        m->setCell(1, 1, mkKnob(snrTone,        "TONE"));
        m->setCell(0, 2, mkSw  (snrFilterMode,  "FILTER MODE", { "HP", "BP" }, { 0, 1 }));
        m->setCell(1, 2, mkSw  (snrResonance,   "RESONANCE",   { "HIGH", "MID", "LOW" }, { 2, 0, 1 }));
        m->setCell(0, 3, mkKnob(snrShellSnappy, "SHELL/SNAPPY"));
        m->setCell(1, 3, mkKnob(snrLevel,       "LEVEL", true, false, true));
        modules[3] = std::move(m);
    }

    // 4: CLAP (2 cols) — even tint
    {
        auto m = std::make_unique<VoiceModulePanel>("CLAP", 2, VoiceClap, false);
        m->setCell(0, 0, mkKnob(clpPitch,       "PITCH", true));
        m->setCell(1, 0, mkKnob(clpSustain,     "SUSTAIN"));
        m->setCell(0, 1, mkKnob(clpReverbDecay, "REVERB DECAY"));
        m->setCell(1, 1, mkKnob(clpCutoff,      "CUTOFF"));
        m->setCell(0, 2, mkSw  (clpReverbMode,  "REVERB", { "INT", "OFF", "EXT" }, { 1, 0, 2 }));
        m->setCell(1, 2, mkSw  (clpFilterOn,    "FILTER", { "ON", "OFF" }, { 1, 0 }, true));
        m->setCell(1, 3, mkKnob(clpLevel,       "LEVEL", true, false, true));
        modules[4] = std::move(m);
    }

    // 5: RIMSHOT (2 cols) — odd tint
    {
        auto m = std::make_unique<VoiceModulePanel>("RIMSHOT", 2, VoiceRimshot, true);
        m->setCell(0, 0, mkKnob(rimPitch,      "PITCH", true));
        m->setCell(1, 0, mkKnob(rimModDecay,   "MOD DECAY"));
        m->setCell(0, 1, mkKnob(rimCutoff,     "CUTOFF"));
        m->setCell(1, 1, mkKnob(rimFilterMod,  "FILTER MOD", false, true));
        m->setCell(0, 2, mkSw  (rimFilterMode, "FILTER", { "HP", "BP", "LP" }, { 0, 1, 2 }));
        m->setCell(1, 2, mkSw  (rimMode,       "MODE",   { "CLV", "HI", "LOW" }, { 2, 0, 1 }));
        m->setCell(0, 3, mkKnob(rimResonance,  "RESONANCE"));
        m->setCell(1, 3, mkKnob(rimLevel,      "LEVEL", true, false, true));
        modules[5] = std::move(m);
    }

    // 6: HIHATS (2 cols: OH + CH) — even tint
    {
        auto m = std::make_unique<VoiceModulePanel>("HIHATS", 2, VoiceOH, false);
        m->setCell(0, 0, mkKnob(hhDecay,    "DECAY"));
        m->setCell(1, 0, mkKnob(hhCutoff,   "CUTOFF"));
        m->setCell(0, 2, mkSw  (hhMode,     "MODE",   { "EXCL", "IND", "FADE" }, { 0, 2, 1 }));
        m->setCell(1, 2, mkSw  (hhFilterOn, "FILTER", { "ON", "OFF" }, { 1, 0 }, true));
        m->setCell(0, 3, mkKnob(hhOhLevel,  "OH LEVEL", true, false, true));
        m->setCell(1, 3, mkKnob(hhChLevel,  "CH LEVEL", true, false, true));
        modules[6] = std::move(m);
    }

    // 7: CYMBALS (2 cols: Crash + Ride) — odd tint
    {
        auto m = std::make_unique<VoiceModulePanel>("CYMBALS", 2, VoiceCrash, true);
        m->setCell(0, 0, mkKnob(cymCrashPitch, "CRASH PITCH", true));
        m->setCell(1, 0, mkKnob(cymRidePitch,  "RIDE PITCH", true));
        m->setCell(0, 1, mkKnob(cymCrashDecay, "CRASH DECAY"));
        m->setCell(1, 1, mkKnob(cymRideDecay,  "RIDE DECAY"));
        m->setCell(0, 2, mkKnob(cymSelect,     "SELECT"));
        m->setCell(1, 2, mkSw  (cymRideLoop,   "RIDE LOOP", { "ON", "OFF" }, { 1, 0 }, true));
        m->setCell(0, 3, mkKnob(cymCrashLevel, "CR LEVEL", true, false, true));
        m->setCell(1, 3, mkKnob(cymRideLevel,  "RD LEVEL", true, false, true));
        modules[7] = std::move(m);
    }

    // 8: MASTER (2 cols) — even tint
    {
        auto m = std::make_unique<VoiceModulePanel>("MASTER", 2, -1, false);
        m->setCell(0, 0, mkKnob(mstCompGain,   "GAIN"));
        m->setCell(1, 0, mkKnob(mstCompBlend,  "BLEND"));
        m->setCell(0, 1, mkKnob(mstCompThresh, "THRESHOLD"));
        m->setCell(1, 1, mkKnob(mstCompRatio,  "RATIO"));
        m->setCell(0, 2, mkSw  (mstCompResp,   "RESPONSE", { "MID", "FAST", "SLOW" }, { 1, 0, 2 }));
        auto led = std::make_unique<GainReductionLed>();
        grLed = led.get();
        m->setCell(1, 2, std::move(led));
        m->setCell(0, 3, mkKnob(mstDrive,      "MASTER DRIVE"));
        m->setCell(1, 3, mkKnob(mstDriveBlend, "BLEND"));
        modules[8] = std::move(m);
    }

    for (auto& mod : modules)
    {
        mod->onHeaderClicked = onVoiceSelected;
        addAndMakeVisible(*mod);
    }
}

void VoicePanels::setMasterGainReductionDb(float db)
{
    if (grLed)
        grLed->setGainReductionDb(db);
}

void VoicePanels::setSelectedVoice(int voiceIdx)
{
    // Map voice 0..9 to module index 0..7
    int modIdx = voiceIdx;
    if (voiceIdx == VoiceOH || voiceIdx == VoiceCH)       modIdx = 6;
    else if (voiceIdx == VoiceCrash || voiceIdx == VoiceRide) modIdx = 7;

    for (size_t i = 0; i < modules.size(); ++i)
        modules[i]->setSelected(static_cast<int>(i) == modIdx);
}

void VoicePanels::resized()
{
    auto b = getLocalBounds();
    // Total columns = 2 + 1 + 3 + 2 + 2 + 2 + 2 + 2 + 2 = 18
    static constexpr std::array<int, 9> kWeights = { 2, 1, 3, 2, 2, 2, 2, 2, 2 };
    const float unitW = static_cast<float>(b.getWidth()) / 18.0f;

    float x = static_cast<float>(b.getX());
    for (size_t i = 0; i < modules.size(); ++i)
    {
        const float w = unitW * static_cast<float>(kWeights[i]);
        const int ix = static_cast<int>(std::round(x));
        const int nx = (i + 1 == modules.size()) ? b.getRight() : static_cast<int>(std::round(x + w));
        modules[i]->setBounds(ix, b.getY(), nx - ix, b.getHeight());
        x += w;
    }
}

} // namespace volt10::ui
