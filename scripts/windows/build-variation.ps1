#Requires -Version 5.1
# Build a validated Type B sprite variation package from a project.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: build-variation.ps1 --project DIR --out OUTPUT_ROOT --id SLUG --name DISPLAY_NAME
                           [--version V] [--author A] [--description D]
                           [--palette FILE.pal] [--force] [--json]

Example:
  .\build-variation.ps1 --project "$HOME\projects\enkidu" --out "$HOME\packages" `
    --id enkidu-hat --name "Enkidu Hat" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli build @args
