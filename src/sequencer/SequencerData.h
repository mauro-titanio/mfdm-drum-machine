#pragma once

#include "../Parameters.h"
#include <array>
#include <cstdint>

namespace volt10::seq
{

static constexpr int kMaxSteps     = 64; // 4 bars of 16 steps
static constexpr int kStepsPerBar  = 16;
static constexpr int kNumBars      = 4;
static constexpr int kNumBanks     = 16;
static constexpr int kNumPatterns  = 16;
static constexpr int kNumSongs     = 16;
static constexpr int kMaxSongParts = 16;
static constexpr uint8_t kSongStopPattern = 16;

enum class ScaleDivision : uint8_t
{
    Div1_8 = 0,
    Div1_4 = 1,
    Div1_2 = 2,
    Div3_4 = 3,
    Div1   = 4,
    Div3_2 = 5,
    Div2   = 6,
    Div4   = 7
};

enum class PlayDirection : uint8_t
{
    FWD = 0,
    BWD = 1,
    PP  = 2,
    PP2 = 3,
    RND = 4
};

enum class RollRate : uint8_t
{
    Quarter    = 0, // 1/4
    Eighth     = 1, // 1/8
    Sixteenth  = 2, // 1/16
    ThirtySec  = 3  // 1/32
};

inline double scaleMultiplier(ScaleDivision s) noexcept
{
    switch (s)
    {
        case ScaleDivision::Div1_8: return 0.125;
        case ScaleDivision::Div1_4: return 0.25;
        case ScaleDivision::Div1_2: return 0.5;
        case ScaleDivision::Div3_4: return 0.75;
        case ScaleDivision::Div1:   return 1.0;
        case ScaleDivision::Div3_2: return 1.5;
        case ScaleDivision::Div2:   return 2.0;
        case ScaleDivision::Div4:   return 4.0;
    }
    return 1.0;
}

inline const char* scaleLabel(ScaleDivision s) noexcept
{
    switch (s)
    {
        case ScaleDivision::Div1_8: return "1.8";
        case ScaleDivision::Div1_4: return "1.4";
        case ScaleDivision::Div1_2: return "1.2";
        case ScaleDivision::Div3_4: return "3.4";
        case ScaleDivision::Div1:   return "1.1";
        case ScaleDivision::Div3_2: return "3.2";
        case ScaleDivision::Div2:   return "2.1";
        case ScaleDivision::Div4:   return "4.1";
    }
    return "1.1";
}

inline const char* directionLabel(PlayDirection d) noexcept
{
    switch (d)
    {
        case PlayDirection::FWD: return "FWD";
        case PlayDirection::BWD: return "BWD";
        case PlayDirection::PP:  return "PP ";
        case PlayDirection::PP2: return "PP2";
        case PlayDirection::RND: return "RND";
    }
    return "FWD";
}

inline const char* rollRateLabel(RollRate r) noexcept
{
    switch (r)
    {
        case RollRate::Quarter:   return "1.4";
        case RollRate::Eighth:    return "1.8";
        case RollRate::Sixteenth: return "16 ";
        case RollRate::ThirtySec: return "32 ";
    }
    return "16 ";
}

inline double rollTriggersPerBeat(RollRate r) noexcept
{
    switch (r)
    {
        case RollRate::Quarter:   return 1.0;
        case RollRate::Eighth:    return 2.0;
        case RollRate::Sixteenth: return 4.0;
        case RollRate::ThirtySec: return 8.0;
    }
    return 4.0;
}

// Odds/Prob encoding:
//  0: 100% (always)
//  1..10: Deterministic odds fractions: 1/8, 1/7, 1/6, 1/5, 1/4, 1/3, 1/2, 2/3, 3/4, 7/8
// 11..15: Random probabilities: 10%, 25%, 50%, 75%, 90%
static constexpr uint8_t kNumOddsProbValues = 16;

inline const char* oddsProbLabel(uint8_t code) noexcept
{
    static constexpr std::array<const char*, kNumOddsProbValues> kLabels = {
        "100",
        "1.8", "1.7", "1.6", "1.5", "1.4", "1.3", "1.2", "2.3", "3.4", "7.8",
        "10P", "25P", "50P", "75P", "90P"
    };
    return kLabels[code < kNumOddsProbValues ? code : 0];
}

struct StepData
{
    bool active       = false;
    bool accented     = true;
    uint8_t ratchet   = 1;  // 1..8
    uint8_t oddsProb  = 0;  // 0..15
    int8_t microTiming = 0; // -50..+50 (% of step)
};

struct TrackData
{
    std::array<StepData, kMaxSteps> steps{};
    uint8_t length          = 16; // 1..64 (LAST)
    ScaleDivision scale     = ScaleDivision::Div1;
    PlayDirection direction = PlayDirection::FWD;
    uint8_t shuffle         = 0;  // 0..15
};

struct PatternData
{
    std::array<TrackData, kNumVoices> tracks{};
    uint8_t masterLength = 16; // 1..64
};

struct BankData
{
    std::array<PatternData, kNumPatterns> patterns{};
    float bpm = 120.0f;
};

struct SongPart
{
    uint8_t patternIndex = 0; // 0..15, or 16 = STOP
    uint8_t repeats      = 1; // 1..9
    bool enabled         = false;
};

struct SongData
{
    uint8_t bankIndex = 0;
    std::array<SongPart, kMaxSongParts> parts{};
};

struct SequencerConfig
{
    bool globalAccentTwoStep = false; // false = 1-step, true = 2-step
    bool invertedOdds        = false;
    bool barFollow           = true;
    bool bankBpmLoad         = false;
    bool lastPatternLoad     = true;
    bool useUserSamples      = false;
    uint8_t midiInChannel    = 1; // 0 = OFF, 1 = OMNI, 2..17 = Ch 1..16
    uint8_t midiOutChannel   = 2; // 0 = OFF, 1 = THRU, 2..17 = Ch 1..16 (default Ch 1)
    uint8_t midiClockOutMode = 1; // 0 = OFF, 1 = ON (playing), 2 = CON (continuous)
};

struct SequencerMemory
{
    std::array<BankData, kNumBanks> banks{};
    std::array<SongData, kNumSongs> songs{};
    SequencerConfig config{};
    uint8_t activeBank    = 0;
    uint8_t activePattern = 0;
    uint8_t activeSong    = 0;
};

inline void populateFactoryDemoPattern(SequencerMemory& mem)
{
    auto& pat = mem.banks[0].patterns[0];
    pat = PatternData{};
    pat.masterLength = 16;

    // Classic driving industrial 16-step beat on Bank 1 Pattern 1
    // BD1: 1, 5, 9, 13
    for (int s : { 0, 4, 8, 12 })
    {
        pat.tracks[VoiceBD1].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceBD1].steps[static_cast<size_t>(s)].accented = (s == 0 || s == 8);
    }
    // BD2: ghost sub on 14
    pat.tracks[VoiceBD2].steps[14].active = true;
    pat.tracks[VoiceBD2].steps[14].accented = false;

