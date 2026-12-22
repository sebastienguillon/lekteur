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

---

## Cutting a Release

Release packages (`.dmg`, `.AppImage`, `.zip` + `SHA256SUMS.txt`) are built automatically by `.github/workflows/release.yml` **only when a version tag (`v*`) is pushed** (normal pushes/PRs run fast verification builds in `.github/workflows/ci.yml` without packaging).

1. Update `LEKTEUR_VERSION_NUMERIC` and `LEKTEUR_VERSION_PRERELEASE` in `CMakeLists.txt` (leave `LEKTEUR_VERSION_PRERELEASE` empty for a stable release).
2. Commit and push to `master` so CI is green on macOS, Linux, and Windows.
3. Create and push an annotated matching Git tag:
   ```bash
   git tag -a v2026.12.0-alpha.1 -m "Lekteur 2026.12.0-alpha.1"
   git push origin v2026.12.0-alpha.1
   ```
4. The `verify-version` job asserts the tag matches `CMakeLists.txt`, builds & tests all 3 platforms, generates `SHA256SUMS.txt`, and publishes a GitHub Release (automatically marked **Pre-release** when a suffix like `-alpha.1` is present).
5. You can also test the full 3-platform packaging pipeline anytime without publishing a release via **Actions → Release → Run workflow** (`workflow_dispatch`).
