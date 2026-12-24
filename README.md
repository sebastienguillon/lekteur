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
- **`src/MediaSession.{h,cpp}` / `src/MediaSessionMac.mm`** — System media keys & Now Playing integration (macOS `MediaPlayer.framework`, Linux MPRIS2 D-Bus, Windows `WM_APPCOMMAND` media keys).
- **`tests/test_lekteur.cpp`** — Automated Qt Test / CTest suite covering folder/M3U scanning, playlist filtering, settings/resume persistence, single-instance IPC, and engine lifecycle.
- **`qml/`** — Declarative UI with three adaptive modes:
  - **Windowed Video:** Video viewport + translucent OSD (volume/seek/status/media info) + docked VLC-style control bar (with chapter ticks, hover timestamp/chapter preview, track/subtitle/speed popups, codec/hwdec badge) + collapsible/detachable playlist.
  - **Fullscreen Video:** Edge-to-edge video + auto-hiding dark translucent bottom control bar + translucent OSD + slide-over playlist drawer.
  - **Audio Mode:** Auto-detected for audio-only tracks with embedded cover art, format/sample-rate badge, ReplayGain toggle, and a compact mini-player mode.

## Building & Running

Lekteur uses **CMake + Ninja**. After the initial setup, you only need to re-run `cmake --build build` when source files change — Ninja recompiles only modified files (typically 1–2 seconds). You do **not** need to re-run `cmake -B build -G Ninja` unless you delete `build/` or change CMake options.

### macOS (Homebrew)
```bash
# 1. One-time dependency install
brew install cmake ninja pkgconf qtbase qtdeclarative qtshadertools qtsvg mpv

# 2. One-time project configuration
cmake -B build -G Ninja

# 3. Compile (run this after code or QML changes)
cmake --build build

# 4. Run automated unit/integration tests
ctest --test-dir build --output-on-failure

# 5. Launch the app (no rebuild needed if nothing changed)
./build/lekteur.app/Contents/MacOS/lekteur [file_or_folder ...]
# Or launch as a regular macOS app bundle:
open build/lekteur.app
```

### Linux (Debian / Ubuntu)
```bash
# 1. One-time dependency install
sudo apt install cmake ninja-build pkg-config g++ \
  qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick-controls qml6-module-qtquick-dialogs \
  qml6-module-qt-labs-platform libmpv-dev libdbus-1-dev

# 2. Configure, build, test, and run
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/lekteur [file_or_folder ...]
```

### Windows (Qt 6 + MSVC)
Run inside a **Visual Studio Developer PowerShell** (x64):
```powershell
# Using vcpkg for libmpv:
vcpkg install mpv
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build
ctest --test-dir build --output-on-failure
.\build\lekteur.exe
```
*(Alternatively, extract a `mpv-dev-x86_64` archive into `mpv-dev/`, run `.\packaging\windows\prepare_mpv_lib.ps1`, and pass `-DMPV_INCLUDE_DIR="$PWD\mpv-dev\include" -DMPV_LIBRARY="$PWD\mpv-dev\mpv.lib"` as done in [.github/workflows/ci.yml](.github/workflows/ci.yml).)*

### CLI Options
```bash
lekteur [options] [files_folders_or_playlists...]
```
- `--append` — Append passed files/folders to the running instance's playlist instead of replacing it.
- `--new-window` — Launch an independent window instead of handing off to an already-running instance.
- `-v, --version` — Print the CalVer version string (e.g. `Lekteur 2026.12.0-alpha`).

### Sanitizer Build (ASan + UBSan)
Useful for catching memory errors and undefined behavior during development (macOS / Linux):
```bash
cmake -B build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DLEKTEUR_ENABLE_SANITIZERS=ON
cmake --build build-asan
ASAN_OPTIONS=detect_leaks=0 ctest --test-dir build-asan --output-on-failure
```

### Local Release Packaging
GitHub Actions builds all three packages automatically when you push a `v*` tag (see [docs/versioning.md](docs/versioning.md)), or you can build a standalone package locally:
- **macOS (`.dmg`):** `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build && ./packaging/macos/bundle_dmg.sh`
- **Linux (`.AppImage`):** `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build && ./packaging/linux/bundle_appimage.sh`
- **Windows (`.zip`):** `.\packaging\windows\bundle_zip.ps1 -BuildDir build -MpvDir mpv-dev`

## Shortcuts

| Key | Action |
|---|---|
| `Space` | Play / Pause |
| `F` / Double-click | Toggle Fullscreen (`Esc` exits) |
| `Left` / `Right` | Seek -5s / +5s (`Shift` for ±30s) |
| `,` / `.` | Previous / Next video frame |
| `Up` / `Down` / Scroll | Volume ±5% (shows translucent OSD) |
| `M` | Mute / Unmute |
| `Shift+M` | Toggle compact Audio Mini-Player |
| `G` | Cycle ReplayGain (Off / Track / Album) |
| `I` | Show Media Info OSD (codec, resolution, hwdec, audio format) |
| `[` / `]` / `Backspace` | Slower / Faster / Reset playback speed |
| `R` | Cycle loop mode (Off / Track / Playlist) |
| `S` | Toggle shuffle |
| `A` / `V` | Cycle audio / subtitle tracks |
| `Z` / `X` (`Alt+Z`) | Subtitle delay -100ms / +100ms (Reset) |
| `Alt+Up` / `Alt+Down` | Subtitle size +10% / -10% |
| `Ctrl+Left` / `Ctrl+Right` | Audio delay -50ms / +50ms |
| `Shift+A` / `Shift+R` | Cycle Aspect Ratio / Rotate video 90° |
| `Shift+S` | Take PNG screenshot |
| `PgUp` / `PgDown` | Previous / Next chapter |
| `L` | Toggle Playlist (docked sidebar or pop-out window) |
| `N` / `P` | Next / Previous track |
| `O` / `Shift+O` | Open files (`Cmd/Ctrl+O`) / Open folder |
| `Cmd+U` / `Ctrl+U` | Open Network Stream URL |
| `Cmd+,` / `Ctrl+,` | Open Preferences |
| `?` | Toggle Keyboard Shortcuts overlay |
| Right-click | Context menu (tracks, video, sync, chapters, preferences) |

## Versioning

Lekteur uses Calendar Versioning (`YYYY.M.MICRO`, no leading zero on the month), with optional pre-release suffixes (e.g. `2026.12.0-alpha`, `2026.12.1`, `2027.1.0`). See [docs/versioning.md](docs/versioning.md) for the full policy and cross-platform packaging rules.

## License

Licensed under the [GNU General Public License v3.0](LICENSE) (`GPL-3.0-or-later`), compatible with Qt 6, `libmpv`, and FFmpeg.
