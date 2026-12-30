#Requires -Version 5.1
# List Type B variation packages installed under a UNI2-IM root (read-only).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: list-packages.ps1 --root UNI2_IM_DIR [--json]

Example:
  .\list-packages.ps1 --root "C:\path\to\game\UNI2-IM" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli package list @args
