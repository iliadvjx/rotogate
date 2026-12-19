#include "Euclid.h"
#include <algorithm>

namespace rotogate
{

std::array<int, 32> generateEuclidPattern(int hits, int steps, int rotate) noexcept
{
    std::array<int, 32> out{};
    const int n = std::clamp(steps, 1, 32);
    const int k = std::clamp(hits, 0, n);

    if (k == 0)
        return out;

    if (k == n)
    {
        for (int i = 0; i < n; ++i)
            out[static_cast<size_t>(i)] = 1;
        return out;
    }

    // Maximally even Euclidean rhythm via Bresenham formula:
    // base[i] = 1 iff ((i * k) % n) < k.
    // Always has a hit at i = 0, exact count k, maximally even spacing.
    // Rotation shifts right by `rotate` steps.
    const int rot = ((rotate % n) + n) % n;
    for (int i = 0; i < n; ++i)
    {
        const int src = ((i - rot) % n + n) % n;
        out[static_cast<size_t>(i)] = (((src * k) % n) < k) ? 1 : 0;
    }

    return out;
}

} // namespace rotogate
