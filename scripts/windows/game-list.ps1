#Requires -Version 5.1
# List character folders in a game installation or UNI2-IM root (read-only).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: game-list.ps1 --root GAME_DIR [--hashes] [--json]

Read-only discovery of character folders under a game installation or UNI2-IM root.
Example:
  .\game-list.ps1 --root "C:\Program Files (x86)\Steam\steamapps\common\UNDER NIGHT IN-BIRTH II Sys Celes" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli game list @args
