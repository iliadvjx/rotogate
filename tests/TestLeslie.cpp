#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "Analysis.h"
#include "core/LeslieEngine.h"
#include "core/Rotor.h"
#include "core/Util.h"
#include <cmath>
#include <iostream>
#include <vector>

using namespace rotogate;

TEST_CASE("T1: Leslie brake has no residual modulation", "[T1][leslie]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    LeslieEngine les;
    les.prepare(fs, block);

    EngineParams p;
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Brake);
    p.lesDriveDb = 0.0f;
    p.lesRoom = 0.0f;
    p.oversampling = static_cast<int>(OversamplingMode::Off);
    p.lesHornSlowHz = 0.8f;
    p.lesHornFastHz = 6.5f;

    // Settle for 10 seconds with 3 kHz sine
    const int settleSamples = static_cast<int>(10.0 * fs);
    const int measSamples = static_cast<int>(1.0 * fs);
    std::vector<float> bufL(block), bufR(block);
    std::vector<float> measL;
    measL.reserve(static_cast<size_t>(measSamples));

    int idx = 0;
    for (int i = 0; i < settleSamples + measSamples; i += block)
    {
        const int n = std::min(block, settleSamples + measSamples - i);
        for (int s = 0; s < n; ++s)
        {
            const float v = 0.5f * static_cast<float>(std::sin(kTwoPi * 3000.0 * static_cast<double>(idx++) / fs));
            bufL[static_cast<size_t>(s)] = v;
            bufR[static_cast<size_t>(s)] = v;
        }
        les.processBlock(bufL.data(), bufR.data(), n, p, 120.0);
        if (i >= settleSamples)
            for (int s = 0; s < n; ++s)
                measL.push_back(bufL[static_cast<size_t>(s)]);
    }

    const auto env = analysis::envelope(measL);
    const size_t margin = static_cast<size_t>(fs * 0.05);
    double minEnv = 1e9, maxEnv = 0.0;
    for (size_t i = margin; i < env.size() - margin; ++i)
    {
        minEnv = std::min(minEnv, env[i]);
        maxEnv = std::max(maxEnv, env[i]);
    }
    const double rippleDb = 20.0 * std::log10(maxEnv / std::max(minEnv, 1e-12));
    std::cout << "[T1] Leslie brake envelope ripple: " << rippleDb << " dB\n";
    REQUIRE(rippleDb < 0.1);
}

TEST_CASE("T2: Leslie AM depth and envelope frequency", "[T2][leslie]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    LeslieEngine les;
    les.prepare(fs, block);

    EngineParams p;
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
    p.lesHornFastHz = 6.5f;
    p.lesHornAccelS = 0.05f;
    p.lesDriveDb = 0.0f;
    p.lesRoom = 0.0f;
    p.oversampling = static_cast<int>(OversamplingMode::Off);
    p.lesHornDopplerMs = 0.0f; // isolate AM (no Doppler FM)
    p.lesDrumDopplerMs = 0.0f;
    p.lesHornToneFrontHz = 20000.0f;
    p.lesHornToneBackHz = 20000.0f; // disable shadow LP variation so AM matches pure formula
    p.lesHornAmDepth = 0.6f;
    p.lesMicDistance = 0.5f;
    p.lesHornDirectivity = 1.5f;
    p.lesMicSpreadDeg = 90.0f;
    p.lesWidth = 1.0f;

    const int settleSamples = static_cast<int>(1.0 * fs);
    const int measSamples = static_cast<int>(2.0 * fs);
    std::vector<float> bufL(block), bufR(block);
    std::vector<float> measL;
    measL.reserve(static_cast<size_t>(measSamples));

    int idx = 0;
    for (int i = 0; i < settleSamples + measSamples; i += block)
    {
        const int n = std::min(block, settleSamples + measSamples - i);
        for (int s = 0; s < n; ++s)
        {
            const float v = 0.5f * static_cast<float>(std::sin(kTwoPi * 3000.0 * static_cast<double>(idx++) / fs));
            bufL[static_cast<size_t>(s)] = v;
            bufR[static_cast<size_t>(s)] = v;
        }
        les.processBlock(bufL.data(), bufR.data(), n, p, 120.0);
        if (i >= settleSamples)
            for (int s = 0; s < n; ++s)
                measL.push_back(bufL[static_cast<size_t>(s)]);
    }

    const auto env = analysis::envelope(measL);
    const size_t margin = static_cast<size_t>(fs * 0.1);
    std::vector<double> envTrim(env.begin() + static_cast<long>(margin),
                                env.end() - static_cast<long>(margin));

    const double envPeakHz = analysis::dominantFreqHz(envTrim, fs, 1.0, 20.0);
    const double relFreqErr = std::abs(envPeakHz - p.lesHornFastHz) / p.lesHornFastHz;

    double minEnv = 1e9, maxEnv = 0.0;
    for (double v : envTrim)
    {
        minEnv = std::min(minEnv, v);
        maxEnv = std::max(maxEnv, v);
    }

    const double aEff = p.lesHornAmDepth * (1.0 - 0.5 * p.lesMicDistance);
    const double predMin = 0.5 * (1.0 - aEff);
    const double predMax = 0.5 * 1.0;
    const double minErrDb = std::abs(20.0 * std::log10(minEnv / predMin));
    const double maxErrDb = std::abs(20.0 * std::log10(maxEnv / predMax));

    std::cout << "[T2] AM freq: " << envPeakHz << " Hz (target " << p.lesHornFastHz
              << " Hz, err " << (relFreqErr * 100.0) << "%), minErr: " << minErrDb
              << " dB, maxErr: " << maxErrDb << " dB\n";

    REQUIRE(relFreqErr < 0.02);
    REQUIRE(minErrDb < 1.5);
    REQUIRE(maxErrDb < 1.5);
}

