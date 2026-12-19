#pragma once

#include "DspPrimitives.h"
#include "FarfisaEngine.h"
#include "Params.h"
#include "Rotor.h"
#include "Util.h"
#include <array>
#include <vector>

namespace rotogate
{

class LeslieEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;

    int getOversamplingLatencySamples(int oversamplingMode) const noexcept;
    float getOversamplingLatencyExact(int oversamplingMode) const noexcept;

    void processBlock(float* left, float* right, int numSamples,
                      const EngineParams& params, double bpm) noexcept;

    double getHornHz() const noexcept { return rotor.getHornHz(); }
    double getDrumHz() const noexcept { return rotor.getDrumHz(); }
    double getHornPhase() const noexcept { return rotor.getHornPhase(); }
    double getDrumPhase() const noexcept { return rotor.getDrumPhase(); }
    float getLastFarfisaCenterHz() const noexcept { return farfisa.getLastPhaserCenterHz(); }

    void setRotorPhases(double hornP, double drumP) noexcept { rotor.setPhases(hornP, drumP); }

private:
    void processChunk(float* left, float* right, int numSamples,
                      const EngineParams& params, double bpm) noexcept;
    void updateCabinetFilters(const EngineParams& params) noexcept;
    void applyDriveBlock(float* left, float* right, int numSamples,
                         const EngineParams& params) noexcept;

    double fs = 48000.0;
    int preparedBlockSize = 512;

    Rotor rotor;
    FarfisaEngine farfisa;

    dsp::StereoOversampler oversampler;
    std::vector<float> workL;
    std::vector<float> workR;
    std::array<DcBlocker, 2> driveDcBlock;

    dsp::LR4Crossover crossover;
    dsp::Lagrange3rdDelay hornDelay;
    dsp::Lagrange3rdDelay drumDelay;

    std::array<float, 2> shadowState{ 0.0f, 0.0f };

    std::array<dsp::Biquad, 2> cabLow;
    std::array<dsp::Biquad, 2> cabHigh;
    float lastCabLowDb = 999.0f;
    float lastCabHighDb = 999.0f;

    dsp::StereoRoomReverb room;
    float lastRoomAmount = -1.0f;

    std::array<SimpleDelayLine, 2> moduleDryDelay;

    LinearSmoother mixSmooth;
    LinearSmoother hornLevelSmooth;
    LinearSmoother drumLevelSmooth;
    LinearSmoother widthSmooth;
};

} // namespace rotogate
