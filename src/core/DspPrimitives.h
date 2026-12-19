#pragma once

#include "Util.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rotogate::dsp
{

// Direct Form II Transposed 2nd-order biquad filter (RBJ Audio EQ Cookbook formulas).
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    float process(float in) noexcept
    {
        const double x = static_cast<double>(in);
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        if (std::abs(z1) < 1.0e-25) z1 = 0.0;
        if (std::abs(z2) < 1.0e-25) z2 = 0.0;
        return static_cast<float>(y);
    }

    void setLowPass(double sampleRate, double freqHz, double Q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 - cosW) * 0.5) / a0;
        b1 = (1.0 - cosW) / a0;
        b2 = ((1.0 - cosW) * 0.5) / a0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setHighPass(double sampleRate, double freqHz, double Q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double a0 = 1.0 + alpha;
        b0 = ((1.0 + cosW) * 0.5) / a0;
        b1 = -(1.0 + cosW) / a0;
        b2 = ((1.0 + cosW) * 0.5) / a0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setLowShelf(double sampleRate, double freqHz, double gainLin, double Q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double A = std::sqrt(std::max(gainLin, 1.0e-6));
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
        const double a0 = (A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha)) / a0;
        b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cosW)) / a0;
        b2 = (A * ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha)) / a0;
        a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cosW)) / a0;
        a2 = ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
    }

    void setHighShelf(double sampleRate, double freqHz, double gainLin, double Q = 0.7071067811865476) noexcept
    {
        const double fc = std::clamp(freqHz, 10.0, sampleRate * 0.49);
        const double A = std::sqrt(std::max(gainLin, 1.0e-6));
        const double w0 = kTwoPi * fc / sampleRate;
        const double cosW = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
        const double a0 = (A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha)) / a0;
        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cosW)) / a0;
        b2 = (A * ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha)) / a0;
        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cosW)) / a0;
        a2 = ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
    }
};

// 4th-order Linkwitz-Riley crossover (2 cascaded 2nd-order Butterworth LP / HP per channel).
// Magnitude response of (low + high) is flat (0 dB) with exact -6 dB crossover at fc.
class LR4Crossover
{
public:
    void prepare(double sampleRate) noexcept
    {
        fs = std::max(sampleRate, 1.0);
        lastCutoff = -1.0;
        setCutoff(800.0);
        reset();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            lp1[static_cast<size_t>(ch)].reset();
            lp2[static_cast<size_t>(ch)].reset();
            hp1[static_cast<size_t>(ch)].reset();
            hp2[static_cast<size_t>(ch)].reset();
        }
    }

    void setCutoff(double freqHz) noexcept
    {
        const double clamped = std::clamp(freqHz, 20.0, fs * 0.45);
        if (std::abs(clamped - lastCutoff) < 0.25)
            return;
        lastCutoff = clamped;
        constexpr double q = 0.7071067811865475244;
        for (int ch = 0; ch < 2; ++ch)
        {
            lp1[static_cast<size_t>(ch)].setLowPass(fs, clamped, q);
            lp2[static_cast<size_t>(ch)].setLowPass(fs, clamped, q);
            hp1[static_cast<size_t>(ch)].setHighPass(fs, clamped, q);
            hp2[static_cast<size_t>(ch)].setHighPass(fs, clamped, q);
        }
    }

    void processSample(int ch, float input, float& outLow, float& outHigh) noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        outLow = lp2[c].process(lp1[c].process(input));
        outHigh = hp2[c].process(hp1[c].process(input));
    }

private:
    double fs = 48000.0;
    double lastCutoff = -1.0;
    std::array<Biquad, 2> lp1{};
    std::array<Biquad, 2> lp2{};
    std::array<Biquad, 2> hp1{};
    std::array<Biquad, 2> hp2{};
};

// 2-channel fractional delay line with 3rd-order Lagrange interpolation.
class Lagrange3rdDelay
{
public:
    void prepare(int maxDelaySamples)
    {
        size = std::max(16, maxDelaySamples + 8);
        for (auto& b : buf)
            b.assign(static_cast<size_t>(size), 0.0f);
        writePos = { 0, 0 };
    }

    void reset() noexcept
    {
        for (auto& b : buf)
            std::fill(b.begin(), b.end(), 0.0f);
        writePos = { 0, 0 };
    }

