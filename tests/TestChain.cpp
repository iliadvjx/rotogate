#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "Analysis.h"
#include "FakePlayHead.h"
#include "core/ParamDefs.h"
#include "core/RotoGateEngine.h"
#include "core/Util.h"
#include <cmath>
#include <iostream>
#include <vector>

using namespace rotogate;

TEST_CASE("T11 & T12: Null test and reported latency accuracy", "[T11][T12][chain]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    constexpr int total = 4096;

    for (int osMode = 0; osMode <= 2; ++osMode)
    {
        for (int laChoice : { 0, 2, 4 })
        {
            RotoGateEngine eng;
            eng.prepare(fs, block);

            EngineParams p;
            p.oversampling = osMode;
            p.thrLookaheadChoice = laChoice;
            p.lesEnable = true;
            p.gateEnable = true;
            p.mixPct = 0.0f; // dry path

            const int reportedLat = eng.getLatencySamples(p);

            // Impulse test (T12)
            std::vector<float> inL(total, 0.0f), inR(total, 0.0f);
            inL[100] = 1.0f;
            inR[100] = 1.0f;
            std::vector<float> outL = inL, outR = inR;

            TransportInfo tr;
            tr.bpm = 120.0;
            tr.bpmValid = true;
            for (int i = 0; i < total; i += block)
                eng.processBlock(outL.data() + i, outR.data() + i, nullptr, nullptr,
                                 std::min(block, total - i), p, tr);

            int peakIdx = -1;
            float peakVal = 0.0f;
            for (int i = 0; i < total; ++i)
            {
                if (std::abs(outL[static_cast<size_t>(i)]) > peakVal)
                {
                    peakVal = std::abs(outL[static_cast<size_t>(i)]);
                    peakIdx = i;
                }
            }
            const int measuredLat = peakIdx - 100;
            REQUIRE(measuredLat == reportedLat);

            // Null test (T11): compare mix=0 against exact delayed input
            double maxErr = 0.0;
            for (int i = reportedLat; i < total; ++i)
                maxErr = std::max(maxErr, std::abs(static_cast<double>(outL[static_cast<size_t>(i)] - inL[static_cast<size_t>(i - reportedLat)])));
            const double errDb = 20.0 * std::log10(std::max(maxErr, 1.0e-15));
            REQUIRE(errDb < -120.0);

            // Both modules disabled
            eng.reset();
            p.mixPct = 100.0f;
            p.lesEnable = false;
            p.gateEnable = false;
            outL = inL;
            outR = inR;
            for (int i = 0; i < total; i += block)
                eng.processBlock(outL.data() + i, outR.data() + i, nullptr, nullptr,
                                 std::min(block, total - i), p, tr);

            double maxErrDis = 0.0;
            for (int i = reportedLat; i < total; ++i)
                maxErrDis = std::max(maxErrDis, std::abs(static_cast<double>(outL[static_cast<size_t>(i)] - inL[static_cast<size_t>(i - reportedLat)])));
            const double errDisDb = 20.0 * std::log10(std::max(maxErrDis, 1.0e-15));
            REQUIRE(errDisDb < -120.0);

            std::cout << "[T11/T12] os=" << osMode << " laChoice=" << laChoice
                      << " latency=" << reportedLat << " samp, nullErr=" << errDb
                      << " dB, bothDisabledErr=" << errDisDb << " dB\n";
        }
    }
}

