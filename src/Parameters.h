#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace volt10
{
static constexpr int kNumVoices = 10;

enum VoiceId : int
{
    VoiceBD1 = 0,
    VoiceBD2 = 1,
    VoiceMachine = 2,
    VoiceSnare = 3,
    VoiceClap = 4,
    VoiceRimshot = 5,
    VoiceOH = 6,
    VoiceCH = 7,
    VoiceCrash = 8,
    VoiceRide = 9
};

static constexpr std::array<int, kNumVoices> kVoiceMidiNotes = {
    36, 37, 38, 39, 40, 41, 42, 43, 44, 45
};

static constexpr std::array<const char*, kNumVoices> kVoiceShortNames = {
    "BD1", "BD2", "MACHINE", "SNARE", "CLAP", "RIM", "OH", "CH", "CRASH", "RIDE"
};

static constexpr std::array<const char*, kNumVoices> kVoiceBusNames = {
    "BD1 Out", "BD2 Out", "Machine Out", "Snare Out", "Clap Out",
    "Rimshot Out", "OH Out", "CH Out", "Crash Out", "Ride Out"
};

// Fixed stereo pan positions [-1.0 L .. +1.0 R] for the Master bus mix
static constexpr std::array<float, kNumVoices> kVoicePanPositions = {
     0.00f, // BD1
     0.00f, // BD2
     0.20f, // Machine
    -0.12f, // Snare
    -0.28f, // Clap
     0.32f, // Rimshot
    -0.45f, // OH
     0.42f, // CH
    -0.60f, // Crash
     0.58f  // Ride
};

namespace ParamIDs
{
    // Bass Drum 1
    inline constexpr const char* bd1Pitch       = "bd1_pitch";
    inline constexpr const char* bd1Decay       = "bd1_decay";
    inline constexpr const char* bd1PitchDecay  = "bd1_pitch_decay";
    inline constexpr const char* bd1SubLevel    = "bd1_sub_level";
    inline constexpr const char* bd1DecAmt      = "bd1_dec_amt";
    inline constexpr const char* bd1Wave        = "bd1_wave";
    inline constexpr const char* bd1ClickLevel  = "bd1_click_level";
    inline constexpr const char* bd1Level       = "bd1_level";

    // BD 2
    inline constexpr const char* bd2Pitch       = "bd2_pitch";
    inline constexpr const char* bd2Decay       = "bd2_decay";
    inline constexpr const char* bd2Tone        = "bd2_tone";
    inline constexpr const char* bd2Level       = "bd2_level";

    // Machine
    inline constexpr const char* macMembrPitch  = "mac_membr_pitch";
    inline constexpr const char* macDetune      = "mac_detune";
    inline constexpr const char* macNoisePitch  = "mac_noise_pitch";
    inline constexpr const char* macMembr1Lvl   = "mac_membr1_lvl";
    inline constexpr const char* macMembr2Lvl   = "mac_membr2_lvl";
    inline constexpr const char* macNoiseDecay  = "mac_noise_decay";
    inline constexpr const char* macPitchDecay  = "mac_pitch_decay";
    inline constexpr const char* macMembrDecay  = "mac_membr_decay";
    inline constexpr const char* macNoiseLevel  = "mac_noise_level";
    inline constexpr const char* macDecAmt      = "mac_dec_amt";
    inline constexpr const char* macClickLevel  = "mac_click_level";
    inline constexpr const char* macLevel       = "mac_level";

    // Snare Drum
    inline constexpr const char* snrShellPitch  = "snr_shell_pitch";
    inline constexpr const char* snrCutoff      = "snr_cutoff";
    inline constexpr const char* snrDecay       = "snr_decay";
    inline constexpr const char* snrTone        = "snr_tone";
    inline constexpr const char* snrFilterMode  = "snr_filter_mode";
    inline constexpr const char* snrResonance   = "snr_resonance";
    inline constexpr const char* snrShellSnappy = "snr_shell_snappy";
    inline constexpr const char* snrLevel       = "snr_level";

    // Clap
    inline constexpr const char* clpPitch       = "clp_pitch";
    inline constexpr const char* clpSustain     = "clp_sustain";
    inline constexpr const char* clpReverbDecay = "clp_reverb_decay";
    inline constexpr const char* clpCutoff      = "clp_cutoff";
    inline constexpr const char* clpReverbMode  = "clp_reverb_mode";
    inline constexpr const char* clpFilterOn    = "clp_filter_on";
    inline constexpr const char* clpLevel       = "clp_level";

    // Rimshot
    inline constexpr const char* rimPitch       = "rim_pitch";
    inline constexpr const char* rimModDecay    = "rim_mod_decay";
    inline constexpr const char* rimCutoff      = "rim_cutoff";
    inline constexpr const char* rimFilterMod   = "rim_filter_mod";
    inline constexpr const char* rimFilterMode  = "rim_filter_mode";
    inline constexpr const char* rimMode        = "rim_mode";
    inline constexpr const char* rimResonance   = "rim_resonance";
    inline constexpr const char* rimLevel       = "rim_level";

    // HiHats (OH + CH)
    inline constexpr const char* hhDecay        = "hh_decay";
    inline constexpr const char* hhCutoff       = "hh_cutoff";
    inline constexpr const char* hhMode         = "hh_mode";
    inline constexpr const char* hhFilterOn     = "hh_filter_on";
    inline constexpr const char* hhOhLevel      = "hh_oh_level";
    inline constexpr const char* hhChLevel      = "hh_ch_level";

    // Cymbals (Crash + Ride)
    inline constexpr const char* cymCrashPitch  = "cym_crash_pitch";
    inline constexpr const char* cymRidePitch   = "cym_ride_pitch";
    inline constexpr const char* cymCrashDecay  = "cym_crash_decay";
    inline constexpr const char* cymRideDecay   = "cym_ride_decay";
    inline constexpr const char* cymSelect      = "cym_select";
    inline constexpr const char* cymRideLoop    = "cym_ride_loop";
    inline constexpr const char* cymCrashLevel  = "cym_crash_level";
    inline constexpr const char* cymRideLevel   = "cym_ride_level";

    // Master Section
    inline constexpr const char* mstCompGain    = "mst_comp_gain";
    inline constexpr const char* mstCompBlend   = "mst_comp_blend";
    inline constexpr const char* mstCompThresh  = "mst_comp_thresh";
    inline constexpr const char* mstCompRatio   = "mst_comp_ratio";
    inline constexpr const char* mstCompResp    = "mst_comp_resp";
    inline constexpr const char* mstDrive       = "mst_drive";
    inline constexpr const char* mstDriveBlend  = "mst_drive_blend";
    inline constexpr const char* mstVolume      = "mst_volume";

    // Clock / Sync / Global Transport
    inline constexpr const char* hostSync       = "host_sync";
    inline constexpr const char* bpm            = "bpm";
    inline constexpr const char* swing          = "swing";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace volt10
