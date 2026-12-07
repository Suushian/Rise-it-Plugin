#include "dsp/WidthLane.h"

#include "dsp/Curves.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{
namespace
{

// Direct Form II Transposed 2nd-order Butterworth HPF in double precision.
// Two cascaded stages with Q = 0.54119610 and Q = 1.30656296 yield an exact
// maximally flat 4th-order (24 dB/oct) Butterworth high-pass filter.
struct BiquadHpf
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void configure(double cutoffHz, double q, double sampleRate) noexcept
    {
        const double fc = std::clamp(cutoffHz, 20.0, sampleRate * 0.42);
        const double w0 = 2.0 * std::numbers::pi_v<double> * fc / sampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * q);
        const double invA0 = 1.0 / (1.0 + alpha);

        b0 = ((1.0 + cosW0) * 0.5) * invA0;
        b1 = -(1.0 + cosW0) * invA0;
        b2 = ((1.0 + cosW0) * 0.5) * invA0;
        a1 = (-2.0 * cosW0) * invA0;
        a2 = (1.0 - alpha) * invA0;
        z1 = 0.0;
        z2 = 0.0;
    }

    double process(double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// First-order allpass section for subtle orthogonal Side generation on pure-mono sources.
// Because L = M + S and R = M - S, mono sum (L + R) == 2*M identically (zero comb filtering!).
struct FirstOrderAllpass
{
    double a = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;

    void configure(double freqHz, double sampleRate) noexcept
    {
        const double fc = std::clamp(freqHz, 80.0, sampleRate * 0.40);
        const double t = std::tan(std::numbers::pi_v<double> * fc / sampleRate);
        a = (t - 1.0) / (t + 1.0);
        x1 = 0.0;
        y1 = 0.0;
    }

    double process(double x) noexcept
    {
        const double y = a * x + x1 - a * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};

} // namespace

bool applyWidthLane(StereoAudioBuffer& buffer,
                    const RenderParams& rawParams,
                    std::size_t buildFrames,
                    const std::atomic<bool>* cancelFlag)
{
    const std::size_t totalFrames = buffer.numFrames();
    if (totalFrames == 0U || buffer.sampleRate <= 0.0)
        return true;

    const RenderParams params = rawParams.sanitized();
    const double effWidth = std::clamp(params.widthAmount * params.intensity, 0.0, 1.0);
    const bool doSideHpf = params.lowEndMonoSafety;

    // Fast bypass if neutral width and mono safety disabled.
    if (effWidth <= 1e-5 && !doSideHpf)
        return true;

    if (buffer.isSilent())
        return true;

    // Preserve any pure-zero trailing silence (e.g. Ring mode when Space == 0%) so
    // IIR HPF state cannot ring sub-audible values into digital silence.
    std::size_t activeEnd = totalFrames;
    while (activeEnd > 0U
           && buffer.left[activeEnd - 1U] == 0.0f
           && buffer.right[activeEnd - 1U] == 0.0f)
    {
        --activeEnd;
    }
    if (activeEnd == 0U)
        return true;

    // Measure existing Mid vs Side energy to compute gentle mono-source stereoizer blend.
    double midSq = 0.0;
    double sideSq = 0.0;
    for (std::size_t i = 0; i < activeEnd; ++i)
    {
        const double m = 0.5 * (static_cast<double>(buffer.left[i]) + static_cast<double>(buffer.right[i]));
        const double s = 0.5 * (static_cast<double>(buffer.left[i]) - static_cast<double>(buffer.right[i]));
        midSq += m * m;
        sideSq += s * s;
    }
    const double midRms = std::sqrt(midSq / static_cast<double>(activeEnd));
    const double sideRms = std::sqrt(sideSq / static_cast<double>(activeEnd));

    // Only synthesize tiny high-frequency orthogonal side when input is practically mono.
    const double naturalRatio = (midRms > 1e-7) ? (sideRms / midRms) : 1.0;
    const double monoSynthBlend = (effWidth > 1e-4 && naturalRatio < 0.18)
                                      ? std::clamp((0.18 - naturalRatio) / 0.18, 0.0, 1.0)
                                      : 0.0;

    // 4th-order Butterworth HPF (24 dB/oct) on Side channel at lowEndMonoHz (default 120 Hz).
    BiquadHpf sideHp1, sideHp2;
    if (doSideHpf)
    {
        sideHp1.configure(params.lowEndMonoHz, 0.541196100146197, buffer.sampleRate);
        sideHp2.configure(params.lowEndMonoHz, 1.3065629648763766, buffer.sampleRate);
    }

    // Orthogonal high-band phase shifter for pure-mono inputs (zero mono-sum cancellation).
    BiquadHpf synthHp;
    FirstOrderAllpass ap1, ap2;
    if (monoSynthBlend > 1e-4)
    {
        synthHp.configure(std::max(380.0, params.lowEndMonoHz * 2.5), 0.7071067811865476, buffer.sampleRate);
        ap1.configure(680.0, buffer.sampleRate);
        ap2.configure(2400.0, buffer.sampleRate);
    }

    const double sStart = 1.0 + (params.widthStart - 1.0) * effWidth;
    double sEnd = 1.0 + (params.widthEnd - 1.0) * effWidth;

    // Adaptive mono-compatibility guard (when lowEndMonoSafety is enabled):
    // prevents boosting Side past Mid on already-uncorrelated wide synths (e.g. unison supersaws),
    // keeping stereo width lush while maintaining non-negative mono phase correlation.
    if (doSideHpf && effWidth > 1e-4 && midRms > 0.15 * sideRms && naturalRatio > 0.45)
    {
        const double safeMaxEnd = std::clamp(0.82 / naturalRatio, 0.72, 2.0);
        sEnd = std::min(sEnd, safeMaxEnd);
    }

    const std::size_t safeBuild = std::max<std::size_t>(1U, std::min(buildFrames, activeEnd));
    const double invBuildDenom = (safeBuild > 1U) ? (1.0 / static_cast<double>(safeBuild - 1U)) : 1.0;

    for (std::size_t i = 0; i < activeEnd; ++i)
    {
        if ((i & 4095U) == 0U && cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const double l = static_cast<double>(buffer.left[i]);
        const double r = static_cast<double>(buffer.right[i]);
        const double mid = 0.5 * (l + r);
        double side = 0.5 * (l - r);

        double sideGain = 1.0;
        if (effWidth > 1e-5)
        {
            const double t = (i < safeBuild) ? (static_cast<double>(i) * invBuildDenom) : 1.0;
            sideGain = evaluateLane(t, sStart, sEnd, params.curve, params.curveBend);
        }

        if (monoSynthBlend > 1e-4 && sideGain > 1.0)
        {
            const double hiMid = synthHp.process(mid);
            const double shifted = ap2.process(ap1.process(hiMid));
            const double synthAmt = monoSynthBlend * std::min(0.32, 0.28 * (sideGain - 1.0));
            side += shifted * synthAmt;
        }

        side *= sideGain;

        if (doSideHpf)
            side = sideHp2.process(sideHp1.process(side));

        // Gentle energy compensation when widening beyond unity so loudness stays balanced.
        const double excess = std::max(0.0, sideGain - 1.0);
        const double comp = 1.0 / std::sqrt(1.0 + 0.20 * excess * excess);

        buffer.left[i] = static_cast<float>((mid + side) * comp);
        buffer.right[i] = static_cast<float>((mid - side) * comp);
    }

    return true;
}

} // namespace riseit::dsp
