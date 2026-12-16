# Versioning Policy (CalVer)

Lekteur uses **Calendar Versioning (CalVer)** in the format **`YYYY.M.MICRO`**, with optional pre-release suffixes.

## Format

```text
YYYY.M.MICRO[-prerelease]
```

| Component | Meaning | Examples |
|---|---|---|
| `YYYY` | Four-digit release year | `2026`, `2027` |
| `M` | Unpadded release month (`1`–`12`) | `1`, `12` |
| `MICRO` | Zero-based release counter within that month | `0`, `1`, `2` |
| `-prerelease` *(optional)* | Pre-release tag for unstable builds | `-alpha`, `-alpha.1`, `-beta.1`, `-rc.1` |

### Progression Examples

- Initial alpha build in December 2026: `2026.12.0-alpha` (or `2026.12.0-alpha.1`, `2026.12.0-alpha.2` for multiple tagged pre-releases before stable)
- First stable release in December 2026: `2026.12.0`
- Second release in December 2026: `2026.12.1`
- First release in January 2027: `2027.1.0`

---

## Design Decisions & Cross-Platform Details

### 1. No Leading Zero on Month (`2027.1.0`, not `2027.01.0`)
Zero-padded numeric segments like `01` are rejected or mishandled by strict SemVer parsers, macOS bundle/notarization validation, and Windows numeric version fields. Using an unpadded month (`1`–`12`) ensures every numeric component is a valid canonical integer across all platforms and toolchains.

### 2. Separate Numeric Version and Pre-Release Suffix in CMake
`CMakeLists.txt` is the single source of truth via two variables:

- `LEKTEUR_VERSION_NUMERIC` (e.g. `2026.12.0`) — strict numeric version passed to `project(Lekteur VERSION ...)` and OS bundle metadata that forbids non-numeric suffixes.
- `LEKTEUR_VERSION_PRERELEASE` (e.g. `alpha`, `alpha.1`, or empty for stable releases).
- `LEKTEUR_VERSION_FULL` — derived automatically (`2026.12.0-alpha` or `2026.12.0`) and injected into C++ as `LEKTEUR_VERSION_STRING` for `--version`, UI display, and release artifacts.

### 3. Numbered Pre-Releases for Tagged Builds
For published GitHub pre-releases, append an incrementing number (`2026.12.0-alpha.1`, `2026.12.0-alpha.2`, `2026.12.0-beta.1`) so multiple unstable builds sort monotonically before `2026.12.0` without bumping the micro number. Git tags use a leading `v` (e.g. `v2026.12.0-alpha.1`, `v2026.12.0`).

### 4. Platform Packaging Rules

| Platform / Format | Numeric Limit / Rule | How Lekteur Maps `2026.12.0-alpha.1` |
|---|---|---|
| **macOS (`Info.plist`)** | `CFBundleVersion` and `CFBundleShortVersionString` kept strictly numeric (`YYYY.M.MICRO`) for notarization and update tooling | `2026.12.0` in `Info.plist`; `2026.12.0-alpha.1` in app UI & `--version` |
| **Windows (`.exe`, Inno Setup, NSIS, MSIX, WinGet)** | Four 16-bit unsigned integers (`0`–`65535`) | `2026.12.0.0` in PE `VERSIONINFO`; `2026.12.0-alpha.1` in display version |
| **Windows `.msi` (legacy Windows Installer)** | Caps `Major` at `255` (incompatible with 4-digit years) | Prefer Inno Setup / NSIS / MSIX / portable `.zip` over `.msi` (or map `YY.M.MICRO` if `.msi` is ever added) |
| **Linux (AppImage, Flatpak, GitHub Releases)** | Standard hyphen pre-release suffix | `2026.12.0-alpha.1` |
| **Linux (`.deb`, `.rpm`)** | Hyphen sorts *newer* than the base version (`2026.12.0-alpha > 2026.12.0`) | Packaging scripts translate `-` to `~` (`2026.12.0~alpha.1 < 2026.12.0`) |
