#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"
OUT_DMG="${2:-dist/lekteur-macos-arm64.dmg}"

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
STAGE_DIR="$ROOT_DIR/dist/macos-stage"
APP_BUNDLE="$STAGE_DIR/Lekteur.app"

rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR" "$(dirname "$OUT_DMG")"

cp -R "$BUILD_DIR/lekteur.app" "$APP_BUNDLE"

MACDEPLOYQT="$(command -v macdeployqt || echo "/opt/homebrew/opt/qtbase/bin/macdeployqt")"
if [[ ! -x "$MACDEPLOYQT" ]]; then
    echo "Error: macdeployqt not found." >&2
    exit 1
fi

HOMEBREW_PREFIX="$(brew --prefix 2>/dev/null || echo "/opt/homebrew")"

# Note: do NOT pass -always-overwrite (causes exponential re-deployment across FFmpeg's dylib graph).
QTSVG_LIB="$HOMEBREW_PREFIX/opt/qtsvg/lib"
DEPLOY_ARGS=(
    "-qmldir=$ROOT_DIR/qml"
    "-libpath=$HOMEBREW_PREFIX/lib"
)
if [[ -d "$QTSVG_LIB" ]]; then
    DEPLOY_ARGS+=("-libpath=$QTSVG_LIB")
fi
"$MACDEPLOYQT" "$APP_BUNDLE" "${DEPLOY_ARGS[@]}"

# Ad-hoc sign after Mach-O install-name rewrites (required on Apple Silicon).
codesign --force --deep --sign - "$APP_BUNDLE"

# Sanity-check the standalone bundled executable before creating the DMG.
"$APP_BUNDLE/Contents/MacOS/lekteur" --version

# Locate dmgbuild (pure-Python HFS+ DMG builder with deterministic .DS_Store Icon View
# and no fragile Finder/AppleScript automation — works reliably locally and in CI).
DMGBUILD="${DMGBUILD:-$(command -v dmgbuild || true)}"
if [[ -z "$DMGBUILD" ]]; then
    VENV_DIR="$ROOT_DIR/dist/.dmgbuild-venv"
    if [[ ! -x "$VENV_DIR/bin/dmgbuild" ]]; then
        python3 -m venv "$VENV_DIR"
        "$VENV_DIR/bin/pip" install --quiet --disable-pip-version-check dmgbuild
    fi
    DMGBUILD="$VENV_DIR/bin/dmgbuild"
fi

rm -f "$OUT_DMG"
"$DMGBUILD" \
    -s "$ROOT_DIR/packaging/macos/dmg_settings.py" \
    -D "app=$APP_BUNDLE" \
    -D "icon=$ROOT_DIR/packaging/macos/lekteur.icns" \
    -D "background=$ROOT_DIR/packaging/macos/dmg_background.png" \
    "Lekteur" \
    "$OUT_DMG"

echo "Created $OUT_DMG"
