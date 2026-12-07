#include "dsp/Safety.h"

#include "common/DeterministicRng.h"
#include "dsp/LoopExtender.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <numbers>
#include <utility>

namespace riseit::dsp
{
namespace
{

constexpr int kOversampleFactor = 4;
constexpr int kTapsPerPhase = 12;
constexpr int kHalfTaps = kTapsPerPhase / 2; // 6

// Zeroth-order modified Bessel function I0(x) for Kaiser window generation.
double besselI0(double x) noexcept
{
    double sum = 1.0;
    double y = 1.0;
    const double halfX = 0.5 * x;
    for (int k = 1; k <= 25; ++k)
    {
        y *= halfX / static_cast<double>(k);
        const double y2 = y * y;
        sum += y2;
        if (y2 < 1e-16 * sum)
            break;
    }
    return sum;
}

using PolyphaseTable = std::array<std::array<double, kTapsPerPhase>, kOversampleFactor>;

const PolyphaseTable& getTruePeakFilterTable()
{
    static const PolyphaseTable table = []()
    {
        PolyphaseTable t {};
        constexpr double beta = 7.0; // >70 dB stopband attenuation
        const double invI0Beta = 1.0 / besselI0(beta);
        const double halfTotal = 0.5 * static_cast<double>(kOversampleFactor * kTapsPerPhase - 1);
        constexpr double pi = std::numbers::pi_v<double>;

        for (int p = 0; p < kOversampleFactor; ++p)
        {
            if (p == 0)
            {
                t[0].fill(0.0);
                t[0][kHalfTaps - 1] = 1.0; // exact original sample
                continue;
            }

            const double frac = static_cast<double>(p) / static_cast<double>(kOversampleFactor);
            double sum = 0.0;
            for (int k = 0; k < kTapsPerPhase; ++k)
            {
                // Interpolate at position (center + frac), where center = kHalfTaps - 1.
                const double dist = (static_cast<double>(kHalfTaps - 1) + frac) - static_cast<double>(k);
                const double sinc = (std::abs(dist) < 1e-12)
                    ? 1.0
                    : std::sin(pi * dist) / (pi * dist);

                const double tapPos = static_cast<double>(k * kOversampleFactor + (kOversampleFactor - p));
                const double norm = (tapPos - halfTotal) / halfTotal;
                const double arg = std::max(0.0, 1.0 - norm * norm);
                const double win = besselI0(beta * std::sqrt(arg)) * invI0Beta;

                const double coeff = sinc * win;
                t[static_cast<std::size_t>(p)][static_cast<std::size_t>(k)] = coeff;
                sum += coeff;
            }

            // Normalize each phase for exact unity DC gain.
            if (std::abs(sum) > 1e-12)
            {
                for (int k = 0; k < kTapsPerPhase; ++k)
                    t[static_cast<std::size_t>(p)][static_cast<std::size_t>(k)] /= sum;
            }
        }
        return t;
    }();
    return table;
}

float measureChannelTruePeak4x(const std::vector<float>& ch)
{
    const std::size_t n = ch.size();
    if (n == 0U)
        return 0.0f;

    const auto& table = getTruePeakFilterTable();
    double maxPeak = 0.0;

    for (std::size_t i = 0; i < n; ++i)
    {
        const double s0 = std::abs(static_cast<double>(ch[i]));
        if (s0 > maxPeak)
            maxPeak = s0;

        // Interior fast path without bounds branches.
        if (i >= static_cast<std::size_t>(kHalfTaps - 1)
            && i + static_cast<std::size_t>(kHalfTaps) < n)
        {
            const float* base = ch.data() + (i - static_cast<std::size_t>(kHalfTaps - 1));
            for (int p = 1; p < kOversampleFactor; ++p)
            {
                const auto& h = table[static_cast<std::size_t>(p)];
                double acc = 0.0;
                for (int k = 0; k < kTapsPerPhase; ++k)
                    acc += static_cast<double>(base[k]) * h[static_cast<std::size_t>(k)];
                const double a = std::abs(acc);
                if (a > maxPeak)
                    maxPeak = a;
            }
        }
        else
        {
            for (int p = 1; p < kOversampleFactor; ++p)
            {
                const auto& h = table[static_cast<std::size_t>(p)];
                double acc = 0.0;
                for (int k = 0; k < kTapsPerPhase; ++k)
                {
                    const auto idx = static_cast<std::int64_t>(i) - (kHalfTaps - 1) + k;
                    if (idx >= 0 && static_cast<std::size_t>(idx) < n)
                        acc += static_cast<double>(ch[static_cast<std::size_t>(idx)]) * h[static_cast<std::size_t>(k)];
                }
                const double a = std::abs(acc);
                if (a > maxPeak)
                    maxPeak = a;
            }
        }
    }

    return static_cast<float>(maxPeak);
}

void applyEdgeMicroFades(StereoAudioBuffer& buffer, double fadeMs)
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U || fadeMs <= 0.0 || buffer.sampleRate <= 0.0)
        return;

