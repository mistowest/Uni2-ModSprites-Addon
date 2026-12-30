#Requires -Version 5.1
# Run a sandboxed, read-only Lua inspection script against a project.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

function Show-Usage {
    Write-Host @'
Usage: run-lua.ps1 --script FILE [--project DIR] [--json]

Scripts get app.* helpers and log/fail, with no os/io/package/debug or filesystem writes.
Example:
  .\run-lua.ps1 --project "$HOME\projects\enkidu" --script lua\palette-summary.lua --json
'@
}

if ($args.Count -eq 0) { Show-Usage; exit 2 }
if ($args[0] -in @('--help', '-h', '-?')) { Show-Usage; exit 0 }
Invoke-Uni2Cli lua run @args
