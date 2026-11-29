# Especificación Técnica y Plan — Correcciones de Secuenciador, Velocity, RESET y Preset `00 - Init`

> **Producto:** `MFDM - Drum Machine`
> **Invariante:** Cero cambios en el motor DSP de síntesis de las 10 voces ni en `MasterSection` ni en la paleta visual industrial oscura + ámbar.

---

# PARTE A: ESPECIFICACIÓN TÉCNICA

## 1. Visibilidad de Labels en Controles de Pista
- **Problema detectado:** `LookAndFeel_V4::drawButtonText` introduce indentaciones horizontales amplias que truncan `"M"` y `"CLR"` a `"..."` en botones compactos.
- **Solución:**
  - Sobrescribir `VoltLookAndFeel::drawButtonText` eliminando padding horizontal excesivo (margen fijo `2 px`) con `drawFittedText` centrado y fuente nítida sin elipsis.
  - Ajustar la columna izquierda de pista (`kLeftControlsWidth = 252 px`):
    - Nombre de pista (`74 px`)
    - Botón `M` (`26 px`)
    - Botón `S` (`26 px`)
    - Control `STEPS` `- [N] +` (`78 px`)
    - Botón `X` de limpieza por pista (`26 px`)

## 2. Corrección del Control `STEPS` (`1`–`32`)
- **Bug detectado:** `DraggableValuePill::mouseDown` salía al pulsar `-`/`+` sin proteger `mouseDrag`, permitiendo que cualquier micro-movimiento arrastrase desde un `dragStartValue` obsoleto.
- **Solución:**
  - Estado explícito `bool isDraggingNumber = false` + zonas clicables claras `-` (`0..22 px`), centro arrastrable (`22..W-22 px`) y `+` (`W-22..W px`).
  - Clic en `-`/`+` modifica exactamente `±1` con clamp estricto `[1, 32]`; arrastre vertical y rueda ajustan con suavidad y clamp `[1, 32]`.
  - `GridSequencerState::setTrackLength` actualiza atómicamente `trackLengths[t]` y envuelve de inmediato `playheadSteps[t]` si quedase `>= newLength`.

## 3. Botón `RESET` Lock-Free para Polirritmias
- Botón `RESET` visible junto a `PLAY / STOP` en la barra superior persistente (`TopBarComponent`).
- Al pulsarlo llama a `sequencerState.requestReset()`:
  - En `GridSequencerEngine::processBlock`, captura `stepPhaseOrigin = rawStepPos` para que `effectiveStepPos = rawStepPos - stepPhaseOrigin` pase a `0.0` en la muestra `0` del bloque actual.
  - Reinicia las **10 pistas al paso 1 simultáneamente** sin detener la reproducción (funciona en Reloj Interno, Ableton Link y Host Sync DAW).

## 4. `VELOCITY` por Paso y 5 Modos Funcionales (`TRIG`, `VEL`, `ACCENT`, `PROB`, `RATCHET`)
- `GridStep` añade `float velocity` (`0.01f..1.0f`, default `0.80f`) empaquetado como entero `1..100` en 7 bits dentro del mismo `std::atomic<uint32_t>` (20 bits totales, 100% lock-free).
- En `GridSequencerEngine::processBlock`:
  - `accent == false`: `vel = clamp(step.velocity, 0.01f, 1.0f) * 0.85f`, `accented = false`.
  - `accent == true`: `vel = min(1.0f, clamp(step.velocity, 0.01f, 1.0f) * 1.25f)`, `accented = true`.
- Persistencia JSON (Presets y `getStateInformation`/`setStateInformation`): tupla de 5 valores `[stepIdx, accent, probability, ratchet, velocity]` con retrocompatibilidad para tuplas de 4 valores (default `0.8`).
- Los 5 botones de modo (`TRIG`, `VEL`, `ACCENT`, `PROB`, `RATCHET`) controlan tanto interacción del ratón como visualización en las celdas y el texto de ayuda contextual de la barra.

## 5. Preset de Fábrica `00 - Init`
- `PresetManager::ensureFactoryPresetsExist()` garantiza siempre la creación de `00 - Init.json` si no existe (sin sobrescribir presets existentes del usuario).
- `00 - Init`: 10 pistas vacías, `16` steps en todas las pistas, `120 BPM`, `0% Swing`, sin mutes/solos y todos los parámetros de síntesis y Master restablecidos exactamente a sus valores neutros por defecto.
- `PresetManager::deserializeFullStateFromJson` restablece cada parámetro APVTS a su valor por defecto antes de aplicar los valores del preset JSON para garantizar restauración determinista completa.

---

# PARTE B: CHECKLIST ATÓMICO

- [x] **1.1 Añadir `velocity` atómica a `GridSequencerData.h` y `GridSequencerEngine.cpp` + `RESET` lock-free sin detener reproducción**
- [x] **1.2 Actualizar `PresetManager.h/.cpp` (serialización `velocity`, reset a defaults al cargar, preset de fábrica `00 - Init`)**
- [x] **1.3 Corregir `VoltLookAndFeel::drawButtonText`, arreglar `DraggableValuePill` (`- [N] +`) y añadir `RESET` en `TopBarComponent`**
- [x] **1.4 Implementar los 5 modos funcionales (`TRIG`, `VEL`, `ACCENT`, `PROB`, `RATCHET`), columna de pista nítida (`M`, `S`, `- [N] +`, `X`) y ayuda contextual en `DrumGridPanel`**
- [x] **1.5 Ampliar tests (`velocity`, `RESET` polirrítmico en vivo, wrap de `STEPS`, `00 - Init`), compilar los 3 targets (`Standalone`, `VST3`, `AU`) y validar `ctest` + `auval` + app Standalone**

## Fase 2: Pulido Visual Completo (Vista `SYNTH` y Barra Superior)
- [x] **2.1 Proximidad Label ↔ Knob (`4–5 px`), aumento `+18%` de diámetro, contraste `#CFD4DC` + tracking, ticks radiales nítidos y lectura formateada en vivo (`Hz`, `ms`, `dB`, `%`) en `VoltKnob` y `VoltLookAndFeel`**
- [x] **2.2 Rediseño de `VoltToggleSwitch` como selector segmentado vertical compacto iluminado en ámbar sin colisiones con la fila 4**
- [x] **2.3 Medidor GR compacto de 5 segmentos en `MASTER`, alternancia sutil de fondos (`#181A1F` / `#1D2026`) entre módulos en `VoicePanels`, y alineación/márgenes de `MASTER VOL`, `BPM`, `SWING` y transporte en `TopBarComponent`**

## Fase 3: 10 Nuevos Presets de Fábrica de Beats Famosos (`04`–`13`)
- [x] **3.1 Implementar los 10 presets famosos (`04 - Blue Monday` a `13 - Berlin Dub`, 14 presets totales) en `PresetManager::ensureFactoryPresetsExist()` creando automáticamente los faltantes sin sobrescribir cambios del usuario, verificar tests + build 3 targets + `auval` + app Standalone**
