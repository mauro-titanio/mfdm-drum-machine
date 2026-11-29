# Especificación Técnica y Plan de Refactorización — MFDM - Drum Machine

> **Producto:** `MFDM - Drum Machine` (código de producto `MFDM`, manufacturer `Mfdm`, bundle `com.mfdm.drummachine`)
> **Plataforma:** macOS (C++20, JUCE 9.0.6, Ableton Link 4.1.1, CMake) — formatos **VST3**, **AU (`.component`)** y **Standalone (`.app`)**.
> **Invariante Crítica:** El motor DSP de síntesis de las 10 voces (`BassDrum1Voice`, `BassDrum2Voice`, `MachineVoice`, `SnareVoice`, `ClapVoice`, `RimshotVoice`, `HiHatsVoice`, `CymbalsVoice`, `CymbalSampleBank`) y `MasterSection` permanece **100% intacto**.

---

# PARTE A: ESPECIFICACIÓN TÉCNICA (El Contrato)

## 1. Rebranding, Estética e Icono Nativo macOS
- **Identidad:** `MFDM - Drum Machine` (`MFDM` como código de producto de 4 caracteres y prefijo de artefactos).
- **Paleta y estilo conservados:** Chasis carbón industrial (`#14161A`), paneles (`#1B1E24`), bordes (`#2D333E`), acentos ámbar/amarillo (`#F2B705`, brillo `#FFE047`), Link cyan (`#38BDF8`), Host green (`#22C55E`), knobs con marcas radiales y switches metálicos vectoriales intactos.
- **Icono nativo macOS:**
  - Generado vectorialmente en `assets/icon_1024.png` y compilado en `assets/MFDM.icns` (vía `iconutil` con todos los tamaños estándar `16x16` hasta `512x512@2x` = `1024x1024`).
  - Integrado en `CMakeLists.txt` mediante `ICON_BIG` / `ICON_SMALL` (y verificación en `Info.plist` + `Contents/Resources/Icon.icns`) para que el `.app` muestre el icono en Dock y Finder.

## 2. Arquitectura de Datos del Nuevo Secuenciador (Lock-Free Atomic State)
Se elimina por completo el secuenciador X0X heredado (Song Mode, bancos 16×16, combos SHIFT, menú CONFIG, `ControlBarPanel`, `StepRowPanel`).

### 2.1 Representación Atómica por Paso y Pista (`src/sequencer/GridSequencerData.h`)
```cpp
static constexpr int kGridMaxSteps = 32;

struct GridStep
{
    bool    active      = false;
    bool    accent      = false;
    uint8_t probability = 100; // 10..100 (%)
    uint8_t ratchet     = 1;   // 1..8 (1x..8x)

    uint32_t pack() const noexcept;
    static GridStep unpack(uint32_t packed) noexcept;
};
```
- `GridSequencerState` (compartido lock-free entre UI y Audio):
  - `std::array<std::array<std::atomic<uint32_t>, 32>, 10> steps`
  - `std::array<std::atomic<int>, 10> trackLengths` (`1..32`, soporta cualquier valor impar `5, 7, 11, 13`, etc.)
  - `std::atomic<uint16_t> muteMask{ 0 }`, `std::atomic<uint16_t> soloMask{ 0 }`
  - `std::atomic<uint16_t> pendingManualTriggers{ 0 }` (audición instantánea al pulsar nombre de pista)
  - `std::array<std::atomic<int>, 10> playheadStep` (`-1` detenido, `0..length-1` en reproducción)
  - `std::atomic<bool> resetPlayheadRequested{ false }`
- **Cero locks, cero asignaciones, cero colas con desbordamiento** en `processBlock`.

### 2.2 Motor *Sample-Accurate* en `processBlock` (`src/sequencer/GridSequencerEngine.h/.cpp`)
- Avanza en coordenadas continuas de paso semicorchea (`stepPos = ppq * 4.0`) dentro de `processBlock`.
- Soporta valores arbitrarios (incluyendo negativos/grandes de Ableton Link) usando módulo euclídeo positivo: `stepIdx = ((n % len) + len) % len`.
- **Swing global (`0%..75%`):** desplaza pasos impares `(n & 1) != 0` hasta `+0.375` pasos con precisión de muestra.
- **Probabilidad (`10%..100%`):** evaluación determinista/PRNG RT-safe (xorshift32) una vez por instancia lógica de paso `n` (compartida por todos los ratchets del mismo paso).
- **Ratchet (`1x..8x`):** dispara `R` triggers equidistantes dentro de la duración efectiva del paso, cada uno con su `sampleOffset` exacto en `[0, numSamples)`.
- **Accent:** escala la velocidad/acento del trigger (`accent = true` -> `vel = 1.0f, accented = true`; normal -> `vel = 0.72f, accented = false`).
- **Corrección crítica de Ableton Link / Standalone:**
  - En Standalone con Link OFF: pulsar `PLAY` arranca inmediatamente en `ppq = 0.0` y avanza en cada `processBlock`.
  - En Standalone con Link ON: cuando `numPeers == 0`, `forceBeatAtTime(0.0, now, 4.0)` arranca al instante en beat 0; cuando hay peers conectados, se alinea al *quantum* 4.0 y propaga BPM y Start/Stop.
  - En VST3/AU con `HOST SYNC` ON: sigue `AudioPlayHead` (`bpm`, `ppqPosition`, `isPlaying`) con detección exacta de saltos/loops. Con `HOST SYNC` OFF (`INT`): sigue transporte interno.

