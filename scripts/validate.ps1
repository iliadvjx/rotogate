<#
.SYNOPSIS
  Run Tracktion pluginval headless against the built RotoGate.vst3 bundle.
#>
param(
    [string]$PluginPath = "build\RotoGate_artefacts\Release\VST3\RotoGate.vst3",
    [int]$Strictness = 5,
    [switch]$TryLevel10
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $PluginPath)) {
    Write-Error "VST3 bundle not found: $PluginPath"
    exit 1
}

$pluginval = Get-Command pluginval -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $pluginval) {
    $localDir = Join-Path $PSScriptRoot "..\build\tools"
    $localExe = Join-Path $localDir "pluginval.exe"
    if (Test-Path $localExe) {
        $pluginval = $localExe
    } else {
        Write-Host "pluginval not found; downloading latest release from Tracktion/pluginval..."
        New-Item -ItemType Directory -Force -Path $localDir | Out-Null
        $rel = Invoke-RestMethod -Headers @{ "User-Agent" = "RotoGate-Validate" } "https://api.github.com/repos/Tracktion/pluginval/releases/latest"
        $asset = $rel.assets | Where-Object { $_.name -match "Windows\.zip$" } | Select-Object -First 1
        if (-not $asset) {
            Write-Error "Could not locate Windows pluginval asset."
            exit 1
        }
        $zipPath = Join-Path $localDir "pluginval.zip"
        Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath
        Expand-Archive -Path $zipPath -DestinationPath $localDir -Force
        Remove-Item -Force $zipPath
        $pluginval = Get-ChildItem -Path $localDir -Recurse -Filter "pluginval.exe" | Select-Object -First 1 -ExpandProperty FullName
    }
}

Write-Host "Using pluginval: $pluginval"
$helpOut = (& $pluginval --help 2>&1) -join "`n"
$useLegacyFlag = $helpOut -match "--validate\b"

function Invoke-Pluginval([int]$level) {
    Write-Host "Running pluginval strictness level $level on $PluginPath ..."
    if ($useLegacyFlag) {
        & $pluginval --strictness-level $level --validate $PluginPath
    } else {
        & $pluginval validate --strictness-level $level $PluginPath
    }
    return $LASTEXITCODE
}

$code = Invoke-Pluginval $Strictness
if ($code -ne 0) {
    Write-Error "pluginval failed at strictness level $Strictness (exit code $code)"
    exit $code
}

if ($TryLevel10 -and $Strictness -lt 10) {
    $code10 = Invoke-Pluginval 10
    if ($code10 -ne 0) {
        Write-Warning "pluginval level 10 returned exit code $code10 (level $Strictness passed)."
    }
}

Write-Host "pluginval strictness level $Strictness PASSED."
exit 0
