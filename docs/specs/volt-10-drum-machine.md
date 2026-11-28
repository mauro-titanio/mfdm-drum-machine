# Especificación Técnica y Plan de Implementación — VOLT-10

> **Producto:** `VOLT-10` — Hybrid 10-Voice Drum Machine & X0X Polyrhythmic Sequencer
> **Plataforma objetivo:** macOS (Apple Silicon / Universal, C++20, JUCE 9.0.6, Ableton Link 4.1.1, CMake 4.x)
> **Formatos de salida:** `VST3` (`.vst3`), `AU` (`.component`), `Standalone` (`.app`) desde una única base de código.
> **Identidad:** Branding 100% original (`VOLT-10` / `VOLT Audio`). Cero referencias, nombres, marcas o texto de fabricantes de hardware externos.

---

# PARTE A: ESPECIFICACIÓN TÉCNICA (El Contrato)

## 1. Contexto, Objetivos y Alcance

### 1.1 Objetivos
Construir una caja de ritmos híbrida profesional en C++20 sobre JUCE y CMake con:
1. **Motor DSP de 10 voces independientes** (8 voces de síntesis analógica virtual con oversampling en etapas no lineales + 2 voces de platos basadas en samples con generación sintética de fábrica y carga de samples de usuario) + **Sección Master estéreo** (compresor soft-knee + distorsión óptica + volumen maestro).
2. **Arquitectura Multi-Out & MIDI completa:** 1 bus principal estéreo (Master con paneo estéreo fijo por voz) + 10 buses individuales mono (uno por voz en VST3/AU), disparo por notas MIDI fijas `36`–`45` y automatización total vía `AudioProcessorValueTreeState` (APVTS).
3. **Sincronización profesional:**
   - **Standalone (.app):** SDK oficial de **Ableton Link** (BPM, quantum/fase y Start/Stop sync) con botón visible y contador de peers + reloj interno + CoreMIDI Clock In/Out.
   - **VST3 / AU:** Sincronización *sample-accurate* obligatoria con el transporte del DAW (`AudioPlayHead`) + selector visible `HOST` / `INT`.
4. **Secuenciador X0X polirrítmico de 64 pasos:** 16 bancos × 16 patrones, Song Mode (16 canciones × 16 partes), longitud por pista, longitud maestra, 8 escalas, 5 direcciones, acentos (1-step / 2-step), ratchets (1–8), odds/probabilidades (+ inverted odds), microtiming (±50%), shuffle por pista, roll en vivo, mute/solo, tap/step recording, reset, reload y backup/restore JSON.
5. **GUI vectorial escalable (Retina):** Estética industrial oscura propia, organizada en 4 zonas funcionales con controles táctiles, display alfanumérico LED de 3 dígitos, encoder `DATA` y 16 teclas de paso con LEDs de doble intensidad.
6. **Seguridad en tiempo real absoluta:** Cero asignaciones de memoria dinámica, cero locks (`std::mutex`) y cero I/O de disco en `processBlock`.

### 1.2 Fuera de alcance (*Out of Scope*)
- Soporte para Windows o Linux (proyecto focalizado en macOS CoreAudio/CoreMIDI/AU/VST3).
- Firma digital de Apple Developer / notarización (se compilan bundles locales ad-hoc listos para uso/desarrollo en macOS).
- Emulación de protocolo USB Mass Storage o firmware DFU físico (sustituidos por carga de carpeta de samples y backup/restore JSON nativos en macOS).
- Control MIDI CC de parámetros (los parámetros se automatizan vía APVTS del DAW).

---

## 2. Arquitectura del Proyecto y Dependencias

### 2.1 Dependencias CMake (`FetchContent`)
- **JUCE:** `https://github.com/juce-framework/JUCE.git`, tag `9.0.6`, `GIT_SHALLOW TRUE`.
  - Módulos enlazados: `juce_audio_utils`, `juce_audio_processors`, `juce_audio_formats`, `juce_dsp`, `juce_gui_extra`.
- **Ableton Link:** `https://github.com/Ableton/link.git`, tag `Link-4.1.1` (con submódulo `asio-standalone`).
  - Se incluye vía `AbletonLinkConfig.cmake` y se enlaza al target compartido / Standalone (`LINK_PLATFORM_MACOSX=1`, `Ableton::Link`).
- **Compilador y estándar:** C++20 (`CMAKE_CXX_STANDARD 20`), `-Wall -Wextra -Wno-unused-parameter`, `-O3` en Release.
- **Identificadores de plugin:**
  - `PRODUCT_NAME`: `VOLT-10`
  - `COMPANY_NAME`: `VOLT Audio`
  - `BUNDLE_ID`: `com.voltaudio.volt10`
  - `PLUGIN_MANUFACTURER_CODE`: `Volt`
  - `PLUGIN_CODE`: `Vl10`
  - `IS_SYNTH`: `TRUE`, `NEEDS_MIDI_INPUT`: `TRUE`, `NEEDS_MIDI_OUTPUT`: `TRUE`, `IS_MIDI_EFFECT`: `FALSE`
  - `FORMATS`: `AU VST3 Standalone`

