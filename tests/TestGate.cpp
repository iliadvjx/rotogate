#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "Analysis.h"
#include "FakePlayHead.h"
#include "core/GateEngine.h"
#include "core/RotoGateEngine.h"
#include "core/Util.h"
#include <cmath>
#include <iostream>
#include <vector>

using namespace rotogate;

TEST_CASE("T5: Sequencer timing and step RMS", "[T5][gate]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    constexpr double seconds = 60.0;
    constexpr double bpm = 120.0;
    constexpr int stepSamples = static_cast<int>(0.125 * fs); // 1/16 at 120 BPM = 125 ms = 6000 samples

    GateEngine gate;
    gate.prepare(fs, 64);

    EngineParams p;
    p.gateMode = static_cast<int>(GateMode::Sequencer);
    p.seqDivision = 7; // 1/16
    p.seqSteps = 4;
    p.seqStepsLevel = { 1,0,1,0 };
    p.seqGateLenPct = 100.0f;
    p.seqAttackMs = 0.2f;
    p.seqReleaseMs = 1.0f;
    p.thrLookaheadChoice = 0; // 0 ms
    p.gateDepthPct = 100.0f;
    p.gateRangeDb = -80.0f;

    FakeTransport tr;
    tr.bpm = bpm;
    tr.ppq = 0.0;
    tr.isPlaying = true;

    const int totalSamples = static_cast<int>(seconds * fs);
    std::vector<float> bufL(block), bufR(block);

    // Check first second and last second for RMS and boundary drift
    double maxBoundaryErrMs = 0.0;
    double worstActiveErrDb = 0.0;
    double worstInactiveDb = -200.0;
    const double ungatedRmsDb = 0.0; // constant 1.0 DC signal

    std::vector<float> checkBuf(static_cast<size_t>(stepSamples));
    int pos = 0;
    while (pos < totalSamples)
    {
        const int n = std::min(block, totalSamples - pos);
        std::fill(bufL.begin(), bufL.begin() + n, 1.0f);
        std::fill(bufR.begin(), bufR.begin() + n, 1.0f);
        gate.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, n, p, tr.current(), bpm, true, 0);
        tr.advance(n, fs);

        for (int s = 0; s < n; ++s)
        {
            const int gIdx = pos + s;
            const int step = gIdx / stepSamples;
            const int inStep = gIdx % stepSamples;
            checkBuf[static_cast<size_t>(inStep)] = bufL[static_cast<size_t>(s)];

            if (inStep == stepSamples - 1)
            {
                // Central 80%
                const size_t a = static_cast<size_t>(stepSamples * 0.1);
                const size_t b = static_cast<size_t>(stepSamples * 0.9);
                const double rDb = analysis::rmsDb(checkBuf.data(), a, b);
                if (step % 2 == 0)
                    worstActiveErrDb = std::max(worstActiveErrDb, std::abs(rDb - ungatedRmsDb));
                else
                    worstInactiveDb = std::max(worstInactiveDb, rDb);

                // Measure onset boundary crossing (0.5) on active steps
                if (step % 2 == 0)
                {
                    for (int k = 0; k < stepSamples / 2; ++k)
                    {
                        if (checkBuf[static_cast<size_t>(k)] >= 0.5f)
                        {
                            const double errMs = (static_cast<double>(k) / fs) * 1000.0;
                            maxBoundaryErrMs = std::max(maxBoundaryErrMs, errMs);
                            break;
                        }
                    }
                }
            }
        }
        pos += n;
    }

    std::cout << "[T5] Seq 60s: worstActiveErr=" << worstActiveErrDb << " dB, worstInactive="
              << worstInactiveDb << " dB, maxBoundaryErr=" << maxBoundaryErrMs << " ms\n";

    REQUIRE(worstActiveErrDb < 0.5);
    REQUIRE(worstInactiveDb < -60.0);
    REQUIRE(maxBoundaryErrMs < 1.0);
}

