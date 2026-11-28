# VOLT-10 — Hybrid 10-Voice Drum Machine & Polyrhythmic X0X Sequencer

**VOLT-10** es una caja de ritmos híbrida de 10 voces escrita en **C++20** para **macOS** con **JUCE 9** y **CMake**, compilable desde una única base de código en tres formatos:

- **VST3** (`VOLT-10.vst3`)
- **Audio Unit / AU** (`VOLT-10.component`)
- **Standalone App** (`VOLT-10.app`)

---

## Características Principales

### 1. Sincronización y Reloj
- **Standalone (`.app`):**
  - **Ableton Link** (SDK oficial `Link-4.1.1`) integrado con sincronización de BPM, fase (*quantum* 4.0) y **Start/Stop**, control visible `LINK ON/OFF` y contador de peers en tiempo real.
  - **Reloj interno** (`30`–`300` BPM).
  - **MIDI Clock In / Out (24 PPQ)** vía CoreMIDI (`0xF8`, `0xFA`, `0xFB`, `0xFC`) con selector de dispositivo de salida MIDI en la barra inferior.
- **VST3 / AU:**
  - Sincronización *sample-accurate* con el transporte del DAW mediante `AudioPlayHead` (BPM, posición PPQ, detección de loops y estado Play/Stop).
  - Selector visible `HOST SYNC` / `INT CLOCK` con indicador de estado `LOCKED`.

### 2. Arquitectura de Audio, Buses Multi-Out y MIDI
- **11 Buses de salida (12 canales totales):**
  - Bus 0 (`Master`): Salida principal estéreo con paneo fijo por voz + sección Master (Compresor estéreo + Distorsión óptica + Volumen).
  - Buses 1–10 (salidas mono individuales pre-master en VST3/AU):
    `BD1 Out`, `BD2 Out`, `Machine Out`, `Snare Out`, `Clap Out`, `Rimshot Out`, `OH Out`, `CH Out`, `Crash Out`, `Ride Out`.
- **Mapa de disparo MIDI fijo:**

