#include "ThresholdGate.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void ThresholdGate::prepare(double sampleRate) noexcept
{
    fs = std::max(sampleRate, 1.0);
    lastHpHz = -1.0f;
    lastLpHz = -1.0f;
    reset();
}

void ThresholdGate::reset() noexcept
{
    for (int ch = 0; ch < 2; ++ch)
    {
        keyHp[static_cast<size_t>(ch)].reset();
        keyLp[static_cast<size_t>(ch)].reset();
    }
    rmsSq = { 0.0f, 0.0f };
    isOpen = { false, false };
    holdRemaining = { 0, 0 };
    gain = { 0.0f, 0.0f };
}

int ThresholdGate::getLookaheadSamples(int lookaheadChoice) const noexcept
{
    const float ms = lookaheadMsFromChoice(lookaheadChoice);
    return std::max(0, static_cast<int>(std::lround(fs * 0.001 * static_cast<double>(ms))));
}

void ThresholdGate::updateKeyFilters(const EngineParams& params) noexcept
{
    const float hpHz = std::clamp(params.thrScHpHz, 20.0f, static_cast<float>(fs * 0.45));
    const float lpHz = std::clamp(params.thrScLpHz, 200.0f, static_cast<float>(fs * 0.49));

    if (std::abs(hpHz - lastHpHz) > 0.5f)
    {
        lastHpHz = hpHz;
        for (int ch = 0; ch < 2; ++ch)
            keyHp[static_cast<size_t>(ch)].setHighPass(fs, static_cast<double>(hpHz), 0.7071);
    }

    if (std::abs(lpHz - lastLpHz) > 1.0f)
    {
        lastLpHz = lpHz;
        for (int ch = 0; ch < 2; ++ch)
            keyLp[static_cast<size_t>(ch)].setLowPass(fs, static_cast<double>(lpHz), 0.7071);
    }
}

void ThresholdGate::processSample(float keyL, float keyR, const EngineParams& params,
                                  float& outGainL, float& outGainR,
                                  float& outFiltKeyL, float& outFiltKeyR) noexcept
{
    updateKeyFilters(params);

    const float fkL = keyLp[0].process(keyHp[0].process(keyL));
    const float fkR = keyLp[1].process(keyHp[1].process(keyR));
    outFiltKeyL = fkL;
    outFiltKeyR = fkR;

    const float fk[2] = { fkL, fkR };
    const bool useRms = (static_cast<ThrDetector>(params.thrDetector) == ThrDetector::RMS);
    const float rmsCoeff = onePoleCoeffFromTau(std::max(0.001, static_cast<double>(params.thrRmsMs) * 0.001), fs);

    float level[2] = { 0.0f, 0.0f };
    for (int ch = 0; ch < 2; ++ch)
    {
        if (useRms)
        {
            const float sq = fk[ch] * fk[ch];
            rmsSq[static_cast<size_t>(ch)] = flushDenormal(
                rmsSq[static_cast<size_t>(ch)] + rmsCoeff * (sq - rmsSq[static_cast<size_t>(ch)]));
            level[ch] = std::sqrt(std::max(0.0f, rmsSq[static_cast<size_t>(ch)]));
        }
        else
        {
            level[ch] = std::abs(fk[ch]);
        }
    }

    if (params.thrStereoLink)
    {
        const float linked = std::max(level[0], level[1]);
        level[0] = linked;
        level[1] = linked;
    }

    const float openLin = dbToLin(params.thrThresholdDb);
    const float closeLin = dbToLin(params.thrThresholdDb - std::max(0.0f, params.thrHysteresisDb));
    const int holdSamples = std::max(0, static_cast<int>(std::lround(fs * 0.001 * static_cast<double>(std::max(0.0f, params.thrHoldMs)))));
    const float attackCoeff = onePoleCoeffFromT90(std::max(0.00001, static_cast<double>(params.thrAttackMs) * 0.001), fs);
    const float releaseCoeff = onePoleCoeffFromT90(std::max(0.0001, static_cast<double>(params.thrReleaseMs) * 0.001), fs);

    float outG[2] = { 0.0f, 0.0f };
    for (int ch = 0; ch < 2; ++ch)
    {
        const size_t c = static_cast<size_t>(ch);
        if (level[ch] >= openLin)
        {
            isOpen[c] = true;
            holdRemaining[c] = holdSamples;
        }
        else if (isOpen[c])
        {
            if (level[ch] >= closeLin)
                holdRemaining[c] = holdSamples;
            else if (holdRemaining[c] > 0)
                --holdRemaining[c];
            else
                isOpen[c] = false;
        }

        const float target = isOpen[c] ? 1.0f : 0.0f;
        const float coeff = (target > gain[c]) ? attackCoeff : releaseCoeff;
        gain[c] = flushDenormal(gain[c] + coeff * (target - gain[c]));
        outG[ch] = gain[c];
    }

    outGainL = outG[0];
    outGainR = outG[1];
}

} // namespace rotogate
