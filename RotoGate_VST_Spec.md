# RotoGate — Leslie + Gate VST3 Effect: Full Build Specification

> **Audience:** an autonomous coding agent. Read this whole document first, then execute the milestones in section 15 in order.
> **Owner's goal:** a VST3 *effect* for FL Studio (Windows 64-bit) that combines a rotary-speaker (Leslie) simulation with a rhythmic gate, inspired by the organ sound at the start of Pink Floyd's "Sum" (The Endless River, Side 2 Pt. 1). The owner could not get this sound from a Hammond or Farfisa plugin with ordinary Leslie/tremolo plugins.
> **Working name:** RotoGate (rename freely in one place: `PLUGIN_NAME` in CMake).
> **GUI:** functional, not pretty. **Parameter coverage:** as wide as possible for both Leslie and Gate.

---

## 0. Rules for the agent

1. Never claim something works unless you ran it and saw the output. Report real numbers from the tests in section 12.
2. Real-time safety is mandatory in `processBlock`: no heap allocation, no locks, no file/IO, no `std::function` creation, no exceptions. Pre-allocate everything in `prepareToPlay`.
3. Separate DSP from plugin glue: all DSP lives in a JUCE-light static library (`rotogate_core`) that takes a plain `struct` of parameter values. The plugin and the test/render tools both link it. This is what makes headless testing possible.
4. If your environment is not Windows, you still must build and run `rotogate_core`, the unit tests and the offline renderer. For the VST3 itself, add the GitHub Actions workflow in section 14 so the owner gets a Windows build artifact, and say clearly that the VST3 was not loaded in a DAW by you.
5. Keep parameter IDs exactly as given in sections 6–8 (they are saved in FL projects; renaming later breaks projects).
6. Commit after every milestone. Keep a `CHANGELOG.md` and a `docs/TEST_REPORT.md` that you regenerate from real test runs.

---

## 1. Background and what is (and is not) known about the target sound

Facts found while researching (use them as design inputs, not as guarantees):

- On "Sum", the credits list Rick Wright on **Farfisa organ** and piano, and David Gilmour on guitars, bass and **EMS VCS3**. The album was assembled from the 1993 Division Bell jam sessions.
- Descriptions of the track's opening mention rippling VCS3 synth figures, a Farfisa that "froths", and "repetitive psychedelic organ effects". The producer, Andy Jackson, said the old Farfisa was dug out and "does wacky stuff".
- No source found documents the exact signal chain of the opening. It is **unconfirmed** whether the pulsing is (a) a gated/chopped organ through a rotary speaker, (b) a sequenced VCS3 part, or (c) a mix. The Leslie+gate idea is the owner's hypothesis. Therefore the plugin must be **flexible enough to find the sound by ear**: many routing options, a sequencer gate, an LFO gate, a threshold gate, and a very tweakable rotor.
- A real Leslie has a horn (highs) and a drum/rotor (lows) split by a crossover around 800 Hz. Typical horn speeds: slow ("chorale") about 48 rpm (0.8 Hz), fast ("tremolo") about 380–400 rpm (about 6.3–6.7 Hz). The audible result is amplitude modulation + Doppler pitch modulation (vibrato/chorus-like) + phasing, plus amp overdrive.
- Farfisa organs of the era did not use a physical Leslie; their built-in "rotating speaker" effects were electronic (an 8-stage phaser plus high-frequency tremolo in the Sferasound unit). This is why a true Doppler Leslie on a Farfisa may not feel "right", so the plugin includes an optional **Farfisa-style engine** (section 6.7).

---

## 2. Deliverables

1. `RotoGate.vst3` (Windows x64, Release) — stereo effect.
2. `rotogate_core` static library (DSP, no plugin dependencies beyond `juce_dsp`/`juce_core`).
3. `rotogate_render` CLI: offline renderer + test-signal generator (section 11).
4. `rotogate_tests` (Catch2 + CTest) implementing section 12.
5. Scripts: `scripts/build.ps1`, `scripts/install_vst3.ps1`, `scripts/validate.ps1`, `scripts/render_demos.ps1`.
6. `.github/workflows/build.yml` (Windows build + tests + pluginval + artifact upload).
7. `README.md` (build, install, test, parameter reference) and `docs/TEST_REPORT.md`.

---

## 3. Tech stack and project layout

