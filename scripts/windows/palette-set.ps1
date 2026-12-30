#Requires -Version 5.1
# Attach a 1024-byte custom .pal palette to a project (copy stored inside the project).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: palette-set.ps1 --project DIR --pal FILE.pal [--json]

The palette must be a valid 1024-byte custom palette (256 RGBA entries).
Example:
  .\palette-set.ps1 --project "$HOME\projects\enkidu" --pal "$HOME\palettes\custom.pal" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli palette set @args
