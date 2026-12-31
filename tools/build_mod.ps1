<#
.SYNOPSIS
  Builds the native Uni2-ModSprites-Addon UNI2-IM add-on DLL (Win32) and
  assembles the Uni2-ModSprites-Addon Mod folder from inbox/ and Type B
  variation packages.

.DESCRIPTION
  1. Configures and builds the uni2_modsprites_addon CMake target for
     Win32/Release (MSVC), producing Uni2ModSpritesAddon.dll, menu.lua and addon.ini.
  2. Verifies the DLL with tools/verify_addon.py (PE32 i386, exports
     UNI2_AddonInit / UNI2_AddonShutdown, no runtime dependencies beyond
     KERNEL32.dll and msvcrt.dll).
  3. Runs tools/assemble_mod.py to stage the add-on under
     UNI2-IM/Addons/Uni2-ModSprites-Addon/, validated compiled packages under
     UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ and generated selectable
     palettes under UNI2-IM/Palettes/<Character>/<Variation>.pal, writes
     BUILD_INFO.json and optionally zips the result.

  No UNI2-IM source tree is cloned, patched or rebuilt. No game files are
  modified by this script.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools\build_mod.ps1 -Uni2SpriteCli build\Release\uni2-sprite.exe
#>
[CmdletBinding()]
param(
    [string]$OutDir = "",
    [string]$Inbox = "",
    [string[]]$Variants = @(),
    [string]$Uni2SpriteCli = "",
    [string]$Zip = "",
    [string]$BuildDir = "",
    [switch]$SkipBuild,
    [switch]$Overwrite,
    [switch]$AllowEmpty
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $OutDir) { $OutDir = Join-Path $repoRoot "build-mod\Uni2-ModSprites-Addon" }
if (-not $Inbox) { $Inbox = Join-Path $repoRoot "inbox" }
if (-not $Zip) { $Zip = "$OutDir.zip" }
if (-not $BuildDir) { $BuildDir = Join-Path $repoRoot "build-addon" }

function Require-Command([string]$Name) {
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if (-not $cmd) { throw "Required command not found on PATH: $Name" }
    return $cmd
}

function Invoke-Checked([string]$File, [string[]]$Arguments) {
    Write-Host "> $File $($Arguments -join ' ')"
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code $LASTEXITCODE`: $File"
    }
}

$python = (Require-Command "python").Source
$addonStageDir = Join-Path $BuildDir "dist\Uni2-ModSprites-Addon"

if (-not $SkipBuild) {
    $cmake = (Require-Command "cmake").Source
    Invoke-Checked $cmake @(
        "-S", $repoRoot, "-B", $BuildDir, "-A", "Win32",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DUNI2_SPRITE_BUILD_GUI=OFF",
        "-DUNI2_SPRITE_BUILD_TESTS=OFF",
        "-DUNI2_SPRITE_ENABLE_LUA=OFF"
    )
    Invoke-Checked $cmake @("--build", $BuildDir, "--config", "Release", "--target", "uni2_modsprites_addon")
}

$dllPath = Join-Path $addonStageDir "Uni2ModSpritesAddon.dll"
$iniPath = Join-Path $addonStageDir "addon.ini"
$menuPath = Join-Path $addonStageDir "menu.lua"
if (-not (Test-Path $dllPath)) { throw "Missing add-on DLL: $dllPath" }
if (-not (Test-Path $iniPath)) { throw "Missing add-on manifest: $iniPath" }
if (-not (Test-Path $menuPath)) { throw "Missing add-on menu script: $menuPath" }

Invoke-Checked $python @((Join-Path $repoRoot "tools\verify_addon.py"), $dllPath)

if (-not $Uni2SpriteCli) {
    foreach ($candidate in @(
        (Join-Path $repoRoot "build\Release\uni2-sprite.exe"),
        (Join-Path $repoRoot "build\uni2-sprite.exe")
    )) {
        if (Test-Path $candidate) { $Uni2SpriteCli = $candidate; break }
    }
}

$assembleArgs = @(
    (Join-Path $repoRoot "tools\assemble_mod.py"),
    "--repo", $repoRoot,
    "--inbox", $Inbox,
    "--out", $OutDir,
    "--zip", $Zip,
    "--addon-dir", $addonStageDir
)
if ($Uni2SpriteCli -and (Test-Path $Uni2SpriteCli)) {
    $assembleArgs += @("--cli", $Uni2SpriteCli)
} elseif ($Uni2SpriteCli) {
    throw "uni2-sprite binary not found: $Uni2SpriteCli"
}
foreach ($variant in $Variants) {
    if ($variant) { $assembleArgs += @("--variants", $variant) }
}
if ($Overwrite) { $assembleArgs += "--overwrite" }
if ($AllowEmpty) { $assembleArgs += "--allow-empty" }

Invoke-Checked $python $assembleArgs
Write-Host ""
Write-Host "Mod ready: $OutDir"
Write-Host "Zip:       $Zip"
