#Requires -Version 5.1
# Validate and import an edited PNG bundle back into a project.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: import-bundle.ps1 --project DIR --bundle PATH [--format F]
                         [--accept-rgba] [--dry-run] [--force] [--json]

Use --dry-run first to validate a bundle without changing the project.
Example:
  .\import-bundle.ps1 --project "$HOME\projects\enkidu" --bundle "$HOME\bundles\enkidu.zip" --dry-run --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli bundle import @args
