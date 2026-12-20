# MFDM - Drum Machine

**MFDM - Drum Machine** (`MFDM`) es una caja de ritmos híbrida de 10 voces escrita en **C++20** para **macOS** con **JUCE 9** y **CMake**, compilable desde una única base de código en tres formatos:

- **VST3** (`MFDM - Drum Machine.vst3`)
- **Audio Unit / AU** (`MFDM - Drum Machine.component`)
- **Standalone App** (`MFDM - Drum Machine.app`, con icono nativo `.icns` para Dock y Finder)

---

## Arquitectura e Interfaz (2 Páginas + Barra Persistente)

### Barra Superior Persistente (siempre visible)
- Identidad **`MFDM - Drum Machine`** y selector instantáneo de vista **`[ SYNTH ]`** / **`[ SEQUENCER ]`** sin interrupción de audio.
- Transporte global: `PLAY / STOP`, `RESET` (resincroniza al instante las 10 pistas polirrítmicas al paso 1 sin detener la reproducción), `BPM` arrastrable (`30`–`300`), `SWING` global (`0%`–`75%`) y `MASTER VOL`.
- Sincronización:
  - **Standalone:** botón `LINK` (Ableton Link SDK `4.1.1`) con contador de peers en vivo + reloj interno.
  - **VST3 / AU:** selector `HOST SYNC` / `INT CLOCK` sincronizado *sample-accurate* con `AudioPlayHead`.
- **Gestor de Presets completo:** desplegable + `SAVE`, `SAVE AS` y `DEL` en formato JSON (`~/Library/Application Support/MFDM - Drum Machine/Presets/`), guardando todos los parámetros de síntesis, sección Master, patrón completo de 10 pistas, longitudes `STEPS`, `Velocity`, `Accent`, `Probability`, `Ratchet`, `BPM` y `Swing`. Incluye **14 presets de fábrica** (`00 - Init` limpio + 3 kits originales + 10 beats clásicos desde `04 - Blue Monday` hasta `13 - Berlin Dub`).

### Página 1 — `[ SYNTH ]`
Paneles analógicos virtuales de las 10 voces + sección Master estéreo (con oversampling 2x en voces no lineales y 4x en Master Drive):
1. **BASS DRUM 1** (VCO triangular Sine/Square, Sub -1 oct, Pitch Env, Click)
2. **BD 2** (Resonador Twin-T + LP Tone)
3. **MACHINE** (2 VCOs triangulares FM/Detune + Noise/Drone + Click)
4. **SNARE DRUM** (2 Bridged-T Shell + SVF 12 dB Snappy auto-oscilante hasta 10 s)
5. **CLAP** (LFSR pitch + multi-pulso VCA bias + BP + Reverb Int/Off/Ext)
6. **RIMSHOT** (Triple Bridged-T HI/LOW/CLV + SVF + Mod Decay / Filter Mod bipolar)
7. **HIHATS (OH + CH)** (Fuente metálica compartida, BP, `EXCL` / `FADE` / `IND`)
8. **CYMBALS (Crash + Ride)** (10 pares sintetizados + carga WAV `48 kHz 16-bit mono` en `CRASH/` y `RIDE/` + `Ride Loop`)
9. **MASTER** (Compresor estéreo soft-knee hasta `+40 dB` + LED GR + Distorsión óptica 4x OS con Auto-Gain + Safety Limiter interno a `-0.5 dBFS`)

### Página 2 — `[ SEQUENCER ]`
Secuenciador polirrítmico multipista tipo Drum Grid (100% *lock-free* y *sample-accurate* dentro de `processBlock`):
- **10 pistas simultáneas:** `BD1`, `BD2`, `MACHINE`, `SNARE`, `CLAP`, `RIM`, `OH`, `CH`, `CRASH`, `RIDE`.
- **Columna de pista:** clic en nombre para audición manual, `M` (Mute), `S` (Solo), longitud individual **`STEPS`** (`- [N] +` de `1`–`32`, incluyendo impares como `5`, `7`, `11`, `13`) y `X` (limpiar pista).
- **Rejilla de 32 pasos** con playhead independiente por fila y **5 modos funcionales**:
  - **`TRIG`**: clic izquierdo activa/desactiva paso (arrastre horizontal pinta/borra).
  - **`VEL`**: clic o arrastre vertical ajusta la **Velocity (`1%–100%`)** con barra vertical de nivel.
  - **`ACCENT`**: clic alterna **Accent** (amarillo brillante + boost dinámico).
  - **`PROB`**: clic o arrastre vertical ajusta **Probabilidad (`10%–100%`)** con barra y porcentaje.
  - **`RATCHET`**: clic, arrastre vertical o rueda ajusta **Ratchet (`1x–8x`)** con badge y subdivisiones.
- Utilidades rápidas: `RANDOMIZE` sutil y `CLEAR ALL`.

---

## Buses de Audio Multi-Out y Mapa MIDI

- **Bus 0 (`Master`):** Estéreo principal (10 voces paneadas -> Master Section).
- **Buses 1–10 (Mono):** `BD1 Out`, `BD2 Out`, `Machine Out`, `Snare Out`, `Clap Out`, `Rimshot Out`, `OH Out`, `CH Out`, `Crash Out`, `Ride Out`.
- **Notas MIDI fijas:** `36` (BD1), `37` (BD2), `38` (Machine), `39` (Snare), `40` (Clap), `41` (Rimshot), `42` (OH), `43` (CH), `44` (Crash), `45` (Ride).

---

## Compilación en macOS

```bash
# 1. Configurar el proyecto (descarga JUCE 9.0.6 y Ableton Link 4.1.1)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 2. Compilar VST3, AU, Standalone y tests
cmake --build build --target MFDM_VST3 MFDM_AU MFDM_Standalone MfdmTests

# 3. Ejecutar suite de tests
ctest --test-dir build --output-on-failure
```

## Ubicación de los Binarios Generados

- **Standalone (`.app`):** `build/MFDM_artefacts/Release/Standalone/MFDM - Drum Machine.app`
- **VST3 (`.vst3`):** `build/MFDM_artefacts/Release/VST3/MFDM - Drum Machine.vst3`
- **Audio Unit (`.component`):** `build/MFDM_artefacts/Release/AU/MFDM - Drum Machine.component`

### Validación del Audio Unit (`auval`)

```bash
cp -R "build/MFDM_artefacts/Release/AU/MFDM - Drum Machine.component" ~/Library/Audio/Plug-Ins/Components/
auval -v aumu MFDM Mfdm
```

## Empaquetado de Release para macOS

```bash
./scripts/package_macos.sh
```

Compila `Standalone`, `VST3` y `AU` en modo `Release` y genera `dist/MFDM-Drum-Machine-macOS-v1.0.0.zip` junto con `INSTALL.txt`.

## Sitio Web (`web/`)

Sitio estático promocional construido con Astro (listo para Vercel o GitHub Pages):

```bash
cd web
pnpm install
pnpm run build
```