- **Framework:** JUCE 8 (latest stable 8.0.x tag; pin the exact tag in CMake, check the tag exists, do not guess). Fetch with `FetchContent`.
- **Language/tooling:** C++20, CMake >= 3.22, MSVC 2022 (Windows). Catch2 v3 via `FetchContent`. Optional: Ninja.
- **Plugin format:** VST3 only (FL Studio loads VST3). `COPY_PLUGIN_AFTER_BUILD FALSE` (copying to Program Files needs admin; use `install_vst3.ps1`).
- **JUCE modules:** `juce_audio_utils`, `juce_audio_processors`, `juce_dsp`, `juce_audio_formats` (renderer only), `juce_gui_basics`.
- **License note (tell the owner in README):** JUCE is dual-licensed (AGPLv3 or a JUCE licence). Personal/non-commercial use is fine; distributing closed-source or selling binaries requires the appropriate JUCE licence tier. Verify current terms on juce.com before distributing.

```
RotoGate/
  CMakeLists.txt
  src/core/
    Params.h              // plain struct EngineParams + enums + defaults
    Util.h                // dB, smoothing, fast approximations, denormal helpers
    Rotor.h/.cpp          // speed state machine + phase accumulators
    LeslieEngine.h/.cpp   // drive, crossover, horn/drum, mics, cabinet, room
    FarfisaEngine.h/.cpp  // phaser + HF tremolo alt engine
    Sequencer.h/.cpp      // tempo-synced step gate gain generator
    Euclid.h/.cpp
    LfoGate.h/.cpp
    ThresholdGate.h/.cpp
    GateEngine.h/.cpp     // combines the 3 sources, smoothing, stereo
    Transport.h           // struct TransportInfo {bpm, ppq, isPlaying, valid}
    RotoGateEngine.h/.cpp // full chain: order, mix, latency, dry delay
  src/plugin/
    ParameterLayout.h/.cpp  // APVTS layout built from one table
    PluginProcessor.h/.cpp
    Presets.h/.cpp
    PluginEditor.h/.cpp
    StepGrid.h/.cpp
  tools/render/main.cpp, Synth.h/.cpp, Wav.h/.cpp
  tests/  (Catch2 files, FakePlayHead, Analysis.h: FFT, Hilbert, envelope helpers)
  scripts/  .github/workflows/  docs/
```

---

## 4. Plugin I/O and host behavior

- Buses: main input stereo, main output stereo (same layout required). Optional **sidechain input** (stereo, disabled by default) used only by the Threshold gate when `thr_key_source = External`. If External is chosen but the bus is not enabled/connected, silently fall back to Internal.
- Sample rates 22.05–192 kHz; block sizes 1 to 8192 (including blocks larger than the prepared size; handle by chunking). Never assume constant block size.
- `getTailLengthSeconds()` returns 2.0 (room + rotor decay).
- **Latency:** `latency = oversamplingLatency (if oversampling on) + lookaheadSamples`. Report via `setLatencySamples`. When a parameter that changes latency is modified, update on the message thread (e.g. `AsyncUpdater`) — never call it from the audio thread. The dry path of the global Mix must be delayed by exactly the reported latency so `mix = 0` equals a pure delayed copy of the input.
- **Transport:** read `AudioPlayHead::getPosition()` once per block: BPM, PPQ position, `isPlaying`. Sequencer/LFO sync logic in section 7.2.
- Process with `juce::ScopedNoDenormals`. Sanitize NaN/Inf at input (replace with 0) and clamp final output to ±16 (about +24 dBFS) as a safety net only.
- Use `juce::SmoothedValue` (or equivalent, 10–30 ms) for all continuous gain/mix/frequency parameters that would click when changed.

---

## 5. Signal flow

```
in -> inGain -> [order switch] -> outGain -> Mix(dry/wet, dry delayed by latency) -> out

order = GateThenLeslie :  Gate -> Leslie
order = LeslieThenGate :  Leslie -> Gate

Leslie module:
  mono/dual-mono input -> drive (oversampled tanh) -> 4th-order LR crossover (default 800 Hz)
     high band -> HORN  : doppler delay + amplitude + angle-dependent lowpass, per mic
     low band  -> DRUM  : doppler delay + amplitude, per mic (counter-rotating by default)
  per mic: horn*level + drum*level -> cabinet shelves -> width -> room -> module Mix

Gate module:
  gain source = Sequencer | LFO | Threshold | Sequencer x Threshold
  -> depth/range/invert -> attack/release smoothing -> multiply audio
```

Why the order matters (explain in README): *Gate -> Leslie* lets the rotor smear and sustain the cut edges (softer, swirling pulses). *Leslie -> Gate* chops the already-swirling sound with hard rhythmic edges. The owner will likely audition both.