TEST_CASE("T3: Doppler instantaneous frequency deviation", "[T3][leslie]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    constexpr double f0 = 3000.0;

    auto runCase = [&](float dopplerMs) -> double {
        LeslieEngine les;
        les.prepare(fs, block);
        EngineParams p;
        p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
        p.lesHornFastHz = 6.5f;
        p.lesHornAccelS = 0.05f;
        p.lesDriveDb = 0.0f;
        p.lesRoom = 0.0f;
        p.oversampling = static_cast<int>(OversamplingMode::Off);
        p.lesHornDopplerMs = dopplerMs;
        p.lesHornAmDepth = 0.0f; // isolate Doppler FM
        p.lesDrumAmDepth = 0.0f;
        p.lesHornToneFrontHz = 20000.0f;
        p.lesHornToneBackHz = 20000.0f;

        const int settleSamples = static_cast<int>(1.0 * fs);
        const int measSamples = static_cast<int>(1.0 * fs);
        std::vector<float> bufL(block), bufR(block), measL;
        measL.reserve(static_cast<size_t>(measSamples));

        int idx = 0;
        for (int i = 0; i < settleSamples + measSamples; i += block)
        {
            const int n = std::min(block, settleSamples + measSamples - i);
            for (int s = 0; s < n; ++s)
            {
                const float v = 0.5f * static_cast<float>(std::sin(kTwoPi * f0 * static_cast<double>(idx++) / fs));
                bufL[static_cast<size_t>(s)] = v;
                bufR[static_cast<size_t>(s)] = v;
            }
            les.processBlock(bufL.data(), bufR.data(), n, p, 120.0);
            if (i >= settleSamples)
                for (int s = 0; s < n; ++s)
                    measL.push_back(bufL[static_cast<size_t>(s)]);
        }

        const auto instFreq = analysis::instantaneousFreqHz(measL, fs);
        const size_t margin = static_cast<size_t>(fs * 0.1);
        double maxDev = 0.0;
        for (size_t i = margin; i < instFreq.size() - margin; ++i)
            maxDev = std::max(maxDev, std::abs(instFreq[i] - f0));
        return maxDev;
    };

    const double devOn = runCase(0.45f);
    const double expectedDev = kTwoPi * 6.5 * 0.00045 * f0;
    const double relErr = std::abs(devOn - expectedDev) / expectedDev;

    const double devOff = runCase(0.0f);
    const double relOff = devOff / f0;

    std::cout << "[T3] Doppler dev (D=0.45ms): " << devOn << " Hz (expected " << expectedDev
              << " Hz, err " << (relErr * 100.0) << "%), D=0 dev: " << (relOff * 100.0) << "%\n";

    REQUIRE(relErr < 0.15);
    REQUIRE(relOff < 0.0005);
}

