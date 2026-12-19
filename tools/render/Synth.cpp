#include "Synth.h"
#include "core/Util.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace rotogate::render
{

namespace
{

double midiToHz(int midi)
{
    return 440.0 * std::pow(2.0, (static_cast<double>(midi) - 69.0) / 12.0);
}

// Chords: Am - F - C - G (4 bars each = 16 beats each at 4/4)
constexpr int kNumChords = 4;
constexpr std::array<std::array<int, 4>, kNumChords> kChords = {{
    {{ 45, 57, 60, 64 }}, // Am (A2, A3, C4, E4)
    {{ 41, 53, 57, 60 }}, // F  (F2, F3, A3, C4)
    {{ 48, 55, 60, 64 }}, // C  (C3, G3, C4, E4)
    {{ 43, 55, 59, 62 }}  // G  (G2, G3, B3, D4)
}};

} // namespace

StereoBuffer generateSynth(const std::string& spec, double seconds, double sampleRate, double bpm)
{
    StereoBuffer buf;
    buf.sampleRate = sampleRate;
    const size_t total = static_cast<size_t>(std::max(1.0, std::round(seconds * sampleRate)));
    buf.left.assign(total, 0.0f);
    buf.right.assign(total, 0.0f);

    if (spec.rfind("sine:", 0) == 0)
    {
        const double hz = std::clamp(std::atof(spec.c_str() + 5), 10.0, sampleRate * 0.45);
        for (size_t i = 0; i < total; ++i)
        {
            const float s = 0.5f * static_cast<float>(std::sin(kTwoPi * hz * static_cast<double>(i) / sampleRate));
            buf.left[i] = s;
            buf.right[i] = s;
        }
        return buf;
    }

    if (spec == "noise")
    {
        DeterministicRng rng;
        rng.seed(0x5A17BEEFu);
        for (size_t i = 0; i < total; ++i)
        {
            buf.left[i] = (rng.next01() * 2.0f - 1.0f) * 0.35f;
            buf.right[i] = (rng.next01() * 2.0f - 1.0f) * 0.35f;
        }
        return buf;
    }

    if (spec == "bursts")
    {
        DeterministicRng rng;
        rng.seed(0x1337C0DEu);
        const float burstAmp = dbToLin(-10.0f);
        const float noiseAmp = dbToLin(-70.0f);
        const size_t period = static_cast<size_t>(sampleRate * 0.5);
        const size_t onLen = static_cast<size_t>(sampleRate * 0.15);
        for (size_t i = 0; i < total; ++i)
        {
            const float n = (rng.next01() * 2.0f - 1.0f) * noiseAmp;
            const size_t pos = i % period;
            const float s = (pos < onLen)
                ? burstAmp * static_cast<float>(std::sin(kTwoPi * 1000.0 * static_cast<double>(i) / sampleRate))
                : 0.0f;
            buf.left[i] = s + n;
            buf.right[i] = s + n;
        }
        return buf;
    }

    // Chord duration: 4 bars each (16 quarter notes) unless total duration is shorter, then fit nicely.
    const double secPerBar = 4.0 * (60.0 / std::clamp(bpm, 20.0, 300.0));
    double chordSec = 4.0 * secPerBar;
    if (seconds < chordSec * 2.0)
        chordSec = seconds / static_cast<double>(kNumChords);

    if (spec == "farfisa")
    {
        // Brighter reedy Farfisa-style organ: 8' + 4' + 2' with rich odd/even harmonics
        for (size_t i = 0; i < total; ++i)
        {
            const double t = static_cast<double>(i) / sampleRate;
            const int chordIdx = static_cast<int>(std::floor(t / chordSec)) % kNumChords;
            const double chordT = std::fmod(t, chordSec);
            // Smooth 8 ms fade at chord changes to prevent clicks
            double env = 1.0;
            if (chordT < 0.008) env = chordT / 0.008;
            else if (chordT > chordSec - 0.012) env = std::max(0.0, (chordSec - chordT) / 0.012);

            double sum = 0.0;
            for (int note : kChords[static_cast<size_t>(chordIdx)])
            {
                const double f0 = midiToHz(note);
                // Reedy drawbar-like comb (8', 4', 2' + clipped harmonics)
                double v = 0.0;
                for (int h = 1; h <= 8; ++h)
                {
                    const double amp = (h == 1 ? 0.55 : h == 2 ? 0.45 : h == 4 ? 0.35 : 0.22 / static_cast<double>(h));
                    v += amp * std::sin(kTwoPi * f0 * static_cast<double>(h) * t);
                }
                sum += std::tanh(v * 0.75);
            }
            const float out = static_cast<float>(sum * 0.14 * env);
            buf.left[i] = out;
            buf.right[i] = out;
        }
        return buf;
    }

    // Default: "organ" (additive tonewheel 888000000-like drawbars: 16', 5-1/3', 8')
    for (size_t i = 0; i < total; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const int chordIdx = static_cast<int>(std::floor(t / chordSec)) % kNumChords;
        const double chordT = std::fmod(t, chordSec);
        double env = 1.0;
        if (chordT < 0.01) env = chordT / 0.01;
        else if (chordT > chordSec - 0.015) env = std::max(0.0, (chordSec - chordT) / 0.015);

        double sum = 0.0;
        for (int note : kChords[static_cast<size_t>(chordIdx)])
        {
            const double f0 = midiToHz(note);
            // Drawbars 888000000: 16' (0.5*f0), 5-1/3' (1.5*f0), 8' (1.0*f0)
            sum += 0.45 * std::sin(kTwoPi * (f0 * 0.5) * t);
            sum += 0.45 * std::sin(kTwoPi * (f0 * 1.5) * t);
            sum += 0.55 * std::sin(kTwoPi * f0 * t);
            // Tiny harmonic warmth
            sum += 0.08 * std::sin(kTwoPi * (f0 * 2.0) * t);
        }
        const float out = static_cast<float>(sum * 0.12 * env);
        buf.left[i] = out;
        buf.right[i] = out;
    }

    return buf;
}

} // namespace rotogate::render