Control-signal alignment: any gain computed from un-delayed input (sequencer, LFO, threshold detector) must be delayed by the same number of samples as the audio it is applied to (lookahead, oversampling). Implement with a small control-rate delay line.

---

## 6. Leslie module

### 6.1 Rotor state

Two rotors: **horn** and **drum**. Each has speed `f` (Hz) and phase `theta` (cycles, wrapped to [0,1)).

Targets by `les_speed_mode`:

| Mode | Horn target | Drum target |
|---|---|---|
| Brake (0) | 0 | 0 |
| Chorale (1) | `les_horn_slow_hz` | horn target x `les_drum_ratio` |
| Tremolo (2) | `les_horn_fast_hz` | horn target x `les_drum_ratio` |
| Manual (3) | `les_manual_hz` | horn target x `les_drum_ratio` |

If `les_sync_on`: horn target = `1 / (divisionLengthInSeconds)` (one rotation per division, using host BPM), overriding the mode table (except Brake), clamped to [0.05, 14] Hz.

Inertia (per-sample exponential approach): `f += (target - f) * (1 - exp(-dt/tau))`, with `tau = T90 / ln(10)` where `T90` is the "time to 90 %" parameter. Use the **accel** time when `target > f`, the **decel** time otherwise, separately for horn and drum.

Phase: `theta += f * dt` (drum phase subtracts if `les_counter_rotate`).

### 6.2 Per-sample processing (mono-sum mode)

Input `x = (L + R) / 2` (mode `les_input_mode = MonoSum`) or process L and R separately with identical rotor phases (`DualMono`).

1. Drive: `y = tanh(k*(x + bias)) - tanh(k*bias)`, `k = db2lin(les_drive_db)`, followed by 20 Hz DC-blocker and gain compensation `1/max(1,sqrt(k))`-style so loudness stays roughly constant. Use `juce::dsp::Oversampling` (2x or 4x by `oversampling` param; IIR half-band) around the nonlinearity. Skip the nonlinearity when `les_drive_db == 0`.
2. Crossover: `juce::dsp::LinkwitzRileyFilter` (4th order), split at `les_crossover_hz` into `low` and `high`.
3. For each virtual microphone `m` in {A, B} at azimuth `phi_m = +/- les_mic_spread_deg/2` (convert to cycles):
   - **Horn**: `a = theta_h - phi_m`, `c = cos(2*pi*a)`.
     - Doppler delay (samples): `d = fs * 0.001 * D * (1 - c) + 2`, where `D = les_horn_doppler_ms` in ms (the delay swings between 0 and 2D, plus a 2-sample offset for the interpolator). Fractional delay with 3rd-order Lagrange (`juce::dsp::DelayLine<float, Lagrange3rd>`), max delay >= 4 ms.
     - Directivity: `g = ((1 + c)/2) ^ les_horn_directivity`.
     - Amplitude: `A_eff = les_horn_am_depth * (1 - 0.5 * les_mic_distance)`; `amp = (1 - A_eff) + A_eff * g`.
     - Shadow filter: one-pole lowpass whose cutoff is `fc = fc_back + (fc_front - fc_back) * g` (`les_horn_tone_back_hz`, `les_horn_tone_front_hz`), coefficient `1 - exp(-2*pi*fc/fs)`.
     - `horn_m = lowpass(delay(high)) * amp`.
   - **Drum**: same geometry with `theta_d`, `les_drum_doppler_ms`, fixed directivity exponent 1.0, `A_eff = les_drum_am_depth * (1 - 0.5*les_mic_distance)`, no shadow filter.
   - `mic_m = horn_m * db2lin(les_horn_level_db) + drum_m * db2lin(les_drum_level_db)`.
4. Cabinet colour: low shelf at 200 Hz (`les_cab_low_db`) and high shelf at 5 kHz (`les_cab_high_db`) on each mic.
5. Width: mid/side on (micA, micB): `side *= les_width` (0 = mono, 1 = natural, up to 1.5).
6. Room: `juce::dsp::Reverb`, room size small (about 0.25), damping about 0.6, wet level = `les_room` (0..1 mapped to 0..0.35). Dry level 1.
7. Module mix `les_mix` (equal-power) against the module input (aligned by latency).

In `DualMono`, the stereo mics are replaced by: L channel uses mic A, R channel uses mic B, each from its own input channel.

### 6.3 Behavior requirements (testable)

- Brake mode (after settling): output amplitude constant; no residual modulation.
- Peak instantaneous frequency deviation of a pure tone in the horn band = `2*pi * f_horn * D` (relative). Example: D = 0.45 ms, f = 6.5 Hz gives about +/-1.84 %.
- AM envelope min/max follow the formulas above.
- Speed ramps follow section 6.1 exactly.

