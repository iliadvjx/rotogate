#include "Sequencer.h"
#include "Euclid.h"
#include "Util.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void Sequencer::prepare(double sampleRate) noexcept
{
    fs = std::max(sampleRate, 1.0);
    reset();
}

void Sequencer::reset() noexcept
{
    env = 0.0f;
    lastOutputGain = 1.0f;
    currentStep = 0;
    cachedHits = -1;
    cachedSteps = -1;
    cachedRotate = -1;
}

float Sequencer::processSample(double ppq, const EngineParams& params) noexcept
{
    const double stepLenQN = divisionQuarterNotes(params.seqDivision);
    const int numSteps = std::clamp(params.seqSteps, 1, 32);

    // Refresh cached Euclidean pattern only when its parameters change
    if (static_cast<SeqSource>(params.seqSource) == SeqSource::Euclid)
    {
        const int hits = std::clamp(params.seqEuclidHits, 0, 32);
        const int rot = std::clamp(params.seqEuclidRotate, 0, 31);
        if (hits != cachedHits || numSteps != cachedSteps || rot != cachedRotate)
        {
            euclidPattern = generateEuclidPattern(hits, numSteps, rot);
            cachedHits = hits;
            cachedSteps = numSteps;
            cachedRotate = rot;
        }
    }

    // Global step position with integer + fine phase offsets
    const double p = ppq / stepLenQN
                   + static_cast<double>(params.seqPhaseOffset)
                   + static_cast<double>(params.seqPhaseFine);

    // Swing applied per pair of steps: boundaries at 0, (1 + o), 2 where o = swing * 0.5
    const double o = static_cast<double>(std::clamp(params.seqSwing, 0.0f, 1.0f)) * 0.5;
    const double pairFloor = std::floor(p * 0.5);
    const double pairFrac = p - 2.0 * pairFloor; // in [0, 2)

    int64_t globalStep = static_cast<int64_t>(pairFloor) * 2;
    double localPhase = 0.0;
    if (pairFrac < (1.0 + o))
    {
        localPhase = pairFrac / (1.0 + o);
    }
    else
    {
        globalStep += 1;
        localPhase = (pairFrac - (1.0 + o)) / (1.0 - o);
    }
    localPhase = std::clamp(localPhase, 0.0, 1.0);

    const int stepIdx = static_cast<int>(((globalStep % numSteps) + numSteps) % numSteps);
    currentStep = stepIdx;

    float level = 0.0f;
    if (static_cast<SeqSource>(params.seqSource) == SeqSource::Euclid)
        level = static_cast<float>(euclidPattern[static_cast<size_t>(stepIdx)]);
    else
        level = std::clamp(params.seqStepsLevel[static_cast<size_t>(stepIdx)], 0.0f, 1.0f);

    const float gateLen01 = std::clamp(params.seqGateLenPct * 0.01f, 0.05f, 1.0f);
    const float rawTarget = (gateLen01 >= 0.9999f || localPhase < static_cast<double>(gateLen01))
        ? level
        : 0.0f;

    // One-pole attack/release smoothing (T90 convention: reaches 90% in attack/release ms)
    const double timeMs = (rawTarget > env)
        ? static_cast<double>(std::max(0.05f, params.seqAttackMs))
        : static_cast<double>(std::max(0.1f, params.seqReleaseMs));
    const float coeff = onePoleCoeffFromT90(timeMs * 0.001, fs);
    env = flushDenormal(env + coeff * (rawTarget - env));

    // Curve shaping: g -> g^(2^(2*curve))
    const float curve = std::clamp(params.seqCurve, -1.0f, 1.0f);
    float shaped = env;
    if (std::abs(curve) > 1.0e-4f)
    {
        const float exponent = std::pow(2.0f, 2.0f * curve);
        shaped = std::pow(std::clamp(env, 0.0f, 1.0f), exponent);
    }

    lastOutputGain = shaped;
    return shaped;
}

} // namespace rotogate
