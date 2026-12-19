# Changelog

All notable changes to RotoGate are documented in this file.

## [0.1.0] - 2026-12-19

### Added
- **M0 Skeleton**: CMake 3.22+ project fetching pinned `JUCE 8.0.18-security` and `Catch2 v3.16.1`. Single-source-of-truth parameter registry (`src/core/ParamDefs.h/.cpp`) driving processor APVTS layout, presets, renderer, and editor.
- **M1 Rotor + Leslie core**: Dual-rotor state machine (`Rotor`) with Brake/Chorale/Tremolo/Manual/Tempo-Sync modes and exponential inertia (`T90 = tau * ln(10)`). Full `LeslieEngine` with oversampled tanh drive (2x/4x IIR half-band + 20 Hz DC blocker), 4th-order Linkwitz-Riley crossover, 3rd-order Lagrange Doppler delay, directivity beam shaping, angle-dependent shadow lowpass, virtual mic spread/distance, cabinet shelves, M/S width, small cabinet room reverb, and latency-aligned equal-power mix.
- **M2 Gate core**: Transport-locked PPQ clock (`GateEngine`), 32-step `Sequencer` with swing/curve/legato, Euclidean rhythm generator (`Euclid`), 6-shape tempo-synced/free `LfoGate` with stereo phase offset & deterministic S&H, and `ThresholdGate` with HP/LP key filters, Peak/RMS detector, hysteresis, hold, lookahead, stereo link, external sidechain support, and key listen.
- **M3 Chain & host behavior**: `RotoGateEngine` supporting `GateThenLeslie` and `LeslieThenGate`, control-signal latency alignment, exact dry-path delay line (`mix = 0` / disabled null test), chunking for arbitrary block sizes, NaN/Inf sanitization, `±16` safety clamp, async latency reporting, host bypass parameter, XML state save/restore, and 10 factory presets.
- **M4 Offline renderer & demos**: `rotogate_render` CLI with tonewheel `organ`, `farfisa`, `sine:<hz>`, `noise`, and `bursts` generators, WAV I/O, `--preset`, `--set`, and `--auto` automation events. `scripts/render_demos.ps1`.
- **M5 Farfisa engine**: Optional 8-stage first-order all-pass phaser + high-frequency tremolo (`FarfisaEngine`) and `Hybrid` 50/50 mode.
- **M6 Editor & CI**: Tabbed resizable JUCE editor (`Global`, `Leslie`, `Gate`), interactive 32-bar `StepGrid` with live playhead, live atomic readouts (horn Hz, drum Hz, BPM, transport state, gate gain bar), PowerShell scripts (`build.ps1`, `install_vst3.ps1`, `validate.ps1`, `render_demos.ps1`), and GitHub Actions workflow (`.github/workflows/build.yml`).
