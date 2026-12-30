#Requires -Version 5.1
# Remove the custom project palette and fall back to the stock/embedded palette.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: palette-reset.ps1 --project DIR [--json]

Example:
  .\palette-reset.ps1 --project "$HOME\projects\enkidu" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli palette reset @args
