#pragma once

#include "DspPrimitives.h"
#include "Params.h"
#include "Util.h"
#include <array>

namespace rotogate
{

// Section 6.7: Farfisa-style electronic "rotating speaker" engine.
// 8-stage first-order all-pass phaser driven by horn rotor phase + high-frequency tremolo.
class FarfisaEngine
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void processSample(float inL, float inR, double hornPhase,
                       const EngineParams& params,
                       float& outL, float& outR) noexcept;

    float getLastPhaserCenterHz() const noexcept { return lastCenterHz; }
    float getLastTremGain() const noexcept { return lastTremGain; }

private:
    static constexpr int kNumStages = 8;

    struct AllpassStage
    {
        float z1 = 0.0f;

        void reset() noexcept { z1 = 0.0f; }

        float process(float x, float coeff) noexcept
        {
            // First-order allpass: H(z) = (coeff + z^-1) / (1 + coeff * z^-1)
            const float out = coeff * x + z1;
            z1 = flushDenormal(x - coeff * out);
            return out;
        }
    };

    double fs = 48000.0;
    std::array<std::array<AllpassStage, kNumStages>, 2> stages{};
    std::array<float, 2> feedbackState{ 0.0f, 0.0f };
    dsp::LR4Crossover crossover;

    float lastCenterHz = 900.0f;
    float lastTremGain = 1.0f;
};

} // namespace rotogate
