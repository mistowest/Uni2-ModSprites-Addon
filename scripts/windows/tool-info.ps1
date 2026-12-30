#Requires -Version 5.1
# Print the resolved tool path and version JSON (useful for troubleshooting).
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '_common.ps1')

$cli = Resolve-Uni2Cli
Write-Host "UNI2 tool: $cli"
Write-Host "Script pack: $PSScriptRoot"
$baseArgs = @()
if ([System.IO.Path]::GetExtension($cli) -ieq '.AppImage') {
    $baseArgs += 'cli'
}
& $cli @baseArgs 'version' '--json'
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
