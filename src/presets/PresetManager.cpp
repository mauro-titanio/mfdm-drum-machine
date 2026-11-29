#include "PresetManager.h"
#include "../Parameters.h"

namespace volt10::presets
{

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
    const auto existing = presetsDir.findChildFiles(juce::File::findFiles, false, "*.json");
    if (!existing.isEmpty())
        return;

    static constexpr const char* kFactoryNames[3] = {
        "01 - Industrial Drive",
        "02 - Polyrhythm 7-13",
        "03 - Broken Electro"
    };

    for (int i = 0; i < 3; ++i)
    {
        auto f = presetsDir.getChildFile(juce::String(kFactoryNames[i]) + ".json");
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
    root->setProperty("version", 2);
    if (presetName.isNotEmpty())
        root->setProperty("name", presetName);

    // 1. Serialize all APVTS parameters (normalized + plain value via copyState XML properties)
    auto paramsObj = new juce::DynamicObject();
    const auto state = apvts.copyState();
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto child = state.getChild(i);
        if (child.hasProperty("id") && child.hasProperty("value"))
            paramsObj->setProperty(child.getProperty("id").toString(), child.getProperty("value"));
    }
    root->setProperty("params", juce::var(paramsObj));

    // 2. Serialize complete GridSequencer snapshot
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
            // Tuple: [stepIndex, accent(0/1), probability(10..100), ratchet(1..8)]
            juce::Array<juce::var> tuple;
            tuple.add(s);
            tuple.add(st.accent ? 1 : 0);
            tuple.add(static_cast<int>(st.probability));
            tuple.add(static_cast<int>(st.ratchet));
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

    // 1. Restore APVTS parameters cleanly (notifying host for DAW consistency)
    if (const auto* paramsObj = root->getProperty("params").getDynamicObject())
    {
        const auto& props = paramsObj->getProperties();
        for (int i = 0; i < props.size(); ++i)
        {
            const auto paramId = props.getName(i).toString();
            // Do not overwrite DAW Host Sync preference when loading sound/pattern presets
            if (paramId == ParamIDs::hostSync)
                continue;

            if (auto* param = apvts.getParameter(paramId))
            {
                const float plainVal = static_cast<float>(static_cast<double>(props.getValueAt(i)));
                param->setValueNotifyingHost(param->convertTo0to1(plainVal));
            }
        }
    }

    // 2. Restore GridSequencer state atomically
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
    root->setProperty("version", 2);

    auto pObj = new juce::DynamicObject();
    seq::GridPatternSnapshot snap;

    auto setStep = [&](int track, int step, bool acc = false, uint8_t prob = 100, uint8_t ratch = 1)
    {
        if (track >= 0 && track < kNumVoices && step >= 0 && step < seq::kGridMaxSteps)
            snap.tracks[static_cast<size_t>(track)].steps[static_cast<size_t>(step)] = { true, acc, prob, ratch };
    };

