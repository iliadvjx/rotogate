#include "ParamDefs.h"
#include "Util.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace rotogate
{

namespace
{

const char* const kOrderChoices[] = { "GateThenLeslie", "LeslieThenGate" };
const char* const kBpmSourceChoices[] = { "Host", "Manual" };
const char* const kOversamplingChoices[] = { "Off", "2x", "4x" };
const char* const kSpeedModeChoices[] = { "Brake", "Chorale", "Tremolo", "Manual" };
const char* const kInputModeChoices[] = { "MonoSum", "DualMono" };
const char* const kEngineChoices[] = { "Rotary", "Farfisa", "Hybrid" };
const char* const kGateModeChoices[] = { "Sequencer", "LFO", "Threshold", "SeqAndThreshold" };
const char* const kSeqSourceChoices[] = { "Manual", "Euclid" };
const char* const kLfoShapeChoices[] = { "Square", "Sine", "Triangle", "SawUp", "SawDown", "S&H" };
const char* const kLookaheadChoices[] = { "0 ms", "1 ms", "2 ms", "5 ms", "10 ms" };
const char* const kDetectorChoices[] = { "Peak", "RMS" };
const char* const kKeySourceChoices[] = { "Internal", "External" };

const char* const kSeqStepIds[32] = {
    "seq_step_01", "seq_step_02", "seq_step_03", "seq_step_04",
    "seq_step_05", "seq_step_06", "seq_step_07", "seq_step_08",
    "seq_step_09", "seq_step_10", "seq_step_11", "seq_step_12",
    "seq_step_13", "seq_step_14", "seq_step_15", "seq_step_16",
    "seq_step_17", "seq_step_18", "seq_step_19", "seq_step_20",
    "seq_step_21", "seq_step_22", "seq_step_23", "seq_step_24",
    "seq_step_25", "seq_step_26", "seq_step_27", "seq_step_28",
    "seq_step_29", "seq_step_30", "seq_step_31", "seq_step_32"
};

const char* const kSeqStepNames[32] = {
    "Step 01", "Step 02", "Step 03", "Step 04",
    "Step 05", "Step 06", "Step 07", "Step 08",
    "Step 09", "Step 10", "Step 11", "Step 12",
    "Step 13", "Step 14", "Step 15", "Step 16",
    "Step 17", "Step 18", "Step 19", "Step 20",
    "Step 21", "Step 22", "Step 23", "Step 24",
    "Step 25", "Step 26", "Step 27", "Step 28",
    "Step 29", "Step 30", "Step 31", "Step 32"
};

#define RG_FLOAT(id, name, unit, tip, grp, mn, mx, def, step, skew, lat, member) \
    ParamDef { id, name, unit, tip, grp, ParamType::Float, mn, mx, def, step, skew, nullptr, 0, lat, \
        [](const EngineParams& p) -> float { return p.member; }, \
        [](EngineParams& p, float v) { p.member = v; } }

#define RG_INT(id, name, unit, tip, grp, mn, mx, def, member) \
    ParamDef { id, name, unit, tip, grp, ParamType::Int, static_cast<float>(mn), static_cast<float>(mx), static_cast<float>(def), 1.0f, 1.0f, nullptr, 0, false, \
        [](const EngineParams& p) -> float { return static_cast<float>(p.member); }, \
        [](EngineParams& p, float v) { p.member = static_cast<int>(std::lround(v)); } }

#define RG_BOOL(id, name, tip, grp, def, member) \
    ParamDef { id, name, "", tip, grp, ParamType::Bool, 0.0f, 1.0f, (def) ? 1.0f : 0.0f, 1.0f, 1.0f, nullptr, 0, false, \
        [](const EngineParams& p) -> float { return p.member ? 1.0f : 0.0f; }, \
        [](EngineParams& p, float v) { p.member = (v >= 0.5f); } }

#define RG_CHOICE_N(id, name, tip, grp, choicesPtr, count, def, lat, member) \
    ParamDef { id, name, "", tip, grp, ParamType::Choice, 0.0f, static_cast<float>((count) - 1), static_cast<float>(def), 1.0f, 1.0f, choicesPtr, static_cast<int>(count), lat, \
        [](const EngineParams& p) -> float { return static_cast<float>(p.member); }, \
        [](EngineParams& p, float v) { p.member = static_cast<int>(std::lround(v)); } }

#define RG_CHOICE(id, name, tip, grp, choicesArr, def, lat, member) \
    RG_CHOICE_N(id, name, tip, grp, choicesArr, sizeof(choicesArr) / sizeof(choicesArr[0]), def, lat, member)

template <int Idx>
ParamDef makeSeqStepDef()
{
    return ParamDef {
        kSeqStepIds[Idx],
        kSeqStepNames[Idx],
        "",
        "Sequencer step level (0..1)",
        ParamGroup::Sequencer,
        ParamType::Float,
        0.0f, 1.0f, 1.0f, 0.01f, 1.0f,
        nullptr, 0, false,
        [](const EngineParams& p) -> float { return p.seqStepsLevel[static_cast<size_t>(Idx)]; },
        [](EngineParams& p, float v) { p.seqStepsLevel[static_cast<size_t>(Idx)] = v; }
    };
}

std::vector<ParamDef> buildParamDefs()
{
    std::vector<ParamDef> d;
    d.reserve(105);

    // ---- Global (Section 8) ----
    d.push_back(RG_FLOAT("in_gain_db", "Input Gain", "dB", "Input gain before processing", ParamGroup::Global, -24.0f, 24.0f, 0.0f, 0.1f, 1.0f, false, inGainDb));
    d.push_back(RG_FLOAT("out_gain_db", "Output Gain", "dB", "Output gain after processing", ParamGroup::Global, -24.0f, 12.0f, 0.0f, 0.1f, 1.0f, false, outGainDb));
    d.push_back(RG_FLOAT("mix", "Mix", "%", "Global dry/wet mix (equal-power, dry latency-aligned)", ParamGroup::Global, 0.0f, 100.0f, 100.0f, 0.1f, 1.0f, false, mixPct));
    d.push_back(RG_CHOICE("order", "Signal Order", "Gate->Leslie smears cuts; Leslie->Gate chops swirl", ParamGroup::Global, kOrderChoices, 0, false, order));
    d.push_back(RG_CHOICE("bpm_source", "BPM Source", "Use host tempo or manual BPM", ParamGroup::Global, kBpmSourceChoices, 0, false, bpmSource));
    d.push_back(RG_FLOAT("manual_bpm", "Manual BPM", "BPM", "Manual tempo when BPM Source is Manual or host invalid", ParamGroup::Global, 20.0f, 300.0f, 120.0f, 0.1f, 1.0f, false, manualBpm));
    d.push_back(RG_CHOICE("oversampling", "Oversampling", "Oversampling factor for Leslie drive stage", ParamGroup::Global, kOversamplingChoices, 1, true, oversampling));
    d.push_back(RG_BOOL("bypass", "Bypass", "Host bypass (latency-compensated pass-through)", ParamGroup::Global, false, bypass));

    // ---- Leslie (Section 6.4) ----
    d.push_back(RG_BOOL("les_enable", "Leslie Enable", "Enable rotary/Farfisa module", ParamGroup::Leslie, true, lesEnable));
    d.push_back(RG_CHOICE("les_speed_mode", "Speed Mode", "Brake, Chorale (slow), Tremolo (fast), or Manual Hz", ParamGroup::Leslie, kSpeedModeChoices, 2, false, lesSpeedMode));
    d.push_back(RG_FLOAT("les_manual_hz", "Manual Horn Hz", "Hz", "Horn speed in Manual mode", ParamGroup::Leslie, 0.1f, 12.0f, 3.0f, 0.01f, 0.45f, false, lesManualHz));
    d.push_back(RG_FLOAT("les_horn_slow_hz", "Horn Slow Hz", "Hz", "Chorale horn speed (default ~48 RPM)", ParamGroup::Leslie, 0.2f, 2.0f, 0.8f, 0.01f, 1.0f, false, lesHornSlowHz));
    d.push_back(RG_FLOAT("les_horn_fast_hz", "Horn Fast Hz", "Hz", "Tremolo horn speed (default ~390 RPM)", ParamGroup::Leslie, 3.0f, 9.0f, 6.5f, 0.01f, 1.0f, false, lesHornFastHz));
    d.push_back(RG_FLOAT("les_drum_ratio", "Drum Ratio", "x", "Drum speed relative to horn speed", ParamGroup::Leslie, 0.3f, 1.2f, 0.86f, 0.01f, 1.0f, false, lesDrumRatio));
    d.push_back(RG_BOOL("les_counter_rotate", "Counter-Rotate", "Drum rotates opposite to horn", ParamGroup::Leslie, true, lesCounterRotate));
    d.push_back(RG_BOOL("les_sync_on", "Rotor Tempo Sync", "Sync horn rotation rate to host BPM division", ParamGroup::Leslie, false, lesSyncOn));
    d.push_back(RG_CHOICE_N("les_sync_div", "Rotor Sync Div", "One horn rotation per rhythmic division", ParamGroup::Leslie, kDivisionNames.data(), kNumDivisions, 4, false, lesSyncDiv));
    d.push_back(RG_FLOAT("les_horn_accel_s", "Horn Accel", "s", "Time to reach 90% speed when speeding up", ParamGroup::Leslie, 0.05f, 8.0f, 0.8f, 0.01f, 0.45f, false, lesHornAccelS));
    d.push_back(RG_FLOAT("les_horn_decel_s", "Horn Decel", "s", "Time to reach 90% speed when slowing down", ParamGroup::Leslie, 0.05f, 10.0f, 1.8f, 0.01f, 0.45f, false, lesHornDecelS));
    d.push_back(RG_FLOAT("les_drum_accel_s", "Drum Accel", "s", "Drum time to reach 90% speed when speeding up", ParamGroup::Leslie, 0.05f, 10.0f, 3.0f, 0.01f, 0.45f, false, lesDrumAccelS));
    d.push_back(RG_FLOAT("les_drum_decel_s", "Drum Decel", "s", "Drum time to reach 90% speed when slowing down", ParamGroup::Leslie, 0.05f, 15.0f, 5.0f, 0.01f, 0.45f, false, lesDrumDecelS));
    d.push_back(RG_FLOAT("les_crossover_hz", "Crossover", "Hz", "4th-order Linkwitz-Riley horn/drum split frequency", ParamGroup::Leslie, 200.0f, 2000.0f, 800.0f, 1.0f, 0.5f, false, lesCrossoverHz));
    d.push_back(RG_CHOICE("les_input_mode", "Input Mode", "MonoSum feeds both mics from (L+R)/2; DualMono splits L/R", ParamGroup::Leslie, kInputModeChoices, 0, false, lesInputMode));
    d.push_back(RG_FLOAT("les_horn_doppler_ms", "Horn Doppler", "ms", "Horn Doppler delay excursion D", ParamGroup::Leslie, 0.0f, 1.5f, 0.45f, 0.005f, 1.0f, false, lesHornDopplerMs));
    d.push_back(RG_FLOAT("les_drum_doppler_ms", "Drum Doppler", "ms", "Drum Doppler delay excursion D", ParamGroup::Leslie, 0.0f, 1.5f, 0.15f, 0.005f, 1.0f, false, lesDrumDopplerMs));
    d.push_back(RG_FLOAT("les_horn_am_depth", "Horn AM Depth", "", "Horn amplitude modulation depth", ParamGroup::Leslie, 0.0f, 1.0f, 0.6f, 0.01f, 1.0f, false, lesHornAmDepth));
    d.push_back(RG_FLOAT("les_drum_am_depth", "Drum AM Depth", "", "Drum amplitude modulation depth", ParamGroup::Leslie, 0.0f, 1.0f, 0.4f, 0.01f, 1.0f, false, lesDrumAmDepth));
    d.push_back(RG_FLOAT("les_horn_directivity", "Horn Directivity", "", "Beam sharpness exponent for horn", ParamGroup::Leslie, 0.5f, 4.0f, 1.5f, 0.01f, 1.0f, false, lesHornDirectivity));
    d.push_back(RG_FLOAT("les_horn_tone_front_hz", "Horn Tone Front", "Hz", "Shadow lowpass cutoff facing microphone", ParamGroup::Leslie, 4000.0f, 20000.0f, 12000.0f, 10.0f, 0.5f, false, lesHornToneFrontHz));
    d.push_back(RG_FLOAT("les_horn_tone_back_hz", "Horn Tone Back", "Hz", "Shadow lowpass cutoff facing away from microphone", ParamGroup::Leslie, 1000.0f, 10000.0f, 3500.0f, 10.0f, 0.5f, false, lesHornToneBackHz));
    d.push_back(RG_FLOAT("les_mic_spread_deg", "Mic Spread", "deg", "Angle between virtual mics A and B", ParamGroup::Leslie, 0.0f, 180.0f, 90.0f, 0.5f, 1.0f, false, lesMicSpreadDeg));
    d.push_back(RG_FLOAT("les_mic_distance", "Mic Distance", "", "0 = close (strong AM), 1 = far (subtle AM)", ParamGroup::Leslie, 0.0f, 1.0f, 0.5f, 0.01f, 1.0f, false, lesMicDistance));
    d.push_back(RG_FLOAT("les_width", "Stereo Width", "", "Mid/Side width scaling (0 = mono, 1 = natural)", ParamGroup::Leslie, 0.0f, 1.5f, 1.0f, 0.01f, 1.0f, false, lesWidth));
    d.push_back(RG_FLOAT("les_drive_db", "Drive", "dB", "Leslie amp tanh overdrive amount", ParamGroup::Leslie, 0.0f, 30.0f, 6.0f, 0.1f, 1.0f, false, lesDriveDb));
    d.push_back(RG_FLOAT("les_drive_bias", "Drive Bias", "", "Asymmetry bias for even harmonics", ParamGroup::Leslie, 0.0f, 1.0f, 0.1f, 0.01f, 1.0f, false, lesDriveBias));
    d.push_back(RG_FLOAT("les_room", "Room", "", "Small cabinet room ambience amount", ParamGroup::Leslie, 0.0f, 1.0f, 0.12f, 0.01f, 1.0f, false, lesRoom));
    d.push_back(RG_FLOAT("les_horn_level_db", "Horn Level", "dB", "Horn band level trim", ParamGroup::Leslie, -12.0f, 12.0f, 0.0f, 0.1f, 1.0f, false, lesHornLevelDb));
    d.push_back(RG_FLOAT("les_drum_level_db", "Drum Level", "dB", "Drum band level trim", ParamGroup::Leslie, -12.0f, 12.0f, 0.0f, 0.1f, 1.0f, false, lesDrumLevelDb));
    d.push_back(RG_FLOAT("les_cab_low_db", "Cabinet Low", "dB", "Cabinet low-shelf EQ at 200 Hz", ParamGroup::Leslie, -12.0f, 12.0f, 0.0f, 0.1f, 1.0f, false, lesCabLowDb));
    d.push_back(RG_FLOAT("les_cab_high_db", "Cabinet High", "dB", "Cabinet high-shelf EQ at 5 kHz", ParamGroup::Leslie, -12.0f, 12.0f, 0.0f, 0.1f, 1.0f, false, lesCabHighDb));
    d.push_back(RG_FLOAT("les_mix", "Leslie Mix", "%", "Leslie module wet/dry mix (equal-power)", ParamGroup::Leslie, 0.0f, 100.0f, 100.0f, 0.1f, 1.0f, false, lesMixPct));
    d.push_back(RG_CHOICE("les_engine", "Leslie Engine", "Rotary Doppler, Farfisa phaser+tremolo, or 50/50 Hybrid", ParamGroup::Leslie, kEngineChoices, 0, false, lesEngine));

    // ---- Farfisa (Section 6.7) ----
    d.push_back(RG_FLOAT("far_phaser_depth", "Farfisa Phaser Depth", "", "8-stage all-pass phaser sweep depth", ParamGroup::Farfisa, 0.0f, 1.0f, 0.7f, 0.01f, 1.0f, false, farPhaserDepth));
    d.push_back(RG_FLOAT("far_phaser_center_hz", "Farfisa Center Hz", "Hz", "Phaser center frequency", ParamGroup::Farfisa, 200.0f, 4000.0f, 900.0f, 1.0f, 0.5f, false, farPhaserCenterHz));
    d.push_back(RG_FLOAT("far_phaser_feedback", "Farfisa Feedback", "", "Phaser resonance feedback (-0.9..0.9)", ParamGroup::Farfisa, -0.9f, 0.9f, 0.3f, 0.01f, 1.0f, false, farPhaserFeedback));
    d.push_back(RG_FLOAT("far_trem_depth", "Farfisa Trem Depth", "", "High-band tremolo depth", ParamGroup::Farfisa, 0.0f, 1.0f, 0.5f, 0.01f, 1.0f, false, farTremDepth));
    d.push_back(RG_FLOAT("far_trem_hz_scale", "Farfisa Trem Scale", "x", "Multiplier on horn speed for Farfisa LFO rate", ParamGroup::Farfisa, 0.5f, 2.0f, 1.0f, 0.01f, 1.0f, false, farTremHzScale));

    // ---- Gate common (Section 7.6) ----
    d.push_back(RG_BOOL("gate_enable", "Gate Enable", "Enable gate module", ParamGroup::GateCommon, true, gateEnable));
    d.push_back(RG_CHOICE("gate_mode", "Gate Mode", "Sequencer, LFO, Threshold, or SeqAndThreshold", ParamGroup::GateCommon, kGateModeChoices, 0, false, gateMode));
    d.push_back(RG_FLOAT("gate_depth", "Gate Depth", "%", "Overall gate modulation depth", ParamGroup::GateCommon, 0.0f, 100.0f, 100.0f, 0.1f, 1.0f, false, gateDepthPct));
    d.push_back(RG_FLOAT("gate_range_db", "Gate Range", "dB", "Minimum gain floor (-80 dB = silence)", ParamGroup::GateCommon, -80.0f, 0.0f, -80.0f, 0.1f, 1.0f, false, gateRangeDb));
    d.push_back(RG_BOOL("gate_invert", "Gate Invert", "Invert gate envelope (1 - g)", ParamGroup::GateCommon, false, gateInvert));
    d.push_back(RG_BOOL("gate_run_when_stopped", "Run When Stopped", "Free-run internal clock when host transport is stopped", ParamGroup::GateCommon, true, gateRunWhenStopped));

    // ---- Sequencer (Section 7.3) ----
    d.push_back(RG_CHOICE_N("seq_division", "Seq Division", "Rhythmic length of one sequencer step", ParamGroup::Sequencer, kDivisionNames.data(), kNumDivisions, 7, false, seqDivision));
    d.push_back(RG_INT("seq_steps", "Seq Steps", "", "Active pattern length (1..32)", ParamGroup::Sequencer, 1, 32, 16, seqSteps));
    d.push_back(RG_CHOICE("seq_source", "Seq Source", "Manual step grid or Euclidean rhythm generator", ParamGroup::Sequencer, kSeqSourceChoices, 0, false, seqSource));
    d.push_back(RG_INT("seq_euclid_hits", "Euclid Hits", "", "Number of hits in Euclidean pattern", ParamGroup::Sequencer, 0, 32, 5, seqEuclidHits));
    d.push_back(RG_INT("seq_euclid_rotate", "Euclid Rotate", "", "Step rotation of Euclidean pattern", ParamGroup::Sequencer, 0, 31, 0, seqEuclidRotate));
    d.push_back(RG_FLOAT("seq_swing", "Swing", "", "Step-pair swing amount (0..1)", ParamGroup::Sequencer, 0.0f, 1.0f, 0.0f, 0.01f, 1.0f, false, seqSwing));
    d.push_back(RG_FLOAT("seq_gate_len", "Gate Length", "%", "Active portion of each step (100% = legato)", ParamGroup::Sequencer, 5.0f, 100.0f, 60.0f, 0.5f, 1.0f, false, seqGateLenPct));
    d.push_back(RG_FLOAT("seq_attack_ms", "Seq Attack", "ms", "Sequencer gate attack time", ParamGroup::Sequencer, 0.1f, 200.0f, 3.0f, 0.1f, 0.4f, false, seqAttackMs));
    d.push_back(RG_FLOAT("seq_release_ms", "Seq Release", "ms", "Sequencer gate release time", ParamGroup::Sequencer, 1.0f, 1000.0f, 60.0f, 0.1f, 0.4f, false, seqReleaseMs));
    d.push_back(RG_FLOAT("seq_curve", "Seq Curve", "", "Gate shaping curve (-1 snappy..+1 concave)", ParamGroup::Sequencer, -1.0f, 1.0f, 0.0f, 0.01f, 1.0f, false, seqCurve));
    d.push_back(RG_INT("seq_phase_offset", "Phase Offset", "steps", "Integer step phase shift", ParamGroup::Sequencer, -16, 16, 0, seqPhaseOffset));
    d.push_back(RG_FLOAT("seq_phase_fine", "Phase Fine", "step", "Fractional step phase shift", ParamGroup::Sequencer, -0.5f, 0.5f, 0.0f, 0.01f, 1.0f, false, seqPhaseFine));

    d.push_back(makeSeqStepDef<0>());  d.push_back(makeSeqStepDef<1>());
    d.push_back(makeSeqStepDef<2>());  d.push_back(makeSeqStepDef<3>());
    d.push_back(makeSeqStepDef<4>());  d.push_back(makeSeqStepDef<5>());
    d.push_back(makeSeqStepDef<6>());  d.push_back(makeSeqStepDef<7>());
    d.push_back(makeSeqStepDef<8>());  d.push_back(makeSeqStepDef<9>());
    d.push_back(makeSeqStepDef<10>()); d.push_back(makeSeqStepDef<11>());
    d.push_back(makeSeqStepDef<12>()); d.push_back(makeSeqStepDef<13>());
    d.push_back(makeSeqStepDef<14>()); d.push_back(makeSeqStepDef<15>());
    d.push_back(makeSeqStepDef<16>()); d.push_back(makeSeqStepDef<17>());
    d.push_back(makeSeqStepDef<18>()); d.push_back(makeSeqStepDef<19>());
    d.push_back(makeSeqStepDef<20>()); d.push_back(makeSeqStepDef<21>());
    d.push_back(makeSeqStepDef<22>()); d.push_back(makeSeqStepDef<23>());
    d.push_back(makeSeqStepDef<24>()); d.push_back(makeSeqStepDef<25>());
    d.push_back(makeSeqStepDef<26>()); d.push_back(makeSeqStepDef<27>());
    d.push_back(makeSeqStepDef<28>()); d.push_back(makeSeqStepDef<29>());
    d.push_back(makeSeqStepDef<30>()); d.push_back(makeSeqStepDef<31>());

    // ---- LFO (Section 7.4) ----
    d.push_back(RG_CHOICE("lfo_shape", "LFO Shape", "LFO waveform shape", ParamGroup::LFO, kLfoShapeChoices, 0, false, lfoShape));
    d.push_back(RG_BOOL("lfo_sync", "LFO Sync", "Sync LFO rate to host BPM division", ParamGroup::LFO, true, lfoSync));
    d.push_back(RG_FLOAT("lfo_rate_hz", "LFO Rate", "Hz", "Free-running LFO rate", ParamGroup::LFO, 0.05f, 30.0f, 4.0f, 0.01f, 0.4f, false, lfoRateHz));
    d.push_back(RG_CHOICE_N("lfo_div", "LFO Division", "Synced LFO cycle division", ParamGroup::LFO, kDivisionNames.data(), kNumDivisions, 4, false, lfoDiv));
    d.push_back(RG_FLOAT("lfo_duty", "LFO Duty", "%", "Pulse width (Square) or skew (Triangle)", ParamGroup::LFO, 5.0f, 95.0f, 50.0f, 0.5f, 1.0f, false, lfoDutyPct));
    d.push_back(RG_FLOAT("lfo_phase", "LFO Phase", "deg", "Global LFO phase offset", ParamGroup::LFO, 0.0f, 360.0f, 0.0f, 1.0f, 1.0f, false, lfoPhaseDeg));
    d.push_back(RG_FLOAT("lfo_stereo_phase", "LFO Stereo Phase", "deg", "Right-channel phase offset (180 = ping-pong)", ParamGroup::LFO, 0.0f, 180.0f, 0.0f, 1.0f, 1.0f, false, lfoStereoPhaseDeg));
    d.push_back(RG_FLOAT("lfo_smooth_ms", "LFO Smooth", "ms", "Edge smoothing lowpass time", ParamGroup::LFO, 0.0f, 100.0f, 2.0f, 0.1f, 0.5f, false, lfoSmoothMs));

    // ---- Threshold (Section 7.5) ----
    d.push_back(RG_FLOAT("thr_threshold_db", "Threshold", "dB", "Gate open threshold level", ParamGroup::Threshold, -80.0f, 0.0f, -30.0f, 0.1f, 1.0f, false, thrThresholdDb));
    d.push_back(RG_FLOAT("thr_hysteresis_db", "Hysteresis", "dB", "Close threshold = Threshold - Hysteresis", ParamGroup::Threshold, 0.0f, 24.0f, 4.0f, 0.1f, 1.0f, false, thrHysteresisDb));
    d.push_back(RG_FLOAT("thr_attack_ms", "Thr Attack", "ms", "Threshold gate attack time", ParamGroup::Threshold, 0.01f, 100.0f, 1.0f, 0.01f, 0.4f, false, thrAttackMs));
    d.push_back(RG_FLOAT("thr_hold_ms", "Thr Hold", "ms", "Hold time before release starts", ParamGroup::Threshold, 0.0f, 1000.0f, 30.0f, 0.5f, 0.5f, false, thrHoldMs));
    d.push_back(RG_FLOAT("thr_release_ms", "Thr Release", "ms", "Threshold gate release time", ParamGroup::Threshold, 1.0f, 2000.0f, 120.0f, 0.5f, 0.4f, false, thrReleaseMs));
    d.push_back(RG_CHOICE("thr_lookahead_ms", "Lookahead", "Audio lookahead delay for transient preservation", ParamGroup::Threshold, kLookaheadChoices, 2, true, thrLookaheadChoice));
    d.push_back(RG_CHOICE("thr_detector", "Detector", "Peak or RMS level detector", ParamGroup::Threshold, kDetectorChoices, 0, false, thrDetector));
    d.push_back(RG_FLOAT("thr_rms_ms", "RMS Window", "ms", "RMS detector averaging window", ParamGroup::Threshold, 1.0f, 100.0f, 10.0f, 0.5f, 1.0f, false, thrRmsMs));
    d.push_back(RG_FLOAT("thr_sc_hp_hz", "Key HPF", "Hz", "Sidechain detector high-pass filter", ParamGroup::Threshold, 20.0f, 2000.0f, 80.0f, 1.0f, 0.5f, false, thrScHpHz));
    d.push_back(RG_FLOAT("thr_sc_lp_hz", "Key LPF", "Hz", "Sidechain detector low-pass filter", ParamGroup::Threshold, 1000.0f, 20000.0f, 20000.0f, 10.0f, 0.5f, false, thrScLpHz));
    d.push_back(RG_BOOL("thr_stereo_link", "Stereo Link", "Link L/R threshold detection using max", ParamGroup::Threshold, true, thrStereoLink));
    d.push_back(RG_CHOICE("thr_key_source", "Key Source", "Internal gate input or external sidechain bus", ParamGroup::Threshold, kKeySourceChoices, 0, false, thrKeySource));
    d.push_back(RG_BOOL("thr_listen", "Key Listen", "Monitor the filtered sidechain key signal", ParamGroup::Threshold, false, thrListen));

    return d;
}

#undef RG_FLOAT
#undef RG_INT
#undef RG_BOOL
#undef RG_CHOICE

} // namespace

const std::vector<ParamDef>& getParamDefs()
{
    static const std::vector<ParamDef> defs = buildParamDefs();
    return defs;
}

const ParamDef* findParamDef(std::string_view id)
{
    static const std::unordered_map<std::string_view, const ParamDef*> map = [] {
        std::unordered_map<std::string_view, const ParamDef*> m;
        const auto& defs = getParamDefs();
        m.reserve(defs.size());
        for (const auto& def : defs)
            m.emplace(def.id, &def);
        return m;
    }();

    const auto it = map.find(id);
    return (it != map.end()) ? it->second : nullptr;
}

bool setParamById(EngineParams& params, std::string_view id, float value)
{
    const auto* def = findParamDef(id);
    if (def == nullptr)
        return false;
    const float clamped = std::clamp(value, def->minVal, def->maxVal);
    def->setter(params, clamped);
    return true;
}

bool getParamById(const EngineParams& params, std::string_view id, float& outValue)
{
    const auto* def = findParamDef(id);
    if (def == nullptr)
        return false;
    outValue = def->getter(params);
    return true;
}

const char* seqStepParamId(int index0Based)
{
    const int idx = std::clamp(index0Based, 0, 31);
    return kSeqStepIds[idx];
}

} // namespace rotogate
