#include "Presets.h"
#include "ParamDefs.h"
#include <algorithm>

namespace rotogate
{

namespace
{

std::vector<Preset> makePresets()
{
    return {
        // 1. Init
        {
            "Init",
            "Default parameters.",
            {}
        },
        // 2. Sum Pulse A (starting point)
        {
            "Sum Pulse A (starting point)",
            "Starting point (not an exact reproduction): Gate->Leslie, 1/16 sequencer, Tremolo, drive 8 dB.",
            {
                { "order", 0.0f },          // GateThenLeslie
                { "gate_enable", 1.0f },
                { "gate_mode", 0.0f },      // Sequencer
                { "seq_division", 7.0f },   // 1/16
                { "seq_steps", 16.0f },
                { "seq_gate_len", 55.0f },
                { "seq_attack_ms", 3.0f },
                { "seq_release_ms", 45.0f },
                { "les_enable", 1.0f },
                { "les_speed_mode", 2.0f }, // Tremolo
                { "les_drive_db", 8.0f },
                { "les_room", 0.14f }
            }
        },
        // 3. Sum Pulse B (hard chop)
        {
            "Sum Pulse B (hard chop)",
            "Starting point (not an exact reproduction): Leslie->Gate, 1/8, 8 steps, tight 25 ms release.",
            {
                { "order", 1.0f },          // LeslieThenGate
                { "gate_enable", 1.0f },
                { "gate_mode", 0.0f },      // Sequencer
                { "seq_division", 4.0f },   // 1/8
                { "seq_steps", 8.0f },
                { "seq_gate_len", 60.0f },
                { "seq_attack_ms", 1.5f },
                { "seq_release_ms", 25.0f },
                { "les_enable", 1.0f },
                { "les_speed_mode", 2.0f }, // Tremolo
                { "les_drive_db", 7.0f }
            }
        },
        // 4. Off-beat Swirl
        {
            "Off-beat Swirl",
            "Alternating 0,1,0,1... pattern with Chorale rotor and 1.5 s accel.",
            {
                { "order", 0.0f },
                { "gate_mode", 0.0f },
                { "seq_division", 4.0f },   // 1/8
                { "seq_steps", 16.0f },
                { "seq_gate_len", 70.0f },
                { "seq_release_ms", 90.0f },
                { "seq_step_01", 0.0f }, { "seq_step_02", 1.0f },
                { "seq_step_03", 0.0f }, { "seq_step_04", 1.0f },
                { "seq_step_05", 0.0f }, { "seq_step_06", 1.0f },
                { "seq_step_07", 0.0f }, { "seq_step_08", 1.0f },
                { "seq_step_09", 0.0f }, { "seq_step_10", 1.0f },
                { "seq_step_11", 0.0f }, { "seq_step_12", 1.0f },
                { "seq_step_13", 0.0f }, { "seq_step_14", 1.0f },
                { "seq_step_15", 0.0f }, { "seq_step_16", 1.0f },
                { "les_speed_mode", 1.0f }, // Chorale
                { "les_horn_accel_s", 1.5f }
            }
        },
        // 5. Euclid 5/16 Chorale
        {
            "Euclid 5/16 Chorale",
            "Euclidean 5 hits over 16 steps through a slow Chorale rotor.",
            {
                { "order", 0.0f },
                { "gate_mode", 0.0f },
                { "seq_source", 1.0f },     // Euclid
                { "seq_division", 7.0f },   // 1/16
                { "seq_steps", 16.0f },
                { "seq_euclid_hits", 5.0f },
                { "seq_euclid_rotate", 0.0f },
                { "seq_gate_len", 65.0f },
                { "seq_release_ms", 80.0f },
                { "les_speed_mode", 1.0f }, // Chorale
                { "les_room", 0.22f }
            }
        },
        // 6. Triplet Rotor Sync
        {
            "Triplet Rotor Sync",
            "Both horn rotor and sequencer synced to 1/8T triplets.",
            {
                { "order", 0.0f },
                { "les_sync_on", 1.0f },
                { "les_sync_div", 6.0f },   // 1/8T
                { "seq_division", 6.0f },   // 1/8T
                { "seq_steps", 12.0f },
                { "seq_gate_len", 55.0f },
                { "seq_release_ms", 50.0f },
                { "les_speed_mode", 2.0f },
                { "les_drive_db", 6.0f }
            }
        },
        // 7. Threshold Organ Chop
        {
            "Threshold Organ Chop",
            "Dynamics threshold gate at -30 dB with 40 ms hold.",
            {
                { "order", 1.0f },          // LeslieThenGate
                { "gate_mode", 2.0f },      // Threshold
                { "thr_threshold_db", -30.0f },
                { "thr_hold_ms", 40.0f },
                { "thr_attack_ms", 1.0f },
                { "thr_release_ms", 90.0f },
                { "les_speed_mode", 2.0f }
            }
        },
        // 8. Auto-pan Gate (LFO)
        {
            "Auto-pan Gate (LFO)",
            "Square LFO gate with 180-degree stereo phase for ping-pong chopping.",
            {
                { "order", 1.0f },          // LeslieThenGate
                { "gate_mode", 1.0f },      // LFO
                { "lfo_shape", 0.0f },      // Square
                { "lfo_sync", 1.0f },
                { "lfo_div", 4.0f },        // 1/8
                { "lfo_stereo_phase", 180.0f },
                { "lfo_smooth_ms", 3.0f },
                { "les_speed_mode", 1.0f }  // Chorale
            }
        },
        // 9. Farfisa Sphere
        {
            "Farfisa Sphere",
            "8-stage all-pass phaser + HF tremolo inspired by vintage Farfisa Sferasound.",
            {
                { "order", 0.0f },
                { "les_engine", 1.0f },     // Farfisa
                { "les_speed_mode", 2.0f }, // Tremolo
                { "far_phaser_depth", 0.78f },
                { "far_phaser_center_hz", 950.0f },
                { "far_phaser_feedback", 0.45f },
                { "far_trem_depth", 0.6f },
                { "seq_division", 7.0f },
                { "seq_gate_len", 60.0f },
                { "les_room", 0.18f }
            }
        },
        // 10. Slow Cloud
        {
            "Slow Cloud",
            "Chorale with long acceleration ramp and heavy cabinet room ambience.",
            {
                { "order", 0.0f },
                { "les_speed_mode", 1.0f }, // Chorale
                { "les_horn_accel_s", 5.5f },
                { "les_horn_decel_s", 7.0f },
                { "les_drum_accel_s", 7.5f },
                { "les_room", 0.75f },
                { "gate_depth", 45.0f },
                { "seq_division", 4.0f },
                { "seq_attack_ms", 35.0f },
                { "seq_release_ms", 350.0f },
                { "seq_gate_len", 80.0f }
            }
        }
    };
}

} // namespace

const std::vector<Preset>& getFactoryPresets()
{
    static const std::vector<Preset> presets = makePresets();
    return presets;
}

int getNumFactoryPresets()
{
    return static_cast<int>(getFactoryPresets().size());
}

const Preset* findFactoryPreset(std::string_view name)
{
    for (const auto& p : getFactoryPresets())
        if (name == p.name)
            return &p;
    return nullptr;
}

EngineParams buildPresetParams(int presetIndex)
{
    EngineParams params;
    const auto& presets = getFactoryPresets();
    if (presets.empty())
        return params;
    const int idx = std::clamp(presetIndex, 0, static_cast<int>(presets.size()) - 1);
    for (const auto& ov : presets[static_cast<size_t>(idx)].overrides)
        setParamById(params, ov.paramId, ov.value);
    return params;
}

} // namespace rotogate
