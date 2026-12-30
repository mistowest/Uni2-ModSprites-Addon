#Requires -Version 5.1
# Import one stock character from a game folder into a new project (read-only on game files).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: import-character.ps1 --root GAME_DIR --character chrNNN --out DIR
                            [--source SEL] [--name NAME] [--palette FILE.pal] [--no-extract] [--json]

Example:
  .\import-character.ps1 --root "C:\Program Files (x86)\Steam\steamapps\common\UNDER NIGHT IN-BIRTH II Sys Celes" `
    --character chr017 --out "$HOME\projects\enkidu" --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli game import @args
