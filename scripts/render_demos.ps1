<#
.SYNOPSIS
  Render dry chord loops and processed demo presets (2, 3, 4, 6, 9) at 120 BPM into demos\.
#>
param(
    [string]$Renderer = ""
)

$ErrorActionPreference = "Stop"

if (-not $Renderer) {
    $candidates = @(
        "build\Release\rotogate_render.exe",
        "build-mingw\rotogate_render.exe",
        "build\rotogate_render.exe"
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $Renderer = $c; break }
    }
}

if (-not $Renderer -or -not (Test-Path $Renderer)) {
    Write-Error "rotogate_render.exe not found. Build the project first."
    exit 1
}

New-Item -ItemType Directory -Force -Path "demos" | Out-Null

Write-Host "Using renderer: $Renderer"
& $Renderer --synth organ   --dry --out demos\organ_dry.wav   --seconds 16 --sr 48000 --bpm 120
& $Renderer --synth farfisa --dry --out demos\farfisa_dry.wav --seconds 16 --sr 48000 --bpm 120

$demos = @(
    @{ file = "demos\02_sum_pulse_a.wav";    synth = "organ";   preset = "Sum Pulse A (starting point)" },
    @{ file = "demos\03_sum_pulse_b.wav";    synth = "organ";   preset = "Sum Pulse B (hard chop)" },
    @{ file = "demos\04_offbeat_swirl.wav";  synth = "organ";   preset = "Off-beat Swirl" },
    @{ file = "demos\06_triplet_sync.wav";   synth = "organ";   preset = "Triplet Rotor Sync" },
    @{ file = "demos\09_farfisa_sphere.wav"; synth = "farfisa"; preset = "Farfisa Sphere" }
)

foreach ($d in $demos) {
    & $Renderer --synth $d.synth --preset $d.preset --out $d.file --seconds 16 --sr 48000 --bpm 120 --playing 1
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Demos written to demos\"