    void pushSample(int ch, float value) noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        buf[c][static_cast<size_t>(writePos[c])] = value;
        writePos[c] = (writePos[c] + 1) % size;
    }

    // Reads sample delayed by delaySamples (>= 1.0f recommended for Lagrange3rd).
    float readSample(int ch, float delaySamples) const noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        const float clamped = std::clamp(delaySamples, 1.0f, static_cast<float>(size - 4));
        const int iDelay = static_cast<int>(std::floor(clamped));
        const float frac = clamped - static_cast<float>(iDelay);

        // Most recently written sample is at (writePos - 1).
        // We interpolate across samples at offsets [iDelay - 1, iDelay, iDelay + 1, iDelay + 2].
        auto tap = [&](int offset) -> float {
            int idx = writePos[c] - 1 - offset;
            while (idx < 0)
                idx += size;
            return buf[c][static_cast<size_t>(idx % size)];
        };

        // 4-point Lagrange centered between tap(iDelay) and tap(iDelay + 1) using x = frac in [0, 1].
        const float ym1 = tap(iDelay - 1);
        const float y0  = tap(iDelay);
        const float y1  = tap(iDelay + 1);
        const float y2  = tap(iDelay + 2);

        const float c0 = y0;
        const float c1 = y1 - ym1 * (1.0f / 3.0f) - y0 * 0.5f - y2 * (1.0f / 6.0f);
        const float c2 = 0.5f * (ym1 + y1) - y0;
        const float c3 = (1.0f / 6.0f) * (y2 - ym1) + 0.5f * (y0 - y1);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

private:
    std::array<std::vector<float>, 2> buf;
    std::array<int, 2> writePos{ 0, 0 };
    int size = 64;
};

// Symmetric odd-length Blackman-windowed half-band FIR 2x oversampler stage.
// Group delay for upsample+downsample round-trip at the 1x rate is exact integer (Taps - 1) / 2!
template <int Taps>
class HalfBand2xStage
{
    static_assert((Taps % 2) == 1 && Taps >= 7, "HalfBand2xStage requires odd Taps >= 7");

public:
    static constexpr int kLatencyBaseRate = (Taps - 1) / 2;

    HalfBand2xStage()
    {
        const int center = (Taps - 1) / 2;
        double sum = 0.0;
        for (int n = 0; n < Taps; ++n)
        {
            const int d = n - center;
            double h = 0.0;
            if (d == 0)
            {
                h = 0.5;
            }
            else if ((d % 2) != 0)
            {
                const double x = static_cast<double>(d) * 0.5;
                h = 0.5 * std::sin(kPi * x) / (kPi * x);
                const double w = 0.42
                               - 0.5 * std::cos(kTwoPi * static_cast<double>(n) / static_cast<double>(Taps - 1))
                               + 0.08 * std::cos(2.0 * kTwoPi * static_cast<double>(n) / static_cast<double>(Taps - 1));
                h *= w;
            }
            coeffs[static_cast<size_t>(n)] = static_cast<float>(h);
            sum += h;
        }
        const float norm = static_cast<float>(1.0 / sum);
        for (auto& c : coeffs)
            c *= norm;
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : upHist) s.fill(0.0f);
        for (auto& s : downHist) s.fill(0.0f);
        upIdx = { 0, 0 };
        downIdx = { 0, 0 };
    }

    // Upsamples 1 sample -> 2 samples (s0, s1) at 2x rate.
    void upsample(int ch, float in, float& s0, float& s1) noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        auto run = [&](float x) -> float {
            upHist[c][static_cast<size_t>(upIdx[c])] = x;
            float acc = 0.0f;
            int idx = upIdx[c];
            for (int k = 0; k < Taps; ++k)
            {
                acc += coeffs[static_cast<size_t>(k)] * upHist[c][static_cast<size_t>(idx)];
                idx = (idx == 0) ? (Taps - 1) : (idx - 1);
            }
            upIdx[c] = (upIdx[c] + 1) % Taps;
            return acc * 2.0f; // compensate zero-stuffing energy loss
        };
        s0 = run(in);
        s1 = run(0.0f);
    }

    // Downsamples 2 samples (s0, s1) -> 1 sample at 1x rate.
    float downsample(int ch, float s0, float s1) noexcept
    {
        const size_t c = static_cast<size_t>(ch);
        auto push = [&](float x) {
            downHist[c][static_cast<size_t>(downIdx[c])] = x;
            downIdx[c] = (downIdx[c] + 1) % Taps;
        };
        push(s0);
        // Compute output at s0 alignment (exact integer delay round-trip)
        float acc = 0.0f;
        int idx = (downIdx[c] == 0) ? (Taps - 1) : (downIdx[c] - 1);
        for (int k = 0; k < Taps; ++k)
        {
            acc += coeffs[static_cast<size_t>(k)] * downHist[c][static_cast<size_t>(idx)];
            idx = (idx == 0) ? (Taps - 1) : (idx - 1);
        }
        push(s1);
        return acc;
    }

