#include "dsp/FilterLane.h"

#include "dsp/Curves.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{
namespace
{

struct CytomicSvf
{
    double ic1eq = 0.0;
    double ic2eq = 0.0;

    void processSample(double v0,
                       double cutoffHz,
                       double resonance,
                       double sampleRate,
                       double& outLp,
                       double& outHp) noexcept
    {
        const double fc = std::clamp(cutoffHz, 15.0, sampleRate * 0.45);
        const double g = std::tan(std::numbers::pi_v<double> * fc / sampleRate);
        // resonance in [0, 0.88] => k in [0.24, 2.0] => Q in [0.5, ~4.17] (no self-oscillation).
        const double k = 2.0 - 2.0 * std::clamp(resonance, 0.0, 0.88);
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

bool applyFilterLane(StereoAudioBuffer& buffer,
                     const RenderParams& params,
                     const std::atomic<bool>* cancelFlag)
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U || buffer.sampleRate <= 0.0)
        return true;

    const double depth = std::clamp(params.filterAmount * params.intensity, 0.0, 1.0);
    if (depth <= 1e-6 || (!params.hpEnabled && !params.lpEnabled))
        return true;

    if (buffer.isSilent())
        return true;

    const double sr = buffer.sampleRate;
    const double nyquistSafe = sr * 0.45;
    const double effectiveRes = std::clamp(params.resonance * depth, 0.0, 0.88);
    // Gentle gain compensation so resonant sweeps do not cause sudden level spikes.
    const double gainComp = 1.0 / (1.0 + 0.35 * effectiveRes);

    // Blend sweep endpoints from wide-open (20 Hz / nyquistSafe) using macro `depth`.
    const double hpStart = 20.0 * std::pow(std::max(20.0, params.hpStartHz) / 20.0, depth);
    const double hpEnd = 20.0 * std::pow(std::max(20.0, params.hpEndHz) / 20.0, depth);
    const double lpStart = nyquistSafe * std::pow(std::clamp(params.lpStartHz, 200.0, nyquistSafe) / nyquistSafe, depth);
    const double lpEnd = nyquistSafe * std::pow(std::clamp(params.lpEndHz, 200.0, nyquistSafe) / nyquistSafe, depth);

    // Smooth wet fade-in across depth in [0, 0.05] for seamless bypass near 0.
    const double wet = std::clamp(depth / 0.05, 0.0, 1.0);
    const double invDenom = (n > 1U) ? 1.0 / static_cast<double>(n - 1U) : 1.0;

    CytomicSvf hpL, hpR;
    CytomicSvf lpL, lpR;

    for (std::size_t i = 0; i < n; ++i)
    {
        if ((i & 4095U) == 0U && cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const double t = static_cast<double>(i) * invDenom;
        const double dryL = buffer.left[i];
        const double dryR = buffer.right[i];
        double sigL = dryL;
        double sigR = dryR;

        if (params.hpEnabled)
        {
            const double hpHz = evaluateLogLane(t, hpStart, hpEnd, params.curve, params.curveBend);
            double dummyLp = 0.0;
            double outHpL = 0.0;
            double outHpR = 0.0;
            hpL.processSample(sigL, hpHz, effectiveRes, sr, dummyLp, outHpL);
            hpR.processSample(sigR, hpHz, effectiveRes, sr, dummyLp, outHpR);
            sigL = outHpL * gainComp;
            sigR = outHpR * gainComp;
        }

        if (params.lpEnabled)
        {
            const double lpHz = evaluateLogLane(t, lpStart, lpEnd, params.curve, params.curveBend);
            double outLpL = 0.0;
            double outLpR = 0.0;
            double dummyHp = 0.0;
            lpL.processSample(sigL, lpHz, effectiveRes, sr, outLpL, dummyHp);
            lpR.processSample(sigR, lpHz, effectiveRes, sr, outLpR, dummyHp);
            sigL = outLpL * gainComp;
            sigR = outLpR * gainComp;
        }

        buffer.left[i] = static_cast<float>(dryL + (sigL - dryL) * wet);
        buffer.right[i] = static_cast<float>(dryR + (sigR - dryR) * wet);
    }

    return true;
}

} // namespace riseit::dsp
