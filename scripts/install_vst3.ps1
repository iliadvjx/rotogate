<#
.SYNOPSIS
  Install RotoGate.vst3 to C:\Program Files\Common Files\VST3 (requires Administrator).
#>
param(
    [string]$Source = "build\RotoGate_artefacts\Release\VST3\RotoGate.vst3"
)

$ErrorActionPreference = "Stop"

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Error "Administrator privileges are required to copy to $env:CommonProgramFiles\VST3. Please re-run PowerShell as Administrator."
    exit 1
}

if (-not (Test-Path $Source)) {
    Write-Error "Built VST3 bundle not found at: $Source. Run scripts\build.ps1 first."
    exit 1
}

$destRoot = Join-Path $env:CommonProgramFiles "VST3"
New-Item -ItemType Directory -Force -Path $destRoot | Out-Null

$destBundle = Join-Path $destRoot "RotoGate.vst3"
if (Test-Path $destBundle) {
    Write-Host "Removing existing bundle: $destBundle"
    Remove-Item -Recurse -Force $destBundle
}

Write-Host "Copying $Source -> $destBundle"
Copy-Item -Recurse -Force -Path $Source -Destination $destBundle
Write-Host "Installed RotoGate.vst3 successfully. In FL Studio: Options > Manage plugins > enable 'Verify plugins' > Start scan."
