#include "dsp/LoopExtender.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{

void removeDcOffset(StereoAudioBuffer& buffer, double cutoffHz)
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U || buffer.sampleRate <= 0.0 || buffer.isSilent())
        return;

    // First remove exact global mean so even short clips lose static DC bias right at sample 0.
    double sumL = 0.0;
    double sumR = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        sumL += buffer.left[i];
        sumR += buffer.right[i];
    }
    const double meanL = sumL / static_cast<double>(n);
    const double meanR = sumR / static_cast<double>(n);

    // Then apply a gentle 1-pole DC blocker (~10 Hz) for drifting low-frequency bias.
    const double fc = std::clamp(cutoffHz, 1.0, 40.0);
    const double r = std::exp(-2.0 * std::numbers::pi_v<double> * fc / buffer.sampleRate);

    double xPrevL = 0.0;
    double yPrevL = 0.0;
    double xPrevR = 0.0;
    double yPrevR = 0.0;

    for (std::size_t i = 0; i < n; ++i)
    {
        const double xL = static_cast<double>(buffer.left[i]) - meanL;
        const double yL = xL - xPrevL + r * yPrevL;
        xPrevL = xL;
        yPrevL = yL;
        buffer.left[i] = static_cast<float>(yL);

        const double xR = static_cast<double>(buffer.right[i]) - meanR;
        const double yR = xR - xPrevR + r * yPrevR;
        xPrevR = xR;
        yPrevR = yR;
        buffer.right[i] = static_cast<float>(yR);
    }
}

StereoAudioBuffer loopExtendWithCrossfade(const StereoAudioBuffer& source,
                                          std::size_t targetFrames,
                                          double crossfadeMs)
{
    StereoAudioBuffer out(targetFrames, source.sampleRate);
    const std::size_t srcLen = source.numFrames();
    if (targetFrames == 0U || srcLen == 0U)
        return out;

    // If source is already >= targetFrames, copy directly with no seam needed.
    if (srcLen >= targetFrames)
    {
        std::copy_n(source.left.begin(), targetFrames, out.left.begin());
        std::copy_n(source.right.begin(), targetFrames, out.right.begin());
        return out;
    }

    const std::size_t desiredXfade = (crossfadeMs > 0.0 && source.sampleRate > 0.0)
        ? static_cast<std::size_t>(std::llround(crossfadeMs * 0.001 * source.sampleRate))
        : 0U;

    // Cap crossfade at <= 25% of source length so step = srcLen - xfade is always >= 75%.
    const std::size_t xfade = (srcLen >= 8U) ? std::min(desiredXfade, srcLen / 4U) : 0U;
    const std::size_t stride = srcLen - xfade;

    const double halfPi = 0.5 * std::numbers::pi_v<double>;

    // Copy initial full body of the first iteration.
    const std::size_t firstCopy = std::min(srcLen, targetFrames);
    std::copy_n(source.left.begin(), firstCopy, out.left.begin());
    std::copy_n(source.right.begin(), firstCopy, out.right.begin());

    std::size_t writePos = stride;
    while (writePos < targetFrames)
    {
        // Overlap-crossfade the first `xfade` samples with the tail already written in `out`.
        const std::size_t xfadeCount = std::min(xfade, targetFrames - writePos);
        for (std::size_t k = 0; k < xfadeCount; ++k)
        {
            const double alpha = (xfade > 1U)
                ? static_cast<double>(k) / static_cast<double>(xfade - 1U)
                : 0.5;
            const double fadeOut = std::cos(alpha * halfPi);
            const double fadeIn = std::sin(alpha * halfPi);
            const std::size_t dst = writePos + k;
            out.left[dst] = static_cast<float>(out.left[dst] * fadeOut + source.left[k] * fadeIn);
            out.right[dst] = static_cast<float>(out.right[dst] * fadeOut + source.right[k] * fadeIn);
        }

        // Copy non-overlapping body.
        const std::size_t bodyStart = xfadeCount;
        const std::size_t bodyDst = writePos + bodyStart;
        if (bodyDst < targetFrames && bodyStart < srcLen)
        {
            const std::size_t bodyLen = std::min(srcLen - bodyStart, targetFrames - bodyDst);
            std::copy_n(source.left.begin() + static_cast<std::ptrdiff_t>(bodyStart),
                        bodyLen,
                        out.left.begin() + static_cast<std::ptrdiff_t>(bodyDst));
            std::copy_n(source.right.begin() + static_cast<std::ptrdiff_t>(bodyStart),
                        bodyLen,
                        out.right.begin() + static_cast<std::ptrdiff_t>(bodyDst));
        }

        writePos += stride;
    }

    return out;
}

} // namespace riseit::dsp