| Nota MIDI | Voz | Bus individual |
|---|---|---|
| `36` (C1) | BD1 (Bass Drum 1) | `BD1 Out` |
| `37` (C#1) | BD2 (Bass Drum 2) | `BD2 Out` |
| `38` (D1) | Machine | `Machine Out` |
| `39` (D#1) | Snare Drum | `Snare Out` |
| `40` (E1) | Clap | `Clap Out` |
| `41` (F1) | Rimshot | `Rimshot Out` |
| `42` (F#1) | OH (Open HiHat) | `OH Out` |
| `43` (G1) | CH (Closed HiHat) | `CH Out` |
| `44` (G#1) | Crash Cymbal | `Crash Out` |
| `45` (A1) | Ride Cymbal | `Ride Out` |

- **Automatización DAW:** Todos los controles de las 10 voces, la sección Master, el modo de sincronización y el BPM están expuestos vía `AudioProcessorValueTreeState` (APVTS).
- **Real-Time Safety:** Cero asignaciones dinámicas de memoria, cero mutex/locks y cero I/O de disco dentro de `processBlock`.

### 3. Motor DSP (10 Voces + Sección Master)
Cada voz se implementa como módulo independiente con oversampling interno (`2x` en etapas no lineales de voces, `4x` en Master Drive):
1. **Bass Drum 1:** VCO triangular con selector `Wave` (`Sine` waveshaper / `Square`), sub-oscilador cuadrado (`-1 oct`, `Sub Level`), envolvente de pitch (`Pitch Decay`, `Dec Amt`), generador de transitorio (`Click Level`), `Pitch`, `Decay`, `Level`.
2. **BD 2:** Resonador Twin-T senoidal amortiguado + filtro paso bajo (`Tone`), `Pitch`, `Decay`, `Level`.
3. **Machine:** 2 VCOs triangulares (`Membr. Pitch`, `Detune` amplio tipo FM, `Membr 1 Lvl`, `Membr 2 Lvl`, `Pitch Decay`, `Dec Amt`, `Membr Decay`, `Click Level`) + sección de ruido (`Noise Pitch`, `Noise Decay` con drone continuo al máximo, `Noise Level`) + `Level`.
4. **Snare Drum:** *Shell* con 2 osciladores bridged-T senoidales (primario afinable ~2 octavas con `Shell Pitch`, secundario fijo, mezcla `Tone`) + *Snappy* de ruido por SVF 12 dB/oct (`Cutoff`, `Filter Mode`: HP/BP, `Resonance`: Mid/Low/High con auto-oscilación en High, `Decay` hasta ~10 s) + `Shell/Snappy` + `Level`.
5. **Clap:** Ruido LFSR con reloj variable (`Pitch`, de ruido blanco a 8-bit) -> envolvente multi-pulso con bias de VCA (`Sustain` hasta infinito) -> filtro BP resonante (`Cutoff`, `Filter` On/Off) + reverb simulada (`Reverb Decay`, `Reverb`: `INT` pre-filtro / `OFF` / `EXT` post-filtro) + `Level`.
6. **Rimshot:** Triple oscilador bridged-T (`Mode`: `HI`, `LOW`, `CLV`; `Pitch` ~2 oct) -> SVF auto-oscilante (`Filter`: HP/BP/LP, `Cutoff`, `Resonance`) + envolvente `Mod Decay` hacia VCA y filtro (`Filter Mod` atenuverter bipolar) + `Level`.
7. **HiHats (OH + CH):** Fuente metálica/ruido compartida con circuitos independientes (OH `Decay` variable, CH fijo) -> filtro BP resonante (`Cutoff`, `Filter` On/Off), switch `Mode`: `EXCL`, `FADE`, `IND`, `OH Level`, `CH Level`.
8. **Cymbals (Crash + Ride):** 10 pares de samples (`Select` 1–10), `Crash Pitch`, `Ride Pitch`, `Crash Decay`, `Ride Decay`, `Ride Loop` (bucle continuo durante el decay del VCA), `CR Level`, `RD Level`. Incluye 10 pares sintetizados de fábrica y carga de samples de usuario (`48 kHz`, `16-bit mono WAV`).
9. **Master Section:** Compresor estéreo soft-knee (`Gain` hasta `+40 dB`, `Blend`, `Threshold`, `Ratio`, `Response`: Fast/Mid/Slow, LED GR) -> Distorsión óptica 4x OS (`Master Drive`, `Blend`) -> `Volume`.

### 4. Secuenciador X0X Polirrítmico
- **Memoria:** 16 bancos × 16 patrones + **Song Mode** (16 canciones de hasta 16 partes, 1–9 repeticiones o `STP`). Guardado/carga JSON y Backup/Restore desde la barra inferior o el menú `CONFIG`.
- **Polirritmia:** Hasta 64 pasos por pista (`BAR1`–`BAR4`), longitud independiente (`LAST`), longitud maestra (`SHIFT + LAST`), 8 escalas (`1/8`, `1/4`, `1/2`, `3/4`, `1`, `3/2`, `2`, `4`) y 5 direcciones (`FWD`, `BWD`, `PP`, `PP2`, `RND`).
- **Expresión:** `ACCENT` (1-step / 2-step), `RATCHET` (1–8), `ODDS/PROB` (`1/8`–`7/8`, `10%`–`90%` + *Inverted Odds* en `CONFIG`), `uTIME` (`-50%` a `+50%`).
- **Performance:** `STEP` / `TAP` (grabación en vivo con `REC`), `MUTE` / `SOLO`, `SHUFFLE` por pista, `ROLL` en vivo (`1/4`, `1/8`, `1/16`, `1/32`), `RESET` global o por pista (`SHIFT + RESET`), `RELOAD`.

---

## Requisitos de Compilación (macOS)

- macOS 13.0 o superior (Apple Silicon o Intel)
- Xcode Command Line Tools (`clang++` con soporte C++20)
- `CMake >= 3.22` (recomendado `Ninja`)
- Conexión a internet en la primera configuración para descargar automáticamente **JUCE 9.0.6** y **Ableton Link 4.1.1** mediante `FetchContent`.

---

## Comandos Exactos de Compilación

```bash
# 1. Configurar el proyecto (descarga JUCE y Ableton Link automáticamente)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 2. Compilar los 3 formatos (VST3, AU y Standalone) + suite de tests
cmake --build build --target VOLT10_VST3 VOLT10_AU VOLT10_Standalone Volt10Tests

# 3. Ejecutar la suite de tests automatizados
ctest --test-dir build --output-on-failure
```

*(Si prefieres Unix Makefiles en lugar de Ninja, omite `-G Ninja` y añade `-j$(sysctl -n hw.ncpu)` a `cmake --build`.)*

---

## Ubicación de los Binarios Generados

Tras compilar en modo `Release`, los 3 artefactos se generan en:

- **Standalone (`.app`):**
  `build/VOLT10_artefacts/Release/Standalone/VOLT-10.app`
- **VST3 (`.vst3`):**
  `build/VOLT10_artefacts/Release/VST3/VOLT-10.vst3`
- **Audio Unit (`.component`):**
  `build/VOLT10_artefacts/Release/AU/VOLT-10.component`

### Instalación opcional en rutas estándar de plugins de macOS

```bash
cp -R build/VOLT10_artefacts/Release/AU/VOLT-10.component ~/Library/Audio/Plug-Ins/Components/
cp -R build/VOLT10_artefacts/Release/VST3/VOLT-10.vst3 ~/Library/Audio/Plug-Ins/VST3/
```

### Validación del Audio Unit con Apple `auval`

```bash
auval -v aumu Vl10 Volt
```

---

## Carga de Samples de Usuario (Cymbals)

Para sustituir cualquiera de los 10 pares de platos por samples propios:
1. Prepara archivos WAV **`48 kHz`, `16-bit mono`** nombrados `1.wav` hasta `10.wav`.
2. Colócalos dentro de dos subcarpetas:
   - `~/Library/Application Support/VOLT-10/SAMPLES/CRASH/1.wav` .. `10.wav`
   - `~/Library/Application Support/VOLT-10/SAMPLES/RIDE/1.wav` .. `10.wav`
3. Haz clic en **`SAMPLES`** en la barra inferior (o activa `USR -> ON` dentro de `SHIFT + CONFIG`).