### 6.4 Leslie parameters

| ID | Type | Range | Default | Notes |
|---|---|---|---|---|
| `les_enable` | bool | | on | |
| `les_speed_mode` | choice | Brake, Chorale, Tremolo, Manual | Tremolo | automatable (FL automation clip) |
| `les_manual_hz` | float | 0.1–12 (skew) | 3.0 | horn Hz in Manual |
| `les_horn_slow_hz` | float | 0.2–2.0 | 0.8 | |
| `les_horn_fast_hz` | float | 3.0–9.0 | 6.5 | |
| `les_drum_ratio` | float | 0.3–1.2 | 0.86 | drum speed = horn x ratio |
| `les_counter_rotate` | bool | | on | drum opposite to horn |
| `les_sync_on` | bool | | off | tempo-synced rotation |
| `les_sync_div` | choice | table in 7.1 | 1/8 | one rotation per division |
| `les_horn_accel_s` | float | 0.05–8 | 0.8 | time to 90 % when speeding up |
| `les_horn_decel_s` | float | 0.05–10 | 1.8 | |
| `les_drum_accel_s` | float | 0.05–10 | 3.0 | |
| `les_drum_decel_s` | float | 0.05–15 | 5.0 | |
| `les_crossover_hz` | float | 200–2000 (skew) | 800 | |
| `les_input_mode` | choice | MonoSum, DualMono | MonoSum | |
| `les_horn_doppler_ms` | float | 0–1.5 | 0.45 | D |
| `les_drum_doppler_ms` | float | 0–1.5 | 0.15 | |
| `les_horn_am_depth` | float | 0–1 | 0.6 | |
| `les_drum_am_depth` | float | 0–1 | 0.4 | |
| `les_horn_directivity` | float | 0.5–4 | 1.5 | beam sharpness |
| `les_horn_tone_front_hz` | float | 4000–20000 | 12000 | |
| `les_horn_tone_back_hz` | float | 1000–10000 | 3500 | |
| `les_mic_spread_deg` | float | 0–180 | 90 | |
| `les_mic_distance` | float | 0–1 | 0.5 | 0 close = more AM |
| `les_width` | float | 0–1.5 | 1.0 | |
| `les_drive_db` | float | 0–30 | 6 | |
| `les_drive_bias` | float | 0–1 | 0.1 | asymmetry |
| `les_room` | float | 0–1 | 0.12 | |
| `les_horn_level_db` | float | -12–+12 | 0 | |
| `les_drum_level_db` | float | -12–+12 | 0 | |
| `les_cab_low_db` | float | -12–+12 | 0 | |
| `les_cab_high_db` | float | -12–+12 | 0 | |
| `les_mix` | float % | 0–100 | 100 | module wet/dry |
| `les_engine` | choice | Rotary, Farfisa, Hybrid | Rotary | section 6.7 |

### 6.7 Farfisa-style engine (optional but implement; Milestone 5)

`les_engine = Farfisa`: replaces the Doppler rotor with an 8-stage first-order all-pass phaser (centre sweep driven by the horn rotor phase through a sine LFO, sweep range about 300–3000 Hz) plus a high-frequency tremolo (amplitude LFO on the band above the crossover). `Hybrid` = Rotary and Farfisa summed 50/50 (level-compensated). Parameters:

| ID | Range | Default |
|---|---|---|
| `far_phaser_depth` | 0–1 | 0.7 |
| `far_phaser_center_hz` | 200–4000 | 900 |
| `far_phaser_feedback` | -0.9–0.9 | 0.3 |
| `far_trem_depth` | 0–1 | 0.5 |
| `far_trem_hz_scale` | 0.5–2 | 1.0 (multiplies horn speed for the LFO rate) |

The Farfisa engine follows the same speed mode/inertia/sync as the Leslie rotors.

---

## 7. Gate module

### 7.1 Division table (used by sequencer, LFO sync, rotor sync)

| Label | Length in quarter notes |
|---|---|
| 1/1 | 4 |
| 1/2 | 2 |
| 1/4 | 1 |
| 1/4T | 2/3 |
| 1/8 | 0.5 |
| 1/8. | 0.75 |
| 1/8T | 1/3 |
| 1/16 | 0.25 |
| 1/16. | 0.375 |
| 1/16T | 1/6 |
| 1/32 | 0.125 |
| 1/32T | 1/12 |

### 7.2 Transport and clock