### 2.2 Estructura de Directorios
```text
volt-10-drum-machine/
├── CMakeLists.txt
├── README.md
├── docs/
│   └── specs/
│       └── volt-10-drum-machine.md
├── src/
│   ├── PluginProcessor.h / .cpp          # AudioProcessor, APVTS, buses multi-out, processBlock RT-safe
│   ├── PluginEditor.h / .cpp             # AudioProcessorEditor, layout 4 zonas, timer UI 60Hz
│   ├── Parameters.h / .cpp               # Definición centralizada de todos los parámetros APVTS
│   ├── dsp/
│   │   ├── DspUtils.h                    # Oversampler 2x/4x RT-safe, SVF, Bridged-T, LFSR, PRNG, denormal guard
│   │   ├── VoiceBase.h                   # Interfaz base común de las 10 voces
│   │   ├── BassDrum1Voice.h / .cpp       # Voz 1: BD1 (Triangle VCO + Sine/Sqr + Sub -1 oct + Pitch Env + Click)
│   │   ├── BassDrum2Voice.h / .cpp       # Voz 2: BD2 (Twin-T resonador senoidal + LP Tone)
│   │   ├── MachineVoice.h / .cpp         # Voz 3: Machine (2 VCOs triangulares FM/Detune + Noise/Drone + Click)
│   │   ├── SnareVoice.h / .cpp           # Voz 4: Snare (2 Bridged-T Shell + SVF 12dB Snappy auto-oscilante)
│   │   ├── ClapVoice.h / .cpp            # Voz 5: Clap (LFSR pitch + multi-pulse VCA bias + BP + Reverb Int/Off/Ext)
│   │   ├── RimshotVoice.h / .cpp         # Voz 6: Rimshot (Triple Bridged-T HI/LOW/CLV + SVF + Mod Decay/Filter Mod)
│   │   ├── HiHatsVoice.h / .cpp          # Voces 7-8: OH & CH (fuente metálica compartida, BP, EXCL/FADE/IND)
│   │   ├── CymbalsVoice.h / .cpp         # Voces 9-10: Crash & Ride (10 pares samples, pitch, decay, Ride Loop)
│   │   ├── CymbalSampleBank.h / .cpp     # Síntesis procedural de 10 pares de fábrica + carga WAV 48kHz 16-bit mono
│   │   └── MasterSection.h / .cpp        # Compresor estéreo soft-knee (+40dB) + Distorsión óptica 4x OS + Volume
│   ├── sync/
│   │   ├── ClockEngine.h / .cpp          # Árbitro de reloj: Host Sync / Ableton Link / MIDI Clock / Interno
│   │   ├── LinkBridge.h / .cpp           # Wrapper RT-safe de ableton::Link (BPM, quantum 4.0, Start/Stop, peers)
│   │   └── MidiClockHandler.h / .cpp     # Generación y recepción CoreMIDI Clock 24 PPQ (0xF8/FA/FB/FC)
│   ├── sequencer/
│   │   ├── SequencerData.h               # Estructuras POD fijas (Step, Track, Pattern, Bank, Song, Config)
│   │   ├── SequencerEngine.h / .cpp      # Motor RT-safe sample-accurate (polirritmia, ratchets, odds, uTIME, roll)
│   │   └── PatternStorage.h / .cpp       # Persistencia JSON (ValueTree/estado DAW + Backup/Restore archivos)
│   └── ui/
│       ├── VoltLookAndFeel.h / .cpp      # LookAndFeel vectorial Retina industrial oscuro
│       ├── CustomControls.h / .cpp       # RotaryKnob, ToggleSwitch2/3, LedDisplay3Digit, StepKeyButton, DataEncoder, GrLed
│       ├── VoicePanels.h / .cpp          # Zona 1: Los 9 paneles de voces + Master
│       ├── ControlBarPanel.h / .cpp      # Zona 2: Controles performance, Display LED, DATA, Link/Host Sync, BAR1-4
│       └── StepRowPanel.h / .cpp         # Zona 3: Transporte (START/STOP/REC) + 16 teclas de paso con LEDs duales
└── tests/
    ├── DspTests.cpp                      # Tests unitarios DSP (10 voces + Master + multi-out + RT-safety)
    ├── SequencerTests.cpp                # Tests unitarios Secuenciador (polirritmia, odds, uTIME, ratchets, song, JSON)
    └── SyncTests.cpp                     # Tests unitarios ClockEngine, Host Sync PPQ y Ableton Link Bridge
```

---

## 3. Contratos de Audio, MIDI y Parámetros (APVTS)

