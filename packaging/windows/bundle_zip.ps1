param(
    [string]$BuildDir = "build",
    [string]$MpvDir = "mpv-dev",
    [string]$OutZip = "dist/lekteur-windows-x64.zip"
)

$ErrorActionPreference = "Stop"

$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$StageDir = Join-Path $RootDir "dist\lekteur-windows"

if (Test-Path $StageDir) {
    Remove-Item -Recurse -Force $StageDir
}
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutZip) | Out-Null

Copy-Item (Join-Path $BuildDir "lekteur.exe") $StageDir
$dll = Get-ChildItem -Path $MpvDir -Recurse -Filter "libmpv-*.dll" | Select-Object -First 1
if (-not $dll) {
    throw "Could not find libmpv-*.dll in $MpvDir"
}
Copy-Item $dll.FullName $StageDir
Copy-Item (Join-Path $RootDir "LICENSE") $StageDir
Copy-Item (Join-Path $RootDir "README.md") $StageDir

& windeployqt.exe `
    --release `
    --qmldir (Join-Path $RootDir "qml") `
    --compiler-runtime `
    --no-translations `
    (Join-Path $StageDir "lekteur.exe")

if ($LASTEXITCODE -ne 0) {
    throw "windeployqt failed with exit code $LASTEXITCODE"
}

if (Test-Path $OutZip) {
    Remove-Item -Force $OutZip
}
Compress-Archive -Path (Join-Path $StageDir "*") -DestinationPath $OutZip -CompressionLevel Optimal
Write-Host "Created $OutZip"