- `bpm`: host BPM if `bpm_source = Host` and valid, otherwise `manual_bpm`.
- Maintain an internal `ppq` accumulator advancing `bpm/60/fs` per sample.
- If host is playing and provides PPQ: at each block start compare with the internal accumulator; if the difference is larger than 1 ms equivalent (or the host loops/jumps), hard-resync to the host value. Otherwise keep the continuous internal value (avoids jitter).
- If host is **not** playing (or provides no PPQ): free-run the internal clock so the gate keeps pulsing while auditioning in FL. Option `gate_run_when_stopped` (default on); when off, the gate stays open when stopped.

### 7.3 Sequencer gate

- Step length `S` (quarter notes) from `seq_division`. Pattern length `seq_steps` (1–32). Global step position `p = ppq / S + seq_phase_offset + seq_phase_fine`, step index `i = floor(p) mod seq_steps`.
- **Swing** `seq_swing` in [0,1]: with `o = swing * 0.5`, in each pair of steps the boundaries are at 0, `(1+o)`, 2 (units of S). Local phase inside a step is normalized to 0..1 within that (possibly stretched/shrunk) step.
- Step level: manual pattern `seq_step_01..32` (0–1) or, when `seq_source = Euclid`, a level of 1 on Euclidean hits (`seq_euclid_hits` over `seq_steps`, rotated by `seq_euclid_rotate`; Bjorklund/Bresenham style) and 0 elsewhere.
- Raw gain target: `level` while `localPhase < seq_gate_len`, else 0 (inactive steps: 0). When consecutive steps are active and `seq_gate_len = 100 %`, the gate stays open across the boundary (legato).
- Smoothing: one-pole attack (`seq_attack_ms`) when the target rises, release (`seq_release_ms`) when it falls; `seq_curve` in [-1,1] applies `g -> g^(2^(2*curve))` to the smoothed value (0 = linear).

| ID | Range | Default |
|---|---|---|
| `seq_division` | table 7.1 | 1/16 |
| `seq_steps` | int 1–32 | 16 |
| `seq_source` | Manual, Euclid | Manual |
| `seq_euclid_hits` | int 0–32 | 5 |
| `seq_euclid_rotate` | int 0–31 | 0 |
| `seq_swing` | 0–1 | 0 |
| `seq_gate_len` | 5–100 % | 60 |
| `seq_attack_ms` | 0.1–200 (skew) | 3 |
| `seq_release_ms` | 1–1000 (skew) | 60 |
| `seq_curve` | -1–1 | 0 |
| `seq_phase_offset` | int -16–16 steps | 0 |
| `seq_phase_fine` | -0.5–0.5 step | 0 |
| `seq_step_01` … `seq_step_32` | 0–1 | 1.0 each |

### 7.4 LFO gate

`u in [0,1]` from the shape, then `g_raw = u`. Shapes: Square (with `lfo_duty`), Sine, Triangle (duty = skew), SawUp, SawDown, SampleAndHold (deterministic PRNG seeded by a fixed seed so renders are repeatable). Rate: free (`lfo_rate_hz`) or synced (`lfo_div`, phase locked to PPQ so it is bar-aligned). `lfo_stereo_phase` offsets the right channel (0–180 deg) for ping-pong gating (the only gate mode that is allowed to differ per channel). `lfo_smooth_ms` low-passes edges (anti-click).

| ID | Range | Default |
|---|---|---|
| `lfo_shape` | Square, Sine, Triangle, SawUp, SawDown, S&H | Square |
| `lfo_sync` | bool | on |
| `lfo_rate_hz` | 0.05–30 (skew) | 4 |
| `lfo_div` | table 7.1 | 1/8 |
| `lfo_duty` | 5–95 % | 50 |
| `lfo_phase` | 0–360 deg | 0 |
| `lfo_stereo_phase` | 0–180 deg | 0 |
| `lfo_smooth_ms` | 0–100 | 2 |

### 7.5 Threshold gate (classic dynamics gate)

Detector on the key signal (internal = the gate input; external = sidechain bus), optional key filters (HP/LP), Peak or RMS detector, hysteresis (open at `thr_threshold_db`, close at `thr_threshold_db - thr_hysteresis_db`), hold timer, attack/release smoothing of the gain, lookahead delay on the audio path (and on any other control signals combined with it), stereo link (max of channels) or per-channel. `thr_listen` outputs the filtered key signal.

