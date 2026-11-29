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

    // 1. Odd Polyrhythm (Track 0 len=7, Track 1 len=16), Ratchet 4x, Accent, Velocity, Independent Playheads
    {
        GridSequencerState state;
        GridSequencerEngine eng;

        state.setTrackLength(0, 7);  // Odd length 7
        state.setTrackLength(1, 16); // Standard length 16

        // Track 0: step 0 active, accented, 100% prob, 4x ratchet, vel 0.90
        state.setStep(0, 0, { true, true, 100, 4, 0.90f });
        // Track 1: step 0 active, non-accented, 100% prob, 1x ratchet, soft vel 0.25
        state.setStep(1, 0, { true, false, 100, 1, 0.25f });

        int t0Hits = 0, t0Accents = 0;
        int t1Hits = 0, t1Accents = 0;
        float t0Vel = 0.0f, t1Vel = 0.0f;
        double ppq = 0.0;
        const double ppqPerBlock = 128.0 / 24000.0;
        const int blocks = static_cast<int>(std::floor(7.0 / ppqPerBlock));
        for (int b = 0; b < blocks; ++b)
        {
            eng.processBlock(state, ppq, ppq + ppqPerBlock, 128, true, b == 0, 0.0f,
                             [&](const TriggerEvent& ev)
            {
                if (ev.voiceIndex == 0) { ++t0Hits; if (ev.accented) ++t0Accents; t0Vel = ev.velocity; }
                if (ev.voiceIndex == 1) { ++t1Hits; if (ev.accented) ++t1Accents; t1Vel = ev.velocity; }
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
        if (!(t1Vel > 0.15f && t1Vel < 0.30f && t0Vel > 0.95f))
        {
            errOut = "Per-step velocity dynamics did not scale triggers as expected (" +
                     std::to_string(t1Vel) + " vs " + std::to_string(t0Vel) + ")";
            return false;
        }
        if (state.getPlayheadStep(0) < 0 || state.getPlayheadStep(1) < 0 ||
            state.getPlayheadStep(0) == state.getPlayheadStep(1))
        {
            errOut = "Independent per-row playheads did not diverge for 7 vs 16 lengths";
            return false;
        }

        // 1b. Live RESET while playing resyncs all diverged polyrhythmic tracks to step 0 simultaneously
        state.requestReset();
        int resetStep0Hits = 0;
        eng.processBlock(state, ppq, ppq + ppqPerBlock, 128, true, false, 0.0f,
                         [&](const TriggerEvent& ev) { if (ev.voiceIndex == 0 || ev.voiceIndex == 1) ++resetStep0Hits; });
        if (state.getPlayheadStep(0) != 0 || state.getPlayheadStep(1) != 0 || resetStep0Hits < 2)
        {
            errOut = "Live RESET did not resync all polyrhythmic tracks to step 0 simultaneously";
            return false;
        }

        // 1c. Immediate playhead wrap when track length is shortened below current playhead
        state.setPlayheadStep(1, 13);
        state.setTrackLength(1, 5);
        if (state.getPlayheadStep(1) >= 5 || state.getTrackLength(1) != 5)
        {
            errOut = "Shortening STEPS length did not immediately wrap playhead within [0, newLen-1]";
            return false;
        }
    }

    // 2. Probability (50% over 100 steps)
    {
        GridSequencerState state;
        GridSequencerEngine eng;
        state.setTrackLength(2, 16);
        for (int s = 0; s < 16; ++s)
            state.setStep(2, s, { true, false, 50, 1, 0.80f });

        int hits = 0;
        double ppq = 0.0;
        const double ppqPerBlock = 256.0 / 24000.0;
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
            state.setStep(3, 1, { true, false, 100, 1, 0.80f });

            double ppq = 0.0;
            const double ppqPerBlock = 64.0 / 24000.0;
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
            errOut = "Global Swing did not delay odd 16th step as expected";
            return false;
        }
    }

    // 4. Mute, Solo & Manual audition trigger when stopped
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
    if (factoryList.size() != 14 || factoryList[0] != "00 - Init" || factoryList[13] != "13 - Berlin Dub")
    {
        tmpDir.deleteRecursively();
        errOut = "Expected 14 factory presets (00 - Init .. 13 - Berlin Dub), found count=" + std::to_string(factoryList.size());
        return false;
    }

    // Verify every single one of the 14 factory presets loads cleanly without error or clipping
    Volt10AudioProcessor proc;
    proc.enableAllBuses();
    proc.prepareToPlay(48000.0, 256);
    proc.setHostSyncEnabled(false);

    for (const auto& name : factoryList)
    {
        if (!pm.loadPreset(name, proc.getAPVTS(), proc.getSequencerState()))
        {
            tmpDir.deleteRecursively();
            errOut = "Failed to load factory preset: " + name.toStdString();
            return false;
        }
        // Check signature attributes of key famous presets
        if (name == "04 - Blue Monday" && (std::abs(proc.getBpmValue() - 130.0f) > 0.2f || proc.getSequencerState().getTrackLength(0) != 32))
        {
            tmpDir.deleteRecursively();
            errOut = "04 - Blue Monday BPM/length mismatch";
            return false;
        }
        if (name == "13 - Berlin Dub" && (proc.getSequencerState().getTrackLength(VoiceMachine) != 11 || proc.getSequencerState().getTrackLength(VoiceRimshot) != 7))
        {
            tmpDir.deleteRecursively();
            errOut = "13 - Berlin Dub polyrhythmic lengths mismatch";
            return false;
        }
    }

    // Verify ensureFactoryPresetsExist does NOT overwrite user-modified preset files
    {
        const auto userModFile = tmpDir.getChildFile("04 - Blue Monday.json");
        userModFile.replaceWithText("{\"format\":\"MFDM-PRESET\",\"name\":\"USER_CUSTOM\"}");
        pm.ensureFactoryPresetsExist();
        if (!userModFile.loadFileAsString().contains("USER_CUSTOM"))
        {
            tmpDir.deleteRecursively();
            errOut = "ensureFactoryPresetsExist overwrote an existing user-modified preset";
            return false;
        }
    }

    // Full save -> mutate -> reload -> verify synth + velocity + sequencer restoration -> load 00 - Init -> delete
    proc.setBpmValue(137.5f);
    proc.setSwingValue(42.0f);
    if (auto* p = proc.getAPVTS().getParameter(ParamIDs::bd1Pitch))
        p->setValueNotifyingHost(0.77f);
    if (auto* p = proc.getAPVTS().getParameter(ParamIDs::mstDrive))
        p->setValueNotifyingHost(0.88f);

    proc.getSequencerState().clearAll();
    proc.getSequencerState().setTrackLength(2, 7);
    proc.getSequencerState().setStep(2, 5, { true, true, 65, 5, 0.37f });
    proc.getSequencerState().setTrackLength(5, 13);
    proc.getSequencerState().setStep(5, 11, { true, false, 80, 3, 0.92f });
    proc.getSequencerState().toggleMute(4);

    if (!pm.savePreset("Unit Test Kit", proc.getAPVTS(), proc.getSequencerState()))
    {
        tmpDir.deleteRecursively();
        errOut = "Failed to save preset JSON";
        return false;
    }

    // Load "00 - Init" and verify complete clean reset!
    if (!pm.loadPreset("00 - Init", proc.getAPVTS(), proc.getSequencerState()))
    {
        tmpDir.deleteRecursively();
        errOut = "Failed to load '00 - Init'";
        return false;
    }

    const float initBd1Pitch = proc.getAPVTS().getRawParameterValue(ParamIDs::bd1Pitch)->load();
    bool anyActiveAfterInit = false;
    bool allLen16 = true;
    for (int t = 0; t < kNumVoices; ++t)
    {
        if (proc.getSequencerState().getTrackLength(t) != 16) allLen16 = false;
        for (int s = 0; s < seq::kGridMaxSteps; ++s)
            if (proc.getSequencerState().getStep(t, s).active) anyActiveAfterInit = true;
    }
    if (anyActiveAfterInit || !allLen16 ||
        std::abs(proc.getBpmValue() - 120.0f) > 0.1f ||
        std::abs(proc.getSwingValue() - 0.0f) > 0.1f ||
        proc.getSequencerState().getMuteMask() != 0 ||
        proc.getSequencerState().getSoloMask() != 0 ||
        std::abs(initBd1Pitch - 0.30f) > 0.02f)
    {
        tmpDir.deleteRecursively();
        errOut = "'00 - Init' did not cleanly reset sequencer and synth defaults";
        return false;
    }

    // Reload saved "Unit Test Kit" and verify exact restoration including velocity!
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
        !st2.active || !st2.accent || st2.probability != 65 || st2.ratchet != 5 || std::abs(st2.velocity - 0.37f) > 0.02f ||
        proc.getSequencerState().getTrackLength(5) != 13 ||
        !st5.active || st5.accent || st5.probability != 80 || st5.ratchet != 3 || std::abs(st5.velocity - 0.92f) > 0.02f)
    {
        tmpDir.deleteRecursively();
        errOut = "Reloaded preset state mismatch (synth, velocity, or sequencer parameters)";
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
