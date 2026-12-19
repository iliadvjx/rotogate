#pragma once

namespace rotogate
{

struct TransportInfo
{
    double bpm = 120.0;
    double ppq = 0.0;
    bool isPlaying = false;
    bool bpmValid = false;
    bool ppqValid = false;
};

} // namespace rotogate