private:
    std::array<float, Taps> coeffs{};
    std::array<std::array<float, Taps>, 2> upHist{};
    std::array<std::array<float, Taps>, 2> downHist{};
    std::array<int, 2> upIdx{ 0, 0 };
    std::array<int, 2> downIdx{ 0, 0 };
};

// 2x / 4x stereo half-band FIR oversampler with exact integer base-rate latency.
class StereoOversampler
{
public:
    static constexpr int kLatency2x = HalfBand2xStage<23>::kLatencyBaseRate;       // 11 samples
    // Outer 2x (11) + inner 2x (15-tap -> 7 at 2x rate, +1 sample align = 8 at 2x = 4 at 1x) = 15 samples
    static constexpr int kLatency4x = kLatency2x + ((HalfBand2xStage<15>::kLatencyBaseRate + 1) / 2); // 15 samples

    void reset() noexcept
    {
        outer.reset();
        inner.reset();
        alignDelay = { 0.0f, 0.0f };
    }

    int getLatencySamples(int factor) const noexcept
    {
        if (factor == 2) return kLatency2x;
        if (factor == 4) return kLatency4x;
        return 0;
    }

    template <typename SampleFn>
    void processBlock(int factor, float* left, float* right, int numSamples, SampleFn&& fn) noexcept
    {
        if (factor == 2)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float l0, l1, r0, r1;
                outer.upsample(0, left[i], l0, l1);
                outer.upsample(1, right[i], r0, r1);
                l0 = fn(l0); l1 = fn(l1);
                r0 = fn(r0); r1 = fn(r1);
                left[i] = outer.downsample(0, l0, l1);
                right[i] = outer.downsample(1, r0, r1);
            }
        }
        else if (factor == 4)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float l0, l1, r0, r1;
                outer.upsample(0, left[i], l0, l1);
                outer.upsample(1, right[i], r0, r1);

                float xl[2] = { l0, l1 };
                float xr[2] = { r0, r1 };
                for (int k = 0; k < 2; ++k)
                {
                    float ll0, ll1, rr0, rr1;
                    inner.upsample(0, xl[k], ll0, ll1);
                    inner.upsample(1, xr[k], rr0, rr1);
                    ll0 = fn(ll0); ll1 = fn(ll1);
                    rr0 = fn(rr0); rr1 = fn(rr1);
                    const float dl = inner.downsample(0, ll0, ll1);
                    const float dr = inner.downsample(1, rr0, rr1);
                    // 1-sample alignment in 2x domain so inner latency is exact integer (4) in 1x domain
                    xl[k] = alignDelay[0];
                    alignDelay[0] = dl;
                    xr[k] = alignDelay[1];
                    alignDelay[1] = dr;
                }

                left[i] = outer.downsample(0, xl[0], xl[1]);
                right[i] = outer.downsample(1, xr[0], xr[1]);
            }
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] = fn(left[i]);
                right[i] = fn(right[i]);
            }
        }
    }

private:
    HalfBand2xStage<23> outer;
    HalfBand2xStage<15> inner;
    std::array<float, 2> alignDelay{ 0.0f, 0.0f };
};

