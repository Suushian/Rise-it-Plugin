#pragma once

#include "common/DeterministicRng.h"
#include "dsp/AudioBuffer.h"

#include <cmath>
#include <cstdint>
#include <numbers>

namespace riseit::dsp::fixtures
{

inline StereoAudioBuffer makeSilence(double durationSec, double sampleRate = 48000.0)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    return StereoAudioBuffer(frames, sampleRate);
}

inline StereoAudioBuffer makeSine(double freqHz,
                                  double durationSec,
                                  double sampleRate = 48000.0,
                                  float amplitude = 0.5f,
                                  double phaseOffsetRad = 0.0)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    for (std::size_t i = 0; i < frames; ++i)
    {
        const float s = amplitude * static_cast<float>(
            std::sin(twoPi * freqHz * static_cast<double>(i) / sampleRate + phaseOffsetRad));
        buf.left[i] = s;
        buf.right[i] = s;
    }
    return buf;
}

// Rich synthetic stereo chord pad (great representative fixture for Stretch & Tape tests).
inline StereoAudioBuffer makeHarmonicPad(double durationSec,
                                         double sampleRate = 48000.0,
                                         float amplitude = 0.5f)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    const double freqsL[] { 220.0, 277.18, 329.63, 440.0, 659.25 };
    const double freqsR[] { 220.6, 276.7, 330.3, 441.1, 658.4 };
    const double weights[] { 0.35, 0.25, 0.20, 0.12, 0.08 };

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        double sl = 0.0;
        double sr = 0.0;
        for (int h = 0; h < 5; ++h)
        {
            sl += weights[h] * std::sin(twoPi * freqsL[h] * t);
            sr += weights[h] * std::sin(twoPi * freqsR[h] * t + 0.3 * h);
        }
        buf.left[i] = amplitude * static_cast<float>(sl);
        buf.right[i] = amplitude * static_cast<float>(sr);
    }
    return buf;
}

// Synthetic percussive transient burst (license-free drum-like fixture).
inline StereoAudioBuffer makePercussiveLoop(double durationSec,
                                            double sampleRate = 48000.0,
                                            double hitsPerSec = 4.0,
                                            std::uint64_t seed = 1337ULL)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    SplitMix64 rng(seed);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    const double periodSec = 1.0 / std::max(0.25, hitsPerSec);

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const double local = std::fmod(t, periodSec);
        const double kickEnv = std::exp(-local * 26.0);
        const double pitch = 55.0 + 180.0 * std::exp(-local * 45.0);
        const double kick = kickEnv * std::sin(twoPi * pitch * local);
        const double hatEnv = std::exp(-local * 60.0);
        const double hatL = 0.25 * hatEnv * rng.nextDoubleSigned();
        const double hatR = 0.25 * hatEnv * rng.nextDoubleSigned();
        buf.left[i] = static_cast<float>(0.65 * kick + hatL);
        buf.right[i] = static_cast<float>(0.65 * kick + hatR);
    }
    return buf;
}

// Short windowed transient pulse centered at exact `centerFrame` for latency alignment tests.
inline StereoAudioBuffer makeImpulsePulse(std::size_t totalFrames,
                                          std::size_t centerFrame,
                                          double sampleRate = 48000.0,
                                          float amplitude = 0.8f)
{
    StereoAudioBuffer buf(totalFrames, sampleRate);
    constexpr int halfWidth = 16;
    const double pi = std::numbers::pi_v<double>;
    for (int k = -halfWidth; k <= halfWidth; ++k)
    {
        const auto idx = static_cast<std::int64_t>(centerFrame) + k;
        if (idx >= 0 && static_cast<std::size_t>(idx) < totalFrames)
        {
            const double w = 0.5 * (1.0 + std::cos(pi * static_cast<double>(k) / static_cast<double>(halfWidth)));
            const float s = amplitude * static_cast<float>(w);
            buf.left[static_cast<std::size_t>(idx)] = s;
            buf.right[static_cast<std::size_t>(idx)] = s;
        }
    }
    return buf;
}

// Deterministic filtered stereo noise fixture.
inline StereoAudioBuffer makeNoise(double durationSec,
                                   double sampleRate = 48000.0,
                                   float amplitude = 0.4f,
                                   std::uint64_t seed = 99ULL)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    SplitMix64 rng(seed);
    for (std::size_t i = 0; i < frames; ++i)
    {
        buf.left[i] = amplitude * rng.nextFloatSigned();
        buf.right[i] = amplitude * rng.nextFloatSigned();
    }
    return buf;
}

// Signal with significant DC offset for DC-removal safety testing.
inline StereoAudioBuffer makeDcBiasedSine(double durationSec,
                                          double sampleRate = 48000.0,
                                          float dcOffset = 0.35f)
{
    auto buf = makeSine(330.0, durationSec, sampleRate, 0.3f);
    for (std::size_t i = 0; i < buf.numFrames(); ++i)
    {
        buf.left[i] += dcOffset;
        buf.right[i] -= dcOffset;
    }
    return buf;
}

// Inverted-polarity stereo signal (correlation = -1.0) for mono safety verification.
inline StereoAudioBuffer makeOutOfPhaseStereo(double durationSec, double sampleRate = 48000.0)
{
    auto buf = makeSine(440.0, durationSec, sampleRate, 0.5f);
    for (std::size_t i = 0; i < buf.numFrames(); ++i)
        buf.right[i] = -buf.left[i];
    return buf;
}

} // namespace riseit::dsp::fixtures
