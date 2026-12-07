#include "dsp/StretchPitch.h"

#include "common/Timing.h"
#include "dsp/Curves.h"
#include "dsp/LoopExtender.h"

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace riseit::dsp
{
namespace
{

inline double pitchAtNormalizedTime(const RenderParams& params, double t) noexcept
{
    const double startSt = params.pitchStartSemitones;
    const double endSt = params.effectivePitchEndSemitones();
    return evaluateLane(t, startSt, endSt, params.curve, params.curveBend);
}

// Sample-exact equivalent of loopExtendWithCrossfade() without allocating an
// extended multi-megabyte buffer (crucial for high-speed +24 st Tape builds).
inline void sampleLoopedEqualPower(const StereoAudioBuffer& source,
                                   std::int64_t frameIndex,
                                   std::size_t xfade,
                                   float& outL,
                                   float& outR) noexcept
{
    const std::size_t srcLen = source.numFrames();
    if (srcLen == 0U)
    {
        outL = 0.0f;
        outR = 0.0f;
        return;
    }

    if (frameIndex <= 0)
    {
        outL = source.left[0];
        outR = source.right[0];
        return;
    }

    const auto idx = static_cast<std::size_t>(frameIndex);
    if (xfade == 0U || srcLen < 8U)
    {
        const std::size_t wrapped = idx % srcLen;
        outL = source.left[wrapped];
        outR = source.right[wrapped];
        return;
    }

    const std::size_t stride = srcLen - xfade;
    if (idx < stride)
    {
        outL = source.left[idx];
        outR = source.right[idx];
        return;
    }

    const std::size_t local = (idx - stride) % stride;
    if (local < xfade)
    {
        const double alpha = (xfade > 1U)
            ? static_cast<double>(local) / static_cast<double>(xfade - 1U)
            : 0.5;
        constexpr double halfPi = 0.5 * std::numbers::pi_v<double>;
        const double fadeOut = std::cos(alpha * halfPi);
        const double fadeIn = std::sin(alpha * halfPi);
        const std::size_t tailIdx = stride + local;
        outL = static_cast<float>(source.left[tailIdx] * fadeOut + source.left[local] * fadeIn);
        outR = static_cast<float>(source.right[tailIdx] * fadeOut + source.right[local] * fadeIn);
        return;
    }

    outL = source.left[local];
    outR = source.right[local];
}

inline float catmullRom(float y0, float y1, float y2, float y3, double frac) noexcept
{
    const double t = frac;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double a0 = -0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3;
    const double a1 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double a2 = -0.5 * y0 + 0.5 * y2;
    const double a3 = y1;
    return static_cast<float>(a0 * t3 + a1 * t2 + a2 * t + a3);
}

} // namespace

std::size_t computeTapeRequiredSourceFrames(const RenderParams& params,
                                            std::size_t buildFrames) noexcept
{
    if (buildFrames == 0U)
        return 0U;
    if (buildFrames == 1U)
        return 16U;

    const double invDenom = 1.0 / static_cast<double>(buildFrames - 1U);
    double totalPos = 0.0;
    double prevSpeed = semitonesToSpeedRatio(pitchAtNormalizedTime(params, 0.0));

    for (std::size_t i = 1; i < buildFrames; ++i)
    {
        const double t = static_cast<double>(i) * invDenom;
        const double speed = semitonesToSpeedRatio(pitchAtNormalizedTime(params, t));
        totalPos += 0.5 * (prevSpeed + speed);
        prevSpeed = speed;
    }

    // Reserve interpolation tail margin (+16 samples) for 4-point cubic resampling.
    return static_cast<std::size_t>(std::ceil(totalPos)) + 16U;
}

bool renderTapeMode(const StereoAudioBuffer& source,
                    const RenderParams& params,
                    std::size_t buildFrames,
                    StereoAudioBuffer& outBuffer,
                    const std::atomic<bool>* cancelFlag,
                    const ProgressCallback& onProgress)
{
    outBuffer = StereoAudioBuffer(buildFrames, source.sampleRate);
    const std::size_t srcLen = source.numFrames();
    if (buildFrames == 0U || srcLen == 0U || source.isSilent())
    {
        if (onProgress)
            onProgress(1.0);
        return true;
    }

    const std::size_t desiredXfade = (params.loopCrossfadeMs > 0.0 && source.sampleRate > 0.0)
        ? static_cast<std::size_t>(std::llround(params.loopCrossfadeMs * 0.001 * source.sampleRate))
        : 0U;
    const std::size_t xfade = (srcLen >= 8U) ? std::min(desiredXfade, srcLen / 4U) : 0U;

    const double invDenom = (buildFrames > 1U) ? 1.0 / static_cast<double>(buildFrames - 1U) : 1.0;
    double readPos = 0.0;
    double speedNow = semitonesToSpeedRatio(pitchAtNormalizedTime(params, 0.0));

    constexpr std::size_t kCheckInterval = 4096U;
    for (std::size_t i = 0; i < buildFrames; ++i)
    {
        if ((i & (kCheckInterval - 1U)) == 0U)
        {
            if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
                return false;
            if (onProgress)
                onProgress(static_cast<double>(i) / static_cast<double>(buildFrames));
        }

        const auto base = static_cast<std::int64_t>(std::floor(readPos));
        const double frac = readPos - static_cast<double>(base);

        float l0 = 0.0f, l1 = 0.0f, l2 = 0.0f, l3 = 0.0f;
        float r0 = 0.0f, r1 = 0.0f, r2 = 0.0f, r3 = 0.0f;
        sampleLoopedEqualPower(source, base - 1, xfade, l0, r0);
        sampleLoopedEqualPower(source, base,     xfade, l1, r1);
        sampleLoopedEqualPower(source, base + 1, xfade, l2, r2);
        sampleLoopedEqualPower(source, base + 2, xfade, l3, r3);

        outBuffer.left[i] = catmullRom(l0, l1, l2, l3, frac);
        outBuffer.right[i] = catmullRom(r0, r1, r2, r3, frac);

        if (i + 1U < buildFrames)
        {
            const double tNext = static_cast<double>(i + 1U) * invDenom;
            const double speedNext = semitonesToSpeedRatio(pitchAtNormalizedTime(params, tNext));
            readPos += 0.5 * (speedNow + speedNext);
            speedNow = speedNext;
        }
    }

    if (onProgress)
        onProgress(1.0);
    return true;
}

bool renderStretchMode(const StereoAudioBuffer& source,
                       const RenderParams& params,
                       std::size_t buildFrames,
                       StereoAudioBuffer& outBuffer,
                       const std::atomic<bool>* cancelFlag,
                       const ProgressCallback& onProgress)
{
    outBuffer = StereoAudioBuffer(buildFrames, source.sampleRate);
    if (buildFrames == 0U || source.empty() || source.isSilent())
    {
        if (onProgress)
            onProgress(1.0);
        return true;
    }

    signalsmith::stretch::SignalsmithStretch<float> stretch;
    stretch.presetDefault(2, static_cast<float>(source.sampleRate));

    const auto inLat = static_cast<std::size_t>(std::max(0, stretch.inputLatency()));
    const auto outLat = static_cast<std::size_t>(std::max(0, stretch.outputLatency()));

    // Extend source to cover the full build plus trailing `inLat` lookahead so the
    // final samples right before the bar line never fade out prematurely.
    const auto extended = loopExtendWithCrossfade(source, buildFrames + inLat, params.loopCrossfadeMs);

    stretch.setTransposeSemitones(static_cast<float>(pitchAtNormalizedTime(params, 0.0)));

    // Pre-fill `inLat` samples via seek() so processing time aligns exactly to sample 0.
    if (inLat > 0U)
    {
        std::array<const float*, 2> seekPtrs { extended.left.data(), extended.right.data() };
        stretch.seek(seekPtrs, static_cast<int>(inLat), 1.0);
    }

    // Collect `buildFrames` from process() + `outLat` from flush(), discarding the first `outLat`
    // pre-roll samples so frame `k` of output aligns exactly with frame `k` of input.
    const std::size_t totalProduced = buildFrames + outLat;
    std::vector<float> rawL(totalProduced, 0.0f);
    std::vector<float> rawR(totalProduced, 0.0f);

    constexpr std::size_t kBlockSize = 256U;
    std::size_t processed = 0U;
    const double invBuild = (buildFrames > 1U) ? 1.0 / static_cast<double>(buildFrames - 1U) : 1.0;

    while (processed < buildFrames)
    {
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const std::size_t block = std::min(kBlockSize, buildFrames - processed);
        const double tMid = (static_cast<double>(processed) + 0.5 * static_cast<double>(block)) * invBuild;
        stretch.setTransposeSemitones(static_cast<float>(pitchAtNormalizedTime(params, tMid)));

        const std::size_t inOffset = inLat + processed;
        std::array<const float*, 2> inPtrs {
            extended.left.data() + inOffset,
            extended.right.data() + inOffset
        };
        std::array<float*, 2> outPtrs {
            rawL.data() + processed,
            rawR.data() + processed
        };
        stretch.process(inPtrs, static_cast<int>(block), outPtrs, static_cast<int>(block));

        processed += block;
        if (onProgress && (processed % (kBlockSize * 16U) == 0U || processed == buildFrames))
            onProgress(static_cast<double>(processed) / static_cast<double>(buildFrames));
    }

    if (outLat > 0U)
    {
        std::array<float*, 2> flushPtrs {
            rawL.data() + buildFrames,
            rawR.data() + buildFrames
        };
        stretch.flush(flushPtrs, static_cast<int>(outLat), 1.0f);
    }

    std::copy_n(rawL.begin() + static_cast<std::ptrdiff_t>(outLat), buildFrames, outBuffer.left.begin());
    std::copy_n(rawR.begin() + static_cast<std::ptrdiff_t>(outLat), buildFrames, outBuffer.right.begin());

    if (onProgress)
        onProgress(1.0);
    return true;
}

} // namespace riseit::dsp
