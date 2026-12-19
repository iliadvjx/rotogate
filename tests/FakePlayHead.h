#pragma once

#include "core/Transport.h"
#include <cmath>

namespace rotogate
{

struct FakeTransport
{
    double bpm = 120.0;
    double ppq = 0.0;
    bool isPlaying = true;
    double loopLengthPpq = 0.0; // 0 = no loop

    TransportInfo current() const noexcept
    {
        TransportInfo t;
        t.bpm = bpm;
        t.ppq = ppq;
        t.isPlaying = isPlaying;
        t.bpmValid = true;
        t.ppqValid = true;
        return t;
    }

    void advance(int numSamples, double sampleRate) noexcept
    {
        if (!isPlaying)
            return;
        ppq += (bpm / 60.0) * (static_cast<double>(numSamples) / sampleRate);
        if (loopLengthPpq > 0.0 && ppq >= loopLengthPpq)
            ppq = std::fmod(ppq, loopLengthPpq);
    }
};

} // namespace rotogate