    // Machine: syncopated metallic accents
    for (int s : { 3, 10, 15 })
    {
        pat.tracks[VoiceMachine].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceMachine].steps[static_cast<size_t>(s)].accented = (s == 10);
    }

    // Snare: 5, 13
    for (int s : { 4, 12 })
    {
        pat.tracks[VoiceSnare].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceSnare].steps[static_cast<size_t>(s)].accented = true;
    }

    // Clap: 13 with subtle microtiming
    pat.tracks[VoiceClap].steps[12].active = true;
    pat.tracks[VoiceClap].steps[12].accented = true;
    pat.tracks[VoiceClap].steps[12].microTiming = -6;

    // Rimshot: 6, 11
    for (int s : { 6, 11 })
    {
        pat.tracks[VoiceRimshot].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceRimshot].steps[static_cast<size_t>(s)].accented = false;
    }

    // OH: offbeats 3, 7, 11, 15 (0-based: 2, 6, 10, 14)
    for (int s : { 2, 6, 10, 14 })
    {
        pat.tracks[VoiceOH].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceOH].steps[static_cast<size_t>(s)].accented = (s == 6 || s == 14);
    }

    // CH: driving 16ths
    for (int s = 0; s < 16; ++s)
    {
        pat.tracks[VoiceCH].steps[static_cast<size_t>(s)].active = (s % 2 == 0 || s == 15);
        pat.tracks[VoiceCH].steps[static_cast<size_t>(s)].accented = (s == 0 || s == 8);
    }
    pat.tracks[VoiceCH].steps[15].ratchet = 2;

    // Crash: beat 1 with 1/4 odds (plays every 4 bars)
    pat.tracks[VoiceCrash].steps[0].active = true;
    pat.tracks[VoiceCrash].steps[0].accented = true;
    pat.tracks[VoiceCrash].steps[0].oddsProb = 5; // 1/4 odds

    // Ride: 4, 8, 12
    for (int s : { 4, 8, 12 })
    {
        pat.tracks[VoiceRide].steps[static_cast<size_t>(s)].active = true;
        pat.tracks[VoiceRide].steps[static_cast<size_t>(s)].accented = false;
    }
}

} // namespace volt10::seq
