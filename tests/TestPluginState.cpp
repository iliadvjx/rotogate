#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "core/ParamDefs.h"
#include "core/Util.h"
#include "plugin/PluginProcessor.h"
#include <cmath>
#include <iostream>

TEST_CASE("T14: Plugin state save/restore produces bit-identical output", "[T14][plugin]")
{
    juce::ScopedJuceInitialiser_GUI guiInit;
    constexpr double fs = 48000.0;
    constexpr int block = 256;

    RotoGateAudioProcessor procA;
    procA.prepareToPlay(fs, block);

    rotogate::DeterministicRng rng;
    rng.seed(0xABCDEF12u);

    // Randomize every parameter on procA
    auto& apvtsA = procA.getAPVTS();
    for (const auto& def : rotogate::getParamDefs())
    {
        if (auto* p = apvtsA.getParameter(def.id))
            p->setValueNotifyingHost(rng.next01());
    }

    juce::MemoryBlock stateData;
    procA.getStateInformation(stateData);
    REQUIRE(stateData.getSize() > 0);

    // Restore into fresh instance
    RotoGateAudioProcessor procB;
    procB.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
    procB.prepareToPlay(fs, block);

    // Check all parameter values match
    auto& apvtsB = procB.getAPVTS();
    for (const auto& def : rotogate::getParamDefs())
    {
        const float vA = apvtsA.getRawParameterValue(def.id)->load();
        const float vB = apvtsB.getRawParameterValue(def.id)->load();
        REQUIRE(vA == Catch::Approx(vB).margin(1e-6f));
    }

    // Re-prepare both cleanly so rotor/delay states match, then process identical audio
    procA.prepareToPlay(fs, block);
    procB.prepareToPlay(fs, block);

    juce::AudioBuffer<float> bufA(2, block);
    juce::AudioBuffer<float> bufB(2, block);
    juce::MidiBuffer midi;

    for (int b = 0; b < 8; ++b)
    {
        for (int i = 0; i < block; ++i)
        {
            const float s = 0.3f * static_cast<float>(std::sin(rotogate::kTwoPi * 440.0 * static_cast<double>(b * block + i) / fs));
            bufA.setSample(0, i, s);
            bufA.setSample(1, i, s * 0.8f);
            bufB.setSample(0, i, s);
            bufB.setSample(1, i, s * 0.8f);
        }

        procA.processBlock(bufA, midi);
        procB.processBlock(bufB, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
                REQUIRE(bufA.getSample(ch, i) == bufB.getSample(ch, i));
    }

    std::cout << "[T14] State save/restore (" << stateData.getSize() << " bytes) bit-identical PASS\n";
}
