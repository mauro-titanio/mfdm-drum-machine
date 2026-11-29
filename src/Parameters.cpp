#include "Parameters.h"

namespace volt10
{

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace ParamIDs;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve(80);

    auto addNorm = [&](const char* id, const char* name, float defVal)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name,
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), defVal));
    };

    auto addBipolar = [&](const char* id, const char* name, float defVal)
    {
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ id, 1 }, name,
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), defVal));
    };

    auto addChoice = [&](const char* id, const char* name, juce::StringArray choices, int defIdx)
    {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ id, 1 }, name, choices, defIdx));
    };

    auto addBool = [&](const char* id, const char* name, bool defVal)
    {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ id, 1 }, name, defVal));
    };

    // 1. Bass Drum 1
    addNorm(bd1Pitch,      "BD1 Pitch",       0.30f);
    addNorm(bd1Decay,      "BD1 Decay",       0.45f);
    addNorm(bd1PitchDecay, "BD1 Pitch Decay", 0.33f);
    addNorm(bd1SubLevel,   "BD1 Sub Level",   0.25f);
    addNorm(bd1DecAmt,     "BD1 Dec Amt",     0.70f);
    addChoice(bd1Wave,     "BD1 Wave",        { "Sine", "Square" }, 0);
    addNorm(bd1ClickLevel, "BD1 Click Level", 0.45f);
    addNorm(bd1Level,      "BD1 Level",       0.85f);

    // 2. BD 2
    addNorm(bd2Pitch, "BD2 Pitch", 0.28f);
    addNorm(bd2Decay, "BD2 Decay", 0.55f);
    addNorm(bd2Tone,  "BD2 Tone",  0.65f);
    addNorm(bd2Level, "BD2 Level", 0.80f);

    // 3. Machine
    addNorm(macMembrPitch, "Machine Membr Pitch", 0.40f);
    addBipolar(macDetune,  "Machine Detune",      0.22f);
    addNorm(macNoisePitch, "Machine Noise Pitch", 0.55f);
    addNorm(macMembr1Lvl,  "Machine Membr 1 Lvl", 0.80f);
    addNorm(macMembr2Lvl,  "Machine Membr 2 Lvl", 0.65f);
    addNorm(macNoiseDecay, "Machine Noise Decay", 0.35f);
    addNorm(macPitchDecay, "Machine Pitch Decay", 0.35f);
    addNorm(macMembrDecay, "Machine Membr Decay", 0.45f);
    addNorm(macNoiseLevel, "Machine Noise Level", 0.40f);
    addNorm(macDecAmt,     "Machine Dec Amt",     0.50f);
    addNorm(macClickLevel, "Machine Click Level", 0.35f);
    addNorm(macLevel,      "Machine Level",       0.75f);

    // 4. Snare Drum
    addNorm(snrShellPitch,  "Snare Shell Pitch",  0.45f);
    addNorm(snrCutoff,      "Snare Cutoff",       0.55f);
    addNorm(snrDecay,       "Snare Decay",        0.35f);
    addNorm(snrTone,        "Snare Tone",         0.40f);
    addChoice(snrFilterMode,"Snare Filter Mode",  { "HP", "BP" }, 0);
    addChoice(snrResonance, "Snare Resonance",    { "Mid", "Low", "High" }, 0);
    addNorm(snrShellSnappy, "Snare Shell/Snappy", 0.55f);
    addNorm(snrLevel,       "Snare Level",        0.80f);

    // 5. Clap
    addNorm(clpPitch,       "Clap Pitch",        0.85f);
    addNorm(clpSustain,     "Clap Sustain",      0.45f);
    addNorm(clpReverbDecay, "Clap Reverb Decay", 0.45f);
    addNorm(clpCutoff,      "Clap Cutoff",       0.55f);
    addChoice(clpReverbMode,"Clap Reverb",       { "Off", "Int", "Ext" }, 1);
    addBool(clpFilterOn,    "Clap Filter",       true);
    addNorm(clpLevel,       "Clap Level",        0.80f);

    // 6. Rimshot
    addNorm(rimPitch,       "Rimshot Pitch",       0.50f);
    addNorm(rimModDecay,    "Rimshot Mod Decay",   0.25f);
    addNorm(rimCutoff,      "Rimshot Cutoff",      0.60f);
    addBipolar(rimFilterMod,"Rimshot Filter Mod",  0.15f);
    addChoice(rimFilterMode,"Rimshot Filter Mode", { "HP", "BP", "LP" }, 1);
    addChoice(rimMode,      "Rimshot Mode",        { "HI", "LOW", "CLV" }, 0);
    addNorm(rimResonance,   "Rimshot Resonance",   0.35f);
    addNorm(rimLevel,       "Rimshot Level",       0.75f);

    // 7. HiHats (OH + CH)
    addNorm(hhDecay,     "HiHats OH Decay", 0.45f);
    addNorm(hhCutoff,    "HiHats Cutoff",   0.60f);
    addChoice(hhMode,    "HiHats Mode",     { "EXCL", "FADE", "IND" }, 1);
    addBool(hhFilterOn,  "HiHats Filter",   true);
    addNorm(hhOhLevel,   "HiHats OH Level", 0.75f);
    addNorm(hhChLevel,   "HiHats CH Level", 0.78f);

    // 8. Cymbals (Crash + Ride)
    addNorm(cymCrashPitch, "Cymbals Crash Pitch", 0.50f);
    addNorm(cymRidePitch,  "Cymbals Ride Pitch",  0.50f);
    addNorm(cymCrashDecay, "Cymbals Crash Decay", 0.65f);
    addNorm(cymRideDecay,  "Cymbals Ride Decay",  0.55f);
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ cymSelect, 1 }, "Cymbals Select", 1, 10, 1));
    addBool(cymRideLoop,   "Cymbals Ride Loop",   false);
    addNorm(cymCrashLevel, "Cymbals Crash Level", 0.72f);
    addNorm(cymRideLevel,  "Cymbals Ride Level",  0.72f);

    // 9. Master Section
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ mstCompGain, 1 }, "Master Comp Gain",
        juce::NormalisableRange<float>(0.0f, 40.0f, 0.1f), 0.0f));
    addNorm(mstCompBlend, "Master Comp Blend", 0.35f);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ mstCompThresh, 1 }, "Master Comp Threshold",
        juce::NormalisableRange<float>(-40.0f, 0.0f, 0.1f), -14.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ mstCompRatio, 1 }, "Master Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f, 0.5f), 4.0f));
    addChoice(mstCompResp, "Master Comp Response", { "Fast", "Mid", "Slow" }, 1);
    addNorm(mstDrive,      "Master Drive",       0.20f);
    addNorm(mstDriveBlend, "Master Drive Blend", 0.25f);
    addNorm(mstVolume,     "Master Volume",      0.80f);

    // Sync & Global Transport
    addBool(hostSync, "Host Sync", true);
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ bpm, 1 }, "BPM",
        juce::NormalisableRange<float>(30.0f, 300.0f, 0.1f), 120.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ swing, 1 }, "Swing",
        juce::NormalisableRange<float>(0.0f, 75.0f, 0.5f), 0.0f));

    return { params.begin(), params.end() };
}

} // namespace volt10