    if (n == 1U)
    {
        buffer.left[0] = 0.0f;
        buffer.right[0] = 0.0f;
        return;
    }

    const auto desired = static_cast<std::size_t>(std::llround(fadeMs * 0.001 * buffer.sampleRate));
    const std::size_t fadeLen = std::min(desired, std::max<std::size_t>(1U, n / 10U));
    constexpr double pi = std::numbers::pi_v<double>;

    for (std::size_t i = 0; i < fadeLen; ++i)
    {
        const double u = static_cast<double>(i) / static_cast<double>(fadeLen);
        const double w = 0.5 * (1.0 - std::cos(pi * u)); // 0 at i=0, approaching 1
        buffer.left[i] = static_cast<float>(buffer.left[i] * w);
        buffer.right[i] = static_cast<float>(buffer.right[i] * w);

        const std::size_t endIdx = n - 1U - i;
        buffer.left[endIdx] = static_cast<float>(buffer.left[endIdx] * w);
        buffer.right[endIdx] = static_cast<float>(buffer.right[endIdx] * w);
    }

    buffer.left[0] = 0.0f;
    buffer.right[0] = 0.0f;
    buffer.left[n - 1U] = 0.0f;
    buffer.right[n - 1U] = 0.0f;
}

void appendU16LE(std::vector<std::uint8_t>& buf, std::uint16_t v)
{
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
}

void appendU32LE(std::vector<std::uint8_t>& buf, std::uint32_t v)
{
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFU));
}

