# RotoGate — Leslie + Gate VST3 Effect

A stereo **VST3 effect** for FL Studio (Windows 64-bit) combining a physical-style rotary speaker (Leslie) simulation, an optional Farfisa-style electronic phaser/tremolo engine, and a multi-mode rhythmic gate (Sequencer, Euclidean, LFO, Threshold, or Sequencer × Threshold).

Inspired by the organ opening of Pink Floyd's *"Sum"* (*The Endless River*, Side 2 Pt. 1). Note: factory presets 2–3 are **starting points** to dial in the sound by ear, not confirmed reproductions of the original studio chain.

---

## Why Signal Order Matters: `Gate -> Leslie` vs `Leslie -> Gate`

- **`GateThenLeslie` (`Gate -> Leslie`)**: The gate cuts the organ first; then the rotating horn/drum and cabinet room smear and soften the cut edges, giving swirling, organic pulses.
- **`LeslieThenGate` (`Leslie -> Gate`)**: The organ swirls through the Leslie first; then the gate chops the already-moving signal with sharp, tight rhythmic edges.

Control signals (Sequencer, LFO, Threshold) are automatically latency-aligned with the audio path in both orders.

---

## Requirements & License Note

- **Framework:** JUCE 8 (pinned tag `8.0.18-security`, fetched automatically via CMake `FetchContent` for the VST3 plugin target). `rotogate_core` and `rotogate_render` use self-contained pure C++20 DSP primitives (RBJ biquads, LR4 crossover, 3rd-order Lagrange delay, half-band FIR oversampling with exact integer latency, Freeverb-style stereo room reverb, and PCM WAV I/O) so headless tests and rendering work on any C++20 compiler, including MinGW and Linux.
- **Tests:** Catch2 v3 (pinned tag `v3.16.1`, fetched automatically)
- **Toolchain (Windows VST3):** CMake >= 3.22, C++20, MSVC 2022 (Visual Studio 17 2022, x64)
- **Optional (core/tests/renderer):** Ninja + Clang/LLVM-MinGW or GCC

