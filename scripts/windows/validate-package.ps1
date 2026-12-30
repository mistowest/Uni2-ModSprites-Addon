#Requires -Version 5.1
# Validate a Type B variation package (read-only).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: validate-package.ps1 --package DIR [--json]

Example:
  .\validate-package.ps1 --package "$HOME\packages\chr017\enkidu-hat" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli package validate @args
