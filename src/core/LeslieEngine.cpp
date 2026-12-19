#include "LeslieEngine.h"
#include <algorithm>
#include <cmath>

namespace rotogate
{

void LeslieEngine::prepare(double sampleRate, int maxBlockSize)
{
    fs = std::max(sampleRate, 1.0);
    preparedBlockSize = std::max(64, maxBlockSize);

    rotor.prepare(fs);
    farfisa.prepare(fs);
    oversampler.reset();

    workL.assign(static_cast<size_t>(preparedBlockSize), 0.0f);
    workR.assign(static_cast<size_t>(preparedBlockSize), 0.0f);

    for (auto& dc : driveDcBlock)
        dc.prepare(fs, 20.0);

    crossover.prepare(fs);

    const int maxDelaySamples = std::max(64, static_cast<int>(std::ceil(fs * 0.005)) + 16);
    hornDelay.prepare(maxDelaySamples);
    drumDelay.prepare(maxDelaySamples);

    lastCabLowDb = 999.0f;
    lastCabHighDb = 999.0f;

    room.prepare(fs);
    room.setParameters(0.25f, 0.6f, 0.0f, 1.0f);
    lastRoomAmount = -1.0f;

    const int maxOsDelay = std::max(16, dsp::StereoOversampler::kLatency4x + 16);
    for (auto& d : moduleDryDelay)
        d.prepare(maxOsDelay);

    mixSmooth.prepare(fs, 0.015);
    hornLevelSmooth.prepare(fs, 0.015);
    drumLevelSmooth.prepare(fs, 0.015);
    widthSmooth.prepare(fs, 0.015);

    reset();
}

void LeslieEngine::reset() noexcept
{
    rotor.reset();
    farfisa.reset();
    oversampler.reset();
    for (auto& dc : driveDcBlock) dc.reset();
    crossover.reset();
    hornDelay.reset();
    drumDelay.reset();
    shadowState = { 0.0f, 0.0f };
    for (int ch = 0; ch < 2; ++ch)
    {
        cabLow[static_cast<size_t>(ch)].reset();
        cabHigh[static_cast<size_t>(ch)].reset();
    }
    room.reset();
    for (auto& d : moduleDryDelay) d.reset(0.0f);

    mixSmooth.reset(1.0f);
    hornLevelSmooth.reset(1.0f);
    drumLevelSmooth.reset(1.0f);
    widthSmooth.reset(1.0f);
}

float LeslieEngine::getOversamplingLatencyExact(int oversamplingMode) const noexcept
{
    return static_cast<float>(getOversamplingLatencySamples(oversamplingMode));
}

int LeslieEngine::getOversamplingLatencySamples(int oversamplingMode) const noexcept
{
    const auto mode = static_cast<OversamplingMode>(oversamplingMode);
    if (mode == OversamplingMode::X2) return oversampler.getLatencySamples(2);
    if (mode == OversamplingMode::X4) return oversampler.getLatencySamples(4);
    return 0;
}

void LeslieEngine::updateCabinetFilters(const EngineParams& params) noexcept
{
    if (std::abs(params.lesCabLowDb - lastCabLowDb) > 0.02f)
    {
        lastCabLowDb = params.lesCabLowDb;
        const double gainLin = static_cast<double>(dbToLin(lastCabLowDb));
        for (int ch = 0; ch < 2; ++ch)
            cabLow[static_cast<size_t>(ch)].setLowShelf(fs, 200.0, gainLin, 0.7071);
    }

    if (std::abs(params.lesCabHighDb - lastCabHighDb) > 0.02f)
    {
        lastCabHighDb = params.lesCabHighDb;
        const double gainLin = static_cast<double>(dbToLin(lastCabHighDb));
        const double highFreq = std::min(5000.0, fs * 0.45);
        for (int ch = 0; ch < 2; ++ch)
            cabHigh[static_cast<size_t>(ch)].setHighShelf(fs, highFreq, gainLin, 0.7071);
    }
}

void LeslieEngine::applyDriveBlock(float* left, float* right, int numSamples,
                                   const EngineParams& params) noexcept
{
    const float driveDb = std::clamp(params.lesDriveDb, 0.0f, 30.0f);
    const auto osMode = static_cast<OversamplingMode>(params.oversampling);
    const int factor = (osMode == OversamplingMode::X2) ? 2 : (osMode == OversamplingMode::X4) ? 4 : 1;
    const bool useDrive = (driveDb > 0.001f);
    const float bias = std::clamp(params.lesDriveBias, 0.0f, 1.0f);
    const float k = dbToLin(driveDb);
    const float tanhOffset = std::tanh(k * bias);
    const float gainComp = 1.0f / std::max(1.0f, std::sqrt(k));

    if (useDrive)
    {
        oversampler.processBlock(factor, left, right, numSamples, [&](float x) noexcept {
            return (std::tanh(k * (x + bias)) - tanhOffset) * gainComp;
        });

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = driveDcBlock[0].process(left[i]);
            right[i] = driveDcBlock[1].process(right[i]);
        }
    }
    else if (factor > 1)
    {
        oversampler.processBlock(factor, left, right, numSamples, [](float x) noexcept { return x; });
    }
}

