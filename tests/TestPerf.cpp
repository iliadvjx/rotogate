#include <catch2/catch_test_macros.hpp>
#include "FakePlayHead.h"
#include "core/RotoGateEngine.h"
#include <chrono>
#include <iostream>
#include <vector>

using namespace rotogate;

TEST_CASE("T16: Performance benchmark (48 kHz, 256 block, all features, 4x OS)", "[T16][perf]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    constexpr double audioSeconds = 20.0;
    const int numBlocks = static_cast<int>((audioSeconds * fs) / block);

    RotoGateEngine eng;
    eng.prepare(fs, block);

    EngineParams p;
    p.lesEnable = true;
    p.lesEngine = static_cast<int>(LeslieEngineType::Hybrid);
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
    p.lesDriveDb = 10.0f;
    p.lesRoom = 0.2f;
    p.oversampling = static_cast<int>(OversamplingMode::X4);
    p.gateEnable = true;
    p.gateMode = static_cast<int>(GateMode::SeqAndThreshold);
    p.thrLookaheadChoice = 2;

    FakeTransport tr;
    tr.bpm = 120.0;
    tr.isPlaying = true;

    std::vector<float> bufL(block, 0.25f), bufR(block, -0.25f);
    // Warmup
    for (int i = 0; i < 16; ++i)
    {
        eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, tr.current());
        tr.advance(block, fs);
    }

    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < numBlocks; ++i)
    {
        eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, tr.current());
        tr.advance(block, fs);
    }
    const auto t1 = std::chrono::steady_clock::now();
    const double elapsedSec = std::chrono::duration<double>(t1 - t0).count();
    const double cpuPct = (elapsedSec / audioSeconds) * 100.0;

    std::cout << "[T16] Processed " << audioSeconds << " s in " << elapsedSec
              << " s -> CPU = " << cpuPct << "% of one core (soft target < 5%)\n";

    REQUIRE(std::isfinite(bufL[0]));
    REQUIRE(cpuPct < 50.0); // sanity bound (soft target 5% reported in Release)
}
