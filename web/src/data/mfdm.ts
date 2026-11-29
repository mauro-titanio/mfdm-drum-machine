export interface VoiceSpec {
  id: string;
  name: string;
  midi: string;
  topology: string;
  highlights: string[];
  accent?: boolean;
}

export interface PresetSpec {
  id: string;
  name: string;
  bpm: number;
  steps: string;
  swing: string;
  tag: string;
}

export const FORMAT_BADGES = [
  'Standalone + Ableton Link',
  'VST3',
  'AU',
  'Apple Silicon & Intel',
] as const;

export const VOICES: VoiceSpec[] = [
  {
    id: 'bd1',
    name: 'BD1',
    midi: 'MIDI 36',
    topology: 'Triangle-Core VCO Kick',
    highlights: ['Sine / Square wave switch', 'Sub -1 octave generator', 'Pitch sweep + Click transient'],
  },
  {
    id: 'bd2',
    name: 'BD2',
    midi: 'MIDI 37',
    topology: 'Twin-T Resonant Kick',
    highlights: ['Bridged-T damped sine core', 'Long 808-style sub tail', 'Dedicated LP Tone shaping'],
  },
  {
    id: 'machine',
    name: 'MACHINE',
    midi: 'MIDI 38',
    topology: 'Dual-VCO FM Percussion',
    highlights: ['2 detunable triangle VCOs', 'Noise & Drone modulation', 'Industrial metallic clangs'],
  },
  {
    id: 'snare',
    name: 'SNARE',
    midi: 'MIDI 39',
    topology: 'Dual Bridged-T + SVF Snappy',
    highlights: ['2 resonant shell oscillators', '12 dB SVF self-oscillation (10 s)', 'Shell / Snappy balance'],
  },
  {
    id: 'clap',
    name: 'CLAP',
    midi: 'MIDI 40',
    topology: 'LFSR Multi-Pulse Clap',
    highlights: ['Pitchable LFSR noise core', 'Classic multi-burst VCA bias', 'Int / Off / Ext Reverb modes'],
  },
  {
    id: 'rimshot',
    name: 'RIMSHOT',
    midi: 'MIDI 41',
    topology: 'Triple Bridged-T + SVF',
    highlights: ['HI / LOW / CLV clave modes', 'Bipolar Filter Mod envelope', 'Resonant metallic snap'],
  },
  {
    id: 'hihats',
    name: 'OH / CH',
    midi: 'MIDI 42–43',
    topology: 'Shared Metallic Hi-Hats',
    highlights: ['6-oscillator metallic cluster', 'Switchable bandpass filter', 'EXCL / FADE / IND choke modes'],
  },
  {
    id: 'cymbals',
    name: 'CRASH / RIDE',
    midi: 'MIDI 44–45',
    topology: 'Hybrid Synth + User WAV',
    highlights: ['10 synthesized cymbal pairs', 'Custom 48 kHz 16-bit mono WAV', 'Independent pitch + Ride Loop'],
    accent: true,
  },
];

export const MASTER_FEATURES = [
  {
    label: 'Soft-Knee Bus Compressor',
    detail: 'Linked stereo detector, 6 dB knee, Fast / Mid / Slow response, parallel Blend, up to +40 dB make-up gain and live GR LED.',
  },
  {
    label: '4x Oversampled Optical Drive + Auto-Gain',
    detail: 'Asymmetric LED/LDR saturation with calibrated wet Auto-Gain (±1.5 dB RMS stability across 0–100% Drive & Blend).',
  },
  {
    label: 'Hidden -0.5 dBFS Safety Limiter',
    detail: 'Zero-allocation transparent peak protection with ultra-fast 0.15 ms attack and musical 65 ms release — zero digital clipping.',
  },
  {
    label: 'Multi-Out 1 + 10 Audio Buses',
    detail: 'Main stereo Master bus with fixed stereo panning plus 10 individual mono voice outputs in VST3 and AU.',
  },
] as const;

export const SEQUENCER_CAPABILITIES = [
  {
    title: 'Independent Track Lengths (1–32)',
    detail: 'Set odd and polymetric lengths per voice (5, 7, 11, 13, 16, 32) with live playhead wrap and zero audio glitches.',
  },
  {
    title: '5 Live Edit Modes',
    detail: 'Switch instantly between TRIG, VEL (1–100%), ACCENT, PROB (10–100%), and RATCHET (1x–8x) with drag & scroll editing.',
  },
  {
    title: 'Global Swing & Instant RESET',
    detail: 'Dial in 0–75% shuffle groove and hit RESET to resync all 10 polyrhythmic lanes to Step 1 sample-accurately without stopping.',
  },
  {
    title: 'Tight Hardware-Grade Sync',
    detail: 'Lock-free processBlock engine synced to Ableton Link 4.1.1 (Standalone) or DAW AudioPlayHead (VST3 / AU), plus MIDI Out.',
  },
] as const;

export const FACTORY_PRESETS: PresetSpec[] = [
  { id: '00', name: 'Init', bpm: 120, steps: '16', swing: '0%', tag: 'Clean Template' },
  { id: '01', name: 'Industrial Drive', bpm: 128, steps: '16', swing: '6%', tag: 'Industrial Techno' },
  { id: '02', name: 'Polyrhythm 7-13', bpm: 124, steps: '5–16', swing: '0%', tag: 'Polymetric' },
  { id: '03', name: 'Broken Electro', bpm: 116, steps: '16', swing: '36%', tag: 'Electro' },
  { id: '04', name: 'Blue Monday', bpm: 130, steps: '32', swing: '0%', tag: 'Synth-Pop' },
  { id: '05', name: 'Planet Rock', bpm: 127, steps: '16', swing: '0%', tag: '808 Electro' },
  { id: '06', name: 'Sexual Healing', bpm: 94, steps: '16', swing: '8%', tag: 'Slow 808 Groove' },
  { id: '07', name: 'Billie Jean', bpm: 117, steps: '16', swing: '0%', tag: 'Surgical Pop/Funk' },
  { id: '08', name: 'Detroit 909', bpm: 126, steps: '16', swing: '4%', tag: 'Detroit Techno' },
  { id: '09', name: 'Amen Break', bpm: 165, steps: '16', swing: '0%', tag: 'Jungle / DnB' },
  { id: '10', name: 'Boom Bap 90s', bpm: 92, steps: '16', swing: '42%', tag: 'Hip-Hop' },
  { id: '11', name: 'Acid House', bpm: 122, steps: '16', swing: '10%', tag: 'Chicago House' },
  { id: '12', name: 'UK Garage 2-Step', bpm: 132, steps: '16', swing: '54%', tag: '2-Step UKG' },
  { id: '13', name: 'Berlin Dub', bpm: 124, steps: '12–16', swing: '14%', tag: 'Dub Techno' },
];

export const GATEKEEPER_CMD = `sudo xattr -cr "/Applications/MFDM - Drum Machine.app" && \\
xattr -cr "$HOME/Library/Audio/Plug-Ins/VST3/MFDM - Drum Machine.vst3" \\
  "$HOME/Library/Audio/Plug-Ins/Components/MFDM - Drum Machine.component"`;
