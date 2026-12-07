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

// Synthetic license-free vocal-like formant phrase (vibrato glottal harmonics + vowel morph + breath).
inline StereoAudioBuffer makeVocalPhrase(double durationSec,
                                         double sampleRate = 48000.0,
                                         std::uint64_t seed = 2026ULL)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    SplitMix64 rng(seed);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    double phase = 0.0;

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const double norm = (frames > 1U) ? (static_cast<double>(i) / static_cast<double>(frames - 1U)) : 0.0;
        // Subtle 5.4 Hz vocal vibrato + gentle two-note phrase lift
        const double baseF0 = (norm < 0.5) ? 261.63 : 293.66;
        const double f0 = baseF0 * (1.0 + 0.012 * std::sin(twoPi * 5.4 * t));
        phase += twoPi * f0 / sampleRate;

        // Formant centers morphing softly from "ah" (700/1200 Hz) to "eh" (520/1850 Hz)
        const double f1 = 700.0 - 180.0 * norm;
        const double f2 = 1200.0 + 650.0 * norm;
        double voice = 0.0;
        for (int h = 1; h <= 10; ++h)
        {
            const double fh = f0 * static_cast<double>(h);
            const double w1 = std::exp(-std::pow((fh - f1) / 220.0, 2.0));
            const double w2 = 0.65 * std::exp(-std::pow((fh - f2) / 340.0, 2.0));
            const double tilt = 1.0 / (0.6 + 0.35 * static_cast<double>(h));
            voice += tilt * (0.25 + w1 + w2) * std::sin(phase * static_cast<double>(h));
        }

        // Gentle syllable envelope + breathiness
        const double env = std::sin(std::numbers::pi_v<double> * std::clamp(norm, 0.0, 1.0));
        const double breath = 0.035 * rng.nextDoubleSigned();
        const double s = 0.34 * (0.35 + 0.65 * env) * (voice + breath);
        buf.left[i] = static_cast<float>(s);
        buf.right[i] = static_cast<float>(s * 0.98 + 0.015 * breath);
    }
    return buf;
}

// Synthetic stereo detuned supersaw synth lead / stab fixture.
inline StereoAudioBuffer makeSynthStab(double durationSec,
                                       double sampleRate = 48000.0)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    const double roots[] { 220.0, 261.63, 329.63, 392.0 }; // Am7 chord
    const double detune[] { -0.008, -0.003, 0.003, 0.009 };

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const double hitT = std::fmod(t, 0.5);
        const double env = (1.0 - std::exp(-hitT * 240.0)) * (0.35 + 0.65 * std::exp(-hitT * 3.8));
        double sl = 0.0;
        double sr = 0.0;
        for (int n = 0; n < 4; ++n)
        {
            const double fl = roots[n] * (1.0 + detune[n]);
            const double fr = roots[n] * (1.0 - detune[n]);
            for (int h = 1; h <= 6; ++h)
            {
                const double w = 1.0 / static_cast<double>(h);
                sl += w * std::sin(twoPi * fl * static_cast<double>(h) * t);
                sr += w * std::sin(twoPi * fr * static_cast<double>(h) * t + 0.25 * n);
            }
        }
        buf.left[i] = static_cast<float>(0.095 * env * sl);
        buf.right[i] = static_cast<float>(0.095 * env * sr);
    }
    return buf;
}

// Synthetic ambient texture / field-recording-style modulated noise + air pad.
inline StereoAudioBuffer makeTextureField(double durationSec,
                                          double sampleRate = 48000.0,
                                          std::uint64_t seed = 4242ULL)
{
    const auto frames = static_cast<std::size_t>(std::llround(durationSec * sampleRate));
    StereoAudioBuffer buf(frames, sampleRate);
    SplitMix64 rng(seed);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    double lpL = 0.0, lpR = 0.0;

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        const double mod = 0.5 + 0.5 * std::sin(twoPi * 0.7 * t);
        const double alpha = 0.04 + 0.14 * mod;
        const double common = rng.nextDoubleSigned();
        const double inL = 0.6 * common + 0.4 * rng.nextDoubleSigned();
        const double inR = 0.6 * common + 0.4 * rng.nextDoubleSigned();
        lpL += alpha * (inL - lpL);
        lpR += alpha * (inR - lpR);
        const double drone = 0.12 * std::sin(twoPi * 110.0 * t) + 0.08 * std::sin(twoPi * 330.0 * t);
        buf.left[i] = static_cast<float>(0.55 * lpL + drone);
        buf.right[i] = static_cast<float>(0.55 * lpR + drone);
    }
    return buf;
}

// Synthetic short full-mix excerpt (sub bass + stereo chord + arp + percussive groove).
inline StereoAudioBuffer makeFullMixExcerpt(double durationSec,
                                            double sampleRate = 48000.0,
                                            std::uint64_t seed = 7777ULL)
{
    auto drums = makePercussiveLoop(durationSec, sampleRate, 4.0, seed);
    auto stab = makeSynthStab(durationSec, sampleRate);
    auto pad = makeHarmonicPad(durationSec, sampleRate, 0.35f);
    const std::size_t frames = drums.numFrames();
    StereoAudioBuffer mix(frames, sampleRate);
    const double twoPi = 2.0 * std::numbers::pi_v<double>;

    for (std::size_t i = 0; i < frames; ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        // Mono sub bass at 55 Hz + subtle offbeat sidechain pulse
        const double beatPos = std::fmod(t * 2.0, 1.0);
        const double duck = 0.35 + 0.65 * std::min(1.0, beatPos * 2.5);
        const double sub = 0.24 * duck * std::sin(twoPi * 55.0 * t);
        mix.left[i] = static_cast<float>(0.42 * drums.left[i] + 0.34 * duck * stab.left[i] + 0.28 * pad.left[i] + sub);
        mix.right[i] = static_cast<float>(0.42 * drums.right[i] + 0.34 * duck * stab.right[i] + 0.28 * pad.right[i] + sub);
    }
    return mix;
}

} // namespace riseit::dsp::fixtures
