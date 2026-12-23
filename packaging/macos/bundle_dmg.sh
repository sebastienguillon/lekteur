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
"$MACDEPLOYQT" "$APP_BUNDLE" \
    -qmldir="$ROOT_DIR/qml" \
    -libpath="$HOMEBREW_PREFIX/lib"

# Ad-hoc sign after Mach-O install-name rewrites (required on Apple Silicon).
codesign --force --deep --sign - "$APP_BUNDLE"

# Sanity-check the standalone bundled executable before creating the DMG.
"$APP_BUNDLE/Contents/MacOS/lekteur" --version

ln -s /Applications "$STAGE_DIR/Applications"

rm -f "$OUT_DMG"
hdiutil create \
    -volname "Lekteur" \
    -srcfolder "$STAGE_DIR" \
    -ov \
    -format UDZO \
    "$OUT_DMG"

echo "Created $OUT_DMG"
