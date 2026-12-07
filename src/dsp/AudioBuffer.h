#pragma once

#include "common/RiseItConfig.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace riseit::dsp
{

// Planar 32-bit float stereo buffer used throughout the offline DSP pipeline (03-dsp-spec.md).
struct StereoAudioBuffer
{
    std::vector<float> left;
    std::vector<float> right;
    double sampleRate = kDefaultSampleRate;

    StereoAudioBuffer() = default;

    StereoAudioBuffer(std::size_t frames, double sr)
        : left(frames, 0.0f), right(frames, 0.0f), sampleRate(sr > 0.0 ? sr : kDefaultSampleRate)
    {
    }

    std::size_t numFrames() const noexcept
    {
        return std::min(left.size(), right.size());
    }

    bool empty() const noexcept
    {
        return numFrames() == 0U;
    }

    double durationSec() const noexcept
    {
        return (sampleRate > 0.0) ? static_cast<double>(numFrames()) / sampleRate : 0.0;
    }

    void resize(std::size_t frames, float fill = 0.0f)
    {
        left.resize(frames, fill);
        right.resize(frames, fill);
    }

    void clear()
    {
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
    }

    float maxAbsPeak() const noexcept
    {
        const std::size_t n = numFrames();
        float peak = 0.0f;
        for (std::size_t i = 0; i < n; ++i)
        {
            const float al = std::abs(left[i]);
            const float ar = std::abs(right[i]);
            if (std::isfinite(al) && al > peak)
                peak = al;
            if (std::isfinite(ar) && ar > peak)
                peak = ar;
        }
        return peak;
    }

    double peakDbfs() const noexcept
    {
        const float p = maxAbsPeak();
        return (p > 1e-9f) ? 20.0 * std::log10(static_cast<double>(p)) : -180.0;
    }

    bool allFinite() const noexcept
    {
        const std::size_t n = numFrames();
        for (std::size_t i = 0; i < n; ++i)
        {
            if (!std::isfinite(left[i]) || !std::isfinite(right[i]))
                return false;
        }
        return true;
    }

    bool isSilent(float threshold = 1e-7f) const noexcept
    {
        return maxAbsPeak() <= threshold;
    }

    double rms() const noexcept
    {
        const std::size_t n = numFrames();
        if (n == 0U)
            return 0.0;
        double sumSq = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double l = left[i];
            const double r = right[i];
            sumSq += l * l + r * r;
        }
        return std::sqrt(sumSq / static_cast<double>(n * 2U));
    }

    // Average stereo correlation in [-1, +1]; returns +1.0 for silence.
    double monoCorrelation() const noexcept
    {
        const std::size_t n = numFrames();
        double sumLR = 0.0;
        double sumL2 = 0.0;
        double sumR2 = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double l = left[i];
            const double r = right[i];
            sumLR += l * r;
            sumL2 += l * l;
            sumR2 += r * r;
        }
        const double denom = std::sqrt(sumL2 * sumR2);
        if (denom <= 1e-18)
            return 1.0;
        return std::clamp(sumLR / denom, -1.0, 1.0);
    }

    double meanDcOffset() const noexcept
    {
        const std::size_t n = numFrames();
        if (n == 0U)
            return 0.0;
        double sumL = 0.0;
        double sumR = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            sumL += left[i];
            sumR += right[i];
        }
        const double meanL = std::abs(sumL / static_cast<double>(n));
        const double meanR = std::abs(sumR / static_cast<double>(n));
        return std::max(meanL, meanR);
    }
};

} // namespace riseit::dsp
