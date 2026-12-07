#include "dsp/SpaceLane.h"

#include "dsp/Curves.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace riseit::dsp
{
namespace
{

// Simple Schroeder allpass diffuser for silky, non-metallic transient smearing.
struct AllpassLine
{
    std::vector<double> buf;
    std::size_t idx = 0;
    double coeff = 0.55;

    void init(std::size_t length, double g)
    {
        buf.assign(std::max<std::size_t>(4U, length), 0.0);
        idx = 0;
        coeff = std::clamp(g, -0.8, 0.8);
    }

    double process(double x) noexcept
    {
        const double delayed = buf[idx];
        const double v = x + coeff * delayed;
        buf[idx] = v;
        if (++idx >= buf.size())
            idx = 0;
        return delayed - coeff * v;
    }
};

struct DelayLine
{
    std::vector<double> buf;
    std::size_t idx = 0;

    void init(std::size_t length)
    {
        buf.assign(std::max<std::size_t>(2U, length), 0.0);
        idx = 0;
    }

    double read() const noexcept
    {
        return buf[idx];
    }

    void writeAndAdvance(double x) noexcept
    {
        buf[idx] = x;
        if (++idx >= buf.size())
            idx = 0;
    }
};

// Exact normalized 8x8 Walsh-Hadamard orthogonal mixing matrix (||H||_2 == 1.0).
// Strictly energy-preserving; guarantees unconditional feedback stability when |g_k| < 1.
inline void hadamard8(std::array<double, 8>& v) noexcept
{
    constexpr double invSqrt8 = 0.3535533905932737622; // 1 / sqrt(8)

    for (int i = 0; i < 8; i += 2)
    {
        const double a = v[static_cast<std::size_t>(i)];
        const double b = v[static_cast<std::size_t>(i + 1)];
        v[static_cast<std::size_t>(i)] = a + b;
        v[static_cast<std::size_t>(i + 1)] = a - b;
    }
    for (int i = 0; i < 8; i += 4)
    {
        for (int j = 0; j < 2; ++j)
        {
            const auto ia = static_cast<std::size_t>(i + j);
            const auto ib = static_cast<std::size_t>(i + j + 2);
            const double a = v[ia];
            const double b = v[ib];
            v[ia] = a + b;
            v[ib] = a - b;
        }
    }
    for (int j = 0; j < 4; ++j)
    {
        const auto ia = static_cast<std::size_t>(j);
        const auto ib = static_cast<std::size_t>(j + 4);
        const double a = v[ia];
        const double b = v[ib];
        v[ia] = (a + b) * invSqrt8;
        v[ib] = (a - b) * invSqrt8;
    }
}

bool isPrime(std::size_t x) noexcept
{
    if (x < 2U)
        return false;
    if ((x & 1U) == 0U)
        return x == 2U;
    for (std::size_t d = 3U; d * d <= x; d += 2U)
    {
        if (x % d == 0U)
            return false;
    }
    return true;
}

std::size_t nextPrime(std::size_t x) noexcept
{
    std::size_t v = std::max<std::size_t>(17U, x);
    if ((v & 1U) == 0U)
        ++v;
    while (!isPrime(v))
        v += 2U;
    return v;
}

double delayBeatsForDivision(DelayDivision div) noexcept
{
    switch (div)
    {
        case DelayDivision::DottedEighth: return 0.75;
        case DelayDivision::Quarter:      return 1.00;
        case DelayDivision::Eighth:       return 0.50;
    }
    return 0.75;
}

} // namespace

bool applySpaceLane(StereoAudioBuffer& buffer,
                    const RenderParams& rawParams,
                    std::size_t buildFrames,
                    const std::atomic<bool>* cancelFlag)
{
    const std::size_t totalFrames = buffer.numFrames();
    if (totalFrames == 0U || buffer.sampleRate <= 0.0)
        return true;

    const RenderParams params = rawParams.sanitized();
    const double effSpace = std::clamp(params.spaceAmount * params.intensity, 0.0, 1.0);
    if (effSpace <= 1e-5)
        return true;

    if (buffer.isSilent())
        return true;

    const double sr = buffer.sampleRate;
    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    const std::size_t safeBuild = std::min(std::max<std::size_t>(1U, buildFrames), totalFrames);
    const double invBuildDenom = (safeBuild > 1U) ? (1.0 / static_cast<double>(safeBuild - 1U)) : 1.0;

    // Equal-power split between Reverb (balance=0) and Delay (balance=1).
    const double bal = std::clamp(params.spaceMixBalance, 0.0, 1.0);
    const double revMix = std::cos(bal * 0.5 * std::numbers::pi_v<double>);
    const double dlyMix = std::sin(bal * 0.5 * std::numbers::pi_v<double>);
    const bool useReverb = (revMix > 1e-4);
    const bool useDelay = (dlyMix > 1e-4);

    // ---- 8-line Hadamard FDN Reverb Setup ----
    DelayLine preDelayL, preDelayR;
    std::array<AllpassLine, 2> diffL, diffR;
    std::array<DelayLine, 8> fdnLines;
    std::array<double, 8> fdnGains {};
    std::array<double, 8> fdnLpState {};
    std::array<double, 8> fdnHpState {};
    double revLpAlpha = 0.5;
    double revHpAlpha = 0.02;

    if (useReverb)
    {
        const auto preLen = static_cast<std::size_t>(std::max<double>(8.0, std::round(sr * 0.014)));
        preDelayL.init(preLen);
        preDelayR.init(preLen + 11U);

        diffL[0].init(nextPrime(static_cast<std::size_t>(std::round(sr * 0.0047))), 0.54);
        diffL[1].init(nextPrime(static_cast<std::size_t>(std::round(sr * 0.0113))), 0.50);
        diffR[0].init(nextPrime(static_cast<std::size_t>(std::round(sr * 0.0061))), 0.54);
        diffR[1].init(nextPrime(static_cast<std::size_t>(std::round(sr * 0.0137))), 0.50);

        constexpr std::array<double, 8> baseMs { 29.3, 37.1, 43.7, 53.3, 61.9, 71.3, 83.7, 97.1 };
        const double rt60 = 0.85 + 4.40 * std::clamp(params.reverbDecay, 0.1, 1.0);

        std::size_t prevPrime = 0;
        for (std::size_t k = 0; k < 8U; ++k)
        {
            std::size_t len = nextPrime(static_cast<std::size_t>(std::round(sr * baseMs[k] * 0.001)));
            if (len <= prevPrime)
                len = nextPrime(prevPrime + 2U);
            prevPrime = len;
            fdnLines[k].init(len);

            const double delaySec = static_cast<double>(len) / sr;
            // Exact exponential RT60 decay per delay line, strictly capped < 0.968.
            fdnGains[k] = std::min(0.968, std::pow(10.0, -3.0 * delaySec / rt60));
        }

        // Smooth air damping LP (~7.2 kHz) and anti-mud tank HP (~170 Hz).
        const double dampHz = std::min(7200.0, sr * 0.35);
        revLpAlpha = 1.0 - std::exp(-twoPi * dampHz / sr);
        revHpAlpha = 1.0 - std::exp(-twoPi * 170.0 / sr);
    }

    // ---- Tempo-Synced Stereo Ping-Pong Delay Setup ----
    DelayLine dlyLineL, dlyLineR;
    double dlyLpL = 0.0, dlyLpR = 0.0;
    double dlyHpL = 0.0, dlyHpR = 0.0;
    double dlyLpAlpha = 0.5;
    double dlyHpAlpha = 0.02;
    const double dlyFb = std::clamp(params.delayFeedback, 0.0, 0.78);

    if (useDelay)
    {
        const double beatSec = 60.0 / clampBpm(params.bpm);
        const double delaySec = std::clamp(beatSec * delayBeatsForDivision(params.delayDivision), 0.020, 2.000);
        const auto dlyLenL = static_cast<std::size_t>(std::max<double>(16.0, std::round(delaySec * sr)));
        // Tiny ~1.5 ms offset on right channel gives subtle lush width without hollow phasing.
        const auto dlyOffset = static_cast<std::size_t>(std::round(sr * 0.0015));
        dlyLineL.init(dlyLenL);
        dlyLineR.init(dlyLenL + dlyOffset);

        const double lpHz = std::min(6200.0, sr * 0.32);
        dlyLpAlpha = 1.0 - std::exp(-twoPi * lpHz / sr);
        dlyHpAlpha = 1.0 - std::exp(-twoPi * 220.0 / sr);
    }

    // Subtle smoothing for input send & dry dip.
    const double revOutScale = 0.58 * revMix;
    const double dlyOutScale = 0.52 * dlyMix;
    constexpr double kDenormalKill = 1e-24;

    for (std::size_t i = 0; i < totalFrames; ++i)
    {
        if ((i & 4095U) == 0U && cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const double inL = static_cast<double>(buffer.left[i]);
        const double inR = static_cast<double>(buffer.right[i]);

        // Automate send intensity rising smoothly up to the drop (bar line).
        // Past buildFrames (Ring tail), dry input is already gated to 0 by AmpLane (AD-10).
        double send = 0.0;
        double dryGain = 1.0;
        if (i < safeBuild)
        {
            const double t = static_cast<double>(i) * invBuildDenom;
            const double shaped = evaluateCurve(t, params.curve, params.curveBend);
            send = effSpace * (0.20 + 0.80 * shaped);
            // Gently pull dry back only at high Space amounts so washes feel cavernous yet focused.
            dryGain = 1.0 - 0.28 * effSpace * shaped;
        }

        const double sendL = inL * send;
        const double sendR = inR * send;

        double wetL = 0.0;
        double wetR = 0.0;

        if (useReverb)
        {
            const double pdL = preDelayL.read();
            const double pdR = preDelayR.read();
            preDelayL.writeAndAdvance(sendL);
            preDelayR.writeAndAdvance(sendR);

            const double dfL = diffL[1].process(diffL[0].process(pdL));
            const double dfR = diffR[1].process(diffR[0].process(pdR));

            std::array<double, 8> r {};
            for (std::size_t k = 0; k < 8U; ++k)
                r[k] = fdnLines[k].read();

            // Mono-compatible stereo output tap matrix (shared positive center weights + decorrelated side).
            const double rCommon = 0.16 * (r[0] + r[2] + r[4] + r[6]);
            const double rSide = 0.13 * (r[1] - r[3] + r[5] - r[7]);
            wetL += (rCommon + rSide) * revOutScale;
            wetR += (rCommon - rSide) * revOutScale;

            hadamard8(r);

            const double injM = 0.30 * (dfL + dfR);
            const double injS = 0.22 * (dfL - dfR);
            constexpr std::array<double, 8> sideSign { 1.0, -1.0, 1.0, -1.0, -1.0, 1.0, -1.0, 1.0 };

            for (std::size_t k = 0; k < 8U; ++k)
            {
                double x = r[k] * fdnGains[k] + injM + sideSign[k] * injS;
                // 1-pole LP damping
                fdnLpState[k] += revLpAlpha * (x - fdnLpState[k]);
                double damped = fdnLpState[k];
                // 1-pole HP anti-mud & DC blocker
                fdnHpState[k] += revHpAlpha * (damped - fdnHpState[k]);
                double clean = damped - fdnHpState[k];
                if (std::abs(clean) < kDenormalKill)
                    clean = 0.0;
                fdnLines[k].writeAndAdvance(clean);
            }
        }

        if (useDelay)
        {
            const double tapL = dlyLineL.read();
            const double tapR = dlyLineR.read();

            wetL += tapL * dlyOutScale;
            wetR += tapR * dlyOutScale;

            // Band-limited feedback with smooth ping-pong cross-blend (mono-safe).
            dlyLpL += dlyLpAlpha * (tapL - dlyLpL);
            dlyLpR += dlyLpAlpha * (tapR - dlyLpR);
            dlyHpL += dlyHpAlpha * (dlyLpL - dlyHpL);
            dlyHpR += dlyHpAlpha * (dlyLpR - dlyHpR);
            const double fL = dlyLpL - dlyHpL;
            const double fR = dlyLpR - dlyHpR;

            double nextL = sendL + dlyFb * (0.30 * fL + 0.70 * fR);
            double nextR = sendR + dlyFb * (0.70 * fL + 0.30 * fR);
            if (std::abs(nextL) < kDenormalKill) nextL = 0.0;
            if (std::abs(nextR) < kDenormalKill) nextR = 0.0;
            dlyLineL.writeAndAdvance(nextL);
            dlyLineR.writeAndAdvance(nextR);
        }

        buffer.left[i] = static_cast<float>(inL * dryGain + wetL);
        buffer.right[i] = static_cast<float>(inR * dryGain + wetR);
    }

    return true;
}

} // namespace riseit::dsp
