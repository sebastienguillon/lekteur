param(
    [string]$MpvDir = "mpv-dev"
)

$ErrorActionPreference = "Stop"

$dll = Get-ChildItem -Path $MpvDir -Recurse -Filter "libmpv-*.dll" | Select-Object -First 1
if (-not $dll) {
    $dll = Get-ChildItem -Path $MpvDir -Recurse -Filter "*mpv*.dll" | Select-Object -First 1
}
if (-not $dll) {
    throw "Could not find libmpv DLL inside $MpvDir"
}

$targetLib = Join-Path $MpvDir "mpv.lib"
$existingLib = Get-ChildItem -Path $MpvDir -Recurse -Filter "*mpv*.lib" | Select-Object -First 1

if ($existingLib) {
    Copy-Item -Force $existingLib.FullName $targetLib
    Write-Host "Copied existing import library: $($existingLib.FullName) -> $targetLib"
} else {
    $defFile = Get-ChildItem -Path $MpvDir -Recurse -Filter "*mpv*.def" | Select-Object -First 1
    if ($defFile) {
        Write-Host "Generating $targetLib from $($defFile.FullName)..."
        & lib.exe "/def:$($defFile.FullName)" "/name:$($dll.Name)" /machine:x64 "/out:$targetLib"
    } else {
        Write-Host "No .def file found; extracting exports from $($dll.FullName) via dumpbin..."
        $genDef = Join-Path $MpvDir "mpv_generated.def"
        $dump = & dumpbin.exe /exports $dll.FullName
        $exports = @("LIBRARY $($dll.Name)", "EXPORTS")
        foreach ($line in $dump) {
            if ($line -match "^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)") {
                $sym = $Matches[1]
                if ($sym -match "^mpv_") {
                    $exports += "  $sym"
                }
            }
        }
        if ($exports.Count -le 2) {
            throw "Failed to extract mpv_* exports from $($dll.FullName)"
        }
        Set-Content -Path $genDef -Value $exports -Encoding ASCII
        & lib.exe "/def:$genDef" "/name:$($dll.Name)" /machine:x64 "/out:$targetLib"
    }
}

if (-not (Test-Path $targetLib)) {
    throw "Failed to produce $targetLib"
}

$header = Join-Path $MpvDir "include\mpv\client.h"
if (-not (Test-Path $header)) {
    throw "Expected header not found: $header"
}

Write-Host "Prepared libmpv for MSVC: $targetLib (DLL: $($dll.FullName))"