## 3. Sistema de Presets Completo (`src/presets/PresetManager.h/.cpp`)
- Directorio: `~/Library/Application Support/MFDM - Drum Machine/Presets/` (archivos `*.json`).
- **Estado completo guardado en cada preset:**
  1. Todos los parámetros del APVTS (síntesis de las 10 voces + Master + `bpm` + `swing`).
  2. Estado completo del secuenciador: 10 pistas × 32 pasos (`active`, `accent`, `probability`, `ratchet`), `length` (`1..32`) por pista, `muteMask`, `soloMask`.
- `getStateInformation` / `setStateInformation` persisten exactamente el mismo bundle completo en proyectos DAW.
- **3 Presets de fábrica iniciales** generados automáticamente si la carpeta `Presets/` está vacía:
  1. `01 - Industrial Drive` (patrón 4/4 potente con ratchets de hi-hat y clap con probabilidad)
  2. `02 - Polyrhythm 7-13` (polirritmia real: BD1=16, Machine=7, Rimshot=13, OH=5, CH=11, Ride=9)
  3. `03 - Broken Electro` (ritmo sincopado con swing, snare larga resonante y FM Machine)

## 4. Arquitectura UI en 2 Páginas + Barra Persistente
- **Ventana limpia:** `1360 × 740` (redimensionable con relación de aspecto, min `1080 × 590`).
- **Barra superior persistente (`src/ui/TopBarComponent.h/.cpp`, ~60 px):**
  - Marca `MFDM - Drum Machine` + emblema geométrico.
  - Pestañas **`[ SYNTH ]`** y **`[ SEQUENCER ]`**.
  - Transporte global: `PLAY / STOP`, `BPM` arrastrable (`30–300`), `SWING` arrastrable (`0–75%`), `MASTER VOL`.
  - Sincronización: `LINK` + peers (Standalone) o `HOST SYNC / INT` (VST3/AU).
  - Gestor de Presets: ComboBox + `SAVE`, `SAVE AS`, `DELETE`.
- **Página 1 (`SYNTH`):** `VoicePanels` intacto (9 módulos verticales: BD1, BD2, Machine, Snare, Clap, Rimshot, HiHats, Cymbals, Master).
- **Página 2 (`SEQUENCER` — `src/ui/DrumGridPanel.h/.cpp`):**
  - Sub-barra de utilidades: modos de edición (`TRIG`, `ACCENT`, `PROB`, `RATCHET`), `CLEAR ALL`, `RANDOMIZE`, leyenda rápida.
  - 10 filas simultáneas: columna izquierda (`Track Name` clicable para preescucha, `M`, `S`, `STEPS 1–32` arrastrable/+/-, `CLR`) + rejilla derecha de 32 celdas con playhead independiente por fila, barra de probabilidad vertical, badge de ratchet `2x..8x`, color Accent brillante vs Ámbar normal y atenuación de pasos `>= STEPS`.

---

# PARTE B: PLAN DE IMPLEMENTACIÓN Y CHECKLIST ATÓMICO

- [x] **1.1 Generar icono nativo macOS (`assets/icon_1024.png` y `assets/MFDM.icns`) y actualizar `CMakeLists.txt` con branding `MFDM - Drum Machine` (`MFDM`)**
- [x] **2.1 Implementar nuevo secuenciador lock-free (`GridSequencerData.h`, `GridSequencerEngine.h/.cpp`) y eliminar archivos del secuenciador X0X antiguo**
- [x] **2.2 Reforzar `ClockEngine` y `LinkBridge` (arranque instantáneo en Standalone + Host Sync VST3/AU + Swing global en APVTS)**
- [x] **3.1 Implementar `PresetManager` completo (JSON APVTS + GridSequencer + 3 presets de fábrica) e integrar en `PluginProcessor`**
- [x] **4.1 Implementar nueva UI de 2 páginas (`TopBarComponent`, `DrumGridPanel`, `PluginEditor` con tabs `[SYNTH]` / `[SEQUENCER]`) conservando `VoicePanels` intacto**
- [x] **5.1 Actualizar suite de tests (`SequencerTests`, `SyncTests`, `ProcessorTests`, `PresetTests`) y `README.md`**
- [x] **5.2 Compilar `Standalone`, `VST3` y `AU`, ejecutar `ctest`, validar `auval -v aumu MFDM Mfdm`, verificar icono `.icns` y smoke-test de la app**
