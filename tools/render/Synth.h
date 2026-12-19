#pragma once

#include <string>
#include <vector>

namespace rotogate::render
{

struct StereoBuffer
{
    double sampleRate = 48000.0;
    std::vector<float> left;
    std::vector<float> right;
};

// Generates test signals: "organ", "farfisa", "sine:<hz>", "noise", "bursts"
StereoBuffer generateSynth(const std::string& spec, double seconds, double sampleRate, double bpm);

} // namespace rotogate::render