### 3.1 Arquitectura de Buses de Audio
Configuración en `BusesProperties()`:
| Bus Index | Nombre | Tipo | Canales | Activo por defecto | Uso |
|---|---|---|---|---|---|
| 0 | `Master` | Output | Stereo (2) | `true` | Mezcla estéreo de las 10 voces con paneo fijo -> Master Section |
| 1 | `BD1 Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Bass Drum 1 |
| 2 | `BD2 Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de BD 2 |
| 3 | `Machine Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Machine |
| 4 | `Snare Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Snare Drum |
| 5 | `Clap Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Clap |
| 6 | `Rimshot Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Rimshot |
| 7 | `OH Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Open HiHat |
| 8 | `CH Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Closed HiHat |
| 9 | `Crash Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Crash Cymbal |
| 10 | `Ride Out` | Output | Mono (1) | `true` (Plugin) / `false` (Standalone) | Salida individual dry de Ride Cymbal |

**Regla `isBusesLayoutSupported`:**
- Main bus (0) debe ser `stereo()`.
- Buses auxiliares (1..10) pueden ser `mono()` o `disabled()` (para garantizar compatibilidad tanto en DAWs multi-out como Logic Pro/Ableton/Reaper como en hosts estéreo simples y Standalone).
- **Paneo estéreo fijo en el Master Bus** (ley equal-power, valores `pan` en `[-1.0, +1.0]`):
  - `BD1`: `0.00`, `BD2`: `0.00`, `Machine`: `+0.20`, `Snare`: `-0.12`, `Clap`: `-0.28`, `Rimshot`: `+0.32`, `OH`: `-0.45`, `CH`: `+0.42`, `Crash`: `-0.60`, `Ride`: `+0.58`.

### 3.2 Mapa MIDI (Entrada y Salida)
- Notas fijas de disparo (`VoiceId` 0..9):
  - `36` = BD1 (0)
  - `37` = BD2 (1)
  - `38` = Machine (2)
  - `39` = Snare (3)
  - `40` = Clap (4)
  - `41` = Rimshot (5)
  - `42` = OH (6)
  - `43` = CH (7)
  - `44` = Crash (8)
  - `45` = Ride (9)
- Velocidad MIDI `1..127`: se normaliza a `[0.35, 1.0]`; velocidad `>= 100` activa el comportamiento de acento (`accented = true`).
- Filtrado de canal MIDI In (`OFF`, `OMNI`, `1`–`16`) y MIDI Out (`OFF`, `THRU`, `1`–`16`) configurable en `CONFIG`.

### 3.3 Contrato Completo de Parámetros APVTS
Todos los controles de síntesis, sección Master y sincronización se registran en `AudioProcessorValueTreeState` con IDs estables y deterministas:

| Grupo | Parameter ID | Tipo | Rango / Opciones | Default |
|---|---|---|---|---|
| **BD1** | `bd1_pitch` | Float | `0.0..1.0` (28–240 Hz exp) | `0.30` |
| | `bd1_decay` | Float | `0.0..1.0` (40 ms–1800 ms exp) | `0.45` |
| | `bd1_pitch_decay` | Float | `0.0..1.0` (8 ms–450 ms exp) | `0.33` |
| | `bd1_sub_level` | Float | `0.0..1.0` | `0.25` |
| | `bd1_dec_amt` | Float | `0.0..1.0` (0–5 octavas) | `0.70` |
| | `bd1_wave` | Choice | `Sine`, `Square` | `0` (Sine) |
| | `bd1_click_level` | Float | `0.0..1.0` | `0.45` |
| | `bd1_level` | Float | `0.0..1.0` | `0.85` |
| **BD2** | `bd2_pitch` | Float | `0.0..1.0` (28–220 Hz exp) | `0.28` |
| | `bd2_decay` | Float | `0.0..1.0` (60 ms–2200 ms exp) | `0.55` |
| | `bd2_tone` | Float | `0.0..1.0` (LP 120 Hz–12 kHz exp) | `0.65` |
| | `bd2_level` | Float | `0.0..1.0` | `0.80` |
| **Machine** | `mac_membr_pitch` | Float | `0.0..1.0` (45–600 Hz exp) | `0.40` |
| | `mac_detune` | Float | `-1.0..1.0` (ratio FM amplio 0.25x–4.0x) | `0.22` |
| | `mac_noise_pitch` | Float | `0.0..1.0` (300 Hz–18 kHz) | `0.55` |
| | `mac_membr1_lvl` | Float | `0.0..1.0` | `0.80` |
| | `mac_membr2_lvl` | Float | `0.0..1.0` | `0.65` |
| | `mac_noise_decay` | Float | `0.0..1.0` (10 ms–4 s; `>=0.99` drone continuo) | `0.35` |
| | `mac_pitch_decay` | Float | `0.0..1.0` (8 ms–600 ms exp) | `0.35` |
| | `mac_membr_decay` | Float | `0.0..1.0` (20 ms–2000 ms exp) | `0.45` |
| | `mac_noise_level` | Float | `0.0..1.0` | `0.40` |
| | `mac_dec_amt` | Float | `0.0..1.0` | `0.50` |
| | `mac_click_level` | Float | `0.0..1.0` | `0.35` |
| | `mac_level` | Float | `0.0..1.0` | `0.75` |
| **Snare** | `snr_shell_pitch` | Float | `0.0..1.0` (~2 oct: 95–380 Hz) | `0.45` |
| | `snr_cutoff` | Float | `0.0..1.0` (250 Hz–14 kHz exp) | `0.55` |
| | `snr_decay` | Float | `0.0..1.0` (10 ms–10000 ms exp) | `0.35` |
| | `snr_tone` | Float | `0.0..1.0` (0=osc1, 1=osc2 fijo) | `0.40` |
| | `snr_filter_mode` | Choice | `HP`, `BP` | `0` (HP) |
| | `snr_resonance` | Choice | `Mid` (suave), `Low` (media), `High` (auto-osc) | `0` (Mid) |
| | `snr_shell_snappy` | Float | `0.0..1.0` (0=Shell, 1=Snappy) | `0.55` |
| | `snr_level` | Float | `0.0..1.0` | `0.80` |
| **Clap** | `clp_pitch` | Float | `0.0..1.0` (LFSR 600 Hz 8-bit -> Fs white noise) | `0.85` |
| | `clp_sustain` | Float | `0.0..1.0` (bias VCA; 0=silencio, 1=infinito) | `0.45` |
| | `clp_reverb_decay` | Float | `0.0..1.0` (40 ms–2500 ms exp) | `0.45` |
| | `clp_cutoff` | Float | `0.0..1.0` (300 Hz–8 kHz exp) | `0.55` |
| | `clp_reverb_mode` | Choice | `Off`, `Int` (pre-filtro), `Ext` (post-filtro) | `1` (Int) |
| | `clp_filter_on` | Bool | `Off`, `On` | `true` |
| | `clp_level` | Float | `0.0..1.0` | `0.80` |
| **Rimshot** | `rim_pitch` | Float | `0.0..1.0` (~2 octavas) | `0.50` |
| | `rim_mod_decay` | Float | `0.0..1.0` (8 ms–800 ms exp) | `0.25` |
| | `rim_cutoff` | Float | `0.0..1.0` (180 Hz–12 kHz exp) | `0.60` |
| | `rim_filter_mod` | Float | `-1.0..1.0` (atenuverter bipolar) | `0.15` |
| | `rim_filter_mode` | Choice | `HP`, `BP`, `LP` | `1` (BP) |
| | `rim_mode` | Choice | `HI`, `LOW`, `CLV` | `0` (HI) |
| | `rim_resonance` | Float | `0.0..1.0` (hasta auto-oscilación) | `0.35` |
| | `rim_level` | Float | `0.0..1.0` | `0.75` |
| **HiHats** | `hh_decay` | Float | `0.0..1.0` (OH: 25 ms–2500 ms exp) | `0.45` |
| | `hh_cutoff` | Float | `0.0..1.0` (1 kHz–16 kHz exp) | `0.60` |
| | `hh_mode` | Choice | `EXCL`, `FADE`, `IND` | `1` (FADE) |
| | `hh_filter_on` | Bool | `Off`, `On` | `true` |
| | `hh_oh_level` | Float | `0.0..1.0` | `0.75` |
| | `hh_ch_level` | Float | `0.0..1.0` | `0.78` |
| **Cymbals** | `cym_crash_pitch` | Float | `0.0..1.0` (rate 0.25x–4.0x exp) | `0.50` |
| | `cym_ride_pitch` | Float | `0.0..1.0` (rate 0.25x–4.0x exp) | `0.50` |
| | `cym_crash_decay` | Float | `0.0..1.0` (20 ms–7000 ms exp) | `0.65` |
| | `cym_ride_decay` | Float | `0.0..1.0` (20 ms–7000 ms exp) | `0.55` |
| | `cym_select` | Int | `1..10` (par de samples) | `1` |
| | `cym_ride_loop` | Bool | `Off`, `On` | `false` |
| | `cym_crash_level` | Float | `0.0..1.0` | `0.72` |
| | `cym_ride_level` | Float | `0.0..1.0` | `0.72` |
| **Master** | `mst_comp_gain` | Float | `0.0..40.0` dB (make-up gain) | `0.0` dB |
| | `mst_comp_blend` | Float | `0.0..1.0` | `0.35` |
| | `mst_comp_thresh` | Float | `-40.0..0.0` dB | `-14.0` dB |
| | `mst_comp_ratio` | Float | `1.0..20.0` | `4.0` |
| | `mst_comp_resp` | Choice | `Fast`, `Mid`, `Slow` | `1` (Mid) |
| | `mst_drive` | Float | `0.0..1.0` | `0.20` |
| | `mst_drive_blend` | Float | `0.0..1.0` | `0.25` |
| | `mst_volume` | Float | `0.0..1.0` (-inf a +6 dB) | `0.80` |
| **Sync** | `sync_mode` | Choice | Plugin: `Host`, `Internal` / Standalone: `Internal`, `Link`, `MIDI` | `0` |
| | `bpm` | Float | `30.0..300.0` BPM | `120.0` |

---

## 4. Diseño del Motor DSP (Voces + Master)

### 4.1 Principios Comunes de DSP
- **Oversampling sin aliasing:** Todas las etapas no lineales (waveshapers de BD1, FM/waveshaping de Machine, filtros SVF con auto-oscilación de Snare/Rimshot, saturación BP de Clap/HiHats y distorsión óptica Master) ejecutan sobremuestreo interno `2x` (voces) y `4x` (Master Drive) mediante un `HalfbandOversampler` ligero preasignado en `prepare(sampleRate, maxBlockSize)` con cero asignaciones en `process`.
- **Protección contra denormales y NaN:** `juce::ScopedNoDenormals` en `processBlock`, clamping suave en lazos de realimentación de filtros auto-oscilantes (`tanh(x)`), y DC blocker (`~15 Hz` 1-pole HPF) en voces con saturación asimétrica.
- **Trigger con precisión de muestra:** Cada voz implementa `trigger(float velocity, bool accented)` invocada exactamente en el `sampleOffset` correspondiente dentro del bloque.

### 4.2 Topología por Voz
1. **Bass Drum 1 (`BassDrum1Voice`):**
   - Integrador triangular de fase $\phi \in [0, 1)$, reseteado en fase controlada en cada disparo para pegada consistente.
   - `Wave = Sine`: shaper sinusoidal `sin(2*pi*phi)` con saturación armónica cálida `tanh(1.15 * x)`; `Wave = Square`: comparador suave saturado `tanh(8.0 * tri)` con oversampling 2x.
   - Sub-oscilador: divisor flip-flop de fase (`-1 oct`, onda cuadrada anti-aliased vía oversampling 2x) mezclado con `Sub Level`.
   - Envolvente de pitch exponencial (`Pitch Decay`, `Dec Amt`), envolvente de amplitud (`Decay`) y pulso transitorio paso-banda (`Click Level`).
2. **BD 2 (`BassDrum2Voice`):**
   - Resonador Twin-T modelado mediante filtro resonante de 2 polos excitado por un pulso corto de disparo + ligero pitch-drop inicial orgánico + saturación analógica suave (2x OS) para emular el amortiguamiento no lineal clásico.
   - Filtro paso bajo ZDF 1-pole/2-pole controlado por `Tone`.
3. **Machine (`MachineVoice`):**
   - 2 VCOs triangulares (`Membr. Pitch` compartido; VCO 2 desplazado por `Detune` con modulación de frecuencia cruzada proporcional a `|Detune|` para timbres FM metálicos/percusivos; niveles `Membr 1 Lvl` y `Membr 2 Lvl`; envolvente de pitch común `Pitch Decay`/`Dec Amt` y envolvente de amplitud `Membr Decay`, 2x OS).
   - Sección Snappy/Noise: ruido filtrado por BPF resonante afinado por `Noise Pitch`, envolvente `Noise Decay` (si `>= 0.99` mantiene gate abierto en modo drone continuo), nivel `Noise Level`, más transitorio `Click Level` independiente.
4. **Snare Drum (`SnareVoice`):**
   - **Shell:** 2 osciladores bridged-T senoidales amortiguados (Osc 1 afinable `95–380 Hz` vía `Shell Pitch`, Osc 2 fijo a `330 Hz`; crossfade vía `Tone`).
   - **Snappy:** Ruido blanco -> SVF TPT 12 dB/oct (`HP` o `BP`), `Cutoff`, `Resonance` con mapeo exacto: `Mid` (Q ≈ 1.2 suave), `Low` (Q ≈ 4.5 media), `High` (auto-oscilación estable con saturación `tanh` en el lazo de feedback, 2x OS) -> VCA con `Decay` exponencial hasta `10 s`.
   - Crossfade `Shell/Snappy` -> `Level`.
5. **Clap (`ClapVoice`):**
   - Generador de ruido LFSR (registro de desplazamiento de 24 bits con realimentación XOR) relojado por un acumulador de fase controlado por `Pitch` (a `1.0` actualiza cada muestra = ruido blanco; a `0.0` ~600 Hz = flujo crunchy 8-bit).
   - Envolvente multi-pulso (4 ráfagas rápidas separadas ~10.5 ms con caída exponencial) modulada por VCA con bias `Sustain` (a `0.0` mudo; a `1.0` bias abierto indefinidamente).
   - Filtro BP resonante (`Cutoff`, bypass con `Filter On/Off`, 2x OS).
   - Reverb simulada: red difusa ligera de 4 líneas de retardo FDN/allpass preasignadas con realimentación controlada por `Reverb Decay`. Selector `Reverb`: `OFF`, `INT` (alimentada antes del filtro BP), `EXT` (alimentada después del filtro BP).
6. **Rimshot (`RimshotVoice`):**
   - Triple oscilador bridged-T:
     - `HI`: 3 osciladores afinados en ratios inarmónicos de rimshot (`1.0x`, `1.83x`, `2.76x`) con fundamental en rango medio-alto (~2 octavas con `Pitch`).
     - `LOW`: 3 osciladores desplazados -1.5 octavas hacia rango tom/kick.
     - `CLV`: únicamente 1 oscilador brillante afinado en rango clave (~1.8x).
   - SVF auto-oscilante (`HP` / `BP` / `LP`, `Cutoff`, `Resonance` con saturación 2x OS).
   - Envolvente `Mod Decay` que controla simultáneamente el VCA y la modulación de frecuencia de corte del filtro a través del atenuverter bipolar `Filter Mod` (`-1..+1`).
7. **HiHats (`HiHatsVoice` — OH & CH):**
   - Banco compartido de 6 osciladores cuadrados inarmónicos (frecuencias clásicas metálicas: `205.3`, `304.4`, `369.6`, `522.7`, `540.0`, `800.0 Hz`) + mezcla sutil de ruido blanco filtrado HP.
   - Dos circuitos VCA y filtro BP resonante pareados (uno para OH con `Decay` variable, otro para CH con decay fijo ~42 ms) para entregar salidas mono independientes `OH Out` y `CH Out` manteniendo exactamente la misma fuente y filtro (`Cutoff`, `Filter On/Off`, 2x OS).
   - Interacción `Mode`:
     - `EXCL`: disparo de CH aplica choke inmediato sobre OH (~1.2 ms ramp a 0).
     - `FADE`: disparo de CH acorta la constante de decaimiento de la cola de OH (comportamiento clásico 808).
     - `IND`: sin interacción.
8. **Cymbals (`CymbalsVoice` + `CymbalSampleBank`):**
   - 10 pares de samples (Crash 1–10 y Ride 1–10).
   - **Fábrica:** Sintetizados determinísticamente en memoria al iniciar (`48 kHz`, 2.5 s cada uno, 10 caracteres distintos: Classic 808/909, Bright Crash, Dark Trash, Industrial Metal, Ping Bell, Lo-Fi 12-bit, Swell Wash, Dry Crisp, Noise Splash, Ring-Mod Cymbal).
   - **Samples de usuario:** Directorio `~/Library/Application Support/VOLT-10/SAMPLES/{CRASH,RIDE}/1.wav..10.wav` (o carpeta elegida por el usuario). Valida y carga WAV `48 kHz, 16-bit mono` (si el usuario proporciona otra tasa/canales, convierte a mono 48 kHz de forma segura en hilo secundario y muestra aviso no bloqueante). Intercambio lock-free mediante puntero atómico a banco inmutable + retiro diferido seguro.
   - Reproducción con interpolación cúbica Hermite para `Crash Pitch` y `Ride Pitch` (0.25x–4.0x), VCA exponencial (`Crash Decay`, `Ride Decay`) y `Ride Loop` (bucle continuo con crossfade de 64 muestras durante el decay del VCA).
9. **Master Section (`MasterSection`):**
   - Compresor estéreo soft-knee (knee 6 dB, detección RMS/pico stereo-linked, `Threshold` -40..0 dB, `Ratio` 1:1..20:1, `Response`: `Fast` 1/40 ms, `Mid` 10/120 ms, `Slow` 30/350 ms, `Gain` hasta +40 dB, `Blend` dry/wet). Exporta `std::atomic<float> gainReductionDb` para el LED de la GUI.
   - Distorsión óptica: sobremuestreo 4x + modelado asimétrico opto-compresivo/waveshaper (`Master Drive`, `Blend` dry/wet) + DC blocker.
   - Volumen maestro (`Volume`) + limitador soft-clip de seguridad a `-0.1 dBFS`.

---

## 5. Sincronización, Reloj y Ableton Link

### 5.1 `ClockEngine`
Unifica las fuentes de reloj en un tick *sample-accurate* dentro de `processBlock`:
- **Modo Plugin (`VST3` / `AU`):**
  - `HOST` (por defecto): Lee `AudioPlayHead::getPosition()` en cada bloque. Si `isPlaying` cambia a `true`, sincroniza fase de pasos directamente desde `ppqPosition` (`stepPhase = ppqPosition * 4.0` para base semicorchea, escalado por `track.scale`). Si `isPlaying` cambia a `false`, detiene el transporte limpiamente. Calcula deltas exactos muestra a muestra (`ppqPerSample = bpm / (60.0 * sampleRate)`).
  - `INT`: Usa reloj interno libre controlado por botón `START`/`STOP` y parámetro `bpm`.
- **Modo Standalone (`.app`):**
  - `LINK`: Integra `ableton::Link` mediante `LinkBridge`:
    - `enable(true)`, `enableStartStopSync(true)`.
    - En `processBlock`: llama `link.captureAudioSessionState()`, lee `tempo()`, `beatAtTime(now, quantum=4.0)` y `isPlaying()`, avanzando el secuenciador de manera continua y libre de jitter con fase bloqueada al quantum de Link.
    - Cuando el usuario cambia BPM o pulsa `START`/`STOP` localmente con Link activo, aplica el cambio mediante `commitAudioSessionState()` / `commitAppSessionState()` para propagarlo a todos los peers.
    - Expone `std::atomic<std::size_t> numPeers` a la GUI.
  - `INT`: Reloj interno libre + envío opcional de MIDI Clock Out (`OFF` / `ON` / `CON`).
  - `MIDI`: Esclavo de MIDI Clock In (`0xF8` 24 PPQ con PLL suavizado para estimación de BPM, `0xFA` Start, `0xFB` Continue, `0xFC` Stop) vía CoreMIDI.

---

## 6. Secuenciador X0X Polirrítmico

### 6.1 Modelo de Datos (POD / Memoria Fija RT-Safe)
```cpp
static constexpr int kNumVoices   = 10;
static constexpr int kMaxSteps    = 64; // 4 bars * 16 steps
static constexpr int kNumBanks    = 16;
static constexpr int kNumPatterns = 16;
static constexpr int kNumSongs    = 16;
static constexpr int kMaxSongParts = 16;

