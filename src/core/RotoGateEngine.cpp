#include "RotoGateEngine.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void RotoGateEngine::prepare(double sampleRate, int maxBlockSize)
{
    fs = std::max(sampleRate, 1.0);
    preparedBlockSize = std::max(64, maxBlockSize);

    leslie.prepare(fs, preparedBlockSize);

    const int maxOsLatency = std::max(
        leslie.getOversamplingLatencySamples(static_cast<int>(OversamplingMode::X2)),
        leslie.getOversamplingLatencySamples(static_cast<int>(OversamplingMode::X4)));
    gate.prepare(fs, maxOsLatency + 16);

    const int maxLookahead = gate.getLookaheadSamples(kNumLookaheadChoices - 1);
    const int maxTotalLatency = std::max(16, maxOsLatency + maxLookahead + 32);

    dryL.assign(static_cast<size_t>(preparedBlockSize), 0.0f);
    dryR.assign(static_cast<size_t>(preparedBlockSize), 0.0f);
    for (int ch = 0; ch < 2; ++ch)
    {
        globalDryDelay[static_cast<size_t>(ch)].prepare(maxTotalLatency);
        moduleCompDelay[static_cast<size_t>(ch)].prepare(maxTotalLatency);
    }

    inGainSmooth.prepare(fs, 0.015);
    outGainSmooth.prepare(fs, 0.015);
    mixSmooth.prepare(fs, 0.015);

    reset();
}

void RotoGateEngine::reset() noexcept
{
    leslie.reset();
    gate.reset();
    for (int ch = 0; ch < 2; ++ch)
    {
        globalDryDelay[static_cast<size_t>(ch)].reset(0.0f);
        moduleCompDelay[static_cast<size_t>(ch)].reset(0.0f);
    }
    inGainSmooth.reset(1.0f);
    outGainSmooth.reset(1.0f);
    mixSmooth.reset(1.0f);
    snapSmoothers = true;
    lastEffectiveBpm = 120.0;
}

int RotoGateEngine::getLatencySamples(int oversamplingMode, int thrLookaheadChoice) const noexcept
{
    const int osLat = leslie.getOversamplingLatencySamples(oversamplingMode);
    const int laLat = gate.getLookaheadSamples(thrLookaheadChoice);
    return osLat + laLat;
}

int RotoGateEngine::getLatencySamples(const EngineParams& params) const noexcept
{
    return getLatencySamples(params.oversampling, params.thrLookaheadChoice);
}

void RotoGateEngine::processBlock(float* left, float* right,
                                  const float* sidechainL, const float* sidechainR,
                                  int numSamples,
                                  const EngineParams& params,
                                  const TransportInfo& transport) noexcept
{
    if (numSamples <= 0 || left == nullptr || right == nullptr)
        return;

    // Effective BPM (Section 7.2)
    double bpm = static_cast<double>(std::clamp(params.manualBpm, 20.0f, 300.0f));
    if (static_cast<BpmSource>(params.bpmSource) == BpmSource::Host && transport.bpmValid)
        bpm = std::clamp(transport.bpm, 20.0, 300.0);
    lastEffectiveBpm = bpm;

    // Transport PPQ sync: hard-resync if difference > 1 ms equivalent (Section 7.2)
    const bool hostSyncActive = transport.isPlaying && transport.ppqValid;
    if (hostSyncActive)
    {
        const double oneMsPpq = 0.001 * (bpm / 60.0);
        if (std::abs(transport.ppq - gate.getPpq()) > oneMsPpq)
            gate.setPpq(transport.ppq);
    }

    const bool runGateClock = hostSyncActive || params.gateRunWhenStopped;

    // Chunk arbitrarily large host blocks into preparedBlockSize chunks
    int offset = 0;
    while (offset < numSamples)
    {
        const int chunk = std::min(numSamples - offset, preparedBlockSize);
        const float* scL = (sidechainL != nullptr) ? (sidechainL + offset) : nullptr;
        const float* scR = (sidechainR != nullptr) ? (sidechainR + offset) : nullptr;
        processChunk(left + offset, right + offset, scL, scR, chunk,
                     params, transport, bpm, runGateClock);
        offset += chunk;
    }
}

