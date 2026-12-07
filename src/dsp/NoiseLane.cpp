#include "dsp/NoiseLane.h"

#include "common/DeterministicRng.h"
#include "dsp/Curves.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace riseit::dsp
{
namespace
{

// Paul Kellet refined 7-pole pinking filter (-3 dB/oct +/-0.05 dB across 20 Hz..20 kHz).
struct PinkNoiseFilter
{
    double b0 = 0.0;
    double b1 = 0.0;
    double b2 = 0.0;
    double b3 = 0.0;
    double b4 = 0.0;
    double b5 = 0.0;
    double b6 = 0.0;

    double process(double white) noexcept
    {
        b0 = 0.99886 * b0 + white * 0.0555179;
        b1 = 0.99332 * b1 + white * 0.0750759;
        b2 = 0.96900 * b2 + white * 0.1538520;
        b3 = 0.86650 * b3 + white * 0.3104856;
        b4 = 0.55000 * b4 + white * 0.5329522;
        b5 = -0.7616 * b5 - white * 0.0168980;
        const double pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362;
        b6 = white * 0.115926;
        return pink * 0.18; // RMS-normalized close to uniform white noise
    }
};

struct NoiseSvf
{
    double ic1eq = 0.0;
    double ic2eq = 0.0;

    void process(double v0,
                 double cutoffHz,
                 double resonance,
                 double sampleRate,
                 double& outLp,
                 double& outHp) noexcept
    {
        const double fc = std::clamp(cutoffHz, 20.0, sampleRate * 0.45);
        const double g = std::tan(std::numbers::pi_v<double> * fc / sampleRate);
        const double k = 2.0 - 2.0 * std::clamp(resonance, 0.0, 0.75);
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1;
        const double a3 = g * a2;

        const double v3 = v0 - ic2eq;
        const double v1 = a1 * ic1eq + a2 * v3;
        const double v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0 * v1 - ic1eq;
        ic2eq = 2.0 * v2 - ic2eq;

        outLp = v2;
        outHp = v0 - k * v1 - v2;
    }
};

} // namespace

bool applyNoiseLane(StereoAudioBuffer& buffer,
                    const RenderParams& rawParams,
                    const std::atomic<bool>* cancelFlag)
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U || buffer.sampleRate <= 0.0)
        return true;

    const RenderParams params = rawParams.sanitized();
    if (!params.noiseEnabled)
        return true;

    const double effAmount = std::clamp(params.noiseAmount * params.intensity, 0.0, 1.0);
    if (effAmount <= 1e-5)
        return true;

    const double sr = buffer.sampleRate;
    const double nyquistSafe = sr * 0.45;
    const bool isPink = (params.noiseType == NoiseType::Pink);

    // Deterministic cross-platform stereo PRNG seeded from params.seed (AD-15).
    const std::uint64_t seedBase = (static_cast<std::uint64_t>(params.seed) << 32U)
                                   ^ (isPink ? 0x5014C01E9A8B7C6DULL : 0x574817E01A2B3C4DULL);
    SplitMix64 rngL(seedBase ^ 0xA5A5A5A5A5A5A5A5ULL);
    SplitMix64 rngR(seedBase ^ 0x5A5A5A5A3C3C3C3CULL);
    SplitMix64 rngC(seedBase ^ 0x1122334455667788ULL);

    PinkNoiseFilter pinkL, pinkR;
    NoiseSvf hpL, hpR, lpL, lpR;

    // Dedicated riser sweep band so noise lifts air without masking low/mid source body.
    const double hpStart = isPink ? 110.0 : 200.0;
    const double hpEnd = std::min(isPink ? 1350.0 : 2400.0, nyquistSafe);
    const double lpStart = std::min(isPink ? 650.0 : 800.0, nyquistSafe);
    const double lpEnd = std::min(isPink ? 16000.0 : 19000.0, nyquistSafe);
    const double res = isPink ? 0.24 : 0.34;
    // Keep noise tasteful by default (03-dsp-spec.md: low default level).
    const double baseGain = effAmount * (isPink ? 0.34 : 0.30);
    const double invDenom = (n > 1U) ? (1.0 / static_cast<double>(n - 1U)) : 1.0;

    for (std::size_t i = 0; i < n; ++i)
    {
        if ((i & 4095U) == 0U && cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const double t = static_cast<double>(i) * invDenom;
        const double shaped = evaluateCurve(t, params.curve, params.curveBend);

        // Triangular-ish smoothed white sample blended with common mid component
        // so stereo noise stays wide while maintaining healthy positive mono correlation.
        const double common = 0.5 * (rngC.nextDoubleSigned() + rngC.nextDoubleSigned());
        const double indL = 0.5 * (rngL.nextDoubleSigned() + rngL.nextDoubleSigned());
        const double indR = 0.5 * (rngR.nextDoubleSigned() + rngR.nextDoubleSigned());
        double nL = 0.58 * common + 0.58 * indL;
        double nR = 0.58 * common + 0.58 * indR;

        if (isPink)
        {
            nL = pinkL.process(nL);
            nR = pinkR.process(nR);
        }

        const double hpHz = evaluateLogLane(t, hpStart, hpEnd, params.curve, params.curveBend);
        const double lpHz = evaluateLogLane(t, lpStart, lpEnd, params.curve, params.curveBend);

        double dummyLp = 0.0;
        double dummyHp = 0.0;
        double fL = 0.0;
        double fR = 0.0;
        hpL.process(nL, hpHz, res * 0.65, sr, dummyLp, fL);
        hpR.process(nR, hpHz, res * 0.65, sr, dummyLp, fR);

        lpL.process(fL, lpHz, res, sr, fL, dummyHp);
        lpR.process(fR, lpHz, res, sr, fR, dummyHp);

        const double env = baseGain * (0.12 + 0.88 * shaped);
        buffer.left[i] = static_cast<float>(static_cast<double>(buffer.left[i]) + fL * env);
        buffer.right[i] = static_cast<float>(static_cast<double>(buffer.right[i]) + fR * env);
    }

    return true;
}

} // namespace riseit::dsp