enum class ScaleDivision : uint8_t { Div1_8, Div1_4, Div1_2, Div3_4, Div1, Div3_2, Div2, Div4 };
enum class PlayDirection : uint8_t { FWD, BWD, PP, PP2, RND };

// Odds/Prob encoding:
// 0 = Always (100%)
// 1..10 = Odds fractions: 1/8, 1/7, 1/6, 1/5, 1/4, 1/3, 1/2, 2/3, 3/4, 7/8
// 11..15 = Probabilities: 10%, 25%, 50%, 75%, 90%
struct StepData {
    bool active = false;
    bool accented = true;
    uint8_t ratchet = 1;       // 1..8
    uint8_t oddsProb = 0;      // 0..15
    int8_t microTiming = 0;    // -50..+50 (% of step duration)
};

struct TrackData {
    std::array<StepData, kMaxSteps> steps{};
    uint8_t length = 16;       // 1..64 (LAST)
    ScaleDivision scale = ScaleDivision::Div1;
    PlayDirection direction = PlayDirection::FWD;
    uint8_t shuffle = 0;       // 0..15 (step keys 1..16 -> 0%..~66% swing)
};

struct PatternData {
    std::array<TrackData, kNumVoices> tracks{};
    uint8_t masterLength = 16; // 1..64
};

