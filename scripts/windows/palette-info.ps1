#Requires -Version 5.1
# Show the active palette and sprite-count information for a project.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: palette-info.ps1 --project DIR [--json]

Example:
  .\palette-info.ps1 --project "$HOME\projects\enkidu" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli palette info @args
