#pragma once

#include "Params.h"
#include <string_view>
#include <vector>

namespace rotogate
{

struct PresetOverride
{
    const char* paramId;
    float value;
};

struct Preset
{
    const char* name;
    const char* description;
    std::vector<PresetOverride> overrides;
};

const std::vector<Preset>& getFactoryPresets();
int getNumFactoryPresets();
const Preset* findFactoryPreset(std::string_view name);

// Returns default EngineParams with the given preset's overrides applied.
EngineParams buildPresetParams(int presetIndex);

} // namespace rotogate
