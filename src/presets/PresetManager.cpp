#include "PresetManager.h"
#include "../Parameters.h"

namespace volt10::presets
{

namespace
{
static constexpr int kNumFactoryPresets = 14;
static constexpr std::array<const char*, kNumFactoryPresets> kFactoryPresetNames = {
    "00 - Init",
    "01 - Industrial Drive",
    "02 - Polyrhythm 7-13",
    "03 - Broken Electro",
    "04 - Blue Monday",
    "05 - Planet Rock",
    "06 - Sexual Healing",
    "07 - Billie Jean",
    "08 - Detroit 909",
    "09 - Amen Break",
    "10 - Funky Drummer",
    "11 - Acid House",
    "12 - 90s Boom Bap",
    "13 - Berlin Dub"
};
} // namespace

PresetManager::PresetManager(juce::File customDirectory)
    : presetsDir(customDirectory != juce::File{} ? customDirectory : getDefaultPresetsDirectory())
{
}

juce::File PresetManager::getDefaultPresetsDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("MFDM - Drum Machine")
        .getChildFile("Presets");
}

juce::String PresetManager::sanitizeFileName(const juce::String& name)
{
    auto clean = name.trim().replaceCharacters("/\\:*?\"<>|", "---------");
    return clean.isEmpty() ? "Untitled" : clean;
}

void PresetManager::ensureFactoryPresetsExist()
{
    presetsDir.createDirectory();

    // Seed any missing factory preset (00..13) without ever overwriting user-modified files
    for (int i = 0; i < kNumFactoryPresets; ++i)
    {
        const auto f = presetsDir.getChildFile(juce::String(kFactoryPresetNames[static_cast<size_t>(i)]) + ".json");
        if (!f.existsAsFile())
            f.replaceWithText(buildFactoryPresetJson(i));
    }
}

juce::StringArray PresetManager::listPresetNames() const
{
    juce::StringArray names;
    if (!presetsDir.isDirectory())
        return names;

    auto files = presetsDir.findChildFiles(juce::File::findFiles, false, "*.json");
    files.sort();
    for (const auto& f : files)
        names.add(f.getFileNameWithoutExtension());
    return names;
}

bool PresetManager::savePreset(const juce::String& name,
                               juce::AudioProcessorValueTreeState& apvts,
                               const seq::GridSequencerState& seqState)
{
    presetsDir.createDirectory();
    const auto safe = sanitizeFileName(name);
    const auto file = presetsDir.getChildFile(safe + ".json");
    const auto json = serializeFullStateToJson(apvts, seqState, safe);
    if (file.replaceWithText(json))
    {
        currentPresetName = safe;
        return true;
    }
    return false;
}

bool PresetManager::loadPreset(const juce::String& name,
                               juce::AudioProcessorValueTreeState& apvts,
                               seq::GridSequencerState& seqState)
{
    const auto file = presetsDir.getChildFile(sanitizeFileName(name) + ".json");
    if (!file.existsAsFile())
        return false;

    juce::String parsedName;
    if (deserializeFullStateFromJson(file.loadFileAsString(), apvts, seqState, &parsedName))
    {
        currentPresetName = name;
        return true;
    }
    return false;
}

bool PresetManager::deletePreset(const juce::String& name)
{
    const auto file = presetsDir.getChildFile(sanitizeFileName(name) + ".json");
    if (!file.existsAsFile())
        return false;

    const bool ok = file.deleteFile();
    if (ok && currentPresetName == name)
    {
        const auto rem = listPresetNames();
        currentPresetName = rem.isEmpty() ? juce::String{} : rem[0];
    }
    return ok;
}

juce::String PresetManager::serializeFullStateToJson(juce::AudioProcessorValueTreeState& apvts,
                                                     const seq::GridSequencerState& seqState,
                                                     const juce::String& presetName)
{
    auto root = new juce::DynamicObject();
    root->setProperty("format", "MFDM-PRESET");
    root->setProperty("version", 3);
    if (presetName.isNotEmpty())
        root->setProperty("name", presetName);

    auto paramsObj = new juce::DynamicObject();
    const auto state = apvts.copyState();
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto child = state.getChild(i);
        if (child.hasProperty("id") && child.hasProperty("value"))
            paramsObj->setProperty(child.getProperty("id").toString(), child.getProperty("value"));
    }
    root->setProperty("params", juce::var(paramsObj));

    const auto snap = seqState.captureSnapshot();
    auto seqObj = new juce::DynamicObject();
    seqObj->setProperty("muteMask", static_cast<int>(snap.muteMask));
    seqObj->setProperty("soloMask", static_cast<int>(snap.soloMask));

    juce::Array<juce::var> tracksArr;
    for (int t = 0; t < kNumVoices; ++t)
    {
        const auto& tr = snap.tracks[static_cast<size_t>(t)];
        auto trObj = new juce::DynamicObject();
        trObj->setProperty("length", tr.length);

        juce::Array<juce::var> stepsArr;
        for (int s = 0; s < seq::kGridMaxSteps; ++s)
        {
            const auto& st = tr.steps[static_cast<size_t>(s)];
            if (!st.active)
                continue;
            juce::Array<juce::var> tuple;
            tuple.add(s);
            tuple.add(st.accent ? 1 : 0);
            tuple.add(static_cast<int>(st.probability));
            tuple.add(static_cast<int>(st.ratchet));
            tuple.add(static_cast<double>(std::round(st.velocity * 100.0f) * 0.01f));
            stepsArr.add(juce::var(tuple));
        }
        trObj->setProperty("steps", juce::var(stepsArr));
        tracksArr.add(juce::var(trObj));
    }
    seqObj->setProperty("tracks", juce::var(tracksArr));
    root->setProperty("sequencer", juce::var(seqObj));

    return juce::JSON::toString(juce::var(root), false);
}