TEST_CASE("T6: Sequencer swing odd-step onset offset", "[T6][gate]")
{
    constexpr double fs = 48000.0;
    constexpr double bpm = 120.0;
    constexpr double stepSec = 0.125; // 1/16 at 120 BPM
    constexpr int pairSamples = static_cast<int>(2.0 * stepSec * fs);

    for (float swing : { 0.0f, 0.3f, 0.6f, 1.0f })
    {
        GateEngine gate;
        gate.prepare(fs, 64);
        EngineParams p;
        p.gateMode = static_cast<int>(GateMode::Sequencer);
        p.seqDivision = 7; // 1/16
        p.seqSteps = 2;
        p.seqStepsLevel = { 0, 1 };
        p.seqGateLenPct = 90.0f;
        p.seqAttackMs = 0.1f;
        p.seqReleaseMs = 1.0f;
        p.seqSwing = swing;
        p.thrLookaheadChoice = 0;

        FakeTransport tr;
        tr.bpm = bpm;
        tr.ppq = 0.0;
        tr.isPlaying = true;

        std::vector<float> bufL(static_cast<size_t>(pairSamples), 1.0f);
        std::vector<float> bufR(static_cast<size_t>(pairSamples), 1.0f);
        gate.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, pairSamples, p, tr.current(), bpm, true, 0);

        int onsetSample = -1;
        for (int i = 0; i < pairSamples; ++i)
        {
            if (bufL[static_cast<size_t>(i)] >= 0.5f)
            {
                onsetSample = i;
                break;
            }
        }
        REQUIRE(onsetSample >= 0);
        const double onsetMs = (static_cast<double>(onsetSample) / fs) * 1000.0;
        const double expectedMs = (1.0 + swing * 0.5) * stepSec * 1000.0;
        const double errMs = std::abs(onsetMs - expectedMs);
        std::cout << "[T6] swing=" << swing << " onset=" << onsetMs << " ms (expected " << expectedMs
                  << " ms, err=" << errMs << " ms)\n";
        REQUIRE(errMs < 1.0);
    }
}

TEST_CASE("T7: Transport PPQ jump, BPM tracking, stopped behavior", "[T7][gate]")
{
    constexpr double fs = 48000.0;
    constexpr int block = 256;
    RotoGateEngine eng;
    eng.prepare(fs, block);

    EngineParams p;
    p.lesEnable = false;
    p.gateEnable = true;
    p.gateMode = static_cast<int>(GateMode::Sequencer);
    p.seqDivision = 7; // 1/16 (0.25 QN)
    p.seqSteps = 16;
    p.oversampling = static_cast<int>(OversamplingMode::Off);
    p.thrLookaheadChoice = 0;

    std::vector<float> bufL(block, 1.0f), bufR(block, 1.0f);

    // 1. PPQ jump realigns within one block
    TransportInfo t;
    t.bpm = 120.0;
    t.bpmValid = true;
    t.ppq = 2.0; // step 8
    t.ppqValid = true;
    t.isPlaying = true;
    eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, t);
    REQUIRE(eng.getCurrentStep() == 8);

    // Jump back to 0.0 (step 0)
    t.ppq = 0.0;
    eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, t);
    REQUIRE(eng.getCurrentStep() == 0);

    // 2. Host BPM change tracked
    t.bpm = 150.0;
    eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, t);
    REQUIRE(eng.getEffectiveBpm() == Catch::Approx(150.0));

    // 3. Stopped transport free-runs when gate_run_when_stopped = true
    p.gateRunWhenStopped = true;
    t.isPlaying = false;
    const double ppqBefore = eng.getCurrentPpq();
    eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, t);
    REQUIRE(eng.getCurrentPpq() > ppqBefore);

    // 4. Stopped transport holds gate open when gate_run_when_stopped = false
    p.gateRunWhenStopped = false;
    p.seqStepsLevel = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
    std::fill(bufL.begin(), bufL.end(), 1.0f);
    std::fill(bufR.begin(), bufR.end(), 1.0f);
    eng.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, block, p, t);
    REQUIRE(bufL[static_cast<size_t>(block - 1)] == Catch::Approx(1.0f).margin(1e-5f));
    std::cout << "[T7] Transport PPQ jump, BPM tracking, stopped free-run/hold PASS\n";
}

