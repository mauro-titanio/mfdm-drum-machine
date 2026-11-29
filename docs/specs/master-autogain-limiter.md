# Especificación Técnica y Plan — Auto-Gain en `MASTER DRIVE` y Safety Limiter Interno

> **Producto:** `MFDM - Drum Machine`
> **Alcance:** Exclusivamente `src/dsp/MasterSection.h`, `src/dsp/MasterSection.cpp` y pruebas en `tests/DspTests.cpp` / `tests/ProcessorTests.cpp`.
> **Invariantes:** Cero controles nuevos en la GUI, cero cambios en el carácter tonal de las 10 voces DSP y 100% *real-time safe* (cero asignaciones dinámicas, cero locks).

---

# PARTE A: ESPECIFICACIÓN TÉCNICA (El Contrato)

## 1. Compensación Automática de Ganancia (Auto-Gain) en `MASTER DRIVE`
### 1.1 Problema actual
En `MasterSection::processStereoSample`, la etapa de distorsión óptica (`driveGain = expMap(drive, 1.0f, 18.0f)`) eleva la energía RMS de la rama *wet* entre `+6 dB` y `+12 dB` respecto a la señal *dry* al subir `MASTER DRIVE`, generando un salto de volumen notable al mover `BLEND` de `0%` a `100%`. Además, la asimetría óptica (`+ 0.14 * d^2`) genera componente DC en la rama *wet* antes de la mezcla.

### 1.2 Solución DSP (Rama Wet exclusivamente)
Aplicada **después** del waveshaper óptico 4x oversampled y **antes** de la mezcla `BLEND`:
1. **DC Blocker dedicado en rama wet** (`wetDcL`, `wetDcR`, HPF 1-polo `18 Hz`) para eliminar el desplazamiento DC asimétrico antes de medir RMS y mezclar con *dry*.
2. **Curva inversa analítica instantánea (`staticComp`):**
   - `staticComp = 1.0f / std::pow(driveGain, 0.44f)` (vale `1.0` a `drive = 0%` y atenúa progresivamente al subir `drive`, evitando saltos en el primer transitorio).
   - Compensación de ganancia nominal del waveshaper (`1.0f / 0.92f` normalizado en el punto de reposo para que a `drive = 0%` la rama wet tenga exactamente `0.0 dB` de diferencia frente a dry).
3. **Emparejamiento RMS adaptativo suave (`rmsTrim`):**
   - Medidores de potencia RMS estéreo pre-drive (`dryRmsSq`) y post-shaper compensado (`wetRmsSq`) con constante de tiempo `~65 ms` (sin bombeo sobre transitorios).
   - Cuando el nivel de entrada supera `-54 dBFS`, calcula `targetTrim = clampf(std::sqrt((dryRmsSq + 1e-6f) / (wetRmsSq + 1e-6f)), 0.22f, 1.45f)` y lo suaviza con un filtro de primer orden (`~85 ms`) -> `wetTrimGain`.
   - Señal wet final: `wetL = wetDcL * staticComp * wetTrimGain`, `wetR = wetDcR * staticComp * wetTrimGain`.
4. **Crossfade `BLEND` estable sin caídas ni picos en 50%:**
   - Mezcla lineal coherente en fase sobre señales RMS-emparejadas (`postDrive = dry * (1 - blend) + wet * blend`), garantizando estabilidad RMS dentro de **`±1.5 dB`** al barrer `MASTER DRIVE` de `0%` a `100%` y `BLEND` en `0%`, `50%` y `100%`.

## 2. Safety Limiter Interno Oculto (`-0.5 dBFS`)
### 2.1 Ubicación y Arquitectura
Etapa final de protección estéreo-enlazada tras `Master Volume` y `DcBlocker` (sin controles visibles en UI y cero asignaciones):
- **Techo (*ceiling*):** `kCeiling = 0.94406088f` (`-0.5 dBFS`).
- **Detector estéreo enlazado:** `peak = std::max(std::abs(l), std::abs(r))`.
- **Envolvente de reducción de ganancia (`limGain`):**
  - `desiredGain = (peak > kCeiling) ? (kCeiling / peak) : 1.0f`.
  - Ataque ultrarrápido (`0.15 ms`) cuando `desiredGain < limGain`.
  - Release musical (`65 ms`) cuando `desiredGain > limGain` para evitar bombeo artificial.
- **Protección de picos instantáneos (soft-knee shoulder):**
  - Lineal 100% transparente por debajo de `-1.5 dBFS` (`0.8414f`).
  - Curva asintótica suave tipo `tanh` únicamente entre `0.8414f` y `0.94406f` (`-0.5 dBFS`), garantizando `|left| <= 0.9441f` y `|right| <= 0.9441f` incluso con `+40 dB` de Compressor Gain y `100%` Master Drive.

## 3. Criterios de Aceptación Verificables
1. Tests unitarios en `Master` verificando:
   - Barrido de `MASTER DRIVE` (`0%`, `25%`, `50%`, `75%`, `100%`) con `BLEND = 100%` y `BLEND = 50%` mantiene el RMS dentro de **`±1.5 dB`** respecto a `BLEND = 0%` (dry).
   - Estrés extremo (`compGain = +40 dB`, `drive = 100%`, `volume = 100%`) garantiza `|sample| <= 0.945f` (`-0.5 dBFS`), sin NaN ni clipping digital.
   - Simulación real con patrón `01 - Industrial Drive` / `11 - Acid House` en `ProcessorIntegration` verificando coherencia de nivel entre `BLEND = 0%` y `BLEND = 100%`.
2. Compilación limpia (0 errores, 0 warnings) de `MFDM_Standalone`, `MFDM_VST3`, `MFDM_AU` y `MfdmTests`.
3. Validación `ctest --test-dir build --output-on-failure` (100% en verde) y `auval -v aumu MFDM Mfdm` aprobada.

---

# PARTE B: PLAN DE IMPLEMENTACIÓN Y CHECKLIST ATÓMICO

- [x] **1.1 Implementar Auto-Gain (DC block wet + curva inversa + emparejamiento RMS suave) y Safety Limiter `-0.5 dBFS` en `MasterSection`**
  - **Archivos:** `src/dsp/MasterSection.h`, `src/dsp/MasterSection.cpp`
  - **Validación:** `cmake --build build --target MfdmTests && ctest --test-dir build --output-on-failure -R Master`
  - **Criterio:** Compilación limpia sin warnings y salidas finitas con techo `-0.5 dBFS`.
- [x] **1.2 Añadir tests cuantitativos de estabilidad RMS (±1.5 dB en `DRIVE` 0–100% y `BLEND` 0/50/100%) y techo `-0.5 dBFS` con patrones reales**
  - **Archivos:** `tests/DspTests.cpp`, `tests/ProcessorTests.cpp`
  - **Validación:** `cmake --build build --target MfdmTests && ctest --test-dir build --output-on-failure`
  - **Criterio:** Todos los tests pasan confirmando estabilidad RMS ±1.5 dB y ausencia de clipping digital.
- [x] **1.3 Compilar los 3 targets (`Standalone`, `VST3`, `AU`), validar `auval -v aumu MFDM Mfdm` y relanzar la app Standalone**
  - **Archivos:** Artefactos generados en `build/MFDM_artefacts/Release/`
  - **Validación:** `cmake --build build --target MFDM_VST3 MFDM_AU MFDM_Standalone && auval -v aumu MFDM Mfdm`
  - **Criterio:** Los 3 formatos compilan sin errores y `auval` pasa completamente.
