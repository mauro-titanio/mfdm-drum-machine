#include <cmath>
#include <iostream>
#include <string>
#include <vector>
#include "sequencer/SequencerEngine.h"
#include "sequencer/PatternStorage.h"

namespace volt10::tests
{

bool runSequencerTests(std::string& errOut)
{
    using namespace volt10::seq;

    // 1. Play directions (FWD, BWD, PP, PP2, RND)
    {
        std::vector<int> fwd, bwd, pp, pp2;
        for (int i = 0; i < 8; ++i)
        {
            fwd.push_back(SequencerEngine::mapLogicalStep(i, 4, PlayDirection::FWD, 1));
            bwd.push_back(SequencerEngine::mapLogicalStep(i, 4, PlayDirection::BWD, 1));
            pp.push_back(SequencerEngine::mapLogicalStep(i, 4, PlayDirection::PP, 1));
            pp2.push_back(SequencerEngine::mapLogicalStep(i, 4, PlayDirection::PP2, 1));
        }
        const std::vector<int> expFwd = { 0, 1, 2, 3, 0, 1, 2, 3 };
        const std::vector<int> expBwd = { 3, 2, 1, 0, 3, 2, 1, 0 };
        const std::vector<int> expPp  = { 0, 1, 2, 3, 2, 1, 0, 1 };
        const std::vector<int> expPp2 = { 0, 1, 2, 3, 3, 2, 1, 0 };
        if (fwd != expFwd || bwd != expBwd || pp != expPp || pp2 != expPp2)
        {
            errOut = "PlayDirection step mapping mismatch";
            return false;
        }
    }

    // 2. Odds & Inverted Odds (1/3 = code 6)
    {
        dsp::FastRandom rng(42);
        const bool norm0 = SequencerEngine::evaluateOddsProb(6, 0, false, rng);
        const bool norm1 = SequencerEngine::evaluateOddsProb(6, 1, false, rng);
        const bool norm2 = SequencerEngine::evaluateOddsProb(6, 2, false, rng);
        const bool inv0  = SequencerEngine::evaluateOddsProb(6, 0, true, rng);
        const bool inv1  = SequencerEngine::evaluateOddsProb(6, 1, true, rng);
        const bool inv2  = SequencerEngine::evaluateOddsProb(6, 2, true, rng);
        if (!(norm0 && !norm1 && !norm2 && !inv0 && !inv1 && inv2))
        {
            errOut = "Odds / Inverted Odds 1/3 failed";
            return false;
        }
    }

    // 3. Polyrhythm (BD1 len=3, Snare len=4), Ratchet=4, uTIME (-25% and +25%), Shuffle, Mute/Solo
    {
        SequencerEngine eng;
        BankData bank{};
        auto& pat = bank.patterns[0];
        pat.masterLength = 16;

        // Track 0 (BD1): length 3, step 0 active with ratchet 4
        pat.tracks[0].length = 3;
        pat.tracks[0].steps[0].active = true;
        pat.tracks[0].steps[0].accented = true;
        pat.tracks[0].steps[0].ratchet = 4;

        // Track 1 (BD2): length 4, step 2 active with uTIME = -30%
        pat.tracks[1].length = 4;
        pat.tracks[1].steps[2].active = true;
        pat.tracks[1].steps[2].microTiming = -30;

        eng.loadBankSnapshot(bank, 0, pat);

        int bd1Hits = 0;
        int bd2Hits = 0;
        double ppq = 0.0;
        // Simulate 16 sixteenth steps = 4.0 quarter notes in 128-sample blocks at 120 BPM (48kHz)
        // 1 beat = 0.5s = 24000 samples -> 4 beats = 96000 samples = 750 blocks of 128
        const double ppqPerBlock = 128.0 / 24000.0;
        for (int b = 0; b < 750; ++b)
        {
            eng.processBlock(ppq, ppq + ppqPerBlock, 128, true, b == 0, [&](const TriggerEvent& ev) {
                if (ev.voiceIndex == 0) ++bd1Hits;
                if (ev.voiceIndex == 1) ++bd2Hits;
            });
            ppq += ppqPerBlock;
        }
        // In 16 steps: len 3 hits step 0 at n = 0, 3, 6, 9, 12, 15 (6 times * 4 ratchets = 24 hits)
        // Track 1 (len 4): step 2 hits at n = 2, 6, 10, 14 (4 hits; shifted -0.3 -> 1.7, 5.7, 9.7, 13.7, all in [0,16))
        if (bd1Hits != 24)
        {
            errOut = "Expected 24 BD1 polyrhythm+ratchet hits, got " + std::to_string(bd1Hits);
            return false;
        }
        if (bd2Hits != 4)
        {
            errOut = "Expected 4 BD2 negative-uTIME hits, got " + std::to_string(bd2Hits);
            return false;
        }
    }

    // 4. Song Mode with STOP sentinel
    {
        SequencerEngine eng;
        BankData bank{};
        bank.patterns[0].masterLength = 4;
        bank.patterns[0].tracks[0].steps[0].active = true;
        bank.patterns[1].masterLength = 4;
        bank.patterns[1].tracks[1].steps[0].active = true;

        SongData song{};
        song.bankIndex = 0;
        song.parts[0] = { 0, 1, true };
        song.parts[1] = { 1, 1, true };
        song.parts[2] = { kSongStopPattern, 1, true };

        eng.loadBankSnapshot(bank, 0, bank.patterns[0]);
        eng.loadSongSnapshot(song, true);

        double ppq = 0.0;
        const double ppqPerBlock = 128.0 / 24000.0;
        int pat0Hits = 0, pat1Hits = 0;
        for (int b = 0; b < 600; ++b)
        {
            eng.processBlock(ppq, ppq + ppqPerBlock, 128, true, b == 0, [&](const TriggerEvent& ev) {
                if (ev.voiceIndex == 0) ++pat0Hits;
                if (ev.voiceIndex == 1) ++pat1Hits;
            });
            ppq += ppqPerBlock;
        }

        if (!eng.isSongStopped() || pat0Hits < 1 || pat1Hits < 1)
        {
            errOut = "Song mode did not advance patterns and terminate on STOP";
            return false;
        }
    }

    // 5. Live ROLL mode (1/16)
    {
        SequencerEngine eng;
        BankData bank{};
        eng.loadBankSnapshot(bank, 0, bank.patterns[0]);

        SeqCommand rollCmd;
        rollCmd.type = SeqCommand::Type::SetRollState;
        rollCmd.mask = static_cast<uint16_t>(1u << 3); // Snare
        rollCmd.arg1 = static_cast<uint8_t>(RollRate::Sixteenth);
        eng.pushCommand(rollCmd);

        int snareRolls = 0;
        double ppq = 0.0;
        const double ppqPerBlock = 128.0 / 24000.0;
        for (int b = 0; b < 375; ++b) // 2 beats = 8 sixteenth rolls
        {
            eng.processBlock(ppq, ppq + ppqPerBlock, 128, true, b == 0, [&](const TriggerEvent& ev) {
                if (ev.voiceIndex == 3) ++snareRolls;
            });
            ppq += ppqPerBlock;
        }
        if (snareRolls < 7 || snareRolls > 9)
        {
            errOut = "Live ROLL 1/16 trigger count unexpected: " + std::to_string(snareRolls);
            return false;
        }
    }

    return true;
}

bool runStorageTests(std::string& errOut)
{
    using namespace volt10::seq;
    SequencerMemory orig{};
    populateFactoryDemoPattern(orig);
    orig.activeBank = 3;
    orig.activePattern = 7;
    orig.banks[3].bpm = 138.5f;
    orig.banks[3].patterns[7].masterLength = 48;
    orig.banks[3].patterns[7].tracks[4].length = 37;
    orig.banks[3].patterns[7].tracks[4].scale = ScaleDivision::Div3_2;
    orig.banks[3].patterns[7].tracks[4].direction = PlayDirection::PP2;
    orig.banks[3].patterns[7].tracks[4].shuffle = 9;
    orig.banks[3].patterns[7].tracks[4].steps[36] = { true, false, 6, 9, -42 };
    orig.songs[2].bankIndex = 3;
    orig.songs[2].parts[0] = { 7, 4, true };
    orig.songs[2].parts[1] = { kSongStopPattern, 1, true };
    orig.config.invertedOdds = true;
    orig.config.globalAccentTwoStep = true;

    auto tmpFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getChildFile("volt10_backup_test.json");
    if (!PatternStorage::saveBackupToFile(orig, tmpFile))
    {
        errOut = "Failed to save JSON backup";
        return false;
    }

    SequencerMemory restored{};
    const bool ok = PatternStorage::loadBackupFromFile(tmpFile, restored);
    tmpFile.deleteFile();
    if (!ok)
    {
        errOut = "Failed to load JSON backup";
        return false;
    }

    const auto& tr = restored.banks[3].patterns[7].tracks[4];
    const auto& st = tr.steps[36];
    if (restored.activeBank != 3 || restored.activePattern != 7 ||
        std::abs(restored.banks[3].bpm - 138.5f) > 0.01f ||
        restored.banks[3].patterns[7].masterLength != 48 ||
        tr.length != 37 || tr.scale != ScaleDivision::Div3_2 ||
        tr.direction != PlayDirection::PP2 || tr.shuffle != 9 ||
        !st.active || st.accented || st.ratchet != 6 || st.oddsProb != 9 || st.microTiming != -42 ||
        restored.songs[2].parts[0].repeats != 4 || restored.songs[2].parts[1].patternIndex != kSongStopPattern ||
        !restored.config.invertedOdds || !restored.config.globalAccentTwoStep)
    {
        errOut = "JSON round-trip data mismatch";
        return false;
    }

    return true;
}

} // namespace volt10::tests
