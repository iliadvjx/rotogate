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

$fullPluginPath = (Resolve-Path $PluginPath).Path

$pluginval = Get-Command pluginval -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source
if (-not $pluginval) {
    $localDir = Join-Path $PSScriptRoot "..\build\tools"
    $localExe = Join-Path $localDir "pluginval.exe"
    if (Test-Path $localExe) {
        $pluginval = (Resolve-Path $localExe).Path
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

function Run-PluginvalCapture([string[]]$ArgsList) {
    $tmpOut = [System.IO.Path]::GetTempFileName()
    $tmpErr = [System.IO.Path]::GetTempFileName()
    try {
        # pluginval.exe on Windows is a GUI-subsystem binary, so use Start-Process -Wait
        # with redirected stdout/stderr to synchronously capture output and the real ExitCode.
        $proc = Start-Process -FilePath $pluginval `
            -ArgumentList $ArgsList `
            -NoNewWindow -Wait -PassThru `
            -RedirectStandardOutput $tmpOut `
            -RedirectStandardError $tmpErr

        $outText = Get-Content -Path $tmpOut -Raw -ErrorAction SilentlyContinue
        $errText = Get-Content -Path $tmpErr -Raw -ErrorAction SilentlyContinue
        if ($outText) { Write-Host $outText.TrimEnd() }
        if ($errText) { Write-Host $errText.TrimEnd() }
        return @{
            ExitCode = [int]$proc.ExitCode
            Output   = "$outText`n$errText"
        }
    } finally {
        Remove-Item -Force -ErrorAction SilentlyContinue $tmpOut, $tmpErr
    }
}

$helpRes = Run-PluginvalCapture @("--help")
$useLegacyFlag = $helpRes.Output -match "--validate\b"

function Invoke-Pluginval([int]$level) {
    Write-Host "Running pluginval strictness level $level on $fullPluginPath ..."
    if ($useLegacyFlag) {
        $res = Run-PluginvalCapture @("--strictness-level", "$level", "--validate-in-process", "--validate", "`"$fullPluginPath`"")
    } else {
        $res = Run-PluginvalCapture @("validate", "--strictness-level", "$level", "--validate-in-process", "`"$fullPluginPath`"")
    }
    return [int]$res.ExitCode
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