struct SongPart {
    uint8_t patternIndex = 0;  // 0..15, o 16 = STOP
    uint8_t repeats = 1;       // 1..9
    bool enabled = false;
};

struct SongData {
    uint8_t bankIndex = 0;
    std::array<SongPart, kMaxSongParts> parts{};
};
```

### 6.2 Reglas de Ejecución y Edge Cases
- **Microtiming negativo (`uTIME < 0`):** El motor evalúa la ventana de disparo mirando tanto el paso actual como el siguiente paso `step + 1` con offset negativo (`nextStepTime + uTimeOffset`), garantizando disparos precisos sin perder notas en el inicio o borde de bucle.
- **Inverted Odds:** Cuando `config.invertedOdds == true`, una fracción `K/N` (ej. `1/3`) que por defecto suena en la pasada `0` de cada `3`, pasa a sonar en la última pasada (`N - 1`, ej. pasada `2` de `3`).
- **Ratchet (`1..8`):** Subdivide la duración efectiva del paso actual en `R` disparos equidistantes, respetando la ventana del bloque de audio con precisión de muestra.
- **Song Mode:** Avanza de parte cada `masterLength` pasos; si encuentra el valor `STOP` (16), detiene la reproducción al terminar la parte anterior; si llega al final sin `STOP`, buclea a la parte 0.
- **Reload / Save:** Al editar un patrón, los cambios se aplican sobre `workingPattern`; `REC` (guardar) copia `workingPattern` al slot de memoria persistente; `RELOAD` restaura `workingPattern` desde el slot guardado.
- **Patrones de fábrica iniciales:** Bank 1 Pattern 1 precargado con un ritmo industrial de demostración para prueba inmediata al pulsar `START`.

---

## 7. Diseño de la Interfaz Gráfica (GUI)

### 7.1 Estética Visual Original (`VOLT-10`)
- Paleta industrial oscura:
  - Fondo chasis: `#16181C`, paneles empotrados: `#1E2127`, bordes técnicos: `#2E333D`.
  - Acento principal (Volt Amber): `#F2B705`, acento secundario (Link Cyan): `#38BDF8`, alerta/Rec: `#EF4444`, texto primario: `#EAECEF`, texto secundario: `#8E95A2`.
