# DESIGN.md — MFDM - Drum Machine (VST / Audio / DSP + Web)

## 1. Visual Direction & Hardware Reference
- **Format:** VST3 | AU | Standalone (`MFDM - Drum Machine`, C++20, JUCE 9.0.6, Ableton Link 4.1.1) + static documentation/download site in `web/` (Astro 5.7.10, GitHub Pages).
- **Hardware Reference:** Industrial slate-and-amber analog drum machine (Elektron Analog Rytm / Vermona DRM1 inspired).
- **Materiality:**
  - **macOS Plugin (`src/ui/`):** Dark tactile hardware chassis (`1360 × 740 px` base, resizable `1060 × 580` to `2240 × 1220 px`) with subtle amber arc glow on rotary knobs, knurled skirt/cap `ColourGradient` shading, soft drop shadows on knobs/keys, and 30 Hz DSP-driven UI telemetry.
  - **Web (`web/`):** Dark slate hardware showcase with subtle amber radial top glow and 48 px technical grid background, sticky frosted header (`backdrop-filter: blur(12px)`), soft depth shadows on chassis/buttons, and radii `4px` / `8px` / `12px`.

## 2. Color Palettes
### macOS Plugin (`src/ui/VoltLookAndFeel.h`)
- Chassis (`chassisBg`): `#14161A`
- Panel (`panelBg` / `panelDarkBg`): `#1B1E24` / `#121418`
- Panel border / divider: `#2D333E` / `#3A414F`
- Text (`textPrimary` / `textSecondary`): `#ECEFF4` / `#939AA8`
- Active amber (`accentAmber` / `accentAmberGlow` / `accentAmberDim`): `#F2B705` / `#FFDC6B` / `#6E5306`
- Ableton Link / Sync (`linkCyan` / `syncGreen`): `#38BDF8` / `#22C55E`
- Alert / Clip (`alertRed`): `#EF4444`

### Web (`web/src/styles/global.css`)
- Chassis / Well (`--bg-chassis` / `--bg-well`): `#121418` / `#0D0F13`
- Panel / Elevated (`--bg-panel` / `--bg-panel-elevated`): `#181A1F` / `#1E2128`
- Borders (`--border-subtle` / `--border-strong`): `#282C36` / `#373C49`
- Text (`--text-primary` / `--text-secondary` / `--text-muted`): `#EEF1F6` / `#CFD4DC` / `#939BA9`
- Accent (`--amber` / `--amber-bright` / `--amber-dim`): `#F5B800` / `#FFCB33` / `#C29100`

## 3. Typography & Numeric Formatting
- **Web Display (`--font-display`):** `Space Grotesk` (weights 600, 700).
- **Web Body (`--font-sans`):** `Inter` (weights 400–700).
- **Web Numeric / Code (`--font-mono`):** `JetBrains Mono` with `font-variant-numeric: tabular-nums` on numeric pills, BPM, preset metadata, and version tags.
- **JUCE Plugin (`src/ui/`):** Clean sans-serif labels with explicit units (`dB`, `ms`/`s`, `%` on Velocity & Probability overlays, `<N>x` on Ratchets).

## 4. Controls & Signal-to-Noise
- **Truthful DSP indicators:** Step playheads, Master Compressor GR meter, and Link/Sync indicators reflect live DSP/sequencer state at 30 Hz.
- **Interactive web controls:** Accessible `SYNTH` / `SEQUENCER` tab switcher with keyboard navigation (`ArrowLeft`/`ArrowRight`/`Home`/`End`), 1-click Terminal copy buttons with `aria-live="polite"` status announcements.
