#Requires -Version 5.1
# Run the bundled CLI with arbitrary arguments (pass-through wrapper).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

if ($args.Count -eq 0) {
    Invoke-Uni2Cli '--help'
}
Invoke-Uni2Cli @args
