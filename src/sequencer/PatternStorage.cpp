#include "PatternStorage.h"

namespace volt10::seq
{

namespace
{
bool isStepDefault(const StepData& s) noexcept
{
    return !s.active && s.accented && s.ratchet == 1 && s.oddsProb == 0 && s.microTiming == 0;
}

bool isTrackDefault(const TrackData& t) noexcept
{
    if (t.length != 16 || t.scale != ScaleDivision::Div1 || t.direction != PlayDirection::FWD || t.shuffle != 0)
        return false;
    for (const auto& s : t.steps)
        if (!isStepDefault(s))
            return false;
    return true;
}

bool isPatternDefault(const PatternData& p) noexcept
{
    if (p.masterLength != 16)
        return false;
    for (const auto& t : p.tracks)
        if (!isTrackDefault(t))
            return false;
    return true;
}
} // namespace

juce::String PatternStorage::toJsonString(const SequencerMemory& mem)
{
    auto root = new juce::DynamicObject();
    root->setProperty("format", "VOLT-10-MEMORY");
    root->setProperty("version", 1);
    root->setProperty("activeBank", static_cast<int>(mem.activeBank));
    root->setProperty("activePattern", static_cast<int>(mem.activePattern));
    root->setProperty("activeSong", static_cast<int>(mem.activeSong));

    // Config
    auto cfgObj = new juce::DynamicObject();
    cfgObj->setProperty("globalAccentTwoStep", mem.config.globalAccentTwoStep);
    cfgObj->setProperty("invertedOdds", mem.config.invertedOdds);
    cfgObj->setProperty("barFollow", mem.config.barFollow);
    cfgObj->setProperty("bankBpmLoad", mem.config.bankBpmLoad);
    cfgObj->setProperty("lastPatternLoad", mem.config.lastPatternLoad);
    cfgObj->setProperty("useUserSamples", mem.config.useUserSamples);
    cfgObj->setProperty("midiInChannel", static_cast<int>(mem.config.midiInChannel));
    cfgObj->setProperty("midiOutChannel", static_cast<int>(mem.config.midiOutChannel));
    cfgObj->setProperty("midiClockOutMode", static_cast<int>(mem.config.midiClockOutMode));
    root->setProperty("config", juce::var(cfgObj));

    // Banks (sparse serialization for compact, fast JSON)
    juce::Array<juce::var> banksArr;
    for (int b = 0; b < kNumBanks; ++b)
    {
        const auto& bank = mem.banks[static_cast<size_t>(b)];
        juce::Array<juce::var> patsArr;

        for (int p = 0; p < kNumPatterns; ++p)
        {
            const auto& pat = bank.patterns[static_cast<size_t>(p)];
            if (isPatternDefault(pat))
                continue;

            auto patObj = new juce::DynamicObject();
            patObj->setProperty("idx", p);
            patObj->setProperty("masterLength", static_cast<int>(pat.masterLength));

            juce::Array<juce::var> tracksArr;
            for (int t = 0; t < kNumVoices; ++t)
            {
                const auto& tr = pat.tracks[static_cast<size_t>(t)];
                if (isTrackDefault(tr))
                    continue;

                auto trObj = new juce::DynamicObject();
                trObj->setProperty("idx", t);
                trObj->setProperty("length", static_cast<int>(tr.length));
                trObj->setProperty("scale", static_cast<int>(tr.scale));
                trObj->setProperty("direction", static_cast<int>(tr.direction));
                trObj->setProperty("shuffle", static_cast<int>(tr.shuffle));

                juce::Array<juce::var> stepsArr;
                for (int s = 0; s < kMaxSteps; ++s)
                {
                    const auto& st = tr.steps[static_cast<size_t>(s)];
                    if (isStepDefault(st))
                        continue;

                    // Compact 6-int array: [stepIdx, active, accented, ratchet, oddsProb, microTiming]
                    juce::Array<juce::var> stTuple;
                    stTuple.add(s);
                    stTuple.add(st.active ? 1 : 0);
                    stTuple.add(st.accented ? 1 : 0);
                    stTuple.add(static_cast<int>(st.ratchet));
                    stTuple.add(static_cast<int>(st.oddsProb));
                    stTuple.add(static_cast<int>(st.microTiming));
                    stepsArr.add(juce::var(stTuple));
                }
                trObj->setProperty("steps", juce::var(stepsArr));
                tracksArr.add(juce::var(trObj));
            }

            patObj->setProperty("tracks", juce::var(tracksArr));
            patsArr.add(juce::var(patObj));
        }

        if (!patsArr.isEmpty() || std::abs(bank.bpm - 120.0f) > 0.01f)
        {
            auto bankObj = new juce::DynamicObject();
            bankObj->setProperty("idx", b);
            bankObj->setProperty("bpm", static_cast<double>(bank.bpm));
            bankObj->setProperty("patterns", juce::var(patsArr));
            banksArr.add(juce::var(bankObj));
        }
    }
    root->setProperty("banks", juce::var(banksArr));

    // Songs
    juce::Array<juce::var> songsArr;
    for (int s = 0; s < kNumSongs; ++s)
    {
        const auto& song = mem.songs[static_cast<size_t>(s)];
        juce::Array<juce::var> partsArr;
        for (int p = 0; p < kMaxSongParts; ++p)
        {
            const auto& part = song.parts[static_cast<size_t>(p)];
            if (!part.enabled)
                continue;
            juce::Array<juce::var> tuple;
            tuple.add(p);
            tuple.add(static_cast<int>(part.patternIndex));
            tuple.add(static_cast<int>(part.repeats));
            partsArr.add(juce::var(tuple));
        }
        if (!partsArr.isEmpty())
        {
            auto songObj = new juce::DynamicObject();
            songObj->setProperty("idx", s);
            songObj->setProperty("bank", static_cast<int>(song.bankIndex));
            songObj->setProperty("parts", juce::var(partsArr));
            songsArr.add(juce::var(songObj));
        }
    }
    root->setProperty("songs", juce::var(songsArr));

    return juce::JSON::toString(juce::var(root), false);
}

bool PatternStorage::fromJsonString(const juce::String& jsonText, SequencerMemory& outMem)
{
    juce::var parsed;
    auto result = juce::JSON::parse(jsonText, parsed);
    if (result.failed() || !parsed.isObject())
        return false;

    const auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return false;

    if (root->getProperty("format").toString() != "VOLT-10-MEMORY")
        return false;

    SequencerMemory loaded{};
    loaded.activeBank    = static_cast<uint8_t>(std::clamp<int>(root->getProperty("activeBank"), 0, kNumBanks - 1));
    loaded.activePattern = static_cast<uint8_t>(std::clamp<int>(root->getProperty("activePattern"), 0, kNumPatterns - 1));
    loaded.activeSong    = static_cast<uint8_t>(std::clamp<int>(root->getProperty("activeSong"), 0, kNumSongs - 1));

    if (const auto* cfgObj = root->getProperty("config").getDynamicObject())
    {
        loaded.config.globalAccentTwoStep = static_cast<bool>(cfgObj->getProperty("globalAccentTwoStep"));
        loaded.config.invertedOdds        = static_cast<bool>(cfgObj->getProperty("invertedOdds"));
        loaded.config.barFollow           = static_cast<bool>(cfgObj->getProperty("barFollow"));
        loaded.config.bankBpmLoad         = static_cast<bool>(cfgObj->getProperty("bankBpmLoad"));
        loaded.config.lastPatternLoad     = static_cast<bool>(cfgObj->getProperty("lastPatternLoad"));
        loaded.config.useUserSamples      = static_cast<bool>(cfgObj->getProperty("useUserSamples"));
        loaded.config.midiInChannel       = static_cast<uint8_t>(std::clamp<int>(cfgObj->getProperty("midiInChannel"), 0, 17));
        loaded.config.midiOutChannel      = static_cast<uint8_t>(std::clamp<int>(cfgObj->getProperty("midiOutChannel"), 0, 17));
        loaded.config.midiClockOutMode    = static_cast<uint8_t>(std::clamp<int>(cfgObj->getProperty("midiClockOutMode"), 0, 2));
    }

    if (const auto* banksArr = root->getProperty("banks").getArray())
    {
        for (const auto& bVar : *banksArr)
        {
            const auto* bObj = bVar.getDynamicObject();
            if (!bObj) continue;
            const int bIdx = static_cast<int>(bObj->getProperty("idx"));
            if (bIdx < 0 || bIdx >= kNumBanks) continue;

            auto& bank = loaded.banks[static_cast<size_t>(bIdx)];
            bank.bpm = std::clamp(static_cast<float>(static_cast<double>(bObj->getProperty("bpm"))), 30.0f, 300.0f);

            if (const auto* patsArr = bObj->getProperty("patterns").getArray())
            {
                for (const auto& pVar : *patsArr)
                {
                    const auto* pObj = pVar.getDynamicObject();
                    if (!pObj) continue;
                    const int pIdx = static_cast<int>(pObj->getProperty("idx"));
                    if (pIdx < 0 || pIdx >= kNumPatterns) continue;

                    auto& pat = bank.patterns[static_cast<size_t>(pIdx)];
                    pat.masterLength = static_cast<uint8_t>(std::clamp<int>(pObj->getProperty("masterLength"), 1, kMaxSteps));

                    if (const auto* tracksArr = pObj->getProperty("tracks").getArray())
                    {
                        for (const auto& tVar : *tracksArr)
                        {
                            const auto* tObj = tVar.getDynamicObject();
                            if (!tObj) continue;
                            const int tIdx = static_cast<int>(tObj->getProperty("idx"));
                            if (tIdx < 0 || tIdx >= kNumVoices) continue;

                            auto& tr = pat.tracks[static_cast<size_t>(tIdx)];
                            tr.length    = static_cast<uint8_t>(std::clamp<int>(tObj->getProperty("length"), 1, kMaxSteps));
                            tr.scale     = static_cast<ScaleDivision>(std::clamp<int>(tObj->getProperty("scale"), 0, 7));
                            tr.direction = static_cast<PlayDirection>(std::clamp<int>(tObj->getProperty("direction"), 0, 4));
                            tr.shuffle   = static_cast<uint8_t>(std::clamp<int>(tObj->getProperty("shuffle"), 0, 15));

                            if (const auto* stepsArr = tObj->getProperty("steps").getArray())
                            {
                                for (const auto& sVar : *stepsArr)
                                {
                                    const auto* tuple = sVar.getArray();
                                    if (!tuple || tuple->size() < 6) continue;
                                    const int sIdx = static_cast<int>((*tuple)[0]);
                                    if (sIdx < 0 || sIdx >= kMaxSteps) continue;

                                    auto& st = tr.steps[static_cast<size_t>(sIdx)];
                                    st.active      = static_cast<int>((*tuple)[1]) != 0;
                                    st.accented    = static_cast<int>((*tuple)[2]) != 0;
                                    st.ratchet     = static_cast<uint8_t>(std::clamp<int>((*tuple)[3], 1, 8));
                                    st.oddsProb    = static_cast<uint8_t>(std::clamp<int>((*tuple)[4], 0, kNumOddsProbValues - 1));
                                    st.microTiming = static_cast<int8_t>(std::clamp<int>((*tuple)[5], -50, 50));
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (const auto* songsArr = root->getProperty("songs").getArray())
    {
        for (const auto& sVar : *songsArr)
        {
            const auto* sObj = sVar.getDynamicObject();
            if (!sObj) continue;
            const int sIdx = static_cast<int>(sObj->getProperty("idx"));
            if (sIdx < 0 || sIdx >= kNumSongs) continue;

            auto& song = loaded.songs[static_cast<size_t>(sIdx)];
            song.bankIndex = static_cast<uint8_t>(std::clamp<int>(sObj->getProperty("bank"), 0, kNumBanks - 1));

            if (const auto* partsArr = sObj->getProperty("parts").getArray())
            {
                for (const auto& pVar : *partsArr)
                {
                    const auto* tuple = pVar.getArray();
                    if (!tuple || tuple->size() < 3) continue;
                    const int partIdx = static_cast<int>((*tuple)[0]);
                    if (partIdx < 0 || partIdx >= kMaxSongParts) continue;

                    auto& part = song.parts[static_cast<size_t>(partIdx)];
                    part.patternIndex = static_cast<uint8_t>(std::clamp<int>((*tuple)[1], 0, kSongStopPattern));
                    part.repeats      = static_cast<uint8_t>(std::clamp<int>((*tuple)[2], 1, 9));
                    part.enabled      = true;
                }
            }
        }
    }

    outMem = loaded;
    return true;
}

bool PatternStorage::saveBackupToFile(const SequencerMemory& mem, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    return file.replaceWithText(toJsonString(mem));
}

bool PatternStorage::loadBackupFromFile(const juce::File& file, SequencerMemory& outMem)
{
    if (!file.existsAsFile())
        return false;
    return fromJsonString(file.loadFileAsString(), outMem);
}

juce::File PatternStorage::getDefaultMemoryFile()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("VOLT-10")
        .getChildFile("memory.json");
}

} // namespace volt10::seq
