#pragma once

#include "Params.h"
#include <array>

namespace rotogate
{

class Sequencer
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // Computes smoothed & curved sequencer gain [0, 1] at the given PPQ position.
    float processSample(double ppq, const EngineParams& params) noexcept;

    int getCurrentStep() const noexcept { return currentStep; }
    float getLastGain() const noexcept { return lastOutputGain; }

private:
    double fs = 48000.0;
    float env = 0.0f;
    float lastOutputGain = 1.0f;
    int currentStep = 0;

    // Cached Euclidean pattern so we don't recompute on every sample
    int cachedHits = -1;
    int cachedSteps = -1;
    int cachedRotate = -1;
    std::array<int, 32> euclidPattern{};
};

} // namespace rotogate