bool PresetManager::deserializeFullStateFromJson(const juce::String& jsonText,
                                                 juce::AudioProcessorValueTreeState& apvts,
                                                 seq::GridSequencerState& seqState,
                                                 juce::String* outPresetName)
{
    juce::var parsed;
    if (juce::JSON::parse(jsonText, parsed).failed() || !parsed.isObject())
        return false;

    const auto* root = parsed.getDynamicObject();
    if (!root || root->getProperty("format").toString() != "MFDM-PRESET")
        return false;

    if (outPresetName != nullptr && root->hasProperty("name"))
        *outPresetName = root->getProperty("name").toString();

    // 1. Reset every APVTS synth/master/transport parameter (except hostSync) to neutral default first
    {
        const auto state = apvts.copyState();
        for (int i = 0; i < state.getNumChildren(); ++i)
        {
            const auto child = state.getChild(i);
            if (!child.hasProperty("id")) continue;
            const auto paramId = child.getProperty("id").toString();
            if (paramId == ParamIDs::hostSync) continue;
            if (auto* param = apvts.getParameter(paramId))
                param->setValueNotifyingHost(param->getDefaultValue());
        }
    }

    // 2. Apply JSON parameter overrides
    if (const auto* paramsObj = root->getProperty("params").getDynamicObject())
    {
        const auto& props = paramsObj->getProperties();
        for (int i = 0; i < props.size(); ++i)
        {
            const auto paramId = props.getName(i).toString();
            if (paramId == ParamIDs::hostSync)
                continue;

            if (auto* param = apvts.getParameter(paramId))
            {
                const float plainVal = static_cast<float>(static_cast<double>(props.getValueAt(i)));
                param->setValueNotifyingHost(param->convertTo0to1(plainVal));
            }
        }
    }

    // 3. Restore GridSequencer state atomically
    if (const auto* seqObj = root->getProperty("sequencer").getDynamicObject())
    {
        seq::GridPatternSnapshot snap;
        snap.muteMask = static_cast<uint16_t>(static_cast<int>(seqObj->getProperty("muteMask")));
        snap.soloMask = static_cast<uint16_t>(static_cast<int>(seqObj->getProperty("soloMask")));

        if (const auto* tracksArr = seqObj->getProperty("tracks").getArray())
        {
            const int count = std::min<int>(tracksArr->size(), kNumVoices);
            for (int t = 0; t < count; ++t)
            {
                const auto* trObj = (*tracksArr)[t].getDynamicObject();
                if (!trObj) continue;

                auto& tr = snap.tracks[static_cast<size_t>(t)];
                tr.length = std::clamp<int>(static_cast<int>(trObj->getProperty("length")), 1, seq::kGridMaxSteps);

                if (const auto* stepsArr = trObj->getProperty("steps").getArray())
                {
                    for (const auto& sVar : *stepsArr)
                    {
                        const auto* tuple = sVar.getArray();
                        if (!tuple || tuple->size() < 4) continue;
                        const int sIdx = static_cast<int>((*tuple)[0]);
                        if (sIdx < 0 || sIdx >= seq::kGridMaxSteps) continue;

                        auto& st = tr.steps[static_cast<size_t>(sIdx)];
                        st.active      = true;
                        st.accent      = static_cast<int>((*tuple)[1]) != 0;
                        st.probability = static_cast<uint8_t>(std::clamp<int>(static_cast<int>((*tuple)[2]), 10, 100));
                        st.ratchet     = static_cast<uint8_t>(std::clamp<int>(static_cast<int>((*tuple)[3]), 1, 8));
                        st.velocity    = (tuple->size() >= 5)
                            ? std::clamp(static_cast<float>(static_cast<double>((*tuple)[4])), 0.01f, 1.0f)
                            : 0.80f;
                    }
                }
            }
        }
        seqState.applySnapshot(snap);
    }

    return true;
}

