#Requires -Version 5.1
# Export the AI-oriented palette-index diagnostics bundle for a project or package.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: export-diagnostics.ps1 (--project DIR | --package DIR) --out DIR
                              [--source working|original]
                              [--palette original|active|embedded|custom]
                              [--palette-file FILE.pal] [--label NAME]
                              [--lang en|pt-BR|es] [--zip] [--force] [--json]

Example:
  .\export-diagnostics.ps1 --project "$HOME\projects\enkidu" `
    --out "$HOME\Downloads\Enkidu_Diagnostics" --lang pt-BR --zip --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli diagnostics export @args
