#include "GateEngine.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void GateEngine::prepare(double sampleRate, int maxExtraControlDelaySamples)
{
    fs = std::max(sampleRate, 1.0);
    sequencer.prepare(fs);
    lfo.prepare(fs);
    threshold.prepare(fs);

    const int maxLookahead = std::max(16, threshold.getLookaheadSamples(kNumLookaheadChoices - 1) + 16);
    for (auto& d : audioLookaheadDelay)
        d.prepare(maxLookahead);

    const int maxCtrlDelay = maxLookahead + std::max(16, maxExtraControlDelaySamples + 16);
    for (auto& d : ctrlDelay)
        d.prepare(maxCtrlDelay);

    depthSmooth.prepare(fs, 0.015);
    rangeLinSmooth.prepare(fs, 0.015);

    reset();
}

void GateEngine::reset() noexcept
{
    ppq = 0.0;
    sequencer.reset();
    lfo.reset();
    threshold.reset();
    for (auto& d : audioLookaheadDelay)
        d.reset(0.0f);
    for (auto& d : ctrlDelay)
        d.reset(1.0f);
    depthSmooth.reset(1.0f);
    rangeLinSmooth.reset(0.0f);
    lastFinalGain = 1.0f;
}

void GateEngine::processBlock(float* left, float* right,
                              const float* sidechainL, const float* sidechainR,
                              int numSamples,
                              const EngineParams& params,
                              const TransportInfo& /*transport*/,
                              double currentBpm,
                              bool runGateClock,
                              int externalControlDelaySamples) noexcept
{
    const auto mode = static_cast<GateMode>(params.gateMode);
    const int lookahead = threshold.getLookaheadSamples(params.thrLookaheadChoice);
    const bool useExternal = (static_cast<ThrKeySource>(params.thrKeySource) == ThrKeySource::External)
                          && (sidechainL != nullptr && sidechainR != nullptr);

    depthSmooth.setTarget(std::clamp(params.gateDepthPct * 0.01f, 0.0f, 1.0f));
    const float rangeLinTarget = (params.gateRangeDb <= -79.99f) ? 0.0f : dbToLin(params.gateRangeDb);
    rangeLinSmooth.setTarget(std::clamp(rangeLinTarget, 0.0f, 1.0f));

    const double ppqInc = std::clamp(currentBpm, 20.0, 300.0) / (60.0 * fs);
    const bool gateOpenIdle = (!runGateClock);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = right[i];

        // Delay audio by lookahead so Threshold gate sees transients ahead of time
        const float delL = audioLookaheadDelay[0].process(inL, lookahead);
        const float delR = audioLookaheadDelay[1].process(inR, lookahead);

        const float keyL = useExternal ? sidechainL[i] : inL;
        const float keyR = useExternal ? sidechainR[i] : inR;

        // Always tick sequencer/lfo gently or compute only active modes
        float seqG = 1.0f;
        float lfoGL = 1.0f;
        float lfoGR = 1.0f;
        float thrGL = 1.0f;
        float thrGR = 1.0f;
        float fkL = keyL;
        float fkR = keyR;

        if (mode == GateMode::Sequencer || mode == GateMode::SeqAndThreshold)
            seqG = gateOpenIdle ? 1.0f : sequencer.processSample(ppq, params);

        if (mode == GateMode::LFO)
        {
            if (gateOpenIdle)
            {
                lfoGL = 1.0f;
                lfoGR = 1.0f;
            }
            else
            {
                lfo.processSample(ppq, params, lfoGL, lfoGR);
            }
        }

        if (mode == GateMode::Threshold || mode == GateMode::SeqAndThreshold || params.thrListen)
            threshold.processSample(keyL, keyR, params, thrGL, thrGR, fkL, fkR);

        // Align Sequencer/LFO control signals by lookahead (+ optional upstream latency in LeslieThenGate mode)
        float alignedCtrlL = 1.0f;
        float alignedCtrlR = 1.0f;

        if (mode == GateMode::Sequencer)
        {
            const float g = ctrlDelay[0].process(seqG, lookahead + externalControlDelaySamples);
            (void)ctrlDelay[1].process(seqG, lookahead + externalControlDelaySamples);
            alignedCtrlL = g;
            alignedCtrlR = g;
        }
        else if (mode == GateMode::LFO)
        {
            alignedCtrlL = ctrlDelay[0].process(lfoGL, lookahead + externalControlDelaySamples);
            alignedCtrlR = ctrlDelay[1].process(lfoGR, lookahead + externalControlDelaySamples);
        }
        else if (mode == GateMode::Threshold)
        {
            (void)ctrlDelay[0].process(1.0f, lookahead + externalControlDelaySamples);
            (void)ctrlDelay[1].process(1.0f, lookahead + externalControlDelaySamples);
            alignedCtrlL = thrGL;
            alignedCtrlR = thrGR;
        }
        else // SeqAndThreshold
        {
            const float seqAligned = ctrlDelay[0].process(seqG, lookahead + externalControlDelaySamples);
            (void)ctrlDelay[1].process(seqG, lookahead + externalControlDelaySamples);
            alignedCtrlL = seqAligned * thrGL;
            alignedCtrlR = seqAligned * thrGR;
        }

        // Key listen overrides output for sidechain auditioning
        if (params.thrListen && (mode == GateMode::Threshold || mode == GateMode::SeqAndThreshold))
        {
            left[i] = fkL;
            right[i] = fkR;
            lastFinalGain = 0.5f * (thrGL + thrGR);
        }
        else
        {
            float gL = params.gateInvert ? (1.0f - alignedCtrlL) : alignedCtrlL;
            float gR = params.gateInvert ? (1.0f - alignedCtrlR) : alignedCtrlR;

            const float depth = depthSmooth.next();
            const float rangeLin = rangeLinSmooth.next();

            const float finalL = depth * (rangeLin + (1.0f - rangeLin) * gL) + (1.0f - depth);
            const float finalR = depth * (rangeLin + (1.0f - rangeLin) * gR) + (1.0f - depth);

            left[i] = delL * finalL;
            right[i] = delR * finalR;
            lastFinalGain = 0.5f * (finalL + finalR);
        }

        ppq += ppqInc;
    }
}

} // namespace rotogate
