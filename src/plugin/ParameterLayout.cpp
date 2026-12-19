#include "ParameterLayout.h"
#include "core/ParamDefs.h"
#include <cmath>

namespace rotogate
{

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& defs = getParamDefs();

    for (const auto& def : defs)
    {
        const juce::ParameterID pid(def.id, 1);

        switch (def.type)
        {
            case ParamType::Float:
            {
                juce::NormalisableRange<float> range(def.minVal, def.maxVal, def.step);
                if (std::abs(def.skew - 1.0f) > 1.0e-4f)
                    range.skew = def.skew;

                auto attrs = juce::AudioParameterFloatAttributes()
                    .withLabel(def.unit ? def.unit : "");

                layout.add(std::make_unique<juce::AudioParameterFloat>(
                    pid, def.name, range, def.defaultVal, attrs));
                break;
            }
            case ParamType::Int:
            {
                layout.add(std::make_unique<juce::AudioParameterInt>(
                    pid, def.name,
                    static_cast<int>(std::lround(def.minVal)),
                    static_cast<int>(std::lround(def.maxVal)),
                    static_cast<int>(std::lround(def.defaultVal))));
                break;
            }
            case ParamType::Bool:
            {
                layout.add(std::make_unique<juce::AudioParameterBool>(
                    pid, def.name, def.defaultVal >= 0.5f));
                break;
            }
            case ParamType::Choice:
            {
                juce::StringArray choices;
                for (int i = 0; i < def.numChoices; ++i)
                    choices.add(def.choices[i]);

                layout.add(std::make_unique<juce::AudioParameterChoice>(
                    pid, def.name, choices,
                    static_cast<int>(std::lround(def.defaultVal))));
                break;
            }
        }
    }

    return layout;
}

void CachedParamPtrs::bind(juce::AudioProcessorValueTreeState& apvts)
{
    const auto& defs = getParamDefs();
    rawPtrs.clear();
    setters.clear();
    rawPtrs.reserve(defs.size());
    setters.reserve(defs.size());

    for (const auto& def : defs)
    {
        rawPtrs.push_back(apvts.getRawParameterValue(def.id));
        setters.push_back(def.setter);
    }
}

void CachedParamPtrs::readInto(EngineParams& outParams) const noexcept
{
    const size_t count = rawPtrs.size();
    for (size_t i = 0; i < count; ++i)
    {
        if (const auto* ptr = rawPtrs[i])
            setters[i](outParams, ptr->load(std::memory_order_relaxed));
    }
}

} // namespace rotogate
