#pragma once

#include "core/Params.h"
#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace rotogate
{

// Builds the complete APVTS ParameterLayout from the single-source-of-truth ParamDefs table.
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Pre-cached atomic raw parameter pointers so processBlock reads all parameters lock-free
// with zero string lookups and zero heap allocations.
struct CachedParamPtrs
{
    std::vector<std::atomic<float>*> rawPtrs;
    std::vector<void (*)(EngineParams&, float)> setters;

    void bind(juce::AudioProcessorValueTreeState& apvts);
    void readInto(EngineParams& outParams) const noexcept;
};

} // namespace rotogate