- 100% vectorial (JUCE `Path`, `Graphics`, escalado automático Retina `2x`/`3x`).
- Dimensión por defecto: `1400 × 780` px, redimensionable manteniendo relación de aspecto (`1050 × 585` a `2240 × 1248`).

### 7.2 Organización en 4 Zonas Funcionales
1. **Zona 1 (Panel Superior — ~56% altura):** 9 módulos verticales etiquetados claramente:
   - `BASS DRUM 1`, `BD 2`, `MACHINE`, `SNARE DRUM`, `CLAP`, `RIMSHOT`, `HIHATS`, `CYMBALS`, `MASTER`.
   - Knobs rotatorios con anillo indicador, marcas radiales y lectura temporal en el display LED de 3 dígitos al mover cualquier control.
   - Switches 2-pos y 3-pos con estética de palanca metálica vectorial.
   - LED de Gain Reduction en `MASTER`.
2. **Zona 2 (Barra Central de Performance y Sync — ~20% altura):**
   - Izquierda: Botones `TRACK SELECT`, `SHUFFLE / ROLL`, `LAST`, `CLEAR`, `SHIFT`, `RESET`, `RELOAD`, `MUTE / SOLO`.
   - Centro-izquierda: **Display LED 3 dígitos** (14 segmentos vectoriales) + **Encoder `DATA`** (arrastre vertical/rueda + clic de confirmación) + **Control de Sync visible**:
     - En Standalone: botón `LINK` (ON/OFF) + contador de peers (`0P`, `1P`, `2P`...) + selector `INT/LINK/MIDI` + botón `AUDIO/MIDI` (abre diálogo nativo CoreAudio/CoreMIDI de JUCE).
     - En VST3/AU: selector `HOST` / `INT` + indicador LED de lock al DAW.
   - Centro-derecha: `PATTERN SELECT`, `BANK / SONG`, `STEP / TAP`, `SCALE / DIRECT` | `ACCENT`, `RATCHET`, `ODDS / PROB`, `uTIME` | `BAR1` `BAR2` `BAR3` `BAR4` | Knob `VOLUME`.