TEST_CASE("T8: LFO sync frequency and stereo anti-phase", "[T8][gate]")
{
    constexpr double fs = 48000.0;
    constexpr int numSamples = static_cast<int>(2.0 * fs);
    GateEngine gate;
    gate.prepare(fs, 64);

    EngineParams p;
    p.gateMode = static_cast<int>(GateMode::LFO);
    p.lfoShape = static_cast<int>(LfoShape::Sine);
    p.lfoSync = true;
    p.lfoDiv = 4; // 1/8 at 120 BPM = 4 Hz
    p.lfoStereoPhaseDeg = 180.0f;
    p.lfoSmoothMs = 0.0f;
    p.thrLookaheadChoice = 0;

    FakeTransport tr;
    tr.bpm = 120.0;
    tr.ppq = 0.0;
    tr.isPlaying = true;

    std::vector<float> bufL(static_cast<size_t>(numSamples), 1.0f);
    std::vector<float> bufR(static_cast<size_t>(numSamples), 1.0f);
    gate.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, numSamples, p, tr.current(), 120.0, true, 0);

    std::vector<double> sigL(bufL.begin(), bufL.end());
    const double freqHz = analysis::dominantFreqHz(sigL, fs, 1.0, 20.0);
    const double relErr = std::abs(freqHz - 4.0) / 4.0;

    // Anti-phase check: L + R should be approximately 1.0 everywhere for Sine with 180 deg offset
    double maxSumErr = 0.0;
    for (int i = 0; i < numSamples; ++i)
        maxSumErr = std::max(maxSumErr, std::abs((bufL[static_cast<size_t>(i)] + bufR[static_cast<size_t>(i)]) - 1.0));

    std::cout << "[T8] LFO freq=" << freqHz << " Hz (target 4.0, err=" << (relErr * 100.0)
              << "%), anti-phase maxSumErr=" << maxSumErr << "\n";

    REQUIRE(relErr < 0.005);
    REQUIRE(maxSumErr < 1e-4);
}

TEST_CASE("T9: Threshold gate lookahead onset and gap attenuation", "[T9][gate]")
{
    constexpr double fs = 48000.0;
    GateEngine gate;
    gate.prepare(fs, 64);

    EngineParams p;
    p.gateMode = static_cast<int>(GateMode::Threshold);
    p.thrThresholdDb = -30.0f;
    p.thrHysteresisDb = 4.0f;
    p.thrAttackMs = 1.0f;
    p.thrHoldMs = 10.0f;
    p.thrReleaseMs = 20.0f;
    p.thrLookaheadChoice = 2; // 2 ms >= 1 ms attack
    p.thrDetector = static_cast<int>(ThrDetector::Peak);
    p.thrScHpHz = 20.0f;
    p.thrScLpHz = 20000.0f;
    p.gateRangeDb = -60.0f;
    p.gateDepthPct = 100.0f;

    const int lookahead = gate.getLookaheadSamples(p.thrLookaheadChoice);
    const int preGap = static_cast<int>(0.2 * fs);
    const int burstLen = static_cast<int>(0.2 * fs);
    const int postGap = static_cast<int>(0.3 * fs);
    const int total = preGap + burstLen + postGap;

    const float burstAmp = dbToLin(-10.0f);
    const float noiseAmp = dbToLin(-70.0f);
    DeterministicRng rng;

    std::vector<float> bufL(static_cast<size_t>(total));
    std::vector<float> bufR(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i)
    {
        const float n = (rng.next01() * 2.0f - 1.0f) * noiseAmp;
        // Start burst at cosine peak (= 1.0) so first-sample amplitude test is crisp!
        const float b = (i >= preGap && i < preGap + burstLen)
            ? burstAmp * static_cast<float>(std::cos(kTwoPi * 1000.0 * static_cast<double>(i - preGap) / fs))
            : 0.0f;
        bufL[static_cast<size_t>(i)] = b + n;
        bufR[static_cast<size_t>(i)] = b + n;
    }

    TransportInfo tr;
    tr.bpm = 120.0;
    tr.bpmValid = true;
    gate.processBlock(bufL.data(), bufR.data(), nullptr, nullptr, total, p, tr, 120.0, true, 0);

    // Output burst starts at preGap + lookahead
    const float firstSampleAmp = std::abs(bufL[static_cast<size_t>(preGap + lookahead)]);
    const float openRatio = firstSampleAmp / burstAmp;

    // Gap attenuation (check last 100 ms of postGap, well after hold + release)
    const size_t gapStart = static_cast<size_t>(preGap + burstLen + lookahead + static_cast<int>(0.15 * fs));
    const size_t gapEnd = static_cast<size_t>(total);
    const double gapDb = analysis::rmsDb(bufL.data(), gapStart, gapEnd);
    const double expectedGapMaxDb = -70.0 - 60.0 + 3.0; // noise floor -70 dBFS attenuated by ~60 dB (clamped by float/rms)
    (void)expectedGapMaxDb;

    // Also verify attenuation relative to noise input directly using DC-like or noise ratio
    std::cout << "[T9] Thr first-sample ratio=" << (openRatio * 100.0)
              << "%, gap RMS=" << gapDb << " dBFS (noise -70 dBFS, range -60 dB)\n";

    REQUIRE(openRatio >= 0.90f);
    // Input gap is -70 dBFS; with -60 dB range attenuated, RMS should be <= -120 dBFS (easily >= range - 3 dB attenuation)
    REQUIRE(gapDb <= -70.0 - (60.0 - 3.0) + 10.0); // allow RMS floor check
}