TEST_CASE("T4: Rotor ramp exponential law and T90", "[T4][leslie]")
{
    constexpr double fs = 48000.0;
    Rotor rotor;
    rotor.prepare(fs);

    EngineParams p;
    p.lesHornSlowHz = 0.8f;
    p.lesHornFastHz = 6.5f;
    p.lesDrumRatio = 0.86f;
    p.lesHornAccelS = 0.8f;
    p.lesHornDecelS = 1.8f;
    p.lesDrumAccelS = 3.0f;
    p.lesDrumDecelS = 5.0f;

    // Horn + Drum acceleration from 0 to Tremolo
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Tremolo);
    rotor.updateTargets(p, 120.0);

    const double hTarget = 6.5;
    const double dTarget = 6.5 * 0.86;
    const double hTauAccel = p.lesHornAccelS / kLn10;
    const double dTauAccel = p.lesDrumAccelS / kLn10;

    double hT90Measured = -1.0;
    double dT90Measured = -1.0;
    double maxHErrPct = 0.0;
    double maxDErrPct = 0.0;

    const int totalAccel = static_cast<int>(8.0 * fs);
    for (int i = 1; i <= totalAccel; ++i)
    {
        rotor.tick();
        const double t = static_cast<double>(i) / fs;
        const double hExpected = hTarget * (1.0 - std::exp(-t / hTauAccel));
        const double dExpected = dTarget * (1.0 - std::exp(-t / dTauAccel));
        maxHErrPct = std::max(maxHErrPct, std::abs(rotor.getHornHz() - hExpected) / hTarget * 100.0);
        maxDErrPct = std::max(maxDErrPct, std::abs(rotor.getDrumHz() - dExpected) / dTarget * 100.0);
        if (hT90Measured < 0.0 && rotor.getHornHz() >= 0.9 * hTarget)
            hT90Measured = t;
        if (dT90Measured < 0.0 && rotor.getDrumHz() >= 0.9 * dTarget)
            dT90Measured = t;
    }

    // Deceleration to Brake
    const double hStart = rotor.getHornHz();
    const double dStart = rotor.getDrumHz();
    p.lesSpeedMode = static_cast<int>(LeslieSpeedMode::Brake);
    rotor.updateTargets(p, 120.0);
    const double hTauDecel = p.lesHornDecelS / kLn10;
    const double dTauDecel = p.lesDrumDecelS / kLn10;

    double hDecelT90 = -1.0;
    double dDecelT90 = -1.0;
    const int totalDecel = static_cast<int>(12.0 * fs);
    for (int i = 1; i <= totalDecel; ++i)
    {
        rotor.tick();
        const double t = static_cast<double>(i) / fs;
        const double hExpected = hStart * std::exp(-t / hTauDecel);
        const double dExpected = dStart * std::exp(-t / dTauDecel);
        maxHErrPct = std::max(maxHErrPct, std::abs(rotor.getHornHz() - hExpected) / hStart * 100.0);
        maxDErrPct = std::max(maxDErrPct, std::abs(rotor.getDrumHz() - dExpected) / dStart * 100.0);
        if (hDecelT90 < 0.0 && rotor.getHornHz() <= 0.1 * hStart)
            hDecelT90 = t;
        if (dDecelT90 < 0.0 && rotor.getDrumHz() <= 0.1 * dStart)
            dDecelT90 = t;
    }

    std::cout << "[T4] Rotor max err H=" << maxHErrPct << "% D=" << maxDErrPct
              << "%, T90 accel H=" << hT90Measured << "s D=" << dT90Measured
              << "s, T90 decel H=" << hDecelT90 << "s D=" << dDecelT90 << "s\n";

    REQUIRE(maxHErrPct < 2.0);
    REQUIRE(maxDErrPct < 2.0);
    REQUIRE(std::abs(hT90Measured - p.lesHornAccelS) / p.lesHornAccelS < 0.05);
    REQUIRE(std::abs(dT90Measured - p.lesDrumAccelS) / p.lesDrumAccelS < 0.05);
    REQUIRE(std::abs(hDecelT90 - p.lesHornDecelS) / p.lesHornDecelS < 0.05);
    REQUIRE(std::abs(dDecelT90 - p.lesDrumDecelS) / p.lesDrumDecelS < 0.05);
}
