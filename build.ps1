# Builds the program and its tests, and puts TimeRemainder.exe in dist\.
param([string]$Config = 'Release')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$build = Join-Path $root 'build'

cmake -S $root -B $build -A x64
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $build --config $Config --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }
ctest --test-dir $build -C $Config --output-on-failure
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item (Join-Path $build "$Config\TimeRemainder.exe") $dist -Force
Write-Host "Built $dist\TimeRemainder.exe"
