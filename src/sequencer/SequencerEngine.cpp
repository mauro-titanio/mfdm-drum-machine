#include "SequencerEngine.h"
#include <algorithm>
#include <cmath>

namespace volt10::seq
{

SequencerEngine::SequencerEngine()
{
    for (auto& s : currentStepPerTrack)
        s.store(0, std::memory_order_relaxed);
    trackPos.fill(0.0);
}

void SequencerEngine::resetPlayheadAll() noexcept
{
    trackPos.fill(0.0);
    masterPos = 0.0;
    rollPos = 0.0;
    lastMasterStepIdx = -1;
    songPartIdx = 0;
    songRepeatCounter = 0;
    songStoppedFlag.store(false, std::memory_order_relaxed);
    activeSongPart.store(0, std::memory_order_relaxed);
    currentMasterStep.store(0, std::memory_order_relaxed);
    for (int t = 0; t < kNumVoices; ++t)
        currentStepPerTrack[static_cast<size_t>(t)].store(0, std::memory_order_relaxed);
}

void SequencerEngine::resetPlayheadTrack(int track) noexcept
{
    if (track >= 0 && track < kNumVoices)
    {
        trackPos[static_cast<size_t>(track)] = 0.0;
        currentStepPerTrack[static_cast<size_t>(track)].store(0, std::memory_order_relaxed);
    }
}

void SequencerEngine::loadBankSnapshot(const BankData& bank, int activePatIdx, const PatternData& workingPat)
{
    stagedBank = bank;
    stagedWorking = workingPat;
    stagedPatternIdx = std::clamp(activePatIdx, 0, kNumPatterns - 1);
    bankSnapshotVersion.fetch_add(1, std::memory_order_release);
}

void SequencerEngine::loadSongSnapshot(const SongData& song, bool enableSongMode)
{
    stagedSong = song;
    stagedSongEnabled = enableSongMode;
    songSnapshotVersion.fetch_add(1, std::memory_order_release);
}

void SequencerEngine::setConfigSnapshot(const SequencerConfig& cfg) noexcept
{
    SeqCommand cmd;
    cmd.type = SeqCommand::Type::SetInvertedOdds;
    cmd.flag = cfg.invertedOdds;
    pushCommand(cmd);
}

bool SequencerEngine::pushCommand(const SeqCommand& cmd) noexcept
{
    const uint32_t w = cmdWrite.load(std::memory_order_relaxed);
    const uint32_t nextW = (w + 1u) % kCmdQueueSize;
    if (nextW == cmdRead.load(std::memory_order_acquire))
        return false; // queue full

    cmdQueue[w] = cmd;
    cmdWrite.store(nextW, std::memory_order_release);
    return true;
}

void SequencerEngine::applyPendingSnapshots() noexcept
{
    const uint32_t bVer = bankSnapshotVersion.load(std::memory_order_acquire);
    if (bVer != consumedBankVersion)
    {
        audioBank = stagedBank;
        workingPattern = stagedWorking;
        activePatternIdx.store(stagedPatternIdx, std::memory_order_relaxed);
        queuedPatternIdx = -1;
        consumedBankVersion = bVer;
    }

    const uint32_t sVer = songSnapshotVersion.load(std::memory_order_acquire);
    if (sVer != consumedSongVersion)
    {
        audioSong = stagedSong;
        songModeEnabled = stagedSongEnabled;
        songPartIdx = 0;
        songRepeatCounter = 0;
        songStoppedFlag.store(false, std::memory_order_relaxed);
        activeSongPart.store(0, std::memory_order_relaxed);
        if (songModeEnabled && audioSong.parts[0].enabled && audioSong.parts[0].patternIndex < kNumPatterns)
        {
            const int pIdx = audioSong.parts[0].patternIndex;
            workingPattern = audioBank.patterns[static_cast<size_t>(pIdx)];
            activePatternIdx.store(pIdx, std::memory_order_relaxed);
        }
        consumedSongVersion = sVer;
    }
}

void SequencerEngine::drainCommands(const TriggerCallback& onTrigger) noexcept
{
    uint32_t r = cmdRead.load(std::memory_order_relaxed);
    const uint32_t w = cmdWrite.load(std::memory_order_acquire);

    while (r != w)
    {
        const SeqCommand& c = cmdQueue[r];
        switch (c.type)
        {
            case SeqCommand::Type::SetStep:
                if (c.track < kNumVoices && c.step < kMaxSteps)
                {
                    auto& st = workingPattern.tracks[c.track].steps[c.step];
                    st.active      = (c.arg1 & 0x01u) != 0;
                    st.accented    = (c.arg1 & 0x02u) != 0;
                    st.ratchet     = std::clamp<uint8_t>((c.arg1 >> 2) & 0x0Fu, 1, 8);
                    st.oddsProb    = std::min<uint8_t>(c.arg2, kNumOddsProbValues - 1);
                    st.microTiming = std::clamp<int8_t>(c.sarg, -50, 50);
                }
                break;

            case SeqCommand::Type::SetTrackLength:
                if (c.track < kNumVoices)
                    workingPattern.tracks[c.track].length = std::clamp<uint8_t>(c.arg1, 1, kMaxSteps);
                break;

            case SeqCommand::Type::SetMasterLength:
                workingPattern.masterLength = std::clamp<uint8_t>(c.arg1, 1, kMaxSteps);
                break;

            case SeqCommand::Type::SetTrackScale:
                if (c.track < kNumVoices && c.arg1 <= static_cast<uint8_t>(ScaleDivision::Div4))
                    workingPattern.tracks[c.track].scale = static_cast<ScaleDivision>(c.arg1);
                break;

            case SeqCommand::Type::SetTrackDirection:
                if (c.track < kNumVoices && c.arg1 <= static_cast<uint8_t>(PlayDirection::RND))
                    workingPattern.tracks[c.track].direction = static_cast<PlayDirection>(c.arg1);
                break;

            case SeqCommand::Type::SetTrackShuffle:
                if (c.track < kNumVoices)
                    workingPattern.tracks[c.track].shuffle = std::min<uint8_t>(c.arg1, 15);
                break;

            case SeqCommand::Type::ClearTrack:
                if (c.track < kNumVoices)
                    for (auto& st : workingPattern.tracks[c.track].steps)
                        st = StepData{};
                break;

            case SeqCommand::Type::ClearPattern:
                for (auto& tr : workingPattern.tracks)
                    for (auto& st : tr.steps)
                        st = StepData{};
                break;

            case SeqCommand::Type::ResetAll:
                resetPlayheadAll();
                break;

            case SeqCommand::Type::ResetTrack:
                resetPlayheadTrack(c.track);
                break;

            case SeqCommand::Type::SetMuteMask:
                muteMask = c.mask;
                break;

            case SeqCommand::Type::SetSoloMask:
                soloMask = c.mask;
                break;

            case SeqCommand::Type::SetRollState:
                rollMask = c.mask;
                if (c.arg1 <= static_cast<uint8_t>(RollRate::ThirtySec))
                    rollRate = static_cast<RollRate>(c.arg1);
                break;

            case SeqCommand::Type::SetInvertedOdds:
                invertedOdds = c.flag;
                break;

            case SeqCommand::Type::QueuePattern:
                if (c.arg1 < kNumPatterns)
                    queuedPatternIdx = c.arg1;
                break;

            case SeqCommand::Type::ImmediateReloadWorking:
            {
                const int pIdx = std::clamp(activePatternIdx.load(std::memory_order_relaxed), 0, kNumPatterns - 1);
                workingPattern = audioBank.patterns[static_cast<size_t>(pIdx)];
                break;
            }

            case SeqCommand::Type::SetSongMode:
                songModeEnabled = c.flag;
                songPartIdx = 0;
                songRepeatCounter = 0;
                songStoppedFlag.store(false, std::memory_order_relaxed);
                activeSongPart.store(0, std::memory_order_relaxed);
                break;

            case SeqCommand::Type::ManualTrigger:
            case SeqCommand::Type::TapRecordHit:
                if (c.track < kNumVoices)
                {
                    if (onTrigger)
                        onTrigger(TriggerEvent{ 0, c.track, 1.0f, c.flag });
                    voiceActivityMask.fetch_or(static_cast<uint16_t>(1u << c.track), std::memory_order_relaxed);

                    if (c.type == SeqCommand::Type::TapRecordHit)
                    {
                        const auto& tr = workingPattern.tracks[c.track];
                        const int curStep = currentStepPerTrack[c.track].load(std::memory_order_relaxed);
                        if (curStep >= 0 && curStep < tr.length)
                        {
                            auto& st = workingPattern.tracks[c.track].steps[static_cast<size_t>(curStep)];
                            st.active = true;
                            st.accented = c.flag;
                        }
                    }
                }
                break;

            default:
                break;
        }

        r = (r + 1u) % kCmdQueueSize;
    }

    cmdRead.store(r, std::memory_order_release);
}

int SequencerEngine::mapLogicalStep(int64_t logicalIndex, uint8_t length, PlayDirection dir, uint32_t seedSalt) noexcept
{
    const int len = std::max(1, static_cast<int>(length));
    if (len == 1)
        return 0;

    auto posMod = [](int64_t a, int64_t m) noexcept -> int
    {
        int64_t r = a % m;
        if (r < 0) r += m;
        return static_cast<int>(r);
    };

    switch (dir)
    {
        case PlayDirection::FWD:
            return posMod(logicalIndex, len);

        case PlayDirection::BWD:
            return (len - 1) - posMod(logicalIndex, len);

        case PlayDirection::PP:
        {
            // Ping-pong without repeating endpoints: 0,1,2,3,2,1 (period = 2*(len-1))
            const int period = 2 * (len - 1);
            const int p = posMod(logicalIndex, period);
            return (p < len) ? p : (period - p);
        }

        case PlayDirection::PP2:
        {
            // Ping-pong WITH endpoint repeat: 0,1,2,3,3,2,1,0 (period = 2*len)
            const int period = 2 * len;
            const int p = posMod(logicalIndex, period);
            return (p < len) ? p : (period - 1 - p);
        }

        case PlayDirection::RND:
        {
            // Deterministic hash per logical step index so uTIME lookahead & ratchets match!
            uint32_t h = static_cast<uint32_t>(logicalIndex) * 2654435761u ^ seedSalt;
            h ^= h >> 16;
            h *= 0x85EBCA6Bu;
            h ^= h >> 13;
            return static_cast<int>(h % static_cast<uint32_t>(len));
        }
    }
    return 0;
}

bool SequencerEngine::evaluateOddsProb(uint8_t oddsProbCode,
                                       int64_t passIndex,
                                       bool invertedOdds,
                                       dsp::FastRandom& rng) noexcept
{
    if (oddsProbCode == 0)
        return true;

    // Deterministic odds fractions 1..10:
    // 1: 1/8, 2: 1/7, 3: 1/6, 4: 1/5, 5: 1/4, 6: 1/3, 7: 1/2, 8: 2/3, 9: 3/4, 10: 7/8
    if (oddsProbCode >= 1 && oddsProbCode <= 10)
    {
        static constexpr std::array<int, 10> kNum = { 1, 1, 1, 1, 1, 1, 1, 2, 3, 7 };
        static constexpr std::array<int, 10> kDen = { 8, 7, 6, 5, 4, 3, 2, 3, 4, 8 };

        const int num = kNum[oddsProbCode - 1];
        const int den = kDen[oddsProbCode - 1];
        int modPass = static_cast<int>(passIndex % den);
        if (modPass < 0) modPass += den;

        if (!invertedOdds)
        {
            // Default: plays on first `num` passes out of `den` (e.g. 1/3 plays on pass 0)
            return modPass < num;
        }
        else
        {
            // Inverted Odds: plays on last `num` passes out of `den` (e.g. 1/3 plays on pass 2)
            return modPass >= (den - num);
        }
    }

    // Probabilities 11..15: 10%, 25%, 50%, 75%, 90%
    static constexpr std::array<float, 5> kProbs = { 0.10f, 0.25f, 0.50f, 0.75f, 0.90f };
    const float p = kProbs[std::min<size_t>(oddsProbCode - 11, 4)];
    return rng.nextUnipolar() < p;
}

void SequencerEngine::advanceSongOrQueuedPattern() noexcept
{
    if (songModeEnabled)
    {
        const auto& curPart = audioSong.parts[static_cast<size_t>(songPartIdx)];
        ++songRepeatCounter;
        if (songRepeatCounter >= std::max<int>(1, curPart.repeats))
        {
            songRepeatCounter = 0;
            // Find next enabled part or wrap
            int nextPart = songPartIdx + 1;
            while (nextPart < kMaxSongParts && !audioSong.parts[static_cast<size_t>(nextPart)].enabled)
                ++nextPart;

            if (nextPart >= kMaxSongParts)
            {
                // Loop back to first enabled part
                nextPart = 0;
            }

            const auto& np = audioSong.parts[static_cast<size_t>(nextPart)];
            if (!np.enabled || np.patternIndex >= kSongStopPattern)
            {
                // STOP sentinel reached
                songStoppedFlag.store(true, std::memory_order_relaxed);
                return;
            }

            songPartIdx = nextPart;
            activeSongPart.store(songPartIdx, std::memory_order_relaxed);
            workingPattern = audioBank.patterns[np.patternIndex];
            activePatternIdx.store(np.patternIndex, std::memory_order_relaxed);
            trackPos.fill(0.0);
        }
        return;
    }

    if (queuedPatternIdx >= 0 && queuedPatternIdx < kNumPatterns)
    {
        workingPattern = audioBank.patterns[static_cast<size_t>(queuedPatternIdx)];
        activePatternIdx.store(queuedPatternIdx, std::memory_order_relaxed);
        queuedPatternIdx = -1;
        trackPos.fill(0.0);
    }
}

void SequencerEngine::processBlock(double startPpq,
                                   double endPpq,
                                   int numSamples,
                                   bool isPlaying,
                                   bool jumpedDiscontinuously,
                                   const TriggerCallback& onTrigger) noexcept
{
    applyPendingSnapshots();
    drainCommands(onTrigger);

    if (!isPlaying || numSamples <= 0 || songStoppedFlag.load(std::memory_order_relaxed))
        return;

    const double deltaPpq = endPpq - startPpq;
    if (deltaPpq <= 0.0)
        return;

    // On DAW transport jump / loop / initial start, align track positions sample-accurately to PPQ
    if (jumpedDiscontinuously)
    {
        const double baseSteps = std::max(0.0, startPpq * 4.0);
        masterPos = baseSteps;
        lastMasterStepIdx = static_cast<int64_t>(std::floor(masterPos)) - 1;
        rollPos = std::max(0.0, startPpq * rollTriggersPerBeat(rollRate));
        for (int t = 0; t < kNumVoices; ++t)
        {
            const double mult = scaleMultiplier(workingPattern.tracks[static_cast<size_t>(t)].scale);
            trackPos[static_cast<size_t>(t)] = baseSteps * mult;
        }
    }

    // Advance master length counter for pattern switch & Song Mode boundaries
    const double masterSteps1 = masterPos + deltaPpq * 4.0;
    const int mLen = std::max(1, static_cast<int>(workingPattern.masterLength));
    const int64_t mIdx1 = static_cast<int64_t>(std::floor(masterSteps1));
    if (mIdx1 > lastMasterStepIdx)
    {
        const int prevCycle = (lastMasterStepIdx >= 0) ? static_cast<int>(lastMasterStepIdx / mLen) : 0;
        const int curCycle  = static_cast<int>(mIdx1 / mLen);
        currentMasterStep.store(static_cast<int>(mIdx1 % mLen), std::memory_order_relaxed);
        if (lastMasterStepIdx >= 0 && curCycle > prevCycle)
            advanceSongOrQueuedPattern();
        lastMasterStepIdx = mIdx1;
    }
    masterPos = masterSteps1;

    if (songStoppedFlag.load(std::memory_order_relaxed))
        return;

    // -------------------------------------------------------------------------
    // Per-Track Polyrhythmic Step Evaluation (uTIME, Shuffle, Ratchet, Odds/Prob)
    // -------------------------------------------------------------------------
    for (int t = 0; t < kNumVoices; ++t)
    {
        const auto& tr = workingPattern.tracks[static_cast<size_t>(t)];
        const double mult = scaleMultiplier(tr.scale);
        const double deltaSteps = deltaPpq * 4.0 * mult;
        const double pos0 = trackPos[static_cast<size_t>(t)];
        const double pos1 = pos0 + deltaSteps;
        trackPos[static_cast<size_t>(t)] = pos1;

        const uint32_t trackSalt = static_cast<uint32_t>(t * 7919 + 17);
        const int64_t nominalNow = static_cast<int64_t>(std::floor(pos1));
        const int mappedNow = mapLogicalStep(nominalNow, tr.length, tr.direction, trackSalt);
        currentStepPerTrack[static_cast<size_t>(t)].store(mappedNow, std::memory_order_relaxed);

        // Mute / Solo check
        const bool isAudible = (soloMask != 0)
            ? ((soloMask & static_cast<uint16_t>(1u << t)) != 0)
            : ((muteMask & static_cast<uint16_t>(1u << t)) == 0);

        // If this voice is currently in live ROLL mode, live ROLL overrides step triggers
        const bool isRolling = (rollMask & static_cast<uint16_t>(1u << t)) != 0;
        if (isRolling || deltaSteps <= 1e-12)
            continue;

        // Check candidate integer step indices [floor(pos0) - 1 .. ceil(pos1) + 1]
        // to seamlessly cover uTIME (-50%..+50%), shuffle (+0..+35%), and ratchets (1..8)
        const int64_t nMin = std::max<int64_t>(0, static_cast<int64_t>(std::floor(pos0)) - 1);
        const int64_t nMax = static_cast<int64_t>(std::ceil(pos1)) + 1;

        for (int64_t n = nMin; n <= nMax; ++n)
        {
            const int stepIdx = mapLogicalStep(n, tr.length, tr.direction, trackSalt);
            const auto& st = tr.steps[static_cast<size_t>(stepIdx)];
            if (!st.active)
                continue;

            // Shuffle delays odd steps (1, 3, 5, ...) proportionally up to ~35% of a step
            const double shuffleOff = ((n & 1) != 0)
                ? (static_cast<double>(tr.shuffle) / 15.0) * 0.35
                : 0.0;
            const double uTimeOff = static_cast<double>(st.microTiming) * 0.01; // -0.50 .. +0.50
            const double baseTriggerPos = static_cast<double>(n) + shuffleOff + uTimeOff;

            const int numRatchets = std::clamp<int>(st.ratchet, 1, 8);
            const double ratchetSpan = 1.0 / static_cast<double>(numRatchets);

            // Evaluate odds/prob once deterministically per logical step pass
            // For probabilistic steps, seed a sub-RNG from logical step n + track so ratchets share the decision
            bool stepFires = true;
            if (st.oddsProb != 0)
            {
                const int64_t passIndex = n / std::max<int64_t>(1, tr.length);
                if (st.oddsProb <= 10)
                {
                    stepFires = evaluateOddsProb(st.oddsProb, passIndex, invertedOdds, rng);
                }
                else
                {
                    // Deterministic per-step-instance PRNG draw (consistent across block boundaries & ratchets)
                    dsp::FastRandom stepRng(static_cast<uint32_t>(n * 2654435761u) ^ (trackSalt * 31u) ^ 0xA511E9B3u);
                    stepFires = evaluateOddsProb(st.oddsProb, passIndex, invertedOdds, stepRng);
                }
            }

            if (!stepFires)
                continue;

            for (int r = 0; r < numRatchets; ++r)
            {
                const double trigPos = baseTriggerPos + static_cast<double>(r) * ratchetSpan;
                // Trigger strictly in [pos0, pos1) — handle exact 0.0 start cleanly
                const bool inWindow = (trigPos >= pos0 && trigPos < pos1)
                    || (n == 0 && r == 0 && pos0 == 0.0 && trigPos < 0.0); // clamp negative uTIME on step 0 to sample 0
                if (inWindow)
                {
                    const double rel = std::clamp((trigPos - pos0) / deltaSteps, 0.0, 0.999999);
                    const int sampleOff = std::clamp(static_cast<int>(std::llround(rel * static_cast<double>(numSamples))),
                                                     0, numSamples - 1);

                    // Activity telemetry pulses even when muted (so MUTE LEDs show active triggers!)
                    voiceActivityMask.fetch_or(static_cast<uint16_t>(1u << t), std::memory_order_relaxed);

                    if (isAudible && onTrigger)
                    {
                        const float vel = st.accented ? 1.0f : 0.68f;
                        onTrigger(TriggerEvent{ sampleOff, t, vel, st.accented });
                    }
                }
            }
        }
    }

    // -------------------------------------------------------------------------
    // Live ROLL Trigger Generation (1/4, 1/8, 1/16, 1/32)
    // -------------------------------------------------------------------------
    const double rollStepRate = rollTriggersPerBeat(rollRate);
    const double r0 = rollPos;
    const double r1 = r0 + deltaPpq * rollStepRate;
    rollPos = r1;

    if (rollMask != 0 && r1 > r0)
    {
        const int64_t kStart = static_cast<int64_t>(std::ceil(r0));
        const int64_t kEnd   = static_cast<int64_t>(std::floor(r1));
        for (int64_t k = kStart; k <= kEnd; ++k)
        {
            const double posK = static_cast<double>(k);
            if (posK < r0 || posK >= r1)
                continue;
            const double rel = std::clamp((posK - r0) / (r1 - r0), 0.0, 0.999999);
            const int sampleOff = std::clamp(static_cast<int>(std::llround(rel * static_cast<double>(numSamples))),
                                             0, numSamples - 1);
            for (int t = 0; t < kNumVoices; ++t)
            {
                if ((rollMask & static_cast<uint16_t>(1u << t)) != 0)
                {
                    voiceActivityMask.fetch_or(static_cast<uint16_t>(1u << t), std::memory_order_relaxed);
                    if (onTrigger)
                        onTrigger(TriggerEvent{ sampleOff, t, 0.95f, true });
                }
            }
        }
    }
}

} // namespace volt10::seq
