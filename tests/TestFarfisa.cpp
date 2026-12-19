#include <catch2/catch_test_macros.hpp>
#include "Analysis.h"
#include "core/LeslieEngine.h"
#include "core/Util.h"
#include <cmath>
#include <iostream>
#include <vector>

using namespace rotogate;

TEST_CASE("M5: Farfisa engine phaser sweep range and HF tremolo rate", "[farfisa][M5]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    LeslieEngine les;
    les.prepare(fs, block);

    EngineParams p;
    p.lesEngine = static_cast<int>(LeslieEngineType::Farfisa);
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
    p.lesHornFastHz = 5.0f;
    p.lesHornAccelS = 0.05f;
    p.lesDriveDb = 0.0f;
    p.lesRoom = 0.0f;
    p.oversampling = static_cast<int>(OversamplingMode::Off);
    p.farPhaserDepth = 0.7f;
    p.farPhaserCenterHz = 900.0f;
    p.farPhaserFeedback = 0.3f;
    p.farTremDepth = 0.8f;
    p.farTremHzScale = 1.0f;

    const int settleSamples = static_cast<int>(1.0 * fs);
    const int measSamples = static_cast<int>(2.0 * fs);
    std::vector<float> bufL(block), bufR(block), measL;
    measL.reserve(static_cast<size_t>(measSamples));

    float minCenter = 1e9f, maxCenter = 0.0f;
    int idx = 0;
    for (int i = 0; i < settleSamples + measSamples; i += block)
    {
        const int n = std::min(block, settleSamples + measSamples - i);
        for (int s = 0; s < n; ++s)
        {
            const float v = 0.5f * static_cast<float>(std::sin(kTwoPi * 4000.0 * static_cast<double>(idx++) / fs));
            bufL[static_cast<size_t>(s)] = v;
            bufR[static_cast<size_t>(s)] = v;
        }
        les.processBlock(bufL.data(), bufR.data(), n, p, 120.0);
        if (i >= settleSamples)
        {
            const float fc = les.getLastFarfisaCenterHz();
            minCenter = std::min(minCenter, fc);
            maxCenter = std::max(maxCenter, fc);
            for (int s = 0; s < n; ++s)
                measL.push_back(bufL[static_cast<size_t>(s)]);
        }
    }

    const auto env = analysis::envelope(measL);
    const size_t margin = static_cast<size_t>(fs * 0.1);
    std::vector<double> envTrim(env.begin() + static_cast<long>(margin),
                                env.end() - static_cast<long>(margin));
    const double peakHz = analysis::dominantFreqHz(envTrim, fs, 1.0, 20.0);

    std::cout << "[M5 Farfisa] phaser sweep=[" << minCenter << ", " << maxCenter
              << "] Hz, HF tremolo envelope peak=" << peakHz << " Hz (target 5.0 Hz)\n";

    REQUIRE(minCenter < 500.0f);
    REQUIRE(maxCenter > 1500.0f);
    REQUIRE(std::abs(peakHz - 5.0) / 5.0 < 0.05);
}
