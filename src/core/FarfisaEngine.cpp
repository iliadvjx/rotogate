#include "FarfisaEngine.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void FarfisaEngine::prepare(double sampleRate) noexcept
{
    fs = std::max(sampleRate, 1.0);
    crossover.prepare(fs);
    reset();
}

void FarfisaEngine::reset() noexcept
{
    for (auto& chStages : stages)
        for (auto& st : chStages)
            st.reset();
    feedbackState = { 0.0f, 0.0f };
    crossover.reset();
    lastCenterHz = 900.0f;
    lastTremGain = 1.0f;
}

void FarfisaEngine::processSample(float inL, float inR, double hornPhase,
                                  const EngineParams& params,
                                  float& outL, float& outR) noexcept
{
    crossover.setCutoff(static_cast<double>(params.lesCrossoverHz));

    const double scaledPhase = wrap01(hornPhase * static_cast<double>(params.farTremHzScale));
    const float lfo = static_cast<float>(std::sin(kTwoPi * scaledPhase));
    const float lfo01 = 0.5f * (lfo + 1.0f);

    const float depth = std::clamp(params.farPhaserDepth, 0.0f, 1.0f);
    const float baseCenter = std::clamp(params.farPhaserCenterHz, 200.0f, 4000.0f);
    const float sweepHz = std::clamp(baseCenter * std::pow(2.0f, 1.65f * depth * lfo),
                                     80.0f, static_cast<float>(fs * 0.42));
    lastCenterHz = sweepHz;

    const float t = std::tan(static_cast<float>(kPi) * sweepHz / static_cast<float>(fs));
    const float apCoeff = std::clamp((t - 1.0f) / (t + 1.0f), -0.99f, 0.99f);

    const float fb = std::clamp(params.farPhaserFeedback, -0.9f, 0.9f);
    const float tremDepth = std::clamp(params.farTremDepth, 0.0f, 1.0f);
    const float tremGain = (1.0f - tremDepth) + tremDepth * lfo01;
    lastTremGain = tremGain;

    const float inputs[2] = { inL, inR };
    float outputs[2] = { 0.0f, 0.0f };

    for (int ch = 0; ch < 2; ++ch)
    {
        float coeff = apCoeff;
        if (ch == 1)
        {
            const float lfoR = static_cast<float>(std::sin(kTwoPi * wrap01(scaledPhase + 0.125)));
            const float sweepR = std::clamp(baseCenter * std::pow(2.0f, 1.65f * depth * lfoR),
                                            80.0f, static_cast<float>(fs * 0.42));
            const float tr = std::tan(static_cast<float>(kPi) * sweepR / static_cast<float>(fs));
            coeff = std::clamp((tr - 1.0f) / (tr + 1.0f), -0.99f, 0.99f);
        }

        float s = inputs[ch] + fb * feedbackState[static_cast<size_t>(ch)];
        s = std::clamp(s, -8.0f, 8.0f);
        for (int i = 0; i < kNumStages; ++i)
            s = stages[static_cast<size_t>(ch)][static_cast<size_t>(i)].process(s, coeff);

        feedbackState[static_cast<size_t>(ch)] = flushDenormal(s);

        const float phased = 0.5f * (inputs[ch] + s);

        float low = 0.0f;
        float high = 0.0f;
        crossover.processSample(ch, phased, low, high);

        outputs[ch] = low + high * tremGain;
    }

    outL = outputs[0];
    outR = outputs[1];
}

} // namespace rotogate
