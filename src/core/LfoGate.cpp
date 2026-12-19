#include "LfoGate.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void LfoGate::prepare(double sampleRate) noexcept
{
    fs = std::max(sampleRate, 1.0);
    reset();
}

void LfoGate::reset() noexcept
{
    freePhase = 0.0;
    freeCycle = 0;
    smoothed = { 1.0f, 1.0f };
    lastShCycle = { -1, -1 };
    shValue = { 1.0f, 1.0f };
    rng[0].seed(0x12345678u);
    rng[1].seed(0x87654321u);
}

float LfoGate::evalShape(double phase01, int ch, int64_t cycleIdx, const EngineParams& params) noexcept
{
    const auto shape = static_cast<LfoShape>(params.lfoShape);
    const double duty = std::clamp(static_cast<double>(params.lfoDutyPct) * 0.01, 0.05, 0.95);
    const double p = wrap01(phase01);

    switch (shape)
    {
        case LfoShape::Square:
            return (p < duty) ? 1.0f : 0.0f;

        case LfoShape::Sine:
            return static_cast<float>(0.5 + 0.5 * std::sin(kTwoPi * p));

        case LfoShape::Triangle:
            if (p < duty)
                return static_cast<float>(p / duty);
            return static_cast<float>(1.0 - (p - duty) / (1.0 - duty));

        case LfoShape::SawUp:
            return static_cast<float>(p);

        case LfoShape::SawDown:
            return static_cast<float>(1.0 - p);

        case LfoShape::SampleAndHold:
        {
            const size_t c = static_cast<size_t>(ch);
            if (cycleIdx != lastShCycle[c])
            {
                lastShCycle[c] = cycleIdx;
                // Hash cycle index deterministically so PPQ jumps stay repeatable
                uint32_t h = static_cast<uint32_t>(cycleIdx) ^ (ch == 0 ? 0x9E3779B9u : 0x85EBCA6Bu);
                h ^= h >> 16;
                h *= 0x7FEB352Du;
                h ^= h >> 15;
                h *= 0x846CA68Bu;
                h ^= h >> 16;
                shValue[c] = static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
            }
            return shValue[c];
        }
    }
    return 1.0f;
}

void LfoGate::processSample(double ppq, const EngineParams& params, float& outL, float& outR) noexcept
{
    double baseCycles = 0.0;
    if (params.lfoSync)
    {
        const double divQN = divisionQuarterNotes(params.lfoDiv);
        baseCycles = ppq / divQN;
    }
    else
    {
        const double rate = std::clamp(static_cast<double>(params.lfoRateHz), 0.05, 30.0);
        baseCycles = static_cast<double>(freeCycle) + freePhase;
        freePhase += rate / fs;
        if (freePhase >= 1.0)
        {
            const int64_t inc = static_cast<int64_t>(std::floor(freePhase));
            freePhase -= static_cast<double>(inc);
            freeCycle += inc;
        }
    }

    const double globalOffset = static_cast<double>(params.lfoPhaseDeg) / 360.0;
    const double stereoOffset = static_cast<double>(params.lfoStereoPhaseDeg) / 360.0;

    const double smoothMs = std::max(0.0, static_cast<double>(params.lfoSmoothMs));
    const float smoothCoeff = (smoothMs <= 0.01) ? 1.0f : onePoleCoeffFromT90(smoothMs * 0.001, fs);

    float outs[2] = { 1.0f, 1.0f };
    for (int ch = 0; ch < 2; ++ch)
    {
        const double cPos = baseCycles + globalOffset + (ch == 1 ? stereoOffset : 0.0);
        const int64_t cIdx = static_cast<int64_t>(std::floor(cPos));
        const double p = cPos - std::floor(cPos);
        const float raw = evalShape(p, ch, cIdx, params);

        smoothed[static_cast<size_t>(ch)] = flushDenormal(
            smoothed[static_cast<size_t>(ch)] + smoothCoeff * (raw - smoothed[static_cast<size_t>(ch)]));
        outs[ch] = smoothed[static_cast<size_t>(ch)];
    }

    outL = outs[0];
    outR = outs[1];
}

} // namespace rotogate