void LeslieEngine::processBlock(float* left, float* right, int numSamples,
                                const EngineParams& params, double bpm) noexcept
{
    int offset = 0;
    while (offset < numSamples)
    {
        const int chunk = std::min(numSamples - offset, preparedBlockSize);
        processChunk(left + offset, right + offset, chunk, params, bpm);
        offset += chunk;
    }
}

void LeslieEngine::processChunk(float* left, float* right, int numSamples,
                                const EngineParams& params, double bpm) noexcept
{
    const int osLatency = getOversamplingLatencySamples(params.oversampling);

    for (int i = 0; i < numSamples; ++i)
    {
        workL[static_cast<size_t>(i)] = moduleDryDelay[0].process(left[i], osLatency);
        workR[static_cast<size_t>(i)] = moduleDryDelay[1].process(right[i], osLatency);
    }

    const bool monoSum = (static_cast<LeslieInputMode>(params.lesInputMode) == LeslieInputMode::MonoSum);
    if (monoSum)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float m = 0.5f * (left[i] + right[i]);
            left[i] = m;
            right[i] = m;
        }
    }

    applyDriveBlock(left, right, numSamples, params);

    crossover.setCutoff(static_cast<double>(params.lesCrossoverHz));
    updateCabinetFilters(params);

    mixSmooth.setTarget(std::clamp(params.lesMixPct * 0.01f, 0.0f, 1.0f));
    hornLevelSmooth.setTarget(dbToLin(params.lesHornLevelDb));
    drumLevelSmooth.setTarget(dbToLin(params.lesDrumLevelDb));
    widthSmooth.setTarget(std::clamp(params.lesWidth, 0.0f, 1.5f));

    const double phiMic[2] = {
        static_cast<double>(params.lesMicSpreadDeg) * 0.5 / 360.0,
        -static_cast<double>(params.lesMicSpreadDeg) * 0.5 / 360.0
    };
    const float hornD = std::max(0.0f, params.lesHornDopplerMs);
    const float drumD = std::max(0.0f, params.lesDrumDopplerMs);
    const float distFactor = 1.0f - 0.5f * std::clamp(params.lesMicDistance, 0.0f, 1.0f);
    const float hornAeff = std::clamp(params.lesHornAmDepth, 0.0f, 1.0f) * distFactor;
    const float drumAeff = std::clamp(params.lesDrumAmDepth, 0.0f, 1.0f) * distFactor;
    const float hornDir = std::clamp(params.lesHornDirectivity, 0.5f, 4.0f);
    const float fcFront = std::clamp(params.lesHornToneFrontHz, 1000.0f, static_cast<float>(fs * 0.49));
    const float fcBack = std::clamp(params.lesHornToneBackHz, 200.0f, static_cast<float>(fs * 0.49));
    const auto engineType = static_cast<LeslieEngineType>(params.lesEngine);
    const float fsF = static_cast<float>(fs);

    rotor.updateTargets(params, bpm);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = right[i];

        const double thetaH = rotor.getHornPhase();
        const double thetaD = rotor.getDrumPhase();

        float rotaryL = 0.0f;
        float rotaryR = 0.0f;

        if (engineType != LeslieEngineType::Farfisa)
        {
            float lowA = 0.0f, highA = 0.0f;
            float lowB = 0.0f, highB = 0.0f;
            crossover.processSample(0, inL, lowA, highA);
            crossover.processSample(1, inR, lowB, highB);

            const float hGain = hornLevelSmooth.next();
            const float dGain = drumLevelSmooth.next();

            hornDelay.pushSample(0, highA);
            hornDelay.pushSample(1, highB);
            drumDelay.pushSample(0, lowA);
            drumDelay.pushSample(1, lowB);

            float mics[2] = { 0.0f, 0.0f };
            for (int m = 0; m < 2; ++m)
            {
                const double aH = thetaH - phiMic[m];
                const float cH = static_cast<float>(std::cos(kTwoPi * aH));
                const float dH = std::max(2.0f, fsF * 0.001f * hornD * (1.0f - cH) + 2.0f);
                const float gH = std::pow(std::max(0.0f, 0.5f * (1.0f + cH)), hornDir);
                const float ampH = (1.0f - hornAeff) + hornAeff * gH;
                const float fcH = fcBack + (fcFront - fcBack) * gH;
                const float lpCoeff = onePoleCoeffFromHz(static_cast<double>(fcH), fs);

                const float hDelayed = hornDelay.readSample(m, dH);
                shadowState[static_cast<size_t>(m)] = flushDenormal(
                    shadowState[static_cast<size_t>(m)] + lpCoeff * (hDelayed - shadowState[static_cast<size_t>(m)]));
                const float hornOut = shadowState[static_cast<size_t>(m)] * ampH;

                const double aD = thetaD - phiMic[m];
                const float cD = static_cast<float>(std::cos(kTwoPi * aD));
                const float dD = std::max(2.0f, fsF * 0.001f * drumD * (1.0f - cD) + 2.0f);
                const float gD = 0.5f * (1.0f + cD);
                const float ampD = (1.0f - drumAeff) + drumAeff * gD;
                const float dDelayed = drumDelay.readSample(m, dD);
                const float drumOut = dDelayed * ampD;

                mics[m] = hornOut * hGain + drumOut * dGain;
            }

            rotaryL = mics[0];
            rotaryR = mics[1];
        }
        else
        {
            (void)hornLevelSmooth.next();
            (void)drumLevelSmooth.next();
        }

        float farL = 0.0f;
        float farR = 0.0f;
        if (engineType != LeslieEngineType::Rotary)
            farfisa.processSample(inL, inR, thetaH, params, farL, farR);

        float sigL = 0.0f;
        float sigR = 0.0f;
        switch (engineType)
        {
            case LeslieEngineType::Rotary:  sigL = rotaryL; sigR = rotaryR; break;
            case LeslieEngineType::Farfisa: sigL = farL;    sigR = farR;    break;
            case LeslieEngineType::Hybrid:
                sigL = 0.5f * (rotaryL + farL);
                sigR = 0.5f * (rotaryR + farR);
                break;
        }

        sigL = cabHigh[0].process(cabLow[0].process(sigL));
        sigR = cabHigh[1].process(cabLow[1].process(sigR));

        const float w = widthSmooth.next();
        const float mid = 0.5f * (sigL + sigR);
        const float side = 0.5f * (sigL - sigR) * w;
        left[i] = mid + side;
        right[i] = mid - side;

        rotor.tick();
    }

    const float roomAmt = std::clamp(params.lesRoom, 0.0f, 1.0f);
    if (std::abs(roomAmt - lastRoomAmount) > 0.002f)
    {
        lastRoomAmount = roomAmt;
        room.setParameters(0.25f, 0.6f, roomAmt * 0.35f, 1.0f);
    }
    if (roomAmt > 0.0005f)
        room.processStereo(left, right, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float m = mixSmooth.next();
        const float gDry = equalPowerDry(m);
        const float gWet = equalPowerWet(m);
        left[i] = workL[static_cast<size_t>(i)] * gDry + left[i] * gWet;
        right[i] = workR[static_cast<size_t>(i)] * gDry + right[i] * gWet;
    }
}

} // namespace rotogate
