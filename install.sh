#!/usr/bin/env bash
set -euo pipefail

# =============================================================================
# MFDM - Drum Machine v1.0.0 — One-Line macOS Installer
# Downloads the official macOS release via curl, installs Standalone (.app),
# VST3 (.vst3), and Audio Unit (.component), clears quarantine attributes, and
# applies a fresh ad-hoc signature so it launches cleanly on Apple Silicon & Intel.
# =============================================================================

VERSION="${MFDM_VERSION:-1.0.0}"
RELEASE_URL="https://github.com/mauro-titanio/mfdm-drum-machine/releases/download/v${VERSION}/MFDM-Drum-Machine-macOS-v${VERSION}.zip"

APP_NAME="MFDM - Drum Machine.app"
VST3_NAME="MFDM - Drum Machine.vst3"
AU_NAME="MFDM - Drum Machine.component"

APP_DEST_DIR="/Applications"
VST3_DEST_DIR="${HOME}/Library/Audio/Plug-Ins/VST3"
AU_DEST_DIR="${HOME}/Library/Audio/Plug-Ins/Components"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "Error: MFDM - Drum Machine installer is for macOS only." >&2
    exit 1
fi

TMP_DIR="$(mktemp -d /tmp/mfdm-install-XXXXXX)"
cleanup() {
    rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

ZIP_FILE="${TMP_DIR}/MFDM-Drum-Machine-macOS-v${VERSION}.zip"
EXTRACT_DIR="${TMP_DIR}/extracted"

echo ""
echo "=============================================================="
echo "  MFDM - Drum Machine v${VERSION} — macOS Installer"
echo "=============================================================="
echo ""

echo "[1/5] Downloading MFDM - Drum Machine v${VERSION}..."
curl -fsSL "${RELEASE_URL}" -o "${ZIP_FILE}"

echo "[2/5] Extracting release archive..."
mkdir -p "${EXTRACT_DIR}"
ditto -x -k "${ZIP_FILE}" "${EXTRACT_DIR}"

APP_SRC="$(find "${EXTRACT_DIR}" -maxdepth 3 -type d -name "${APP_NAME}" -print -quit)"
VST3_SRC="$(find "${EXTRACT_DIR}" -maxdepth 3 -type d -name "${VST3_NAME}" -print -quit)"
AU_SRC="$(find "${EXTRACT_DIR}" -maxdepth 3 -type d -name "${AU_NAME}" -print -quit)"

if [[ -z "${APP_SRC}" || -z "${VST3_SRC}" || -z "${AU_SRC}" ]]; then
    echo "Error: Release archive is missing one or more expected bundles." >&2
    exit 1
fi

echo "[3/5] Installing Standalone (.app), VST3, and Audio Unit (.component)..."
mkdir -p "${VST3_DEST_DIR}" "${AU_DEST_DIR}"

# Determine whether /Applications requires sudo
APP_DEST="${APP_DEST_DIR}/${APP_NAME}"
USE_SUDO=false
if [[ ! -w "${APP_DEST_DIR}" ]] || { [[ -e "${APP_DEST}" ]] && [[ ! -w "${APP_DEST}" ]]; }; then
    USE_SUDO=true
fi

run_app_cmd() {
    if [[ "${USE_SUDO}" == true ]]; then
        sudo "$@"
    else
        "$@"
    fi
}

# Stop running standalone instance if active before replacing .app
pkill -x "MFDM - Drum Machine" >/dev/null 2>&1 || true

run_app_cmd rm -rf "${APP_DEST}"
run_app_cmd ditto "${APP_SRC}" "${APP_DEST}"

VST3_DEST="${VST3_DEST_DIR}/${VST3_NAME}"
rm -rf "${VST3_DEST}"
ditto "${VST3_SRC}" "${VST3_DEST}"

AU_DEST="${AU_DEST_DIR}/${AU_NAME}"
rm -rf "${AU_DEST}"
ditto "${AU_SRC}" "${AU_DEST}"

echo "[4/5] Clearing quarantine flags and applying ad-hoc signatures..."
run_app_cmd xattr -cr "${APP_DEST}"
xattr -cr "${VST3_DEST}" "${AU_DEST}"

run_app_cmd codesign --force --deep --sign - "${APP_DEST}" >/dev/null 2>&1
codesign --force --deep --sign - "${VST3_DEST}" >/dev/null 2>&1
codesign --force --deep --sign - "${AU_DEST}" >/dev/null 2>&1

echo "[5/5] Refreshing macOS Audio Unit registry..."
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true

echo ""
echo "=============================================================="
echo "  MFDM - Drum Machine v${VERSION} installed successfully!"
echo "=============================================================="
echo ""
echo "  Standalone : ${APP_DEST}"
echo "  VST3       : ${VST3_DEST}"
echo "  Audio Unit : ${AU_DEST}"
echo ""
echo "  You can now open MFDM - Drum Machine from /Applications"
echo "  or load the VST3 / AU plugin directly in your DAW."
echo ""
