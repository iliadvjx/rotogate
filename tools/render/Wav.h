#pragma once

#include "Synth.h"
#include <string>

namespace rotogate::render
{

bool readWavFile(const std::string& path, StereoBuffer& out, std::string& error);
bool writeWavFile(const std::string& path, const StereoBuffer& buf, int bitsPerSample, std::string& error);

} // namespace rotogate::render
