#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rotogate
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kLn10 = 2.30258509299404568402;
constexpr float kTwoPiF = 6.28318530717958647692f;

inline float dbToLin(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

inline float linToDb(float lin) noexcept
{
    return 20.0f * std::log10(std::max(lin, 1.0e-12f));
}

inline float sanitizeSample(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    return x;
}

inline float clampOutput(float x) noexcept
{
    if (!std::isfinite(x))
        return 0.0f;
    return std::clamp(x, -16.0f, 16.0f);
}

inline float flushDenormal(float x) noexcept
{
    return (std::abs(x) < 1.0e-30f) ? 0.0f : x;
}

inline double wrap01(double phase) noexcept
{
    phase -= std::floor(phase);
    if (phase < 0.0)
        phase += 1.0;
    if (phase >= 1.0)
        phase -= 1.0;
    return phase;
}

inline float wrap01f(float phase) noexcept
{
    phase -= std::floor(phase);
    if (phase < 0.0f)
        phase += 1.0f;
    if (phase >= 1.0f)
        phase -= 1.0f;
    return phase;
}

inline float equalPowerDry(float mix01) noexcept
{
    return std::cos(std::clamp(mix01, 0.0f, 1.0f) * static_cast<float>(kPi * 0.5));
}

inline float equalPowerWet(float mix01) noexcept
{
    return std::sin(std::clamp(mix01, 0.0f, 1.0f) * static_cast<float>(kPi * 0.5));
}

// One-pole coefficient from time constant tau (seconds)
inline float onePoleCoeffFromTau(double tauSeconds, double sampleRate) noexcept
{
    if (tauSeconds <= 1.0e-9 || sampleRate <= 0.0)
        return 1.0f;
    return static_cast<float>(1.0 - std::exp(-1.0 / (tauSeconds * sampleRate)));
}

// One-pole coefficient from T90 (time to reach 90%) in seconds: tau = T90 / ln(10)
inline float onePoleCoeffFromT90(double t90Seconds, double sampleRate) noexcept
{
    if (t90Seconds <= 1.0e-9 || sampleRate <= 0.0)
        return 1.0f;
    const double tau = t90Seconds / kLn10;
    return onePoleCoeffFromTau(tau, sampleRate);
}

// One-pole lowpass coefficient from cutoff Hz
inline float onePoleCoeffFromHz(double fcHz, double sampleRate) noexcept
{
    if (sampleRate <= 0.0)
        return 1.0f;
    const double clamped = std::clamp(fcHz, 1.0, sampleRate * 0.49);
    return static_cast<float>(1.0 - std::exp(-kTwoPi * clamped / sampleRate));
}

// Division lengths in quarter notes (Section 7.1)
constexpr int kNumDivisions = 12;
constexpr std::array<double, kNumDivisions> kDivisionQuarterNotes = {
    4.0,          // 0: 1/1
    2.0,          // 1: 1/2
    1.0,          // 2: 1/4
    2.0 / 3.0,    // 3: 1/4T
    0.5,          // 4: 1/8
    0.75,         // 5: 1/8.
    1.0 / 3.0,    // 6: 1/8T
    0.25,         // 7: 1/16
    0.375,        // 8: 1/16.
    1.0 / 6.0,    // 9: 1/16T
    0.125,        // 10: 1/32
    1.0 / 12.0    // 11: 1/32T
};

constexpr std::array<const char*, kNumDivisions> kDivisionNames = {
    "1/1", "1/2", "1/4", "1/4T",
    "1/8", "1/8.", "1/8T",
    "1/16", "1/16.", "1/16T",
    "1/32", "1/32T"
};

inline double divisionQuarterNotes(int idx) noexcept
{
    const int clamped = std::clamp(idx, 0, kNumDivisions - 1);
    return kDivisionQuarterNotes[static_cast<size_t>(clamped)];
}

// Lookahead choices (ms) for threshold gate
constexpr int kNumLookaheadChoices = 5;
constexpr std::array<float, kNumLookaheadChoices> kLookaheadMsValues = {
    0.0f, 1.0f, 2.0f, 5.0f, 10.0f
};

inline float lookaheadMsFromChoice(int idx) noexcept
{
    return kLookaheadMsValues[static_cast<size_t>(std::clamp(idx, 0, kNumLookaheadChoices - 1))];
}

// Simple linear parameter smoother (no allocations, RT-safe)
struct LinearSmoother
{
    float current = 0.0f;
    float target = 0.0f;
    float step = 0.0f;
    int remaining = 0;
    int rampSamples = 512;

    void prepare(double sampleRate, double rampSeconds = 0.015) noexcept
    {
        rampSamples = std::max(1, static_cast<int>(std::round(sampleRate * rampSeconds)));
    }

    void reset(float value) noexcept
    {
        current = value;
        target = value;
        step = 0.0f;
        remaining = 0;
    }

    void setTarget(float newTarget) noexcept
    {
        if (std::abs(newTarget - target) < 1.0e-9f)
            return;
        target = newTarget;
        if (rampSamples <= 1)
        {
            current = target;
            remaining = 0;
            step = 0.0f;
            return;
        }
        remaining = rampSamples;
        step = (target - current) / static_cast<float>(remaining);
    }

    float next() noexcept
    {
        if (remaining > 0)
        {
            current += step;
            --remaining;
            if (remaining == 0)
                current = target;
        }
        return current;
    }

    bool isSmoothing() const noexcept { return remaining > 0; }
};

// Simple 20 Hz DC blocker
struct DcBlocker
{
    float x1 = 0.0f;
    float y1 = 0.0f;
    float r = 0.997f;

    void prepare(double sampleRate, double cutoffHz = 20.0) noexcept
    {
        r = static_cast<float>(std::exp(-kTwoPi * cutoffHz / std::max(sampleRate, 1.0)));
        reset();
    }

    void reset() noexcept
    {
        x1 = 0.0f;
        y1 = 0.0f;
    }

    float process(float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = flushDenormal(y);
        return y1;
    }
};

// Deterministic xorshift32 PRNG (RT-safe, reproducible)
struct DeterministicRng
{
    uint32_t state = 0x9E3779B9u;

    void seed(uint32_t s) noexcept
    {
        state = (s == 0u) ? 0x9E3779B9u : s;
    }

    uint32_t nextU32() noexcept
    {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    float next01() noexcept
    {
        return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f);
    }
};

// Simple pre-allocated ring delay line for float (used for control alignment & dry delay)
class SimpleDelayLine
{
public:
    void prepare(int maxDelaySamples)
    {
        const int sz = std::max(1, maxDelaySamples + 1);
        buffer.assign(static_cast<size_t>(sz), 0.0f);
        size = sz;
        writeIdx = 0;
    }

    void reset(float fillValue = 0.0f) noexcept
    {
        std::fill(buffer.begin(), buffer.end(), fillValue);
        writeIdx = 0;
    }

    void push(float value) noexcept
    {
        buffer[static_cast<size_t>(writeIdx)] = value;
        writeIdx = (writeIdx + 1) % size;
    }

    // delaySamples = 0 returns the most recently pushed sample
    float get(int delaySamples) const noexcept
    {
        const int d = std::clamp(delaySamples, 0, size - 1);
        int idx = writeIdx - 1 - d;
        if (idx < 0)
            idx += size;
        return buffer[static_cast<size_t>(idx)];
    }

    // Convenience: push sample and return delayed sample
    float process(float value, int delaySamples) noexcept
    {
        push(value);
        return get(delaySamples);
    }

private:
    std::vector<float> buffer;
    int size = 1;
    int writeIdx = 0;
};

} // namespace rotogate
