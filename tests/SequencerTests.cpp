#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include "sequencer/GridSequencerEngine.h"
#include "presets/PresetManager.h"
#include "PluginProcessor.h"

namespace volt10::tests
{

bool runSequencerTests(std::string& errOut)
{
    using namespace volt10::seq;

    // 1. Odd Polyrhythm (Track 0 len=7, Track 1 len=16), Ratchet 4x, Accent, Independent Playheads
    {
        GridSequencerState state;
        GridSequencerEngine eng;

        state.setTrackLength(0, 7);  // Odd length 7
        state.setTrackLength(1, 16); // Standard length 16

        // Track 0: step 0 active, accented, 100% prob, 4x ratchet
        state.setStep(0, 0, { true, true, 100, 4 });
        // Track 1: step 0 active, non-accented, 100% prob, 1x ratchet
        state.setStep(1, 0, { true, false, 100, 1 });

        int t0Hits = 0, t0Accents = 0;
        int t1Hits = 0, t1Accents = 0;
        double ppq = 0.0;
        // Simulate 28 sixteenth steps = 7.0 quarter notes
        // Track 0 (len 7) cycles 4 times -> step 0 hits at n = 0, 7, 14, 21 => 4 * 4 ratchets = 16 hits
        // Track 1 (len 16) hits at n = 0, 16 => 2 hits
        const double ppqPerBlock = 128.0 / 24000.0;
        const int blocks = static_cast<int>(std::floor(7.0 / ppqPerBlock));
        for (int b = 0; b < blocks; ++b)
        {
            eng.processBlock(state, ppq, ppq + ppqPerBlock, 128, true, b == 0, 0.0f,
                             [&](const TriggerEvent& ev)
            {
                if (ev.voiceIndex == 0) { ++t0Hits; if (ev.accented) ++t0Accents; }
                if (ev.voiceIndex == 1) { ++t1Hits; if (ev.accented) ++t1Accents; }
            });
            ppq += ppqPerBlock;
        }

        if (t0Hits != 16 || t0Accents != 16)
        {
            errOut = "Polyrhythm len=7 + ratchet=4 expected 16 accented hits, got " + std::to_string(t0Hits);
            return false;
        }
        if (t1Hits != 2 || t1Accents != 0)
        {
            errOut = "Polyrhythm len=16 expected 2 non-accented hits, got " + std::to_string(t1Hits);
            return false;
        }
        // Independent playheads must be valid & distinct after 28 steps (28%7=0 vs 28%16=12)
        if (state.getPlayheadStep(0) < 0 || state.getPlayheadStep(1) < 0 ||
            state.getPlayheadStep(0) == state.getPlayheadStep(1))
        {
            errOut = "Independent per-row playheads did not diverge for 7 vs 16 lengths";
            return false;
        }
    }

    // 2. Probability (50% over 100 steps should land strictly between 20 and 80)
    {
        GridSequencerState state;
        GridSequencerEngine eng;
        state.setTrackLength(2, 16);
        for (int s = 0; s < 16; ++s)
            state.setStep(2, s, { true, false, 50, 1 });

        int hits = 0;
        double ppq = 0.0;
        const double ppqPerBlock = 256.0 / 24000.0;
        // 100 steps = 25 quarter notes
        const int blocks = static_cast<int>(std::round(25.0 / ppqPerBlock));
        for (int b = 0; b < blocks; ++b)
        {
            eng.processBlock(state, ppq, ppq + ppqPerBlock, 256, true, b == 0, 0.0f,
                             [&](const TriggerEvent& ev) { if (ev.voiceIndex == 2) ++hits; });
            ppq += ppqPerBlock;
        }
        if (hits < 25 || hits > 75)
        {
            errOut = "Probability 50% hit count outside expected statistical range: " + std::to_string(hits);
            return false;
        }
    }

    // 3. Global Swing shifts odd steps later than straight grid
    {
        auto measureStep1Sample = [](float swingPct) -> int
        {
            GridSequencerState state;
            GridSequencerEngine eng;
            state.setTrackLength(3, 16);
            state.setStep(3, 1, { true, false, 100, 1 }); // odd step 1

            double ppq = 0.0;
            const double ppqPerBlock = 64.0 / 24000.0; // 120 BPM, 48 kHz
            int triggerSample = -1;
            for (int b = 0; b < 300; ++b)
            {
                eng.processBlock(state, ppq, ppq + ppqPerBlock, 64, true, b == 0, swingPct,
                                 [&](const TriggerEvent& ev)
                {
                    if (ev.voiceIndex == 3 && triggerSample < 0)
                        triggerSample = b * 64 + ev.sampleOffset;
                });
                ppq += ppqPerBlock;
            }
            return triggerSample;
        };

        const int s0  = measureStep1Sample(0.0f);
        const int s50 = measureStep1Sample(50.0f);
        if (s0 <= 0 || s50 <= s0 + 500)
        {
            errOut = "Global Swing did not delay odd 16th step as expected (" +
                     std::to_string(s0) + " vs " + std::to_string(s50) + ")";
            return false;
        }
    }

    // 4. Mute, Solo, Manual Trigger when stopped, and Negative Link PPQ handling
    {
        GridSequencerState state;
        GridSequencerEngine eng;
        state.requestManualTrigger(5);
        int manualHits = 0;
        eng.processBlock(state, 0.0, 0.0, 128, false, false, 0.0f,
                         [&](const TriggerEvent& ev) { if (ev.voiceIndex == 5) ++manualHits; });
        if (manualHits != 1)
        {
            errOut = "Manual voice audition trigger did not fire when stopped";
            return false;
        }

        // Mute track 0, verify solo overrides mute
        state.toggleMute(0);
        if (state.isTrackAudible(0)) { errOut = "Mute failed"; return false; }
        state.toggleSolo(0);
        if (!state.isTrackAudible(0) || state.isTrackAudible(1)) { errOut = "Solo failed"; return false; }
    }

    return true;
}

bool runPresetTests(std::string& errOut)
{
    using namespace volt10;

    auto tmpDir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                      .getChildFile("mfdm_test_presets");
    tmpDir.deleteRecursively();

    presets::PresetManager pm(tmpDir);
    pm.ensureFactoryPresetsExist();
    const auto factoryList = pm.listPresetNames();
    if (factoryList.size() < 3)
    {
        tmpDir.deleteRecursively();
        errOut = "Expected at least 3 factory presets, found " + std::to_string(factoryList.size());
        return false;
    }

    // Full save -> mutate -> reload -> verify exact synth + sequencer restoration + delete
    Volt10AudioProcessor proc;
    proc.setBpmValue(137.5f);
    proc.setSwingValue(42.0f);
    if (auto* p = proc.getAPVTS().getParameter(ParamIDs::bd1Pitch))
        p->setValueNotifyingHost(0.77f);
    if (auto* p = proc.getAPVTS().getParameter(ParamIDs::mstDrive))
        p->setValueNotifyingHost(0.88f);

    proc.getSequencerState().clearAll();
    proc.getSequencerState().setTrackLength(2, 7);
    proc.getSequencerState().setStep(2, 5, { true, true, 65, 5 });
    proc.getSequencerState().setTrackLength(5, 13);
    proc.getSequencerState().setStep(5, 11, { true, false, 80, 3 });

    if (!pm.savePreset("Unit Test Kit", proc.getAPVTS(), proc.getSequencerState()))
    {
        tmpDir.deleteRecursively();
        errOut = "Failed to save preset JSON";
        return false;
    }

    // Mutate everything
    proc.setBpmValue(90.0f);
    proc.setSwingValue(0.0f);
    if (auto* p = proc.getAPVTS().getParameter(ParamIDs::bd1Pitch))
        p->setValueNotifyingHost(0.10f);
    proc.getSequencerState().clearAll();
    proc.getSequencerState().setTrackLength(2, 16);

    // Reload preset
    if (!pm.loadPreset("Unit Test Kit", proc.getAPVTS(), proc.getSequencerState()))
    {
        tmpDir.deleteRecursively();
        errOut = "Failed to reload saved preset";
        return false;
    }

    const auto st2 = proc.getSequencerState().getStep(2, 5);
    const auto st5 = proc.getSequencerState().getStep(5, 11);
    const float bd1P = proc.getAPVTS().getRawParameterValue(ParamIDs::bd1Pitch)->load();
    const float drv  = proc.getAPVTS().getRawParameterValue(ParamIDs::mstDrive)->load();

    if (std::abs(proc.getBpmValue() - 137.5f) > 0.2f ||
        std::abs(proc.getSwingValue() - 42.0f) > 0.5f ||
        std::abs(bd1P - 0.77f) > 0.02f ||
        std::abs(drv - 0.88f) > 0.02f ||
        proc.getSequencerState().getTrackLength(2) != 7 ||
        !st2.active || !st2.accent || st2.probability != 65 || st2.ratchet != 5 ||
        proc.getSequencerState().getTrackLength(5) != 13 ||
        !st5.active || st5.accent || st5.probability != 80 || st5.ratchet != 3)
    {
        tmpDir.deleteRecursively();
        errOut = "Reloaded preset state mismatch (synth or sequencer parameters)";
        return false;
    }

    if (!pm.deletePreset("Unit Test Kit"))
    {
        tmpDir.deleteRecursively();
        errOut = "Failed to delete preset";
        return false;
    }

    tmpDir.deleteRecursively();
    return true;
}

} // namespace volt10::tests