| ID | Range | Default |
|---|---|---|
| `thr_threshold_db` | -80–0 | -30 |
| `thr_hysteresis_db` | 0–24 | 4 |
| `thr_attack_ms` | 0.01–100 (skew) | 1 |
| `thr_hold_ms` | 0–1000 | 30 |
| `thr_release_ms` | 1–2000 (skew) | 120 |
| `thr_lookahead_ms` | choice: 0, 1, 2, 5, 10 | 2 |
| `thr_detector` | Peak, RMS | Peak |
| `thr_rms_ms` | 1–100 | 10 |
| `thr_sc_hp_hz` | 20–2000 | 80 |
| `thr_sc_lp_hz` | 1000–20000 | 20000 |
| `thr_stereo_link` | bool | on |
| `thr_key_source` | Internal, External | Internal |
| `thr_listen` | bool | off |

### 7.6 Gate combination and common controls

`gate_mode`: Sequencer, LFO, Threshold, SeqAndThreshold (product of the two gains). Common:

| ID | Range | Default |
|---|---|---|
| `gate_enable` | bool | on |
| `gate_mode` | choice | Sequencer |
| `gate_depth` | 0–100 % | 100 |
| `gate_range_db` | -80–0 (at -80 treat as -inf) | -80 |
| `gate_invert` | bool | off |
| `gate_run_when_stopped` | bool | on |

Final gain: `g_final = depth * (range_lin + (1 - range_lin) * g) + (1 - depth)`, where `g` is the combined smoothed gate gain (inverted as `1 - g` first if `gate_invert`).

---

## 8. Global parameters

| ID | Range | Default |
|---|---|---|
| `in_gain_db` | -24–+24 | 0 |
| `out_gain_db` | -24–+12 | 0 |
| `mix` | 0–100 % (equal-power) | 100 |
| `order` | GateThenLeslie, LeslieThenGate | GateThenLeslie |
| `bpm_source` | Host, Manual | Host |
| `manual_bpm` | 20–300 | 120 |
| `oversampling` | Off, 2x, 4x | 2x |

Host bypass: expose the standard bypass parameter via `getBypassParameter()`.

---

## 9. Editor (simple, functional)

- `juce::TabbedComponent` with tabs **Global**, **Leslie**, **Gate**; resizable (min 720x520). All controls via APVTS attachments (`SliderAttachment`, `ComboBoxAttachment`, `ButtonAttachment`), grouped with labels and units, double-click resets to default, tooltips on every control.
- **Gate tab** includes `StepGrid`: a 32-bar component (bars beyond `seq_steps` greyed), click/drag edits `seq_step_NN` using begin/endChangeGesture; current playing step highlighted (read from an atomic updated by the audio thread).
- Small live readouts (atomics): horn Hz, drum Hz, gate gain bar, current BPM and transport state.
- Preset dropdown wired to the host program list (`getNumPrograms`, `setCurrentProgram`, `getProgramName`), plus "Reset to Init".
- No custom graphics required.

---

## 10. Factory presets

Implement in `Presets.cpp` as tables of `{paramID, value}` overrides on top of defaults:

1. **Init** — defaults.
2. **Sum Pulse A (starting point)** — GateThenLeslie, sequencer 1/16, 16 steps, gate_len 55 %, Tremolo, drive 8 dB.
3. **Sum Pulse B (hard chop)** — LeslieThenGate, 1/8, steps 8, release 25 ms.
4. **Off-beat Swirl** — pattern 0,1,0,1…, Chorale, accel 1.5 s.
5. **Euclid 5/16 Chorale**.
6. **Triplet Rotor Sync** — `les_sync_on`, 1/8T, sequencer 1/8T.
7. **Threshold Organ Chop** — mode Threshold, -30 dB, hold 40 ms.
8. **Auto-pan Gate (LFO)** — LFO square, stereo phase 180.
9. **Farfisa Sphere** — engine Farfisa.
10. **Slow Cloud** — Brake->Chorale, long accel, heavy room.

Presets 2–3 are *guesses*, not reproductions of the original track. Mark them clearly as "starting points".

---

## 11. Offline renderer and test-signal generator (`rotogate_render`)

Purpose: let the owner and the agent hear and measure the effect without a DAW.

```
rotogate_render --in file.wav | --synth organ|farfisa|sine:1000|noise|bursts
                --out out.wav --seconds 16 --sr 48000 --block 512
                --bpm 120 --playing 1 [--start-ppq 0]
                --preset "Sum Pulse A (starting point)"
                --set seq_division=7 --set les_speed_mode=2
                --auto "4.0:les_speed_mode=1" --auto "8.0:gate_mode=1"
                --list-params
```