    if (presetIndex == 0)
    {
        // Preset 1: Industrial Drive (128 BPM, 16 steps, punchy techno groove + ratchets + prob)
        root->setProperty("name", "01 - Industrial Drive");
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
        pObj->setProperty(ParamIDs::mstCompBlend, 0.45);
        pObj->setProperty(ParamIDs::mstDrive, 0.35);
        pObj->setProperty(ParamIDs::mstDriveBlend, 0.30);

        for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, s == 0 || s == 8, 100, 1);
        setStep(VoiceBD2, 14, false, 70, 1);
        setStep(VoiceMachine, 3, false, 90, 1);
        setStep(VoiceMachine, 10, true, 100, 2);
        setStep(VoiceMachine, 15, false, 60, 1);
        setStep(VoiceSnare, 4, true, 100, 1);
        setStep(VoiceSnare, 12, true, 100, 1);
        setStep(VoiceClap, 12, true, 75, 1);
        setStep(VoiceRimshot, 6, false, 80, 1);
        setStep(VoiceRimshot, 11, false, 60, 1);
        for (int s : { 2, 6, 10, 14 }) setStep(VoiceOH, s, s == 6 || s == 14, 100, 1);
        for (int s = 0; s < 16; s += 2) setStep(VoiceCH, s, s == 0 || s == 8, 100, 1);
        setStep(VoiceCH, 15, false, 90, 3);
        setStep(VoiceCrash, 0, true, 40, 1);
        for (int s : { 4, 8, 12 }) setStep(VoiceRide, s, false, 85, 1);
    }
    else if (presetIndex == 1)
    {
        // Preset 2: Polyrhythm 7-13 (124 BPM, true odd lengths across voices!)
        root->setProperty("name", "02 - Polyrhythm 7-13");
        pObj->setProperty(ParamIDs::bpm, 124.0);
        pObj->setProperty(ParamIDs::swing, 0.0);
        pObj->setProperty(ParamIDs::bd1Pitch, 0.32);
        pObj->setProperty(ParamIDs::bd1Wave, 0.0);
        pObj->setProperty(ParamIDs::macMembrPitch, 0.58);
        pObj->setProperty(ParamIDs::macDetune, 0.62);
        pObj->setProperty(ParamIDs::macMembrDecay, 0.32);
        pObj->setProperty(ParamIDs::rimMode, 2.0); // CLV bright clave
        pObj->setProperty(ParamIDs::rimResonance, 0.65);
        pObj->setProperty(ParamIDs::cymSelect, 4.0);
        pObj->setProperty(ParamIDs::cymRideLoop, 1.0);
        pObj->setProperty(ParamIDs::mstDrive, 0.28);
        pObj->setProperty(ParamIDs::mstDriveBlend, 0.25);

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

        for (int s : { 0, 4, 8, 12 }) setStep(VoiceBD1, s, s == 0, 100, 1);
        for (int s : { 0, 7, 10 })    setStep(VoiceBD2, s, s == 0, 80, 1);
        for (int s : { 0, 2, 5 })     setStep(VoiceMachine, s, s == 0, 95, s == 5 ? 2 : 1);
        for (int s : { 4, 12 })       setStep(VoiceSnare, s, true, 100, 1);
        for (int s : { 3, 9 })        setStep(VoiceClap, s, s == 9, 85, 1);
        for (int s : { 1, 5, 10 })    setStep(VoiceRimshot, s, s == 5, 90, 1);
        setStep(VoiceOH, 2, true, 90, 1);
        for (int s : { 0, 2, 4, 6, 8 }) setStep(VoiceCH, s, s == 0, 100, s == 8 ? 2 : 1);
        setStep(VoiceCrash, 0, true, 30, 1);
        for (int s : { 0, 3, 5 })     setStep(VoiceRide, s, s == 0, 80, 1);
    }
    else
    {
        // Preset 3: Broken Electro (116 BPM, 36% swing, 808 BD2 + lo-fi LFSR clap + long snappy snare)
        root->setProperty("name", "03 - Broken Electro");
        pObj->setProperty(ParamIDs::bpm, 116.0);
        pObj->setProperty(ParamIDs::swing, 36.0);
        pObj->setProperty(ParamIDs::bd1Pitch, 0.24);
        pObj->setProperty(ParamIDs::bd1Decay, 0.35);
        pObj->setProperty(ParamIDs::bd2Pitch, 0.22);
        pObj->setProperty(ParamIDs::bd2Decay, 0.78);
        pObj->setProperty(ParamIDs::bd2Tone, 0.55);
        pObj->setProperty(ParamIDs::snrDecay, 0.52);
        pObj->setProperty(ParamIDs::snrResonance, 1.0); // Medium res
        pObj->setProperty(ParamIDs::clpPitch, 0.35);    // Crunchy retro LFSR
        pObj->setProperty(ParamIDs::clpReverbMode, 2.0);// Ext post-filter reverb
        pObj->setProperty(ParamIDs::cymSelect, 5.0);
        pObj->setProperty(ParamIDs::cymRideLoop, 1.0);
        pObj->setProperty(ParamIDs::mstCompGain, 4.0);
        pObj->setProperty(ParamIDs::mstCompBlend, 0.50);

        for (int t = 0; t < kNumVoices; ++t)
            snap.tracks[static_cast<size_t>(t)].length = 16;
        snap.tracks[VoiceRide].length = 24;

        for (int s : { 0, 6, 10 }) setStep(VoiceBD1, s, s == 0, 100, 1);
        for (int s : { 0, 10 })    setStep(VoiceBD2, s, true, 100, 1);
        setStep(VoiceMachine, 14, true, 85, 4);
        for (int s : { 4, 12 })    setStep(VoiceSnare, s, true, 100, 1);
        setStep(VoiceSnare, 15, false, 55, 2);
        setStep(VoiceClap, 4, false, 80, 1);
        setStep(VoiceClap, 12, true, 100, 1);
        for (int s : { 2, 9 })     setStep(VoiceRimshot, s, false, 75, 1);
        for (int s : { 6, 14 })    setStep(VoiceOH, s, true, 100, 1);
        for (int s = 0; s < 16; ++s)
            if (s % 2 == 0 || s == 7 || s == 15)
                setStep(VoiceCH, s, s == 0 || s == 8, s % 2 == 0 ? 100 : 65, s == 15 ? 2 : 1);
        for (int s : { 0, 8, 16, 20 }) setStep(VoiceRide, s, s == 0, 75, 1);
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