juce::String PresetManager::buildFactoryPresetJson(int presetIndex)
{
    auto root = new juce::DynamicObject();
    root->setProperty("format", "MFDM-PRESET");
    root->setProperty("version", 3);

    const int safeIdx = std::clamp(presetIndex, 0, kNumFactoryPresets - 1);
    root->setProperty("name", kFactoryPresetNames[static_cast<size_t>(safeIdx)]);

    auto pObj = new juce::DynamicObject();
    seq::GridPatternSnapshot snap;

    auto setAllLen = [&](int len)
    {
        for (int t = 0; t < kNumVoices; ++t)
            snap.tracks[static_cast<size_t>(t)].length = len;
    };

    auto setStep = [&](int track, int step, bool acc = false, uint8_t prob = 100, uint8_t ratch = 1, float vel = 0.80f)
    {
        if (track >= 0 && track < kNumVoices && step >= 0 && step < seq::kGridMaxSteps)
            snap.tracks[static_cast<size_t>(track)].steps[static_cast<size_t>(step)] = { true, acc, prob, ratch, vel };
    };

    setAllLen(16);

    switch (safeIdx)
    {
        case 0: // 00 - Init (Empty 16-step sequencer, 120 BPM, 0% Swing, neutral synth defaults)
            pObj->setProperty(ParamIDs::bpm, 120.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            break;

        case 1: // 01 - Industrial Drive
            pObj->setProperty(ParamIDs::bpm, 128.0);
            pObj->setProperty(ParamIDs::swing, 6.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.27);
            pObj->setProperty(ParamIDs::bd1Decay, 0.52);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.38);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.55);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.48);
            pObj->setProperty(ParamIDs::snrDecay, 0.34);
            pObj->setProperty(ParamIDs::clpPitch, 0.82);
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.52);
            pObj->setProperty(ParamIDs::mstCompThresh, -16.0);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.42);
            pObj->setProperty(ParamIDs::mstDrive, 0.32);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.26);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, s == 0 || s == 8, 100, 1, s == 0 ? 1.0f : 0.88f);
            setStep(VoiceBD2, 14, false, 70, 1, 0.65f);
            setStep(VoiceMachine, 3, false, 90, 1, 0.72f);
            setStep(VoiceMachine, 10, true, 100, 2, 0.92f);
            setStep(VoiceMachine, 15, false, 60, 1, 0.58f);
            setStep(VoiceSnare, 4, true, 100, 1, 0.95f);
            setStep(VoiceSnare, 12, true, 100, 1, 0.95f);
            setStep(VoiceClap, 12, true, 75, 1, 0.88f);
            setStep(VoiceRimshot, 6, false, 80, 1, 0.70f);
            setStep(VoiceRimshot, 11, false, 60, 1, 0.55f);
            for (int s : { 2, 6, 10, 14 }) setStep(VoiceOH, s, s == 6 || s == 14, 100, 1, (s == 6 || s == 14) ? 0.90f : 0.72f);
            for (int s = 0; s < 16; s += 2) setStep(VoiceCH, s, s == 0 || s == 8, 100, 1, (s % 4 == 0) ? 0.88f : 0.60f);
            setStep(VoiceCH, 15, false, 90, 3, 0.74f);
            setStep(VoiceCrash, 0, true, 40, 1, 0.85f);
            for (int s : { 4, 8, 12 }) setStep(VoiceRide, s, false, 85, 1, 0.68f);
            break;

        case 2: // 02 - Polyrhythm 7-13
            pObj->setProperty(ParamIDs::bpm, 124.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.32);
            pObj->setProperty(ParamIDs::macMembrPitch, 0.58);
            pObj->setProperty(ParamIDs::macDetune, 0.62);
            pObj->setProperty(ParamIDs::macMembrDecay, 0.32);
            pObj->setProperty(ParamIDs::rimMode, 2.0);
            pObj->setProperty(ParamIDs::rimResonance, 0.65);
            pObj->setProperty(ParamIDs::cymSelect, 4.0);
            pObj->setProperty(ParamIDs::cymRideLoop, 1.0);
            pObj->setProperty(ParamIDs::mstDrive, 0.26);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.22);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            snap.tracks[VoiceBD1].length     = 16;
            snap.tracks[VoiceBD2].length     = 12;
            snap.tracks[VoiceMachine].length = 7;
            snap.tracks[VoiceSnare].length   = 16;
            snap.tracks[VoiceClap].length    = 11;
            snap.tracks[VoiceRimshot].length = 13;
            snap.tracks[VoiceOH].length      = 5;
            snap.tracks[VoiceCH].length      = 9;
            snap.tracks[VoiceCrash].length   = 16;
            snap.tracks[VoiceRide].length    = 7;

            for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, s == 0, 100, 1, 0.92f);
            for (int s : { 0, 7, 10 })    setStep(VoiceBD2, s, s == 0, 80, 1, 0.78f);
            for (int s : { 0, 2, 5 })     setStep(VoiceMachine, s, s == 0, 95, s == 5 ? 2 : 1, s == 0 ? 0.90f : 0.68f);
            for (int s : { 4, 12 })       setStep(VoiceSnare, s, true, 100, 1, 0.92f);
            for (int s : { 3, 9 })        setStep(VoiceClap, s, s == 9, 85, 1, 0.80f);
            for (int s : { 1, 5, 10 })    setStep(VoiceRimshot, s, s == 5, 90, 1, 0.76f);
            setStep(VoiceOH, 2, true, 90, 1, 0.82f);
            for (int s : { 0, 2, 4, 6, 8 }) setStep(VoiceCH, s, s == 0, 100, s == 8 ? 2 : 1, (s == 0) ? 0.88f : 0.62f);
            setStep(VoiceCrash, 0, true, 30, 1, 0.85f);
            for (int s : { 0, 3, 5 })     setStep(VoiceRide, s, s == 0, 80, 1, 0.72f);
            break;

        case 3: // 03 - Broken Electro
            pObj->setProperty(ParamIDs::bpm, 116.0);
            pObj->setProperty(ParamIDs::swing, 36.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.24);
            pObj->setProperty(ParamIDs::bd1Decay, 0.35);
            pObj->setProperty(ParamIDs::bd2Pitch, 0.22);
            pObj->setProperty(ParamIDs::bd2Decay, 0.78);
            pObj->setProperty(ParamIDs::bd2Tone, 0.55);
            pObj->setProperty(ParamIDs::snrDecay, 0.52);
            pObj->setProperty(ParamIDs::snrResonance, 1.0);
            pObj->setProperty(ParamIDs::clpPitch, 0.35);
            pObj->setProperty(ParamIDs::clpReverbMode, 2.0);
            pObj->setProperty(ParamIDs::cymSelect, 5.0);
            pObj->setProperty(ParamIDs::cymRideLoop, 1.0);
            pObj->setProperty(ParamIDs::mstCompGain, 3.0);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.45);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            snap.tracks[VoiceRide].length = 24;
            for (int s : { 0, 6, 10 }) setStep(VoiceBD1, s, s == 0, 100, 1, s == 0 ? 0.96f : 0.82f);
            for (int s : { 0, 10 })    setStep(VoiceBD2, s, true, 100, 1, 0.90f);
            setStep(VoiceMachine, 14, true, 85, 4, 0.86f);
            for (int s : { 4, 12 })    setStep(VoiceSnare, s, true, 100, 1, 0.94f);
            setStep(VoiceSnare, 15, false, 55, 2, 0.52f);
            setStep(VoiceClap, 4, false, 80, 1, 0.72f);
            setStep(VoiceClap, 12, true, 100, 1, 0.92f);
            for (int s : { 2, 9 })     setStep(VoiceRimshot, s, false, 75, 1, 0.65f);
            for (int s : { 6, 14 })    setStep(VoiceOH, s, true, 100, 1, 0.85f);
            for (int s = 0; s < 16; ++s)
                if (s % 2 == 0 || s == 7 || s == 15)
                    setStep(VoiceCH, s, s == 0 || s == 8, s % 2 == 0 ? 100 : 65, s == 15 ? 2 : 1, (s % 4 == 0) ? 0.85f : 0.55f);
            for (int s : { 0, 8, 16, 20 }) setStep(VoiceRide, s, s == 0, 75, 1, 0.70f);
            break;

        case 4: // 04 - Blue Monday (130 BPM, 0% Swing, 32 steps, iconic 16th BD1 kick roll + dry snare/clap + steady hats)
            setAllLen(32);
            pObj->setProperty(ParamIDs::bpm, 130.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.30);
            pObj->setProperty(ParamIDs::bd1Decay, 0.38);
            pObj->setProperty(ParamIDs::bd1PitchDecay, 0.26);
            pObj->setProperty(ParamIDs::bd1DecAmt, 0.66);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.22);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.60);
            pObj->setProperty(ParamIDs::bd1Level, 0.88);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.52);
            pObj->setProperty(ParamIDs::snrDecay, 0.22);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.58);
            pObj->setProperty(ParamIDs::snrLevel, 0.80);
            pObj->setProperty(ParamIDs::clpPitch, 0.86);
            pObj->setProperty(ParamIDs::clpSustain, 0.34);
            pObj->setProperty(ParamIDs::clpReverbMode, 0.0); // Dry crisp clap
            pObj->setProperty(ParamIDs::clpLevel, 0.74);
            pObj->setProperty(ParamIDs::hhDecay, 0.36);
            pObj->setProperty(ParamIDs::hhCutoff, 0.66);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.68);
            pObj->setProperty(ParamIDs::hhChLevel, 0.72);
            pObj->setProperty(ParamIDs::mstCompThresh, -14.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 4.0);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.32);
            pObj->setProperty(ParamIDs::mstDrive, 0.16);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.14);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            // Signature 16th-note kick roll on bar 1 beats 1-2 (steps 1..8 -> 0..7) + firm 4/4 pulse
            for (int s = 0; s < 8; ++s)
                setStep(VoiceBD1, s, (s == 0 || s == 4), 100, 1, (s % 2 == 0) ? 0.94f : 0.78f);
            for (int s : { 8, 12, 16, 20, 24, 28 })
                setStep(VoiceBD1, s, (s % 8 == 0), 100, 1, 0.94f);
            setStep(VoiceBD1, 30, false, 85, 1, 0.74f);
            setStep(VoiceBD1, 31, false, 85, 1, 0.82f);

            // Dry snare & clap on beats 2 & 4 across both bars
            for (int s : { 4, 12, 20, 28 })
            {
                setStep(VoiceSnare, s, true, 100, 1, 0.92f);
                setStep(VoiceClap,  s, true, 100, 1, 0.84f);
            }
            // Constant driving CH (8ths + synth-pop pulse) & OH offbeats
            for (int s = 0; s < 32; s += 2)
                setStep(VoiceCH, s, (s % 4 == 0), 100, 1, (s % 4 == 0) ? 0.84f : 0.60f);
            for (int s : { 2, 10, 18, 26 })
                setStep(VoiceOH, s, false, 100, 1, 0.74f);
            setStep(VoiceRimshot, 14, false, 75, 1, 0.60f);
            setStep(VoiceRimshot, 30, false, 75, 1, 0.64f);
            break;

        case 5: // 05 - Planet Rock (127 BPM, 0% Swing, 16 steps, classic 808 electro syncopation + CLV rimshot)
            pObj->setProperty(ParamIDs::bpm, 127.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            pObj->setProperty(ParamIDs::bd2Pitch, 0.21);
            pObj->setProperty(ParamIDs::bd2Decay, 0.82); // Long classic 808 tail
            pObj->setProperty(ParamIDs::bd2Tone, 0.58);
            pObj->setProperty(ParamIDs::bd2Level, 0.90);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.46);
            pObj->setProperty(ParamIDs::snrDecay, 0.30);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.62);
            pObj->setProperty(ParamIDs::snrLevel, 0.82);
            pObj->setProperty(ParamIDs::clpPitch, 0.88);
            pObj->setProperty(ParamIDs::clpReverbMode, 1.0);
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.40);
            pObj->setProperty(ParamIDs::clpLevel, 0.76);
            pObj->setProperty(ParamIDs::rimMode, 2.0); // CLV clave mode
            pObj->setProperty(ParamIDs::rimPitch, 0.52);
            pObj->setProperty(ParamIDs::rimModDecay, 0.20);
            pObj->setProperty(ParamIDs::rimLevel, 0.74);
            pObj->setProperty(ParamIDs::hhMode, 1.0); // Classic 808 FADE
            pObj->setProperty(ParamIDs::hhDecay, 0.46);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.68);
            pObj->setProperty(ParamIDs::hhChLevel, 0.70);
            pObj->setProperty(ParamIDs::mstCompThresh, -15.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 3.8);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.32);
            pObj->setProperty(ParamIDs::mstDrive, 0.18);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.15);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            // Classic electro 808 syncopation: steps 1, 7, 11 (0-based: 0, 6, 10)
            setStep(VoiceBD2, 0,  true,  100, 1, 0.98f);
            setStep(VoiceBD2, 6,  false, 100, 1, 0.86f);
            setStep(VoiceBD2, 10, true,  100, 1, 0.94f);
            setStep(VoiceBD2, 14, false, 45,  1, 0.68f);

            // Snare + Clap on 5 and 13 (0-based: 4, 12)
            for (int s : { 4, 12 })
            {
                setStep(VoiceSnare, s, true, 100, 1, 0.94f);
                setStep(VoiceClap,  s, true, 100, 1, 0.86f);
            }
            // 16th CH with expressive velocity groove
            for (int s = 0; s < 16; ++s)
            {
                const float v = (s % 4 == 0) ? 0.88f : ((s % 2 == 0) ? 0.68f : 0.44f);
                setStep(VoiceCH, s, (s % 4 == 0), 100, 1, v);
            }
            setStep(VoiceOH, 14, false, 100, 1, 0.76f);
            // Rimshot CLV groove
            for (int s : { 0, 3, 6, 10, 12 })
                setStep(VoiceRimshot, s, (s == 0 || s == 6), 100, 1, (s == 0 || s == 6) ? 0.84f : 0.66f);
            break;

        case 6: // 06 - Sexual Healing (94 BPM, 8% Swing, 16 steps, warm 808 slow groove + prominent CLV + soft hats)
            pObj->setProperty(ParamIDs::bpm, 94.0);
            pObj->setProperty(ParamIDs::swing, 8.0);
            pObj->setProperty(ParamIDs::bd2Pitch, 0.25);
            pObj->setProperty(ParamIDs::bd2Decay, 0.70);
            pObj->setProperty(ParamIDs::bd2Tone, 0.44); // Warm round LP
            pObj->setProperty(ParamIDs::bd2Level, 0.88);
            pObj->setProperty(ParamIDs::clpPitch, 0.84);
            pObj->setProperty(ParamIDs::clpSustain, 0.48);
            pObj->setProperty(ParamIDs::clpReverbMode, 1.0); // Soft INT reverb
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.58);
            pObj->setProperty(ParamIDs::clpCutoff, 0.50);
            pObj->setProperty(ParamIDs::clpLevel, 0.74);
            pObj->setProperty(ParamIDs::rimMode, 2.0); // Prominent CLV clave
            pObj->setProperty(ParamIDs::rimPitch, 0.56);
            pObj->setProperty(ParamIDs::rimModDecay, 0.24);
            pObj->setProperty(ParamIDs::rimLevel, 0.82);
            pObj->setProperty(ParamIDs::hhDecay, 0.34);
            pObj->setProperty(ParamIDs::hhCutoff, 0.58);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.58);
            pObj->setProperty(ParamIDs::hhChLevel, 0.60);
            pObj->setProperty(ParamIDs::mstCompThresh, -15.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 3.0);
            pObj->setProperty(ParamIDs::mstCompResp, 2.0); // Slow smooth glue
            pObj->setProperty(ParamIDs::mstCompBlend, 0.28);
            pObj->setProperty(ParamIDs::mstDrive, 0.10);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.10);
            pObj->setProperty(ParamIDs::mstVolume, 0.80);

            setStep(VoiceBD2, 0,  true,  100, 1, 0.94f);
            setStep(VoiceBD2, 3,  false, 100, 1, 0.68f);
            setStep(VoiceBD2, 8,  true,  100, 1, 0.90f);
            setStep(VoiceBD2, 10, false, 100, 1, 0.72f);

            setStep(VoiceClap, 4,  true, 100, 1, 0.86f);
            setStep(VoiceClap, 12, true, 100, 1, 0.90f);

            // Signature lush clave groove
            for (int s : { 0, 3, 6, 10, 14 })
                setStep(VoiceRimshot, s, (s == 0 || s == 10), 100, 1, (s == 0 || s == 10) ? 0.92f : 0.74f);

            // Delicate dynamic 16th hats
            for (int s = 0; s < 16; ++s)
            {
                if (s == 2 || s == 10) continue;
                const float v = (s % 4 == 0) ? 0.66f : ((s % 2 == 0) ? 0.50f : 0.34f);
                setStep(VoiceCH, s, false, 100, 1, v);
            }
            setStep(VoiceOH, 2,  false, 100, 1, 0.54f);
            setStep(VoiceOH, 10, false, 100, 1, 0.56f);
            break;

        case 7: // 07 - Billie Jean (117 BPM, 0% Swing, 16 steps, surgical dry pop/funk)
            pObj->setProperty(ParamIDs::bpm, 117.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.34);
            pObj->setProperty(ParamIDs::bd1Decay, 0.24); // Tight dry kick
            pObj->setProperty(ParamIDs::bd1PitchDecay, 0.22);
            pObj->setProperty(ParamIDs::bd1DecAmt, 0.62);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.14);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.54);
            pObj->setProperty(ParamIDs::bd1Level, 0.88);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.54);
            pObj->setProperty(ParamIDs::snrDecay, 0.22);
            pObj->setProperty(ParamIDs::snrTone, 0.42);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.54);
            pObj->setProperty(ParamIDs::snrLevel, 0.86);
            pObj->setProperty(ParamIDs::clpReverbMode, 0.0);
            pObj->setProperty(ParamIDs::clpLevel, 0.28); // Subtle dry transient layer
            pObj->setProperty(ParamIDs::hhCutoff, 0.68);
            pObj->setProperty(ParamIDs::hhChLevel, 0.72);
            pObj->setProperty(ParamIDs::mstCompThresh, -14.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 4.0);
            pObj->setProperty(ParamIDs::mstCompResp, 0.0); // Fast surgical punch
            pObj->setProperty(ParamIDs::mstCompBlend, 0.34);
            pObj->setProperty(ParamIDs::mstDrive, 0.08);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.08);
            pObj->setProperty(ParamIDs::mstVolume, 0.80);

            // Surgical kick strictly on 1 and 9 (0-based: 0, 8)
            setStep(VoiceBD1, 0, true, 100, 1, 0.96f);
            setStep(VoiceBD1, 8, true, 100, 1, 0.96f);
            // Crisp punchy snare on 5 and 13 (0-based: 4, 12)
            setStep(VoiceSnare, 4,  true, 100, 1, 0.96f);
            setStep(VoiceSnare, 12, true, 100, 1, 0.96f);
            setStep(VoiceClap,  4,  false, 100, 1, 0.55f);
            setStep(VoiceClap,  12, false, 100, 1, 0.55f);
            // 8th CH accented on strong beats + ultra-soft ghost 16ths
            for (int s = 0; s < 16; s += 2)
                setStep(VoiceCH, s, (s % 4 == 0), 100, 1, (s % 4 == 0) ? 0.90f : 0.62f);
            for (int s : { 3, 7, 11, 15 })
                setStep(VoiceCH, s, false, 100, 1, 0.24f);
            break;

        case 8: // 08 - Detroit 909 (126 BPM, 4% Swing, 16 steps, classic 909 Detroit house/techno + glue)
            pObj->setProperty(ParamIDs::bpm, 126.0);
            pObj->setProperty(ParamIDs::swing, 4.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.29);
            pObj->setProperty(ParamIDs::bd1Decay, 0.48);
            pObj->setProperty(ParamIDs::bd1PitchDecay, 0.30);
            pObj->setProperty(ParamIDs::bd1DecAmt, 0.72);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.28);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.60);
            pObj->setProperty(ParamIDs::bd1Level, 0.88);
            pObj->setProperty(ParamIDs::clpPitch, 0.88);
            pObj->setProperty(ParamIDs::clpReverbMode, 1.0);
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.44);
            pObj->setProperty(ParamIDs::clpLevel, 0.78);
            pObj->setProperty(ParamIDs::hhDecay, 0.54);
            pObj->setProperty(ParamIDs::hhCutoff, 0.68);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.76);
            pObj->setProperty(ParamIDs::hhChLevel, 0.62);
            pObj->setProperty(ParamIDs::cymSelect, 2.0); // Bright studio bell ride
            pObj->setProperty(ParamIDs::cymRidePitch, 0.56);
            pObj->setProperty(ParamIDs::cymRideDecay, 0.42);
            pObj->setProperty(ParamIDs::cymRideLevel, 0.64);
            pObj->setProperty(ParamIDs::mstCompThresh, -18.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 5.5);
            pObj->setProperty(ParamIDs::mstCompGain, 3.5);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.52); // Master glue pushing
            pObj->setProperty(ParamIDs::mstDrive, 0.22);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.18);
            pObj->setProperty(ParamIDs::mstVolume, 0.76);

            for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, true, 100, 1, 0.96f);
            for (int s : { 2, 6, 10, 14 }) setStep(VoiceOH, s, true, 100, 1, 0.88f);
            for (int s : { 0, 3, 4, 7, 8, 11, 12, 15 })
                setStep(VoiceCH, s, false, 100, 1, (s % 4 == 0) ? 0.58f : 0.46f);
            setStep(VoiceClap, 4,  true, 100, 1, 0.88f);
            setStep(VoiceClap, 12, true, 100, 1, 0.90f);
            for (int s = 0; s < 16; s += 2)
                setStep(VoiceRide, s, (s % 4 == 2), 100, 1, (s % 4 == 2) ? 0.80f : 0.62f);
            setStep(VoiceRimshot, 7,  false, 75, 1, 0.56f);
            setStep(VoiceRimshot, 14, false, 75, 1, 0.60f);
            break;

        case 9: // 09 - Amen Break (168 BPM, 0% Swing, 32 steps, classic jungle breakbeat + ghost snares + 2x ratchets)
            setAllLen(32);
            pObj->setProperty(ParamIDs::bpm, 168.0);
            pObj->setProperty(ParamIDs::swing, 0.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.33);
            pObj->setProperty(ParamIDs::bd1Decay, 0.26);
            pObj->setProperty(ParamIDs::bd1PitchDecay, 0.24);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.56);
            pObj->setProperty(ParamIDs::bd1Level, 0.86);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.58);
            pObj->setProperty(ParamIDs::snrDecay, 0.25);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.62);
            pObj->setProperty(ParamIDs::snrLevel, 0.86);
            pObj->setProperty(ParamIDs::cymSelect, 1.0);
            pObj->setProperty(ParamIDs::cymRidePitch, 0.58);
            pObj->setProperty(ParamIDs::cymRideDecay, 0.34);
            pObj->setProperty(ParamIDs::cymRideLevel, 0.62);
            pObj->setProperty(ParamIDs::cymCrashLevel, 0.58);
            pObj->setProperty(ParamIDs::hhChLevel, 0.55);
            pObj->setProperty(ParamIDs::mstCompThresh, -16.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 6.0);
            pObj->setProperty(ParamIDs::mstCompGain, 3.0);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.45);
            pObj->setProperty(ParamIDs::mstDrive, 0.26);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.20);
            pObj->setProperty(ParamIDs::mstVolume, 0.76);

            // Syncopated Amen BD1 across 32 steps
            for (int s : { 0, 2, 10, 11, 16, 18, 26 })
                setStep(VoiceBD1, s, (s == 0 || s == 16), 100, 1, (s == 0 || s == 16) ? 0.96f : 0.84f);

            // Main snares + signature low-velocity ghost notes + bar-end 2x ratchets
            for (int s : { 4, 12, 20, 28 })
                setStep(VoiceSnare, s, true, 100, 1, 0.96f);
            for (int s : { 7, 9, 15, 23, 25 })
                setStep(VoiceSnare, s, false, 100, 1, (s == 9 || s == 25) ? 0.36f : 0.28f);
            setStep(VoiceSnare, 30, false, 100, 2, 0.76f); // 2x jungle ratchet fill
            setStep(VoiceSnare, 31, true,  80,  2, 0.88f); // 2x accented turnaround

            // Relentless jungle Ride on 8ths
            for (int s = 0; s < 32; s += 2)
                setStep(VoiceRide, s, (s % 8 == 0), 100, 1, (s % 4 == 0) ? 0.82f : 0.66f);
            for (int s : { 1, 5, 13, 17, 21, 29 })
                setStep(VoiceCH, s, false, 100, 1, 0.38f);
            setStep(VoiceCrash, 0, true, 50, 1, 0.76f);
            break;

        case 10: // 10 - Funky Drummer (100 BPM, 18% Swing, 16 steps, funk break with ghost snares & OH barks)
            pObj->setProperty(ParamIDs::bpm, 100.0);
            pObj->setProperty(ParamIDs::swing, 18.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.31);
            pObj->setProperty(ParamIDs::bd1Decay, 0.32);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.18);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.46);
            pObj->setProperty(ParamIDs::bd1Level, 0.86);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.52);
            pObj->setProperty(ParamIDs::snrDecay, 0.24);
            pObj->setProperty(ParamIDs::snrTone, 0.46);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.58);
            pObj->setProperty(ParamIDs::snrLevel, 0.86);
            pObj->setProperty(ParamIDs::hhMode, 1.0); // Classic choke
            pObj->setProperty(ParamIDs::hhDecay, 0.28);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.74);
            pObj->setProperty(ParamIDs::hhChLevel, 0.70);
            pObj->setProperty(ParamIDs::mstCompThresh, -16.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 4.5);
            pObj->setProperty(ParamIDs::mstCompGain, 2.5);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.40);
            pObj->setProperty(ParamIDs::mstDrive, 0.18);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.14);
            pObj->setProperty(ParamIDs::mstVolume, 0.78);

            // BD1 syncopation on steps 1, 3, 11 (0-based: 0, 2, 10)
            setStep(VoiceBD1, 0,  true,  100, 1, 0.94f);
            setStep(VoiceBD1, 2,  false, 100, 1, 0.80f);
            setStep(VoiceBD1, 10, true,  100, 1, 0.88f);
            setStep(VoiceBD1, 6,  false, 40,  1, 0.62f);

            // Snare on 5 & 13 (4, 12) + iconic low-velocity ghost notes on 8, 10, 16 (7, 9, 15)
            setStep(VoiceSnare, 4,  true,  100, 1, 0.96f);
            setStep(VoiceSnare, 12, true,  100, 1, 0.96f);
            setStep(VoiceSnare, 7,  false, 100, 1, 0.26f);
            setStep(VoiceSnare, 9,  false, 100, 1, 0.30f);
            setStep(VoiceSnare, 15, false, 100, 1, 0.32f);

            // 16th CH + signature OH on steps 8 and 14 (0-based: 7, 13)
            for (int s = 0; s < 16; ++s)
            {
                if (s == 7 || s == 13) continue;
                const float v = (s % 4 == 0) ? 0.84f : ((s % 2 == 0) ? 0.68f : 0.42f);
                setStep(VoiceCH, s, (s % 4 == 0), 100, 1, v);
            }
            setStep(VoiceOH, 7,  false, 100, 1, 0.76f);
            setStep(VoiceOH, 13, true,  100, 1, 0.82f);
            break;

        case 11: // 11 - Acid House (124 BPM, 10% Swing, 16 steps, classic Chicago House + raw clap + Machine)
            pObj->setProperty(ParamIDs::bpm, 124.0);
            pObj->setProperty(ParamIDs::swing, 10.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.28);
            pObj->setProperty(ParamIDs::bd1Decay, 0.46);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.30);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.52);
            pObj->setProperty(ParamIDs::bd1Level, 0.88);
            pObj->setProperty(ParamIDs::clpPitch, 0.72); // Raw crunchy clap
            pObj->setProperty(ParamIDs::clpCutoff, 0.60);
            pObj->setProperty(ParamIDs::clpReverbMode, 1.0);
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.38);
            pObj->setProperty(ParamIDs::clpLevel, 0.82);
            pObj->setProperty(ParamIDs::rimMode, 0.0); // HI rimshot
            pObj->setProperty(ParamIDs::rimPitch, 0.54);
            pObj->setProperty(ParamIDs::rimResonance, 0.45);
            pObj->setProperty(ParamIDs::rimLevel, 0.70);
            pObj->setProperty(ParamIDs::macMembrPitch, 0.48);
            pObj->setProperty(ParamIDs::macDetune, 0.34);
            pObj->setProperty(ParamIDs::macMembrDecay, 0.26);
            pObj->setProperty(ParamIDs::macNoiseLevel, 0.25);
            pObj->setProperty(ParamIDs::macLevel, 0.56);
            pObj->setProperty(ParamIDs::hhDecay, 0.48);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.74);
            pObj->setProperty(ParamIDs::hhChLevel, 0.66);
            pObj->setProperty(ParamIDs::mstCompThresh, -16.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 4.5);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.40);
            pObj->setProperty(ParamIDs::mstDrive, 0.34);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.28);
            pObj->setProperty(ParamIDs::mstVolume, 0.76);

            for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, true, 100, 1, 0.96f);
            setStep(VoiceClap, 4,  true,  100, 1, 0.90f);
            setStep(VoiceClap, 12, true,  100, 1, 0.92f);
            setStep(VoiceClap, 15, false, 50,  1, 0.58f);
            for (int s : { 2, 6, 10, 14 }) setStep(VoiceOH, s, true, 100, 1, 0.84f);
            for (int s : { 0, 3, 4, 7, 8, 11, 12, 15 })
                setStep(VoiceCH, s, false, 100, 1, (s % 4 == 0) ? 0.68f : 0.52f);
            for (int s : { 3, 6, 11, 14 })
                setStep(VoiceRimshot, s, (s == 11), 100, 1, 0.72f);
            for (int s : { 1, 7, 10, 13 })
                setStep(VoiceMachine, s, false, 80, 1, (s == 10) ? 0.72f : 0.56f);
            break;

        case 12: // 12 - 90s Boom Bap (92 BPM, 24% Swing, 16 steps, heavy East Coast hip-hop + 25% Crash)
            pObj->setProperty(ParamIDs::bpm, 92.0);
            pObj->setProperty(ParamIDs::swing, 24.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.24); // Heavy boom-bap low end
            pObj->setProperty(ParamIDs::bd1Decay, 0.50);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.42);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.42);
            pObj->setProperty(ParamIDs::bd1Level, 0.90);
            pObj->setProperty(ParamIDs::snrShellPitch, 0.32); // Deep dusty snare
            pObj->setProperty(ParamIDs::snrCutoff, 0.42);
            pObj->setProperty(ParamIDs::snrDecay, 0.32);
            pObj->setProperty(ParamIDs::snrFilterMode, 1.0); // BP dusty tone
            pObj->setProperty(ParamIDs::snrResonance, 1.0);
            pObj->setProperty(ParamIDs::snrShellSnappy, 0.50);
            pObj->setProperty(ParamIDs::snrLevel, 0.88);
            pObj->setProperty(ParamIDs::hhCutoff, 0.52);
            pObj->setProperty(ParamIDs::hhDecay, 0.36);
            pObj->setProperty(ParamIDs::hhChLevel, 0.68);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.60);
            pObj->setProperty(ParamIDs::cymSelect, 3.0); // Dark crash
            pObj->setProperty(ParamIDs::cymCrashPitch, 0.44);
            pObj->setProperty(ParamIDs::cymCrashDecay, 0.58);
            pObj->setProperty(ParamIDs::cymCrashLevel, 0.52);
            pObj->setProperty(ParamIDs::mstCompThresh, -18.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 5.0);
            pObj->setProperty(ParamIDs::mstCompGain, 3.0);
            pObj->setProperty(ParamIDs::mstCompResp, 2.0); // Slow warm pump
            pObj->setProperty(ParamIDs::mstCompBlend, 0.46);
            pObj->setProperty(ParamIDs::mstDrive, 0.32);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.24);
            pObj->setProperty(ParamIDs::mstVolume, 0.76);

            setStep(VoiceBD1, 0,  true,  100, 1, 0.96f);
            setStep(VoiceBD1, 7,  false, 100, 1, 0.76f);
            setStep(VoiceBD1, 8,  true,  100, 1, 0.90f);
            setStep(VoiceBD1, 10, false, 100, 1, 0.84f);
            setStep(VoiceBD1, 15, false, 35,  1, 0.62f);

            setStep(VoiceSnare, 4,  true,  100, 1, 0.98f);
            setStep(VoiceSnare, 12, true,  100, 1, 0.98f);
            setStep(VoiceSnare, 14, false, 45,  1, 0.28f);

            // 8th CH with strong boom-bap velocity dynamics
            for (int s = 0; s < 16; s += 2)
                setStep(VoiceCH, s, (s % 4 == 0), 100, 1, (s % 4 == 0) ? 0.86f : 0.40f);
            setStep(VoiceOH, 14, false, 65, 1, 0.60f);
            // Soft Crash on step 1 with 25% probability
            setStep(VoiceCrash, 0, false, 25, 1, 0.58f);
            break;

        case 13: // 13 - Berlin Dub (128 BPM, 6% Swing, Polyrhythmic: BD1/OH=16, Machine=11 @70%, Rim=7 @60%)
            pObj->setProperty(ParamIDs::bpm, 128.0);
            pObj->setProperty(ParamIDs::swing, 6.0);
            pObj->setProperty(ParamIDs::bd1Pitch, 0.21); // Deep sub-bass techno kick
            pObj->setProperty(ParamIDs::bd1Decay, 0.62);
            pObj->setProperty(ParamIDs::bd1PitchDecay, 0.28);
            pObj->setProperty(ParamIDs::bd1SubLevel, 0.48);
            pObj->setProperty(ParamIDs::bd1ClickLevel, 0.34);
            pObj->setProperty(ParamIDs::bd1Level, 0.90);
            pObj->setProperty(ParamIDs::hhCutoff, 0.42); // Dark filtered dub hats
            pObj->setProperty(ParamIDs::hhDecay, 0.44);
            pObj->setProperty(ParamIDs::hhFilterOn, 1.0);
            pObj->setProperty(ParamIDs::hhOhLevel, 0.66);
            pObj->setProperty(ParamIDs::hhChLevel, 0.52);
            pObj->setProperty(ParamIDs::macMembrPitch, 0.46);
            pObj->setProperty(ParamIDs::macDetune, -0.38);
            pObj->setProperty(ParamIDs::macMembrDecay, 0.42);
            pObj->setProperty(ParamIDs::macNoiseDecay, 0.48);
            pObj->setProperty(ParamIDs::macLevel, 0.66);
            pObj->setProperty(ParamIDs::rimMode, 0.0);
            pObj->setProperty(ParamIDs::rimCutoff, 0.48);
            pObj->setProperty(ParamIDs::rimResonance, 0.62);
            pObj->setProperty(ParamIDs::rimFilterMod, 0.45);
            pObj->setProperty(ParamIDs::rimModDecay, 0.32);
            pObj->setProperty(ParamIDs::rimLevel, 0.68);
            pObj->setProperty(ParamIDs::clpReverbMode, 2.0); // Post-filter dub tail
            pObj->setProperty(ParamIDs::clpReverbDecay, 0.74);
            pObj->setProperty(ParamIDs::clpCutoff, 0.44);
            pObj->setProperty(ParamIDs::clpLevel, 0.58);
            pObj->setProperty(ParamIDs::mstCompThresh, -16.0);
            pObj->setProperty(ParamIDs::mstCompRatio, 4.5);
            pObj->setProperty(ParamIDs::mstCompGain, 2.5);
            pObj->setProperty(ParamIDs::mstCompBlend, 0.44);
            pObj->setProperty(ParamIDs::mstDrive, 0.26);
            pObj->setProperty(ParamIDs::mstDriveBlend, 0.22);
            pObj->setProperty(ParamIDs::mstVolume, 0.76);

            // Polyrhythmic lengths
            snap.tracks[VoiceMachine].length = 11;
            snap.tracks[VoiceRimshot].length = 7;

            for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, true, 100, 1, 0.94f);
            for (int s : { 2, 6, 10, 14 }) setStep(VoiceOH, s, false, 100, 1, 0.78f);
            for (int s : { 0, 3, 7, 8, 11, 15 })
                setStep(VoiceCH, s, false, 75, 1, (s % 4 == 0) ? 0.50f : 0.38f);
            // Machine on 11-step polyrhythm @ 70% probability
            for (int s : { 0, 3, 6, 9 })
                setStep(VoiceMachine, s, (s == 0), 70, 1, (s == 0) ? 0.82f : 0.64f);
            // Rimshot on 7-step polyrhythm @ 60% probability
            for (int s : { 1, 4, 6 })
                setStep(VoiceRimshot, s, (s == 1), 60, 1, (s == 1) ? 0.78f : 0.60f);
            // Occasional dub reverb clap
            setStep(VoiceClap, 12, false, 45, 1, 0.72f);
            break;
    }

    root->setProperty("params", juce::var(pObj));

    auto seqObj = new juce::DynamicObject();
    seqObj->setProperty("muteMask", 0);
    seqObj->setProperty("soloMask", 0);

    juce::Array<juce::var> tracksArr;
    for (int t = 0; t < kNumVoices; ++t)
    {
        const auto& tr = snap.tracks[static_cast<size_t>(t)];
        auto trObj = new juce::DynamicObject();
        trObj->setProperty("length", tr.length);
        juce::Array<juce::var> stepsArr;
        for (int s = 0; s < seq::kGridMaxSteps; ++s)
        {
            const auto& st = tr.steps[static_cast<size_t>(s)];
            if (!st.active) continue;
            juce::Array<juce::var> tuple;
            tuple.add(s);
            tuple.add(st.accent ? 1 : 0);
            tuple.add(static_cast<int>(st.probability));
            tuple.add(static_cast<int>(st.ratchet));
            tuple.add(static_cast<double>(std::round(st.velocity * 100.0f) * 0.01f));
            stepsArr.add(juce::var(tuple));
        }
        trObj->setProperty("steps", juce::var(stepsArr));
        tracksArr.add(juce::var(trObj));
    }
    seqObj->setProperty("tracks", juce::var(tracksArr));
    root->setProperty("sequencer", juce::var(seqObj));

    return juce::JSON::toString(juce::var(root), false);
}

} // namespace volt10::presets