- Uses the **same** `RotoGateEngine` as the plugin (with the fake transport).
- `--synth organ`: additive tonewheel-style organ (drawbars 888000000-like), sustained chords Am – F – C – G, 4 bars each.
- `--synth farfisa`: brighter reedy waveform with 8'+4'+2' registers, same chords.
- `--auto "time:param=value"` applies parameter changes at that time (used for speed-ramp tests).
- `scripts/render_demos.ps1` writes into `demos/`: dry chord loop (for dragging into FL as audio), and processed versions with presets 2, 3, 4, 6, 9 at 120 BPM.

---

## 12. Automated tests (Catch2 + CTest)

Provide `tests/Analysis.h` (FFT, analytic signal via Hilbert, envelope, instantaneous frequency) and `FakePlayHead` (BPM, PPQ, playing, looping/jumps).

| # | Test | Pass criterion |
|---|---|---|
| T1 | Leslie brake | After 10 s settle, 3 kHz sine envelope ripple < 0.1 dB |
| T2 | Leslie AM | In Tremolo, envelope-spectrum peak within 2 % of `les_horn_fast_hz`; envelope min/max within 1.5 dB of values predicted by the 6.2 formulas |
| T3 | Doppler | Peak instantaneous-frequency deviation of 3 kHz tone within 15 % of `2*pi*f_horn*D*f0`; with `D=0` deviation < 0.05 % |
| T4 | Rotor ramp | Rotor Hz follows `target*(1-exp(-t/tau))` within 2 %; T90 matches parameter within 5 % (accel and decel, horn and drum) |
| T5 | Sequencer timing | 120 BPM, 1/16, pattern 1,0,1,0: step = 125 ms; active-step RMS within 0.5 dB of ungated (central 80 %); inactive RMS < -60 dB; boundaries within 1 ms over 60 s |
| T6 | Swing | Odd-step onset offset equals `swing*0.5*S` within 1 ms |
| T7 | Transport | PPQ jump/loop: pattern realigns within one block; host BPM change tracked; stopped transport free-runs (or holds open when `gate_run_when_stopped` off) |
| T8 | LFO | Synced 1/8 at 120 BPM = 4 Hz within 0.5 %; stereo phase 180 gives anti-phase gains |
| T9 | Threshold gate | 1 kHz -10 dBFS bursts over -70 dB noise, threshold -30: burst onset first-sample amplitude >= 90 % with lookahead >= attack; gaps attenuated >= `range - 3` dB |
| T10 | Euclid | Hit counts and rotation match reference patterns for (3,8), (5,16), (7,12), rotations 0..n |
| T11 | Null | Both modules disabled or `mix = 0`: output equals input delayed by reported latency, error < -120 dBFS (all oversampling modes) |
| T12 | Latency | Reported latency equals measured latency of an impulse through the dry path |
| T13 | Fuzz | 10 min of audio: random parameter changes every block, random block sizes 1..4096, SR in {44.1, 48, 96, 192} kHz: no NaN/Inf, no asserts, peak < 16 |
| T14 | State | Randomize params -> `getStateInformation` -> new instance `setStateInformation`: all params equal; processed output bit-identical for identical input |
| T15 | SR independence | Gate timing and rotor Hz identical (within tolerance) at 44.1/48/96/192 kHz |
| T16 | Performance | Stereo, 48 kHz, 256-sample blocks, all features, 4x oversampling: report CPU as percent of one core (soft target < 5 % on a modern CPU) |

Write results (numbers, not just pass/fail) to `docs/TEST_REPORT.md`.

---

## 13. Plugin validation and manual FL Studio test

### 13.1 pluginval (automated)

Download pluginval (Tracktion) and run headless against the built VST3:

```
pluginval --strictness-level 5 --validate "build\RotoGate_artefacts\Release\VST3\RotoGate.vst3"
```

(Newer pluginval versions use `pluginval validate --strictness-level 5 <plugin>`; older ones use `--validate`. Detect which one works.) Must pass at level 5; try level 10 and fix what is reasonable. `scripts/validate.ps1` wraps this and returns a non-zero exit code on failure. Also run JUCE `AudioPluginHost` for a quick manual load.

### 13.2 FL Studio manual checklist (owner does this; include in README)

