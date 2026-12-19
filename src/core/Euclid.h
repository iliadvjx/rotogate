#pragma once

#include <array>

namespace rotogate
{

// Generates Euclidean rhythm pattern (Bjorklund/Bresenham distribution) of length `steps`
// with `hits` active steps, rotated by `rotate`.
// Returns array of size 32 where indices [0, steps) are 0 or 1.
std::array<int, 32> generateEuclidPattern(int hits, int steps, int rotate) noexcept;

} // namespace rotogate
