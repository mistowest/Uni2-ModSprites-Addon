#Requires -Version 5.1
# Export a project (or selected sprites) as an editable bundle directory/archive.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: export-bundle.ps1 --project DIR --out PATH
                         [--format directory|zip|tar|tar.gz|tgz]
                         [--id N] [--modified] [--no-palette] [--force] [--json]

Example:
  .\export-bundle.ps1 --project "$HOME\projects\enkidu" --out "$HOME\bundles\enkidu.zip" --format zip --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli bundle export @args
