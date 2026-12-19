#pragma once

#include "Params.h"
#include <cstddef>
#include <string_view>
#include <vector>

namespace rotogate
{

enum class ParamType
{
    Float,
    Int,
    Bool,
    Choice
};

enum class ParamGroup
{
    Global,
    Leslie,
    Farfisa,
    GateCommon,
    Sequencer,
    LFO,
    Threshold
};

struct ParamDef
{
    const char* id;
    const char* name;
    const char* unit;
    const char* tooltip;
    ParamGroup group;
    ParamType type;
    float minVal;
    float maxVal;
    float defaultVal;
    float step;
    float skew; // 1.0 = linear; otherwise JUCE NormalisableRange skew factor
    const char* const* choices;
    int numChoices;
    bool isLatencyAffecting;

    // Accessors directly into EngineParams (single source of truth)
    float (*getter)(const EngineParams&);
    void (*setter)(EngineParams&, float);
};

// Returns the complete static table of all RotoGate parameters.
const std::vector<ParamDef>& getParamDefs();

// Lookup by exact parameter ID (returns nullptr if not found).
const ParamDef* findParamDef(std::string_view id);

// Helper: set a parameter on EngineParams by ID (clamped to valid range). Returns false if unknown ID.
bool setParamById(EngineParams& params, std::string_view id, float value);

// Helper: get a parameter from EngineParams by ID. Returns false if unknown ID.
bool getParamById(const EngineParams& params, std::string_view id, float& outValue);

// Helper: build the exact parameter ID for step index 0..31 ("seq_step_01".."seq_step_32")
const char* seqStepParamId(int index0Based);

} // namespace rotogate
