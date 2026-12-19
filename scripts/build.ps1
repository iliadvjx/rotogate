<#
.SYNOPSIS
  Configure, build (Release, x64, MSVC 2022), and run CTest for RotoGate.
#>
param(
    [string]$BuildDir = "build",
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"

cmake -S . -B $BuildDir -G "Visual Studio 17 2022" -A x64 `
    -DROTOGATE_BUILD_PLUGIN=ON `
    -DROTOGATE_BUILD_TESTS=ON `
    -DROTOGATE_BUILD_RENDER=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $BuildDir --config $Config --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

ctest --test-dir $BuildDir -C $Config --output-on-failure
exit $LASTEXITCODE