3. **Zona 3 (Fila Inferior — ~20% altura):**
   - Izquierda: 3 teclas de transporte (`START`, `STOP`, `REC`).
   - Derecha: 16 teclas de paso (`1`–`16`) estilo tecla mecánica con LED rectangular de doble intensidad (apagado / tenue sin acento / brillante con acento / flash playhead) y rótulos inferiores `BD1`, `BD2`, `MACHINE`, `SNARE`, `CLAP`, `RIM`, `OH`, `CH`, `CRASH`, `RIDE` (1–10) y `CONFIG` (16).
4. **Zona 4 (Banda Superior/Inferior de Identidad — ~4% altura):**
   - Marca original `VOLT-10` con badge de estado (`B01 P01 • 120.0 BPM • STEP`), acceso rápido a `SAMPLES` (cargar carpeta / activar user samples) y `BACKUP / RESTORE` (guardar/cargar JSON).

---

## 8. Criterios de Aceptación (*Definition of Done*)
1. `CMakeLists.txt` descarga automáticamente JUCE `9.0.6` y Ableton Link `Link-4.1.1` vía `FetchContent`.
2. Compilación limpia (0 errores) de los 3 targets macOS: `VOLT-10.vst3`, `VOLT-10.component` (AU) y `VOLT-10.app` (Standalone).
3. Suite de tests automatizados (`Volt10Tests` vía `ctest`) 100% en verde cubriendo las 10 voces DSP, Master Section, Secuenciador X0X, sincronización Host/Link y persistencia JSON.
4. Validación del Audio Unit con Apple `auval -v aumu Vl10 Volt` aprobada sin fallos.
5. Arranque verificado del Standalone `.app` en macOS con CoreAudio/CoreMIDI y Ableton Link activo sin crashes ni fugas.
6. Verificación de cero referencias a fabricantes externos en todo el repositorio (`grep`/`rg`).
7. `README.md` completo con comandos exactos de compilación, rutas de binarios generados, guía de uso de samples y sincronización.

---

# PARTE B: PLAN DE IMPLEMENTACIÓN Y CHECKLIST ATÓMICO (La Ejecución)

Cada subtarea se ejecutará de forma estrictamente secuencial tras la aprobación de esta especificación, verificando compilación y pruebas antes de marcarla como `- [x]`.

## Fase 1: Repositorio GitFlow, CMake y Esqueleto del Proyecto
- [x] **1.1 Inicializar repositorio Git (GitFlow) y estructura base CMake con FetchContent (JUCE + Ableton Link)**
  - **Archivos:** `.gitignore`, `CMakeLists.txt`, `src/Parameters.h`, `src/Parameters.cpp`, `src/PluginProcessor.h`, `src/PluginProcessor.cpp`, `src/PluginEditor.h`, `src/PluginEditor.cpp` (esqueleto compilable).
  - **Rama:** Crear `main` -> `develop` -> `feature/volt-10-core` antes de cualquier commit.
  - **Validación:** `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --target VOLT-10_Standalone VOLT-10_VST3 VOLT-10_AU`
  - **Criterio:** Descarga exitosa de JUCE 9.0.6 y Ableton Link 4.1.1, y compilación limpia de los 3 formatos base.