TEST_CASE("T13: Fuzz test across sample rates, block sizes, random params", "[T13][chain]")
{
    const std::vector<double> sampleRates = { 44100.0, 48000.0, 96000.0, 192000.0 };
    const auto& defs = getParamDefs();
    DeterministicRng rng;
    rng.seed(0xC0FFEE42u);

    float globalPeak = 0.0f;
    double totalSeconds = 0.0;

    for (double sr : sampleRates)
    {
        RotoGateEngine eng;
        eng.prepare(sr, 512);
        EngineParams p;
        FakeTransport tr;
        tr.isPlaying = true;
        tr.bpm = 120.0;

        // 2.5 minutes per SR = 10 minutes total audio
        const int targetSamples = static_cast<int>(150.0 * sr);
        std::vector<float> bufL(4096), bufR(4096);
        int processed = 0;

        while (processed < targetSamples)
        {
            const int block = 1 + static_cast<int>(rng.nextU32() % 4096u);
            const int n = std::min(block, targetSamples - processed);

            // Randomize a handful of parameters every block
            for (int k = 0; k < 8; ++k)
            {
                const auto& def = defs[static_cast<size_t>(rng.nextU32() % defs.size())];
                const float r = rng.next01();
                const float val = def.minVal + r * (def.maxVal - def.minVal);
                setParamById(p, def.id, val);
            }

            // Input with occasional loud signal
            for (int i = 0; i < n; ++i)
            {
                bufL[static_cast<size_t>(i)] = (rng.next01() * 2.0f - 1.0f) * 0.5f;
                bufR[static_cast<size_t>(i)] = (rng.next01() * 2.0f - 1.0f) * 0.5f;
            }
            // Inject occasional NaN/Inf to verify sanitization
            if ((rng.nextU32() % 200u) == 0u && n > 2)
                bufL[0] = std::numeric_limits<float>::quiet_NaN();

            eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, n, p, tr.current());
            tr.advance(n, sr);

            bool blockFinite = true;
            float blockPeak = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float l = bufL[static_cast<size_t>(i)];
                const float r = bufR[static_cast<size_t>(i)];
                if (!std::isfinite(l) || !std::isfinite(r))
                {
                    blockFinite = false;
                    break;
                }
                const float pk = std::max(std::abs(l), std::abs(r));
                if (pk > blockPeak) blockPeak = pk;
            }
            if (!blockFinite)
                REQUIRE(blockFinite);
            if (blockPeak > 16.0f)
                REQUIRE(blockPeak <= 16.0f);
            globalPeak = std::max(globalPeak, blockPeak);
            processed += n;
        }
        totalSeconds += static_cast<double>(processed) / sr;
    }

    std::cout << "[T13] Fuzz " << totalSeconds << " s audio across 4 SRs PASS, max peak=" << globalPeak << "\n";
}

TEST_CASE("T15: Sample-rate independence for gate timing and rotor Hz", "[T15][chain]")
{
    const std::vector<double> sampleRates = { 44100.0, 48000.0, 96000.0, 192000.0 };

    for (double sr : sampleRates)
    {
        RotoGateEngine eng;
        eng.prepare(sr, 512);
        EngineParams p;
        p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
        p.lesHornFastHz = 6.5f;
        p.lesHornAccelS = 0.2f;
        p.gateMode = static_cast<int>(GateMode::LFO);
        p.lfoShape = static_cast<int>(LfoShape::Sine);
        p.lfoSync = true;
        p.lfoDiv = 4; // 1/8 = 4 Hz at 120 BPM
        p.lfoSmoothMs = 0.0f;
        p.oversampling = static_cast<int>(OversamplingMode::Off);
        p.thrLookaheadChoice = 0;
        p.lesEnable = true;

        // First settle rotor for 2 seconds
        FakeTransport tr;
        tr.bpm = 120.0;
        tr.isPlaying = true;
        const int settleN = static_cast<int>(2.0 * sr);
        std::vector<float> bufL(512, 1.0f), bufR(512, 1.0f);
        for (int i = 0; i < settleN; i += 512)
        {
            const int n = std::min(512, settleN - i);
            eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, n, p, tr.current());
            tr.advance(n, sr);
        }
        const double hornHz = eng.getHornHz();
        REQUIRE(std::abs(hornHz - 6.5) / 6.5 < 0.01);

        // Measure LFO rate with les disabled
        eng.reset();
        tr.ppq = 0.0;
        p.lesEnable = false;
        const int measN = static_cast<int>(2.0 * sr);
        std::vector<double> meas(static_cast<size_t>(measN));
        for (int i = 0; i < measN; i += 512)
        {
            const int n = std::min(512, measN - i);
            std::fill(bufL.begin(), bufL.begin() + n, 1.0f);
            std::fill(bufR.begin(), bufR.begin() + n, 1.0f);
            eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, n, p, tr.current());
            tr.advance(n, sr);
            for (int s = 0; s < n; ++s)
                meas[static_cast<size_t>(i + s)] = static_cast<double>(bufL[static_cast<size_t>(s)]);
        }
        const double lfoHz = analysis::dominantFreqHz(meas, sr, 1.0, 20.0);
        std::cout << "[T15] SR=" << sr << " hornHz=" << hornHz << " lfoHz=" << lfoHz << "\n";
        REQUIRE(std::abs(lfoHz - 4.0) / 4.0 < 0.01);
    }
}
