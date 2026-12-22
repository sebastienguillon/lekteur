# Lekteur

Fast, stable, cross-platform (macOS, Linux, Windows) playback-only media player built with **C++20**, **Qt 6 (Qt Quick / QML)**, and **`libmpv`** (FFmpeg under the hood).

## Architecture

- **`src/PlayerEngine.{h,cpp}`** — Owns the `mpv_handle`, observes playback/media/track/chapter/playlist properties asynchronously, manages per-file resume & display sleep inhibition, and exposes Qt properties & commands to QML.
- **`src/VideoSurface.{h,cpp}`** — Isolated graphics-API boundary (~175 lines) rendering `libmpv` frames into Qt Quick via `QQuickFramebufferObject` + OpenGL Render API. Designed to be swapped to `QQuickRhiItem` (Vulkan/Metal/D3D11) when `libmpv`'s non-GL render API lands for native HDR without touching the rest of the app.
- **`src/PlaylistModel.{h,cpp}`** — Virtualized `QAbstractListModel` with real-time search/filtering synced with `libmpv`'s native playlist.
- **`src/MediaScanner.{h,cpp}`** — Recursive natural-sorted folder scanning plus `.m3u`/`.m3u8` playlist loading and atomic saving.
- **`src/AppSettings.{h,cpp}`** — Persists volume, mute, loop mode, ReplayGain, window geometry (with off-screen clamping), and LRU per-file resume positions via atomic writes.
- **`src/SleepInhibitor.{h,cpp}`** — Prevents display sleep during active video playback (macOS IOKit, Windows `SetThreadExecutionState`, Linux D-Bus `ScreenSaver`), releasing automatically on pause, stop, or audio-only playback.
- **`src/SingleInstance.{h,cpp}`** — Single-instance local-socket IPC (routes secondary launches to the running window unless `--new-window` is passed; `--append` queues files).
- **`src/MediaSession.{h,cpp}` / `src/MediaSessionMac.mm`** — System media keys & Now Playing integration (macOS `MediaPlayer.framework`, Linux MPRIS2 D-Bus).
- **`tests/test_lekteur.cpp`** — Automated Qt Test / CTest suite covering folder/M3U scanning, playlist filtering, settings/resume persistence, single-instance IPC, and engine lifecycle.
- **`qml/`** — Declarative UI with three adaptive modes:
  - **Windowed Video:** Video viewport + translucent OSD (volume/seek/status/media info) + docked VLC-style control bar (with chapter ticks, hover timestamp/chapter preview, track/subtitle/speed popups, codec/hwdec badge) + collapsible/detachable playlist.
  - **Fullscreen Video:** Edge-to-edge video + auto-hiding dark translucent bottom control bar + translucent OSD + slide-over playlist drawer.
  - **Audio Mode:** Auto-detected for audio-only tracks with embedded cover art, format/sample-rate badge, ReplayGain toggle, and a compact mini-player mode.

## Building

### macOS (Homebrew)
```bash
brew install cmake ninja pkgconf qtbase qtdeclarative qtshadertools qtsvg mpv
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/lekteur.app/Contents/MacOS/lekteur [file1 file2 ...]
```

### Linux (Debian / Ubuntu)
```bash
sudo apt install cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qt-labs-platform libmpv-dev libdbus-1-dev
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/lekteur [file1 file2 ...]
```

### Sanitizer Build (ASan + UBSan)
```bash
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DLEKTEUR_ENABLE_SANITIZERS=ON
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

### Windows (vcpkg + Qt 6)
```powershell
vcpkg install mpv
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.x/msvc2022_64" -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build
.\build\lekteur.exe
```

## Shortcuts

| Key | Action |
|---|---|
| `Space` | Play / Pause |
| `F` / Double-click | Toggle Fullscreen (`Esc` exits) |
| `Left` / `Right` | Seek -5s / +5s (`Shift` for ±30s) |
| `Up` / `Down` / Scroll | Volume ±5% (shows translucent OSD) |
| `M` | Mute / Unmute |
| `Shift+M` | Toggle compact Audio Mini-Player |
| `G` | Cycle ReplayGain (Off / Track / Album) |
| `I` | Show Media Info OSD (codec, resolution, hwdec, audio format) |
| `[` / `]` / `Backspace` | Slower / Faster / Reset playback speed |
| `R` | Cycle loop mode (Off / Track / Playlist) |
| `S` | Toggle shuffle |
| `A` / `V` | Cycle audio / subtitle tracks |
| `PgUp` / `PgDown` | Previous / Next chapter |
| `L` | Toggle Playlist (docked sidebar or pop-out window) |
| `N` / `P` | Next / Previous track |
| `O` / `Cmd+O` | Open files or playlists (`Shift+O` to open a folder) |

## Versioning

Lekteur uses Calendar Versioning (`YYYY.M.MICRO`, no leading zero on the month), with optional pre-release suffixes (e.g. `2026.12.0-alpha`, `2026.12.1`, `2027.1.0`). See [docs/versioning.md](docs/versioning.md) for the full policy and cross-platform packaging rules.

## License

Licensed under the [GNU General Public License v3.0](LICENSE) (`GPL-3.0-or-later`), compatible with Qt 6, `libmpv`, and FFmpeg.
