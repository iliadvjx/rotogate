#pragma once

#include "DspPrimitives.h"
#include "Params.h"
#include "Util.h"
#include <array>

namespace rotogate
{

class ThresholdGate
{
public:
    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    int getLookaheadSamples(int lookaheadChoice) const noexcept;

    void processSample(float keyL, float keyR, const EngineParams& params,
                       float& outGainL, float& outGainR,
                       float& outFiltKeyL, float& outFiltKeyR) noexcept;

    float getLastGain() const noexcept { return 0.5f * (gain[0] + gain[1]); }

private:
    void updateKeyFilters(const EngineParams& params) noexcept;

    double fs = 48000.0;

    std::array<dsp::Biquad, 2> keyHp;
    std::array<dsp::Biquad, 2> keyLp;
    float lastHpHz = -1.0f;
    float lastLpHz = -1.0f;

    std::array<float, 2> rmsSq{ 0.0f, 0.0f };
    std::array<bool, 2> isOpen{ false, false };
    std::array<int, 2> holdRemaining{ 0, 0 };
    std::array<float, 2> gain{ 0.0f, 0.0f };
};

} // namespace rotogate