void appendS24LE(std::vector<std::uint8_t>& buf, double sample)
{
    const double clamped = std::clamp(sample, -1.0, 1.0);
    const auto scaled = static_cast<std::int32_t>(std::llround(clamped * 8388607.0));
    const auto clampedInt = std::clamp<std::int32_t>(scaled, -8388607, 8388607);
    const auto bits = static_cast<std::uint32_t>(clampedInt);
    buf.push_back(static_cast<std::uint8_t>(bits & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((bits >> 8) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((bits >> 16) & 0xFFU));
}

} // namespace

float measureTruePeak4x(const StereoAudioBuffer& buffer)
{
    if (buffer.empty())
        return 0.0f;
    return std::max(measureChannelTruePeak4x(buffer.left), measureChannelTruePeak4x(buffer.right));
}

SafetyStats applySafety(StereoAudioBuffer& buffer, const RenderParams& params)
{
    SafetyStats stats;
    const std::size_t n = buffer.numFrames();
    if (n == 0U)
    {
        stats.wasSilent = true;
        return stats;
    }

    // Replace any accidental NaN/Inf before analysis.
    for (std::size_t i = 0; i < n; ++i)
    {
        if (!std::isfinite(buffer.left[i]))
            buffer.left[i] = 0.0f;
        if (!std::isfinite(buffer.right[i]))
            buffer.right[i] = 0.0f;
    }

    if (buffer.isSilent())
    {
        buffer.clear();
        stats.wasSilent = true;
        return stats;
    }

    // Preserve any pure-zero trailing silence (e.g. Ring mode when Space == 0%) so
    // DC-blocker state never leaks sub-audible rumble into digital silence.
    std::size_t activeEnd = n;
    while (activeEnd > 0U
           && buffer.left[activeEnd - 1U] == 0.0f
           && buffer.right[activeEnd - 1U] == 0.0f)
    {
        --activeEnd;
    }

    if (params.enableDcRemoval)
    {
        if (activeEnd == n)
        {
            removeDcOffset(buffer, 10.0);
        }
        else if (activeEnd > 0U)
        {
            StereoAudioBuffer active(activeEnd, buffer.sampleRate);
            std::copy_n(buffer.left.begin(), activeEnd, active.left.begin());
            std::copy_n(buffer.right.begin(), activeEnd, active.right.begin());
            removeDcOffset(active, 10.0);
            applyEdgeMicroFades(active, params.edgeFadeMs);
            std::copy_n(active.left.begin(), activeEnd, buffer.left.begin());
            std::copy_n(active.right.begin(), activeEnd, buffer.right.begin());
            std::fill(buffer.left.begin() + static_cast<std::ptrdiff_t>(activeEnd), buffer.left.end(), 0.0f);
            std::fill(buffer.right.begin() + static_cast<std::ptrdiff_t>(activeEnd), buffer.right.end(), 0.0f);
        }
    }

    applyEdgeMicroFades(buffer, params.edgeFadeMs);

    if (buffer.isSilent())
    {
        buffer.clear();
        stats.wasSilent = true;
        return stats;
    }

    const double sr = (buffer.sampleRate > 0.0) ? buffer.sampleRate : kDefaultSampleRate;
    const double ceilingLin = std::pow(10.0, params.ceilingDbtp / 20.0);
    // Leave tiny margin for smooth lookahead envelope before final true-peak check.
    const double limiterThreshold = ceilingLin * 0.992;

    const float preSamplePeak = buffer.maxAbsPeak();
    double minGain = 1.0;

    if (static_cast<double>(preSamplePeak) > limiterThreshold)
    {
        // O(N) monotonic deque sliding-window maximum over centered lookahead window (~1.5 ms).
        const auto lookahead = static_cast<std::size_t>(std::max<double>(8.0, std::round(sr * 0.0015)));
        std::vector<double> targetGain(n, 1.0);
        std::deque<std::pair<std::size_t, double>> maxQ;

        for (std::size_t i = 0; i < n + lookahead; ++i)
        {
            if (i < n)
            {
                const double peak = std::max(std::abs(static_cast<double>(buffer.left[i])),
                                             std::abs(static_cast<double>(buffer.right[i])));
                while (!maxQ.empty() && maxQ.back().second <= peak)
                    maxQ.pop_back();
                maxQ.emplace_back(i, peak);
            }

            if (i >= lookahead)
            {
                const std::size_t center = i - lookahead;
                const std::size_t winStart = (center > lookahead) ? (center - lookahead) : 0U;
                while (!maxQ.empty() && maxQ.front().first < winStart)
                    maxQ.pop_front();

                const double winPeak = maxQ.empty() ? 0.0 : maxQ.front().second;
                if (winPeak > limiterThreshold)
                    targetGain[center] = limiterThreshold / winPeak;
            }
        }

        // Smooth release (~50 ms) while honoring fast downward attack so peaks never poke through.
        const double releaseCoeff = std::exp(-1.0 / (sr * 0.050));
        double envGain = 1.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double g = targetGain[i];
            if (g < envGain)
                envGain = g;
            else
                envGain = g + releaseCoeff * (envGain - g);

            envGain = std::min(envGain, 1.0); // Strictly downward-only
            buffer.left[i] = static_cast<float>(buffer.left[i] * envGain);
            buffer.right[i] = static_cast<float>(buffer.right[i] * envGain);
            if (envGain < minGain)
                minGain = envGain;
        }
        stats.limiterEngaged = true;
    }

    // Verify 4x oversampled true peak and apply final exact downward trim only if exceeded.
    float tp = measureTruePeak4x(buffer);
    if (static_cast<double>(tp) > ceilingLin && tp > 0.0f)
    {
        const double trim = (ceilingLin * 0.999) / static_cast<double>(tp);
        for (std::size_t i = 0; i < n; ++i)
        {
            buffer.left[i] = static_cast<float>(buffer.left[i] * trim);
            buffer.right[i] = static_cast<float>(buffer.right[i] * trim);
        }
        minGain *= trim;
        stats.limiterEngaged = true;
        tp = measureTruePeak4x(buffer);
    }

    // Re-assert exact zero boundary endpoints when micro-fade is enabled.
    if (params.edgeFadeMs > 0.0)
    {
        buffer.left[0] = 0.0f;
        buffer.right[0] = 0.0f;
        buffer.left[n - 1U] = 0.0f;
        buffer.right[n - 1U] = 0.0f;
    }

    const float sp = buffer.maxAbsPeak();
    stats.samplePeakLinear = sp;
    stats.samplePeakDbfs = (sp > 1e-9f) ? 20.0 * std::log10(static_cast<double>(sp)) : -180.0;
    stats.truePeakLinear = tp;
    stats.truePeakDbtp = (tp > 1e-9f) ? 20.0 * std::log10(static_cast<double>(tp)) : -180.0;
    stats.maxGainReductionDb = (minGain < 1.0 && minGain > 1e-9)
        ? -20.0 * std::log10(minGain)
        : 0.0;
    return stats;
}

