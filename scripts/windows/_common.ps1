# Shared helpers for the Uni2-ModSprites-Addon Windows script pack.

function Resolve-Uni2Cli {
    if ($env:UNI2_SPRITE) {
        if (Test-Path -LiteralPath $env:UNI2_SPRITE -PathType Leaf) {
            return (Resolve-Path -LiteralPath $env:UNI2_SPRITE).Path
        }
        $resolved = Get-Command $env:UNI2_SPRITE -ErrorAction SilentlyContinue
        if ($resolved) { return $resolved.Source }
        throw "UNI2_SPRITE does not point to a runnable executable: $env:UNI2_SPRITE"
    }
    $candidates = @(
        (Join-Path $PSScriptRoot 'uni2-sprite.exe'),
        (Join-Path (Split-Path -Parent $PSScriptRoot) 'uni2-sprite.exe'),
        (Join-Path (Get-Location).Path 'uni2-sprite.exe')
    )
    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    $resolved = Get-Command 'uni2-sprite.exe' -ErrorAction SilentlyContinue
    if (-not $resolved) {
        $resolved = Get-Command 'uni2-sprite' -ErrorAction SilentlyContinue
    }
    if ($resolved) { return $resolved.Source }
    throw "Could not locate uni2-sprite.exe. Set `$env:UNI2_SPRITE = 'C:\path\to\uni2-sprite.exe', extract this script pack next to the uncompressed windows-x64 zip, or add uni2-sprite.exe to PATH."
}

function Invoke-Uni2Cli {
    $cli = Resolve-Uni2Cli
    $baseArgs = @()
    if ([System.IO.Path]::GetExtension($cli) -ieq '.AppImage') {
        $baseArgs += 'cli'
    }
    & $cli @baseArgs @args
    $code = $LASTEXITCODE
    if ($null -ne $code -and $code -ne 0) {
        exit $code
    }
}
