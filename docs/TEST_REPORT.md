# RotoGate Automated Test Report

Generated from a real Release build using:
- **Compiler:** LLVM-MinGW Clang `23.1.8` (`x86_64-w64-windows-gnu`, `-O3` via CMake `Release`)
- **Build system:** CMake `4.5.2`, Ninja `1.13.2`
- **Test framework:** Catch2 `v3.16.1` via CTest
- **Targets executed locally:** `rotogate_core`, `rotogate_tests`, `rotogate_render`
- **Result:** **17 / 17 test cases passed (1,858 assertions, 9.71 s total)**

> **Note on VST3 target & T14:** JUCE 8 does not support MinGW on Windows (`juce_TargetPlatform.h`). The Windows `RotoGate.vst3` plugin target, `T14` (`TestPluginState.cpp`), and `pluginval` strictness level 5/10 are configured for **MSVC 2022** in `scripts/build.ps1`, `scripts/validate.ps1`, and `.github/workflows/build.yml`. The VST3 binary was **not** built or loaded in a DAW on this machine because Visual Studio 2022 Build Tools are not installed here.

---

## Core DSP & Engine Test Results

| # | Test | Measured Result | Pass Criterion | Status |
|---|---|---|---|---|
| T1 | Leslie brake | Envelope ripple: **`0.00542 dB`** (after 10 s settle, 3 kHz sine) | `< 0.1 dB` | PASS |
| T2 | Leslie AM | Peak freq: **`6.49997 Hz`** (`0.00050%` err vs `6.5 Hz`); `minErr = 0.0442 dB`, `maxErr = 0.0566 dB` | `< 2%` freq, `< 1.5 dB` env | PASS |
| T3 | Doppler | `D=0.45 ms`: **`55.64 Hz`** (expected `55.14 Hz`, **`0.919%` err**); `D=0`: **`0.0146%`** | `< 15%` err; `< 0.05%` at `D=0` | PASS |
| T4 | Rotor ramp | Max err H=`6.67e-7%`, D=`1.66e-6%`; accel T90 H=`0.8 s`, D=`3.0 s`; decel T90 H=`1.8 s`, D=`5.0 s` | `< 2%` curve, `< 5%` T90 | PASS |
| T5 | Sequencer 60 s | Active RMS err: **`1.04e-6 dB`**; inactive RMS: **`-200 dB`**; max boundary err: **`0.0625 ms`** | `< 0.5 dB`, `< -60 dB`, `< 1 ms` | PASS |
| T6 | Swing | `0.0`: `125.042 ms` (err `0.042 ms`); `0.3`: `143.792 ms` (err `0.042 ms`); `0.6`: `162.542 ms` (err `0.042 ms`); `1.0`: `187.542 ms` (err `0.042 ms`) | `< 1 ms` | PASS |
| T7 | Transport | PPQ jump realigns within 1 block (step 8 -> step 0); BPM `150` tracked; stopped free-runs / holds open | Exact behavior | PASS |
| T8 | LFO | Rate: **`4.00024 Hz`** (`0.00612%` err vs `4.0 Hz`); anti-phase `maxSumErr = 0` | `< 0.5%` | PASS |
| T9 | Threshold gate | First-sample burst amplitude: **`99.03%`**; gap RMS: **`-134.78 dBFS`** (noise `-70 dBFS`, range `-60 dB`) | `>= 90%`; `>= range - 3 dB` | PASS |
| T10 | Euclid | Exact counts & rotations 0..n for `(3,8)`, `(5,16)`, `(7,12)`, plus `(0,16)` and `(16,16)` | Match reference | PASS |
| T11 | Null | All 9 `(os, lookahead)` combos: `mix=0` err **`-300 dB`** (bit-exact); both disabled err **`-300 dB`** | `< -120 dBFS` | PASS |
| T12 | Latency | Reported == measured impulse latency: `os=0`: `0, 96, 480`; `os=1`: `11, 107, 491`; `os=2`: `15, 111, 495` samp | Exact match | PASS |
| T13 | Fuzz | **`600 s`** audio across `{44.1, 48, 96, 192}` kHz, random blocks `1..4096`, random params + NaN injection; finite, max peak `16.0` | No NaN/Inf, peak `<= 16` | PASS |
| T14 | State | Implemented in `tests/TestPluginState.cpp`; runs in MSVC/CI plugin build | Bit-identical restore | PENDING (MSVC/CI) |
| T15 | SR independence | `44.1`: H=`6.5`, LFO=`4.00015`; `48`: H=`6.5`, LFO=`4.00024`; `96`: H=`6.5`, LFO=`4.00024`; `192`: H=`6.5`, LFO=`4.00024` | Within tolerance | PASS |
| T16 | Performance | 20 s stereo (48 kHz, 256-sample blocks, Hybrid + SeqAndThreshold + 4x OS): `0.764 s` -> **`3.82%`** of one core | Soft target `< 5%` | PASS |
| M5 | Farfisa engine | Phaser sweep: **`[404.3, 2004.1] Hz`** (`depth=0.7, center=900 Hz`); HF tremolo peak: **`5.00031 Hz`** (target `5.0 Hz`) | Active sweep & rate match | PASS |

---

## Rendered Demo Files (`demos/`, 48 kHz, 24-bit stereo, 16 s)

| File | Preset / Signal | Peak (dBFS) | RMS (dBFS) |
|---|---|---|---|
| `organ_dry.wav` | Tonewheel organ dry (Am–F–C–G) | `-4.86` | `-16.12` |
| `farfisa_dry.wav` | Farfisa organ dry (Am–F–C–G) | `-9.02` | `-18.19` |
| `02_sum_pulse_a.wav` | Sum Pulse A (starting point) | `-4.53` | `-17.10` |
| `03_sum_pulse_b.wav` | Sum Pulse B (hard chop) | `-4.54` | `-17.38` |
| `04_offbeat_swirl.wav` | Off-beat Swirl | `-4.57` | `-19.67` |
| `06_triplet_sync.wav` | Triplet Rotor Sync | `-4.72` | `-17.77` |
| `09_farfisa_sphere.wav` | Farfisa Sphere | `-7.82` | `-21.22` |

Total registered parameters (`rotogate_render --list-params`): **118**.