std::vector<std::uint8_t> encodeStereoWav24Dithered(const StereoAudioBuffer& buffer,
                                                    bool enableDither,
                                                    std::uint32_t seed)
{
    const std::size_t numFrames = buffer.numFrames();
    constexpr std::uint16_t numChannels = 2;
    constexpr std::uint16_t bitsPerSample = 24;
    constexpr std::uint16_t bytesPerSample = bitsPerSample / 8;
    constexpr std::uint16_t blockAlign = numChannels * bytesPerSample;
    const auto safeSr = static_cast<std::uint32_t>(
        std::max<std::int64_t>(8000, std::llround(buffer.sampleRate)));
    const std::uint32_t byteRate = safeSr * blockAlign;
    const auto dataBytes = static_cast<std::uint32_t>(numFrames * blockAlign);
    const std::uint32_t riffChunkSize = 36U + dataBytes;

    std::vector<std::uint8_t> out;
    out.reserve(44U + dataBytes);

    out.insert(out.end(), { 'R', 'I', 'F', 'F' });
    appendU32LE(out, riffChunkSize);
    out.insert(out.end(), { 'W', 'A', 'V', 'E' });

    out.insert(out.end(), { 'f', 'm', 't', ' ' });
    appendU32LE(out, 16U);
    appendU16LE(out, 1U); // PCM
    appendU16LE(out, numChannels);
    appendU32LE(out, safeSr);
    appendU32LE(out, byteRate);
    appendU16LE(out, blockAlign);
    appendU16LE(out, bitsPerSample);

    out.insert(out.end(), { 'd', 'a', 't', 'a' });
    appendU32LE(out, dataBytes);

    // Deterministic SplitMix64 TPDF dither with silence auto-mute (AD-15, 03-dsp-spec.md).
    SplitMix64 rng((static_cast<std::uint64_t>(seed) << 32U) ^ 0xD174E255A5A5ULL);
    constexpr double kLsb = 1.0 / 8388607.0;
    constexpr float kSilenceGate = 1e-7f;

    for (std::size_t i = 0; i < numFrames; ++i)
    {
        const float fl = buffer.left[i];
        const float fr = buffer.right[i];

        if (!enableDither || (std::abs(fl) <= kSilenceGate && std::abs(fr) <= kSilenceGate))
        {
            appendS24LE(out, (std::abs(fl) <= kSilenceGate) ? 0.0 : static_cast<double>(fl));
            appendS24LE(out, (std::abs(fr) <= kSilenceGate) ? 0.0 : static_cast<double>(fr));
        }
        else
        {
            const double ditherL = (rng.nextDouble01() - rng.nextDouble01()) * kLsb;
            const double ditherR = (rng.nextDouble01() - rng.nextDouble01()) * kLsb;
            appendS24LE(out, static_cast<double>(fl) + ditherL);
            appendS24LE(out, static_cast<double>(fr) + ditherR);
        }
    }

    return out;
}

} // namespace riseit::dsp
