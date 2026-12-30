# Local Windows verification: build with MSVC, run CTest and repository checks.
$ErrorActionPreference = "Stop"
$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = if ($env:BUILD_DIR) { $env:BUILD_DIR } else { Join-Path $repoRoot "build" }

cmake -S $repoRoot -B $buildDir -A x64 -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
ctest --test-dir $buildDir -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "Tests failed" }

$python = Get-Command python -ErrorAction SilentlyContinue
if (-not $python) { $python = Get-Command python3 -ErrorAction SilentlyContinue }
if (-not $python) { throw "Python 3 not found on PATH" }
& $python.Source (Join-Path $repoRoot "tools\check_repo.py")
if ($LASTEXITCODE -ne 0) { throw "check_repo.py failed" }
& $python.Source (Join-Path $repoRoot "tools\validate_skills.py")
if ($LASTEXITCODE -ne 0) { throw "validate_skills.py failed" }
Write-Host "Verification finished successfully."