// Lightweight stereo Freeverb-style small cabinet room reverb (zero alloc in processStereo).
class StereoRoomReverb
{
public:
    void prepare(double sampleRate)
    {
        const double scale = std::max(sampleRate, 8000.0) / 44100.0;
        constexpr std::array<int, 8> kCombTunings = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        constexpr std::array<int, 4> kAllpassTunings = { 556, 441, 341, 225 };
        constexpr int kStereoSpread = 23;

        for (int ch = 0; ch < 2; ++ch)
        {
            const int spread = (ch == 1) ? kStereoSpread : 0;
            for (int i = 0; i < 8; ++i)
            {
                const int sz = std::max(16, static_cast<int>(std::lround((kCombTunings[static_cast<size_t>(i)] + spread) * scale)));
                combs[static_cast<size_t>(ch)][static_cast<size_t>(i)].prepare(sz);
            }
            for (int i = 0; i < 4; ++i)
            {
                const int sz = std::max(16, static_cast<int>(std::lround((kAllpassTunings[static_cast<size_t>(i)] + spread) * scale)));
                allpasses[static_cast<size_t>(ch)][static_cast<size_t>(i)].prepare(sz);
            }
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& chC : combs)
            for (auto& c : chC)
                c.reset();
        for (auto& chA : allpasses)
            for (auto& a : chA)
                a.reset();
    }

    void setParameters(float roomSize, float damping, float wetLevel, float dryLevel = 1.0f) noexcept
    {
        feedback = 0.7f + 0.28f * std::clamp(roomSize, 0.0f, 1.0f);
        damp1 = std::clamp(damping, 0.0f, 1.0f) * 0.4f;
        damp2 = 1.0f - damp1;
        wet = std::clamp(wetLevel, 0.0f, 1.0f) * 3.0f;
        dry = std::clamp(dryLevel, 0.0f, 1.0f);
    }

    void processStereo(float* left, float* right, int numSamples) noexcept
    {
        for (int n = 0; n < numSamples; ++n)
        {
            const float inL = left[n];
            const float inR = right[n];
            const float mono = (inL + inR) * 0.015f;

            float outL = 0.0f;
            float outR = 0.0f;
            for (int i = 0; i < 8; ++i)
            {
                outL += combs[0][static_cast<size_t>(i)].process(mono, feedback, damp1, damp2);
                outR += combs[1][static_cast<size_t>(i)].process(mono, feedback, damp1, damp2);
            }
            for (int i = 0; i < 4; ++i)
            {
                outL = allpasses[0][static_cast<size_t>(i)].process(outL);
                outR = allpasses[1][static_cast<size_t>(i)].process(outR);
            }

            left[n] = inL * dry + outL * wet;
            right[n] = inR * dry + outR * wet;
        }
    }

private:
    struct Comb
    {
        std::vector<float> buf;
        int idx = 0;
        float filterStore = 0.0f;

        void prepare(int sz)
        {
            buf.assign(static_cast<size_t>(sz), 0.0f);
            idx = 0;
            filterStore = 0.0f;
        }
        void reset() noexcept
        {
            std::fill(buf.begin(), buf.end(), 0.0f);
            idx = 0;
            filterStore = 0.0f;
        }
        float process(float in, float fb, float d1, float d2) noexcept
        {
            const float out = buf[static_cast<size_t>(idx)];
            filterStore = flushDenormal(out * d2 + filterStore * d1);
            buf[static_cast<size_t>(idx)] = flushDenormal(in + filterStore * fb);
            idx = (idx + 1) % static_cast<int>(buf.size());
            return out;
        }
    };

    struct Allpass
    {
        std::vector<float> buf;
        int idx = 0;

        void prepare(int sz)
        {
            buf.assign(static_cast<size_t>(sz), 0.0f);
            idx = 0;
        }
        void reset() noexcept
        {
            std::fill(buf.begin(), buf.end(), 0.0f);
            idx = 0;
        }
        float process(float in) noexcept
        {
            const float bufOut = buf[static_cast<size_t>(idx)];
            const float out = -in + bufOut;
            buf[static_cast<size_t>(idx)] = flushDenormal(in + bufOut * 0.5f);
            idx = (idx + 1) % static_cast<int>(buf.size());
            return out;
        }
    };

    std::array<std::array<Comb, 8>, 2> combs;
    std::array<std::array<Allpass, 4>, 2> allpasses;
    float feedback = 0.77f;
    float damp1 = 0.24f;
    float damp2 = 0.76f;
    float wet = 0.0f;
    float dry = 1.0f;
};

} // namespace rotogate::dsp