1. Install: run `scripts\install_vst3.ps1` as Administrator (copies to `C:\Program Files\Common Files\VST3`). Prefer the default VST3 folder; FL's custom-path handling for VST3 is unreliable.
2. FL Studio: Options > Manage plugins; enable **Verify plugins** (needed so `.vst3` files are scanned); Start scan. Find RotoGate under Plugin database > Installed > Effects.
3. Load a dry chord loop (`demos\organ_dry.wav`) on an audio track, put RotoGate in the mixer insert. Press Play and listen.
4. Tempo sync: change project BPM, loop the playlist, jump the playhead; the pulses must stay on the grid. Stop playback: pulses keep running (default) or stay open (option off).
5. Automation: right-click `les_speed_mode`, `gate_mode`, `mix` > Create automation clip; verify smooth rotor acceleration on the speed switch.
6. Save project, close, reopen: parameters and step pattern restored. Browse presets from the plugin's preset/program menu.
7. Render to WAV in FL; the render must match realtime playback rhythm exactly.
8. Stress: 5+ instances, buffer sizes 64–2048, sample rates 44.1/48/96 kHz, no clicks or CPU spikes. Check latency compensation by duplicating a track, inverting polarity, and setting `mix = 0` — silence expected.
9. Report anything odd with plugin version, FL version, buffer size.

---

## 14. Build, CI, scripts

- `scripts/build.ps1`: configure `cmake -S . -B build -G "Visual Studio 17 2022" -A x64`, build Release, run `ctest -C Release --output-on-failure`.
- `scripts/install_vst3.ps1`: copy the `.vst3` bundle to `$env:CommonProgramFiles\VST3\` (requires admin; fail with a clear message otherwise).
- `.github/workflows/build.yml` on `windows-latest`: build, run tests, download and run pluginval at level 5, upload `RotoGate.vst3` and `docs/TEST_REPORT.md` as artifacts. Add a Linux job that builds `rotogate_core` + tests + renderer only.
- CMake: `juce_add_plugin(RotoGate FORMATS VST3 PRODUCT_NAME "RotoGate" COMPANY_NAME "<owner>" PLUGIN_MANUFACTURER_CODE Rtgt PLUGIN_CODE Rg01 IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE VST3_CATEGORIES "Fx Modulation" COPY_PLUGIN_AFTER_BUILD FALSE)`. Do not use `/fp:fast` (it breaks NaN/denormal handling); keep MSVC's default `/fp:precise`.

---

## 15. Milestones (execute in order; each ends with green tests and a commit)

- **M0 Skeleton:** CMake, JUCE fetch, empty effect passes `pluginval` level 5. Parameter layout generated from one table (ID, name, range, default, unit, type) shared by processor, presets and renderer.
- **M1 Rotor + Leslie core:** Rotor, crossover, horn/drum, mics, drive, cabinet, width, room; tests T1–T4, T11 (Leslie only).
- **M2 Gate core:** Transport clock, Sequencer, Euclid, LFO, Threshold, combination, smoothing; tests T5–T10.
- **M3 Chain and host behavior:** order switch, mix, latency reporting, control alignment, oversampling; tests T11–T15; state save/restore; presets.
- **M4 Renderer and demos:** `rotogate_render`, synths, `render_demos.ps1`; run T16 and write `TEST_REPORT.md`.
- **M5 Farfisa engine:** section 6.7 with tests (phaser notch sweep frequency range, tremolo rate).
- **M6 Editor:** tabs, StepGrid, readouts; re-run pluginval at levels 5 and 10; finalize README.

**Definition of done:** all tests green with numbers in the report; pluginval level 5 passes; VST3 artifact available for Windows; README explains install, FL scan steps, parameters and the "Gate->Leslie vs Leslie->Gate" difference.

---

## 16. Parameter-tuning guide for the owner (put in README)

Because the original chain is unconfirmed, tune by ear in this order:
1. Set `order = GateThenLeslie`, mode Sequencer, 1/16, 16 steps, 55 % gate length; Leslie Tremolo, drive 6–10 dB. Listen for the pulsing rhythm.
2. Match the **rhythm** first: try 1/8, 1/16, 1/8T, Euclid hits 3/5/7, swing 0–0.3.
3. Match the **edge character**: hard chop = short attack/release and `LeslieThenGate`; soft swirl = longer release and `GateThenLeslie`.
4. Match the **movement**: Chorale vs Tremolo, rotor sync on/off, horn Doppler depth, `les_mic_spread_deg`, `les_mic_distance`.
5. If a Hammond sounds right but a Farfisa does not, try `les_engine = Farfisa` or `Hybrid`.
6. If the original part is actually a sequenced synth figure rather than a gated organ, the gate alone will not reproduce it; note which feature is missing (per-step filter/ring-mod are good candidates for a version 2).

## 17. Out of scope (ideas for v2)

Per-step pitch/filter/ring-mod (VCS3-style), gate-envelope-to-rotor-speed modulation, MIDI-triggered gate, CLAP/AU formats, resizable vector GUI, preset file import/export.
