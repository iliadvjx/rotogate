#pragma once

#include "Params.h"
#include "Util.h"
#include <array>
#include <cstdint>

namespace rotogate
{

class LfoGate
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // Outputs stereo LFO gate gains in [0, 1] (only gate mode allowed to differ L/R).
    void processSample(double ppq, const EngineParams& params, float& outL, float& outR) noexcept;

    float getLastGainL() const noexcept { return smoothed[0]; }
    float getLastGainR() const noexcept { return smoothed[1]; }

private:
    float evalShape(double phase01, int ch, int64_t cycleIdx, const EngineParams& params) noexcept;

    double fs = 48000.0;
    double freePhase = 0.0;
    int64_t freeCycle = 0;

    std::array<float, 2> smoothed{ 1.0f, 1.0f };
    std::array<int64_t, 2> lastShCycle{ -1, -1 };
    std::array<float, 2> shValue{ 1.0f, 1.0f };
    std::array<DeterministicRng, 2> rng;
};

} // namespace rotogate
