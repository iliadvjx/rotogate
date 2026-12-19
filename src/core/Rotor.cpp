#include "Rotor.h"
#include "Util.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void Rotor::prepare(double sampleRate) noexcept
{
    fs = std::max(sampleRate, 1.0);
    dt = 1.0 / fs;
    reset();
}

void Rotor::reset() noexcept
{
    hornHz = 0.0;
    drumHz = 0.0;
    hornPhase = 0.0;
    drumPhase = 0.0;
    hornTargetHz = 0.0;
    drumTargetHz = 0.0;
}

void Rotor::setPhases(double hornP, double drumP) noexcept
{
    hornPhase = wrap01(hornP);
    drumPhase = wrap01(drumP);
}

void Rotor::updateTargets(const EngineParams& params, double bpm) noexcept
{
    const auto mode = static_cast<LeslieSpeedMode>(params.lesSpeedMode);
    double hTarget = 0.0;

    switch (mode)
    {
        case LeslieSpeedMode::Brake:
            hTarget = 0.0;
            break;
        case LeslieSpeedMode::Chorale:
            hTarget = static_cast<double>(params.lesHornSlowHz);
            break;
        case LeslieSpeedMode::Tremolo:
            hTarget = static_cast<double>(params.lesHornFastHz);
            break;
        case LeslieSpeedMode::Manual:
            hTarget = static_cast<double>(params.lesManualHz);
            break;
    }

    if (params.lesSyncOn && mode != LeslieSpeedMode::Brake)
    {
        const double safeBpm = std::clamp(bpm, 20.0, 300.0);
        const double divQN = divisionQuarterNotes(params.lesSyncDiv);
        const double divSeconds = divQN * (60.0 / safeBpm);
        if (divSeconds > 1.0e-6)
            hTarget = std::clamp(1.0 / divSeconds, 0.05, 14.0);
    }

    hornTargetHz = hTarget;
    drumTargetHz = hTarget * static_cast<double>(params.lesDrumRatio);
    counterRotate = params.lesCounterRotate;

    hornAccelCoeff = onePoleCoeffFromT90(static_cast<double>(params.lesHornAccelS), fs);
    hornDecelCoeff = onePoleCoeffFromT90(static_cast<double>(params.lesHornDecelS), fs);
    drumAccelCoeff = onePoleCoeffFromT90(static_cast<double>(params.lesDrumAccelS), fs);
    drumDecelCoeff = onePoleCoeffFromT90(static_cast<double>(params.lesDrumDecelS), fs);
}

void Rotor::tick() noexcept
{
    const double hCoeff = (hornTargetHz > hornHz)
        ? static_cast<double>(hornAccelCoeff)
        : static_cast<double>(hornDecelCoeff);
    hornHz += (hornTargetHz - hornHz) * hCoeff;

    const double dCoeff = (drumTargetHz > drumHz)
        ? static_cast<double>(drumAccelCoeff)
        : static_cast<double>(drumDecelCoeff);
    drumHz += (drumTargetHz - drumHz) * dCoeff;

    hornPhase = wrap01(hornPhase + hornHz * dt);
    const double drumDelta = drumHz * dt;
    drumPhase = wrap01(counterRotate ? (drumPhase - drumDelta) : (drumPhase + drumDelta));
}

} // namespace rotogate
