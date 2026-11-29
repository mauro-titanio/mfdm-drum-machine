#!/usr/bin/env bash
set -euo pipefail

# =============================================================================
# MFDM - Drum Machine — macOS Release Packaging Script (v1.0.0)
# Compiles Standalone (.app), VST3 (.vst3), and Audio Unit (.component) in
# Release mode and creates dist/MFDM-Drum-Machine-macOS-v1.0.0.zip.
# =============================================================================

export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

VERSION="${VERSION:-1.0.0}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
DIST_DIR="${ROOT_DIR}/dist"
STAGE_NAME="MFDM-Drum-Machine-macOS-v${VERSION}"
STAGE_DIR="${DIST_DIR}/${STAGE_NAME}"
ZIP_PATH="${DIST_DIR}/${STAGE_NAME}.zip"
ARTEFACTS_DIR="${BUILD_DIR}/MFDM_artefacts/Release"

APP_SRC="${ARTEFACTS_DIR}/Standalone/MFDM - Drum Machine.app"
VST3_SRC="${ARTEFACTS_DIR}/VST3/MFDM - Drum Machine.vst3"
AU_SRC="${ARTEFACTS_DIR}/AU/MFDM - Drum Machine.component"

echo "==> Configuring CMake (Release)..."
if [ ! -f "${BUILD_DIR}/CMakeCache.txt" ]; then
    if command -v ninja >/dev/null 2>&1; then
        cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja -DCMAKE_BUILD_TYPE=Release
    else
        cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
    fi
fi

echo "==> Building MFDM - Drum Machine (Standalone, VST3, AU) [Release]..."
cmake --build "${BUILD_DIR}" --config Release --target MFDM_Standalone MFDM_VST3 MFDM_AU

for bundle in "${APP_SRC}" "${VST3_SRC}" "${AU_SRC}"; do
    if [ ! -d "${bundle}" ]; then
        echo "ERROR: Expected bundle not found: ${bundle}" >&2
        exit 1
    fi
done

echo "==> Staging distribution folder..."
rm -rf "${STAGE_DIR}" "${ZIP_PATH}"
mkdir -p "${STAGE_DIR}"

cp -R "${APP_SRC}"  "${STAGE_DIR}/"
cp -R "${VST3_SRC}" "${STAGE_DIR}/"
cp -R "${AU_SRC}"   "${STAGE_DIR}/"

cat <<EOF > "${STAGE_DIR}/INSTALL.txt"
MFDM - Drum Machine v${VERSION} (macOS)
======================================================================

Included Formats:
  - MFDM - Drum Machine.app        (Standalone App + Ableton Link)
  - MFDM - Drum Machine.vst3       (VST3 Plugin — Multi-Out 1+10)
  - MFDM - Drum Machine.component  (Audio Unit / AU Plugin — Multi-Out 1+10)

----------------------------------------------------------------------
1. INSTALLATION PATHS
----------------------------------------------------------------------

Copy each bundle to its corresponding macOS directory:

  Standalone (.app):
    /Applications/

  VST3 (.vst3):
    ~/Library/Audio/Plug-Ins/VST3/

  Audio Unit (.component):
    ~/Library/Audio/Plug-Ins/Components/

Quick copy from Terminal (run inside this extracted folder):

  cp -R "MFDM - Drum Machine.app" "/Applications/"
  mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
  cp -R "MFDM - Drum Machine.vst3" ~/Library/Audio/Plug-Ins/VST3/
  cp -R "MFDM - Drum Machine.component" ~/Library/Audio/Plug-Ins/Components/

----------------------------------------------------------------------
2. MACOS GATEKEEPER PERMISSIONS (REQUIRED FOR UNSIGNED BUILDS)
----------------------------------------------------------------------

If macOS reports that the app or plugin "is damaged" or "cannot be
opened because the developer cannot be verified", clear the quarantine
attribute with:

  xattr -cr "/Applications/MFDM - Drum Machine.app" \\
    "\$HOME/Library/Audio/Plug-Ins/VST3/MFDM - Drum Machine.vst3" \\
    "\$HOME/Library/Audio/Plug-Ins/Components/MFDM - Drum Machine.component"

After installing the Audio Unit, restart your DAW (or log out/in) so
macOS registers the updated AU component.

----------------------------------------------------------------------
3. USER PRESETS & CUSTOM CYMBAL WAV SAMPLES
----------------------------------------------------------------------

  Factory & User Presets (JSON):
    ~/Library/Application Support/MFDM - Drum Machine/Presets/

  Custom Cymbal Samples (48 kHz, 16-bit mono WAV):
    ~/Library/Application Support/MFDM - Drum Machine/Samples/CRASH/
    ~/Library/Application Support/MFDM - Drum Machine/Samples/RIDE/
EOF

echo "==> Creating archive: ${ZIP_PATH}"
ditto -c -k --sequesterRsrc --keepParent "${STAGE_DIR}" "${ZIP_PATH}"
rm -rf "${STAGE_DIR}"

ZIP_SIZE="$(du -sh "${ZIP_PATH}" | awk '{print $1}')"
echo "==> Done! Created ${ZIP_PATH} (${ZIP_SIZE})"
