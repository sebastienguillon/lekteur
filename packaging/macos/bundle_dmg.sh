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

"$MACDEPLOYQT" "$APP_BUNDLE" -qmldir="$ROOT_DIR/qml" -always-overwrite

if command -v dylibbundler >/dev/null 2>&1; then
    dylibbundler -od -b \
        -x "$APP_BUNDLE/Contents/MacOS/lekteur" \
        -d "$APP_BUNDLE/Contents/Frameworks" \
        -p "@executable_path/../Frameworks/"
else
    echo "Error: dylibbundler not found. Install with: brew install dylibbundler" >&2
    exit 1
fi

# Ad-hoc sign after Mach-O install-name rewrites (required on Apple Silicon).
codesign --force --deep --sign - "$APP_BUNDLE"

ln -s /Applications "$STAGE_DIR/Applications"

rm -f "$OUT_DMG"
hdiutil create \
    -volname "Lekteur" \
    -srcfolder "$STAGE_DIR" \
    -ov \
    -format UDZO \
    "$OUT_DMG"

echo "Created $OUT_DMG"
