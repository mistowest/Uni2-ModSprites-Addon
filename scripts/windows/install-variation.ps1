#Requires -Version 5.1
# Validate and install a Type B package into UNI2-IM/Packs/ModSprites (existing UNI2-IM root).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: install-variation.ps1 --package DIR --root UNI2_IM_DIR [--force] [--json]

Copies only into UNI2-IM/Packs/ModSprites/<Character>/<Variation>/ and validates the package first.
Example:
  .\install-variation.ps1 --package "$HOME\packages\chr017\enkidu-hat" `
    --root "C:\path\to\game\UNI2-IM" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli package install @args
