#pragma once

#include "Params.h"
#include "Transport.h"

namespace rotogate
{

class Rotor
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    // Call once per sample (or advance with current target speeds).
    void updateTargets(const EngineParams& params, double bpm) noexcept;
    void tick() noexcept;

    double getHornHz() const noexcept { return hornHz; }
    double getDrumHz() const noexcept { return drumHz; }
    double getHornPhase() const noexcept { return hornPhase; }
    double getDrumPhase() const noexcept { return drumPhase; }

    double getHornTargetHz() const noexcept { return hornTargetHz; }
    double getDrumTargetHz() const noexcept { return drumTargetHz; }

    // Set phases directly (useful for deterministic testing)
    void setPhases(double hornP, double drumP) noexcept;

private:
    double fs = 48000.0;
    double dt = 1.0 / 48000.0;

    double hornHz = 0.0;
    double drumHz = 0.0;
    double hornPhase = 0.0;
    double drumPhase = 0.0;

    double hornTargetHz = 0.0;
    double drumTargetHz = 0.0;

    float hornAccelCoeff = 1.0f;
    float hornDecelCoeff = 1.0f;
    float drumAccelCoeff = 1.0f;
    float drumDecelCoeff = 1.0f;
    bool counterRotate = true;
};

} // namespace rotogate
