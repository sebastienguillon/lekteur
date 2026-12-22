#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"
OUT_APPIMAGE="${2:-dist/lekteur-linux-x86_64.AppImage}"

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
APPDIR="$ROOT_DIR/dist/AppDir"
TOOLS_DIR="$ROOT_DIR/dist/tools"

rm -rf "$APPDIR"
mkdir -p "$APPDIR" "$TOOLS_DIR" "$(dirname "$OUT_APPIMAGE")"

cmake --install "$BUILD_DIR" --prefix "$APPDIR/usr"

LINUXDEPLOY="$TOOLS_DIR/linuxdeploy-x86_64.AppImage"
LINUXDEPLOY_QT="$TOOLS_DIR/linuxdeploy-plugin-qt-x86_64.AppImage"

if [[ ! -x "$LINUXDEPLOY" ]]; then
    curl -fsSL -o "$LINUXDEPLOY" \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
    chmod +x "$LINUXDEPLOY"
fi

if [[ ! -x "$LINUXDEPLOY_QT" ]]; then
    curl -fsSL -o "$LINUXDEPLOY_QT" \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
    chmod +x "$LINUXDEPLOY_QT"
fi

export APPIMAGE_EXTRACT_AND_RUN=1
export QML_SOURCES_PATHS="$ROOT_DIR/qml"
if [[ -z "${QMAKE:-}" ]]; then
    QMAKE="$(command -v qmake6 || command -v qmake || echo /usr/lib/qt6/bin/qmake)"
fi
export QMAKE
export OUTPUT="$OUT_APPIMAGE"

# Bundle Qt, QML, libmpv, and shared libraries into a portable AppImage.
"$LINUXDEPLOY" \
    --appdir "$APPDIR" \
    --desktop-file "$APPDIR/usr/share/applications/lekteur.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/scalable/apps/lekteur.svg" \
    --plugin qt \
    --output appimage

chmod +x "$OUT_APPIMAGE"
echo "Created $OUT_APPIMAGE"
