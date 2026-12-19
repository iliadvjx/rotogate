#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace rotogate::analysis
{

constexpr double kPi = 3.14159265358979323846;

inline size_t nextPow2(size_t n)
{
    size_t p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

// In-place radix-2 Cooley-Tukey FFT (double precision).
inline void fft(std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    if (n <= 1)
        return;

    // Bit-reversal permutation
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }

    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double angle = 2.0 * kPi / static_cast<double>(len) * (inverse ? 1.0 : -1.0);
        const std::complex<double> wlen(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j];
                const auto v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }

    if (inverse)
    {
        const double invN = 1.0 / static_cast<double>(n);
        for (auto& x : a)
            x *= invN;
    }
}

// Analytic signal via FFT Hilbert transform.
inline std::vector<std::complex<double>> hilbert(const std::vector<float>& x)
{
    const size_t n = x.size();
    const size_t nfft = nextPow2(n);
    std::vector<std::complex<double>> spec(nfft, { 0.0, 0.0 });
    for (size_t i = 0; i < n; ++i)
        spec[i] = { static_cast<double>(x[i]), 0.0 };

    fft(spec, false);

    // Zero negative frequencies, double positive frequencies (except DC and Nyquist).
    if (nfft >= 2)
    {
        for (size_t i = 1; i < nfft / 2; ++i)
            spec[i] *= 2.0;
        for (size_t i = nfft / 2 + 1; i < nfft; ++i)
            spec[i] = { 0.0, 0.0 };
    }

    fft(spec, true);
    spec.resize(n);
    return spec;
}

inline std::vector<double> envelope(const std::vector<float>& x)
{
    const auto z = hilbert(x);
    std::vector<double> env(z.size(), 0.0);
    for (size_t i = 0; i < z.size(); ++i)
        env[i] = std::abs(z[i]);
    return env;
}

inline std::vector<double> instantaneousFreqHz(const std::vector<float>& x, double fs)
{
    const auto z = hilbert(x);
    std::vector<double> freq(z.size(), 0.0);
    if (z.size() < 2)
        return freq;

    for (size_t i = 1; i < z.size(); ++i)
    {
        const auto prod = z[i] * std::conj(z[i - 1]);
        const double dphi = std::arg(prod);
        freq[i] = dphi * fs / (2.0 * kPi);
    }
    freq[0] = freq[1];
    return freq;
}

// Magnitude spectrum peak frequency (parabolic interpolation around max bin, ignoring DC).
inline double dominantFreqHz(const std::vector<double>& signal, double fs,
                             double minHz = 0.2, double maxHz = -1.0)
{
    const size_t n = signal.size();
    if (n < 16)
        return 0.0;

    // Subtract mean (DC)
    double mean = 0.0;
    for (double v : signal)
        mean += v;
    mean /= static_cast<double>(n);

    // Zero-pad to at least 4x for sharp peak resolution
    const size_t nfft = nextPow2(n * 4);
    std::vector<std::complex<double>> spec(nfft, { 0.0, 0.0 });
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 * (1.0 - std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n - 1)));
        spec[i] = { (signal[i] - mean) * w, 0.0 };
    }

    fft(spec, false);

    const double hiHz = (maxHz > 0.0) ? std::min(maxHz, fs * 0.49) : (fs * 0.49);
    const size_t minBin = std::max<size_t>(1, static_cast<size_t>(std::floor(minHz * static_cast<double>(nfft) / fs)));
    const size_t maxBin = std::min<size_t>(nfft / 2 - 2, static_cast<size_t>(std::ceil(hiHz * static_cast<double>(nfft) / fs)));

    size_t bestBin = minBin;
    double bestMag = -1.0;
    for (size_t b = minBin; b <= maxBin; ++b)
    {
        const double m = std::abs(spec[b]);
        if (m > bestMag)
        {
            bestMag = m;
            bestBin = b;
        }
    }

    double binOffset = 0.0;
    if (bestBin > 1 && bestBin + 1 < nfft / 2)
    {
        const double alpha = std::abs(spec[bestBin - 1]);
        const double beta = std::abs(spec[bestBin]);
        const double gamma = std::abs(spec[bestBin + 1]);
        const double denom = (alpha - 2.0 * beta + gamma);
        if (std::abs(denom) > 1.0e-18)
            binOffset = 0.5 * (alpha - gamma) / denom;
    }

    return (static_cast<double>(bestBin) + binOffset) * fs / static_cast<double>(nfft);
}

inline double rms(const float* data, size_t start, size_t end)
{
    if (end <= start)
        return 0.0;
    double sumSq = 0.0;
    for (size_t i = start; i < end; ++i)
        sumSq += static_cast<double>(data[i]) * static_cast<double>(data[i]);
    return std::sqrt(sumSq / static_cast<double>(end - start));
}

inline double rmsDb(const float* data, size_t start, size_t end)
{
    const double r = rms(data, start, end);
    return 20.0 * std::log10(std::max(r, 1.0e-12));
}

inline double maxAbsDiffDb(const std::vector<float>& a, const std::vector<float>& b, size_t start = 0)
{
    const size_t n = std::min(a.size(), b.size());
    double maxDiff = 0.0;
    for (size_t i = start; i < n; ++i)
        maxDiff = std::max(maxDiff, std::abs(static_cast<double>(a[i]) - static_cast<double>(b[i])));
    return 20.0 * std::log10(std::max(maxDiff, 1.0e-15));
}

} // namespace rotogate::analysis
