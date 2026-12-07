#pragma once

#include <algorithm>
#include <cmath>

namespace riseit::dsp
{

enum class CurveType
{
    Linear,
    Exponential,
    SCurve
};

// Maps normalized time t in [0, 1] through a deterministic, monotonic curve in [0, 1].
// Optional bend in [-1, +1] adjusts concavity smoothly without breaking endpoints.
inline double evaluateCurve(double t, CurveType type, double bend = 0.0) noexcept
{
    if (!std::isfinite(t))
        return 0.0;
    const double u = std::clamp(t, 0.0, 1.0);
    if (u <= 0.0)
        return 0.0;
    if (u >= 1.0)
        return 1.0;

    const double safeBend = std::isfinite(bend) ? std::clamp(bend, -1.0, 1.0) : 0.0;
    double shaped = u;

    switch (type)
    {
        case CurveType::Linear:
            shaped = u;
            break;

        case CurveType::Exponential:
            // Classic riser ramp: slow start, strong acceleration near the drop.
            shaped = std::pow(u, 2.2);
            break;

        case CurveType::SCurve:
            // Quintic smoothstep: zero slope at both ends, energetic center sweep.
            shaped = u * u * u * (u * (u * 6.0 - 15.0) + 10.0);
            break;
    }

    if (std::abs(safeBend) > 1e-6)
    {
        // Positive bend delays rise toward the drop; negative bend pushes rise earlier.
        const double exponent = std::pow(2.5, safeBend);
        shaped = std::pow(std::clamp(shaped, 0.0, 1.0), exponent);
    }

    return std::clamp(shaped, 0.0, 1.0);
}

inline double evaluateLane(double t,
                           double startValue,
                           double endValue,
                           CurveType type,
                           double bend = 0.0) noexcept
{
    const double s = evaluateCurve(t, type, bend);
    return startValue + (endValue - startValue) * s;
}

// Perceptually smooth logarithmic interpolation (used for filter cutoff sweeps in Hz).
inline double evaluateLogLane(double t,
                              double startHz,
                              double endHz,
                              CurveType type,
                              double bend = 0.0) noexcept
{
    const double lo = std::max(1.0, startHz);
    const double hi = std::max(1.0, endHz);
    const double s = evaluateCurve(t, type, bend);
    return lo * std::pow(hi / lo, s);
}

} // namespace riseit::dsp