## Fase 2: Infraestructura DSP y Voces 1–6 (Síntesis Analógica)
- [x] **2.1 Utilidades DSP RT-safe (Oversampler 2x/4x, SVF TPT auto-oscilante, Bridged-T, LFSR, PRNG)**
  - **Archivos:** `src/dsp/DspUtils.h`, `src/dsp/VoiceBase.h`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R DspUtils`
  - **Criterio:** Oversampler 2x/4x sin NaN/denormales, filtros estables hasta auto-oscilación.
- [x] **2.2 Voces Bass Drum 1, BD 2 y Machine**
  - **Archivos:** `src/dsp/BassDrum1Voice.h`, `src/dsp/BassDrum1Voice.cpp`, `src/dsp/BassDrum2Voice.h`, `src/dsp/BassDrum2Voice.cpp`, `src/dsp/MachineVoice.h`, `src/dsp/MachineVoice.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R "BD1|BD2|Machine"`
  - **Criterio:** Respuesta válida de wave Sine/Sqr, Sub -1 oct, Twin-T, FM Detune y Noise Drone continuo al máximo.
- [x] **2.3 Voces Snare Drum, Clap y Rimshot**
  - **Archivos:** `src/dsp/SnareVoice.h`, `src/dsp/SnareVoice.cpp`, `src/dsp/ClapVoice.h`, `src/dsp/ClapVoice.cpp`, `src/dsp/RimshotVoice.h`, `src/dsp/RimshotVoice.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R "Snare|Clap|Rimshot"`
  - **Criterio:** Auto-oscilación Snare High, decay hasta 10 s, Clap LFSR + multi-pulso + Sustain infinito + Reverb Int/Off/Ext, Rimshot HI/LOW/CLV + Filter Mod bipolar.

## Fase 3: Voces 7–10 (HiHats, Cymbals + SampleBank) y Sección Master
- [x] **3.1 Voz HiHats (OH + CH) con modos EXCL / FADE / IND**
  - **Archivos:** `src/dsp/HiHatsVoice.h`, `src/dsp/HiHatsVoice.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R HiHats`
  - **Criterio:** Salidas mono separadas OH/CH, choke inmediato en EXCL, recorte de cola en FADE e independencia en IND.
- [x] **3.2 CymbalSampleBank (10 pares sintetizados + carga WAV 48kHz 16-bit mono) y Voz Cymbals (Crash + Ride)**
  - **Archivos:** `src/dsp/CymbalSampleBank.h`, `src/dsp/CymbalSampleBank.cpp`, `src/dsp/CymbalsVoice.h`, `src/dsp/CymbalsVoice.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R Cymbals`
  - **Criterio:** 10 pares de fábrica distintos, carga de `CRASH/{1..10}.wav` y `RIDE/{1..10}.wav`, pitch variable y Ride Loop operativo durante decay del VCA.
- [x] **3.3 Sección Master (Compresor estéreo soft-knee +40 dB + Distorsión óptica 4x OS + Volume)**
  - **Archivos:** `src/dsp/MasterSection.h`, `src/dsp/MasterSection.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R Master`
  - **Criterio:** Reducción de ganancia medible (GR LED), blend dry/wet, respuesta Fast/Mid/Slow y saturación óptica sin aliasing ni NaN con +40 dB.

## Fase 4: Secuenciador X0X Polirrítmico y Persistencia JSON
- [x] **4.1 Estructuras de datos, motor RT-safe del secuenciador y Song Mode**
  - **Archivos:** `src/sequencer/SequencerData.h`, `src/sequencer/SequencerEngine.h`, `src/sequencer/SequencerEngine.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R Sequencer`
  - **Criterio:** Polirritmia 64 pasos, `LAST`, `MASTER LENGTH`, 8 escalas, 5 direcciones, `ACCENT` (1/2-step), `RATCHET` (1–8), `ODDS/PROB` (+ Inverted Odds), `uTIME` (±50%), `SHUFFLE`, `MUTE`/`SOLO`, `ROLL`, `RESET`, `RELOAD` y `Song Mode` verificados.
- [x] **4.2 Persistencia JSON y Backup/Restore**
  - **Archivos:** `src/sequencer/PatternStorage.h`, `src/sequencer/PatternStorage.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R Storage`
  - **Criterio:** Round-trip completo de 16 bancos × 16 patrones + 16 canciones + config sin pérdida de datos.

## Fase 5: Sincronización (Ableton Link, Host Sync, MIDI Clock) e Integración del AudioProcessor
- [x] **5.1 LinkBridge (Ableton Link SDK), MidiClockHandler y ClockEngine**
  - **Archivos:** `src/sync/LinkBridge.h`, `src/sync/LinkBridge.cpp`, `src/sync/MidiClockHandler.h`, `src/sync/MidiClockHandler.cpp`, `src/sync/ClockEngine.h`, `src/sync/ClockEngine.cpp`
  - **Validación:** `cmake --build build --target Volt10Tests && ctest --test-dir build --output-on-failure -R Sync`
  - **Criterio:** Ableton Link BPM/quantum/Start-Stop funcional, Host Sync sample-accurate desde PPQ, y MIDI Clock 24 PPQ verificado.
- [x] **5.2 Integración completa en `Volt10AudioProcessor` (APVTS, Multi-Out 1+10 buses, MIDI 36–45, RT-safety)**
  - **Archivos:** `src/Parameters.h`, `src/Parameters.cpp`, `src/PluginProcessor.h`, `src/PluginProcessor.cpp`, `tests/DspTests.cpp`, `tests/SequencerTests.cpp`, `tests/SyncTests.cpp`
  - **Validación:** `cmake --build build && ctest --test-dir build --output-on-failure`
  - **Criterio:** Todos los tests pasan; `processBlock` entrega audio en Master estéreo + 10 salidas mono individuales y responde a MIDI 36–45 y automatización APVTS.

## Fase 6: Interfaz Gráfica Vectorial Retina (4 Zonas)
- [x] **6.1 `VoltLookAndFeel` y controles vectoriales personalizados**
  - **Archivos:** `src/ui/VoltLookAndFeel.h`, `src/ui/VoltLookAndFeel.cpp`, `src/ui/CustomControls.h`, `src/ui/CustomControls.cpp`
  - **Validación:** `cmake --build build --target VOLT-10_Standalone`
  - **Criterio:** Knobs, switches 2/3 posiciones, display LED 3 dígitos, encoder DATA, LED GR y teclas con LED dual compilando sin warnings.
- [x] **6.2 Paneles de las 4 zonas y `PluginEditor` completo**
  - **Archivos:** `src/ui/VoicePanels.h`, `src/ui/VoicePanels.cpp`, `src/ui/ControlBarPanel.h`, `src/ui/ControlBarPanel.cpp`, `src/ui/StepRowPanel.h`, `src/ui/StepRowPanel.cpp`, `src/PluginEditor.h`, `src/PluginEditor.cpp`
  - **Validación:** `cmake --build build --target VOLT-10_Standalone VOLT-10_VST3 VOLT-10_AU`
  - **Criterio:** Los 3 formatos compilan limpiamente con todos los controles conectados a APVTS, secuenciador, Ableton Link (Standalone), Host Sync (Plugin), carga de samples y backup/restore.

## Fase 7: Verificación Final, Validación AU/VST3/Standalone y Documentación
- [x] **7.1 Auditoría de branding, validación `auval`, smoke test de Standalone y `README.md`**
  - **Archivos:** `README.md`
  - **Validación:**
    - `ctest --test-dir build --output-on-failure`
    - `auval -v aumu Vl10 Volt`
    - Smoke test de `VOLT-10.app` y verificación de bundles `.vst3` / `.component` / `.app`
    - Búsqueda negativa de marcas externas en todo el repo.
  - **Criterio:** 100% de criterios de aceptación verificados y documentados en `README.md`.
