#pragma once

#include "GateEngine.h"
#include "LeslieEngine.h"
#include "Params.h"
#include "Transport.h"
#include "Util.h"
#include <array>
#include <vector>

namespace rotogate
{

class RotoGateEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;

    // Exact reported latency in samples: oversamplingLatency + lookaheadSamples
    int getLatencySamples(const EngineParams& params) const noexcept;
    int getLatencySamples(int oversamplingMode, int thrLookaheadChoice) const noexcept;

    // Process stereo block in-place. sidechainL/R are optional (nullptr if unavailable).
    // Handles arbitrarily large blocks (including > prepared maxBlockSize) via chunking.
    void processBlock(float* left, float* right,
                      const float* sidechainL, const float* sidechainR,
                      int numSamples,
                      const EngineParams& params,
                      const TransportInfo& transport) noexcept;

    // Live metering getters (safe to read after processBlock)
    double getHornHz() const noexcept { return leslie.getHornHz(); }
    double getDrumHz() const noexcept { return leslie.getDrumHz(); }
    double getHornPhase() const noexcept { return leslie.getHornPhase(); }
    double getDrumPhase() const noexcept { return leslie.getDrumPhase(); }
    int getCurrentStep() const noexcept { return gate.getCurrentStep(); }
    float getLastGateGain() const noexcept { return gate.getLastGateGain(); }
    double getEffectiveBpm() const noexcept { return lastEffectiveBpm; }
    double getCurrentPpq() const noexcept { return gate.getPpq(); }
    float getLastFarfisaCenterHz() const noexcept { return leslie.getLastFarfisaCenterHz(); }

    // Deterministic rotor phase setter for tests
    void setRotorPhases(double hornP, double drumP) noexcept { leslie.setRotorPhases(hornP, drumP); }

private:
    void processChunk(float* left, float* right,
                      const float* sidechainL, const float* sidechainR,
                      int numSamples,
                      const EngineParams& params,
                      const TransportInfo& transport,
                      double effectiveBpm,
                      bool runGateClock) noexcept;

    double fs = 48000.0;
    int preparedBlockSize = 512;
    double lastEffectiveBpm = 120.0;

    LeslieEngine leslie;
    GateEngine gate;

    std::vector<float> dryL;
    std::vector<float> dryR;
    std::array<SimpleDelayLine, 2> globalDryDelay;
    std::array<SimpleDelayLine, 2> moduleCompDelay; // keeps total latency constant if one module is disabled

    LinearSmoother inGainSmooth;
    LinearSmoother outGainSmooth;
    LinearSmoother mixSmooth;
    bool snapSmoothers = true;
};

} // namespace rotogate