> **JUCE License Note:** JUCE is dual-licensed (AGPLv3 or a commercial/personal JUCE license). Personal/non-commercial use is fine under the applicable terms; distributing closed-source builds or selling binaries requires the appropriate JUCE license tier. Verify current terms on [juce.com](https://juce.com) before distributing binaries.

---

## Build, Test, Validate & Render Demos

### Windows (MSVC 2022 — builds VST3, tests, and renderer)
```powershell
.\scripts\build.ps1
```
Output VST3 bundle: `build\RotoGate_artefacts\Release\VST3\RotoGate.vst3`

### Validate with pluginval
```powershell
.\scripts\validate.ps1 -Strictness 5 -TryLevel10
```
Automatically downloads `pluginval` from GitHub if not found on `PATH`. Must pass at strictness level 5.

### Render Demo WAVs
```powershell
.\scripts\render_demos.ps1
```
Writes into `demos\`:
- `organ_dry.wav`, `farfisa_dry.wav` (dry chord loops Am–F–C–G for dragging into FL Studio)
- Processed demos at 120 BPM using presets 2, 3, 4, 6, and 9.

### Portable / Core-only Build (Ninja + Clang/LLVM-MinGW or Linux)
```bash
cmake -S . -B build-mingw -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DROTOGATE_BUILD_PLUGIN=OFF -DROTOGATE_BUILD_TESTS=ON -DROTOGATE_BUILD_RENDER=ON
cmake --build build-mingw --parallel
ctest --test-dir build-mingw --output-on-failure
```

### Offline CLI Renderer (`rotogate_render`)
```bash
rotogate_render --synth organ --out out.wav --seconds 16 --sr 48000 --block 512 \
                --bpm 120 --playing 1 --preset "Sum Pulse A (starting point)" \
                --set seq_division=7 --set les_speed_mode=2 \
                --auto "4.0:les_speed_mode=1" --auto "8.0:gate_mode=1"
```
Use `--list-params` or `--list-presets` to inspect exact parameter IDs, ranges, and factory preset names.

---

## Install & FL Studio Manual Checklist

1. **Install:** Run PowerShell as **Administrator** and execute:
   ```powershell
   .\scripts\install_vst3.ps1
   ```
   This copies `RotoGate.vst3` into `C:\Program Files\Common Files\VST3\`. (Prefer the default VST3 folder; FL Studio's custom-path VST3 scanning can be unreliable.)
2. **Scan in FL Studio:** `Options > Manage plugins` → enable **Verify plugins** → click **Start scan**. Locate **RotoGate** under `Plugin database > Installed > Effects`.
3. **Audition:** Drop `demos\organ_dry.wav` onto an audio track, insert **RotoGate** on its mixer track, press Play, and listen.
4. **Tempo sync:** Change project BPM, loop a playlist section, and jump the playhead — pulses stay locked to the grid. Stop playback to verify `gate_run_when_stopped` (keeps pulsing when On; holds open when Off).
5. **Automation:** Right-click `les_speed_mode`, `gate_mode`, or `mix` → `Create automation clip`; verify smooth rotor acceleration/deceleration on speed changes.
6. **Save/Reload:** Save, close, and reopen the FL project; verify parameters and step pattern restore exactly. Browse presets via the plugin's preset dropdown or host program menu.
7. **Offline render:** Export/render to WAV inside FL Studio; rhythm must match realtime playback.
8. **Stress & latency null check:** Load 5+ instances across buffer sizes 64–2048 and sample rates 44.1/48/96 kHz. Duplicate a track, invert polarity, and set `mix = 0` on RotoGate — expect silence (perfect latency compensation).
9. **Reporting issues:** Include plugin version, FL Studio version, buffer size, and sample rate.

---

## Parameter-Tuning Guide (Finding the Sound by Ear)

1. Start with `order = GateThenLeslie`, `gate_mode = Sequencer`, `seq_division = 1/16`, `seq_steps = 16`, `seq_gate_len = 55%`; Leslie `Tremolo`, `les_drive_db = 6–10 dB`.
2. Dial in the **rhythm** first: try `1/8`, `1/16`, `1/8T`, Euclidean hits `3`/`5`/`7`, and `seq_swing` `0–0.3`.
3. Dial in the **edge character**: short attack/release + `LeslieThenGate` for hard chops; longer release + `GateThenLeslie` for softer swirling pulses.
4. Dial in the **movement**: `Chorale` vs `Tremolo`, `les_sync_on`, `les_horn_doppler_ms`, `les_mic_spread_deg`, and `les_mic_distance`.
5. If a Hammond feels right but a Farfisa does not, switch `les_engine` to **`Farfisa`** or **`Hybrid`**.
6. If the target sound turns out to be a sequenced synth figure rather than a gated organ, note which modulation (e.g., per-step filter or ring-mod) is needed for a v2.

---

## Parameter Reference Summary

All exact parameter IDs are defined once in [ParamDefs.cpp](file:///e:/Codes/VSTProjects/RotoGate/src/core/ParamDefs.cpp) and never change (project compatibility).

- **Global:** `in_gain_db`, `out_gain_db`, `mix`, `order`, `bpm_source`, `manual_bpm`, `oversampling`, `bypass`
- **Leslie:** `les_enable`, `les_speed_mode`, `les_manual_hz`, `les_horn_slow_hz`, `les_horn_fast_hz`, `les_drum_ratio`, `les_counter_rotate`, `les_sync_on`, `les_sync_div`, `les_horn_accel_s`, `les_horn_decel_s`, `les_drum_accel_s`, `les_drum_decel_s`, `les_crossover_hz`, `les_input_mode`, `les_horn_doppler_ms`, `les_drum_doppler_ms`, `les_horn_am_depth`, `les_drum_am_depth`, `les_horn_directivity`, `les_horn_tone_front_hz`, `les_horn_tone_back_hz`, `les_mic_spread_deg`, `les_mic_distance`, `les_width`, `les_drive_db`, `les_drive_bias`, `les_room`, `les_horn_level_db`, `les_drum_level_db`, `les_cab_low_db`, `les_cab_high_db`, `les_mix`, `les_engine`
- **Farfisa:** `far_phaser_depth`, `far_phaser_center_hz`, `far_phaser_feedback`, `far_trem_depth`, `far_trem_hz_scale`
- **Gate Common:** `gate_enable`, `gate_mode`, `gate_depth`, `gate_range_db`, `gate_invert`, `gate_run_when_stopped`
- **Sequencer:** `seq_division`, `seq_steps`, `seq_source`, `seq_euclid_hits`, `seq_euclid_rotate`, `seq_swing`, `seq_gate_len`, `seq_attack_ms`, `seq_release_ms`, `seq_curve`, `seq_phase_offset`, `seq_phase_fine`, `seq_step_01`..`seq_step_32`
- **LFO:** `lfo_shape`, `lfo_sync`, `lfo_rate_hz`, `lfo_div`, `lfo_duty`, `lfo_phase`, `lfo_stereo_phase`, `lfo_smooth_ms`
- **Threshold:** `thr_threshold_db`, `thr_hysteresis_db`, `thr_attack_ms`, `thr_hold_ms`, `thr_release_ms`, `thr_lookahead_ms`, `thr_detector`, `thr_rms_ms`, `thr_sc_hp_hz`, `thr_sc_lp_hz`, `thr_stereo_link`, `thr_key_source`, `thr_listen`

See `docs/TEST_REPORT.md` for measured automated test results.