void RotoGateEngine::processChunk(float* left, float* right,
                                  const float* sidechainL, const float* sidechainR,
                                  int numSamples,
                                  const EngineParams& params,
                                  const TransportInfo& transport,
                                  double effectiveBpm,
                                  bool runGateClock) noexcept
{
    const int osLat = leslie.getOversamplingLatencySamples(params.oversampling);
    const int laLat = gate.getLookaheadSamples(params.thrLookaheadChoice);
    const int totalLat = osLat + laLat;

    // Sanitize input and feed dry latency-aligned delay line
    for (int i = 0; i < numSamples; ++i)
    {
        const float sL = sanitizeSample(left[i]);
        const float sR = sanitizeSample(right[i]);
        left[i] = sL;
        right[i] = sR;

        dryL[static_cast<size_t>(i)] = globalDryDelay[0].process(sL, totalLat);
        dryR[static_cast<size_t>(i)] = globalDryDelay[1].process(sR, totalLat);
    }

    // Fast path for bypass or both modules disabled: exact latency-compensated dry copy
    const bool bypassAll = params.bypass || (!params.lesEnable && !params.gateEnable);
    if (bypassAll)
    {
        // Still advance internal PPQ so clock stays continuous when re-enabled
        const double ppqInc = effectiveBpm / (60.0 * fs);
        gate.setPpq(gate.getPpq() + ppqInc * static_cast<double>(numSamples));

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = clampOutput(dryL[static_cast<size_t>(i)]);
            right[i] = clampOutput(dryR[static_cast<size_t>(i)]);
        }
        return;
    }

    // Input gain
    const float targetInGain = dbToLin(std::clamp(params.inGainDb, -24.0f, 24.0f));
    const float targetOutGain = dbToLin(std::clamp(params.outGainDb, -24.0f, 12.0f));
    const float targetMix = std::clamp(params.mixPct * 0.01f, 0.0f, 1.0f);
    if (snapSmoothers)
    {
        inGainSmooth.reset(targetInGain);
        outGainSmooth.reset(targetOutGain);
        mixSmooth.reset(targetMix);
        snapSmoothers = false;
    }
    else
    {
        inGainSmooth.setTarget(targetInGain);
        outGainSmooth.setTarget(targetOutGain);
        mixSmooth.setTarget(targetMix);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float gIn = inGainSmooth.next();
        left[i] *= gIn;
        right[i] *= gIn;
    }

    const auto order = static_cast<SignalOrder>(params.order);
    if (order == SignalOrder::GateThenLeslie)
    {
        if (params.gateEnable)
        {
            gate.processBlock(left, right, sidechainL, sidechainR, numSamples,
                              params, transport, effectiveBpm, runGateClock, 0);
        }
        else
        {
            const double ppqInc = effectiveBpm / (60.0 * fs);
            gate.setPpq(gate.getPpq() + ppqInc * static_cast<double>(numSamples));
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] = moduleCompDelay[0].process(left[i], laLat);
                right[i] = moduleCompDelay[1].process(right[i], laLat);
            }
        }

        if (params.lesEnable)
        {
            leslie.processBlock(left, right, numSamples, params, effectiveBpm);
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] = moduleCompDelay[0].process(left[i], osLat);
                right[i] = moduleCompDelay[1].process(right[i], osLat);
            }
        }
    }
    else // LeslieThenGate
    {
        if (params.lesEnable)
        {
            leslie.processBlock(left, right, numSamples, params, effectiveBpm);
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] = moduleCompDelay[0].process(left[i], osLat);
                right[i] = moduleCompDelay[1].process(right[i], osLat);
            }
        }

        if (params.gateEnable)
        {
            const int extDelay = params.lesEnable ? osLat : osLat;
            gate.processBlock(left, right, sidechainL, sidechainR, numSamples,
                              params, transport, effectiveBpm, runGateClock, extDelay);
        }
        else
        {
            const double ppqInc = effectiveBpm / (60.0 * fs);
            gate.setPpq(gate.getPpq() + ppqInc * static_cast<double>(numSamples));
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] = moduleCompDelay[0].process(left[i], laLat);
                right[i] = moduleCompDelay[1].process(right[i], laLat);
            }
        }
    }

    // Output gain + global equal-power mix (dry delayed by exact reported latency) + safety clamp
    for (int i = 0; i < numSamples; ++i)
    {
        const float gOut = outGainSmooth.next();
        const float m = mixSmooth.next();
        const float gDry = equalPowerDry(m);
        const float gWet = equalPowerWet(m);

        // When mix == 0 exactly, avoid any floating-point residual from wet * 0
        if (m <= 0.0f)
        {
            left[i] = clampOutput(dryL[static_cast<size_t>(i)]);
            right[i] = clampOutput(dryR[static_cast<size_t>(i)]);
        }
        else
        {
            left[i] = clampOutput(dryL[static_cast<size_t>(i)] * gDry + (left[i] * gOut) * gWet);
            right[i] = clampOutput(dryR[static_cast<size_t>(i)] * gDry + (right[i] * gOut) * gWet);
        }
    }
}

} // namespace rotogate
