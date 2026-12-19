#pragma once

#include "LfoGate.h"
#include "Params.h"
#include "Sequencer.h"
#include "ThresholdGate.h"
#include "Transport.h"
#include "Util.h"
#include <array>

namespace rotogate
{

class GateEngine
{
public:
    void prepare(double sampleRate, int maxExtraControlDelaySamples);
    void reset() noexcept;

    int getLookaheadSamples(int lookaheadChoice) const noexcept
    {
        return threshold.getLookaheadSamples(lookaheadChoice);
    }

    // Processes stereo block in-place.
    // sidechainL/R may be nullptr if external sidechain bus is unavailable.
    // externalControlDelaySamples: delay already present on audio (e.g. Leslie oversampling latency in LeslieThenGate mode).
    void processBlock(float* left, float* right,
                      const float* sidechainL, const float* sidechainR,
                      int numSamples,
                      const EngineParams& params,
                      const TransportInfo& transport,
                      double currentBpm,
                      bool runGateClock,
                      int externalControlDelaySamples) noexcept;

    // Called from RotoGateEngine to keep internal PPQ synced cleanly
    void setPpq(double newPpq) noexcept { ppq = newPpq; }
    double getPpq() const noexcept { return ppq; }

    int getCurrentStep() const noexcept { return sequencer.getCurrentStep(); }
    float getLastGateGain() const noexcept { return lastFinalGain; }

private:
    double fs = 48000.0;
    double ppq = 0.0;

    Sequencer sequencer;
    LfoGate lfo;
    ThresholdGate threshold;

    // Audio lookahead delay (used so ThresholdGate opens on transients)
    std::array<SimpleDelayLine, 2> audioLookaheadDelay;

    // Control alignment delay lines for Sequencer/LFO/Threshold (aligns with lookahead + optional osLatency)
    std::array<SimpleDelayLine, 2> ctrlDelay;

    LinearSmoother depthSmooth;
    LinearSmoother rangeLinSmooth;

    float lastFinalGain = 1.0f;
};

} // namespace rotogate
