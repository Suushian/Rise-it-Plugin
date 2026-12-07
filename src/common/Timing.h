#pragma once

#include "common/RiseItConfig.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace riseit
{

enum class EndBehavior
{
    Cut,
    Ring
};

inline double clampBpm(double bpm) noexcept
{
    if (!std::isfinite(bpm) || bpm <= 0.0)
        return kDefaultBpm;
    return std::clamp(bpm, kMinBpm, kMaxBpm);
}

// Primary build length in seconds: bars * beatsPerBar * 60 / BPM (03-dsp-spec.md).
inline double durationSeconds(int bars, double bpm, int beatsPerBar = kDefaultBeatsPerBar) noexcept
{
    const int safeBars = std::max(1, bars);
    const int safeBeats = std::max(1, beatsPerBar);
    const double safeBpm = clampBpm(bpm);
    return static_cast<double>(safeBars) * static_cast<double>(safeBeats) * 60.0 / safeBpm;
}

inline std::int64_t buildSampleCount(int bars,
                                     double bpm,
                                     double sampleRate,
                                     int beatsPerBar = kDefaultBeatsPerBar) noexcept
{
    const double safeSr = (std::isfinite(sampleRate) && sampleRate > 0.0) ? sampleRate : kDefaultSampleRate;
    return std::max<std::int64_t>(1, std::llround(durationSeconds(bars, bpm, beatsPerBar) * safeSr));
}

inline std::int64_t totalSampleCount(int bars,
                                     double bpm,
                                     double sampleRate,
                                     EndBehavior endBehavior,
                                     double tailSec,
                                     int beatsPerBar = kDefaultBeatsPerBar) noexcept
{
    const double safeSr = (std::isfinite(sampleRate) && sampleRate > 0.0) ? sampleRate : kDefaultSampleRate;
    const double baseSec = durationSeconds(bars, bpm, beatsPerBar);
    const double clampedTail = (endBehavior == EndBehavior::Ring && std::isfinite(tailSec))
                                   ? std::clamp(tailSec, 0.0, 10.0)
                                   : 0.0;
    return std::max<std::int64_t>(1, std::llround((baseSec + clampedTail) * safeSr));
}

// Stutter slice length in milliseconds for note divisor (4 = 1/4, 16 = 1/16, 64 = 1/64).
inline double stutterSliceMs(double bpm, int noteDivisor) noexcept
{
    const double safeBpm = clampBpm(bpm);
    const int safeDiv = std::max(1, noteDivisor);
    const double quarterMs = 60000.0 / safeBpm;
    return quarterMs * (4.0 / static_cast<double>(safeDiv));
}

// Crossfade capped at <= 25% of slice length (03-dsp-spec.md).
inline double safeCrossfadeMs(double targetMs, double sliceLengthMs) noexcept
{
    if (!std::isfinite(targetMs) || !std::isfinite(sliceLengthMs) || targetMs <= 0.0 || sliceLengthMs <= 0.0)
        return 0.0;
    return std::min(targetMs, sliceLengthMs * 0.25);
}

// Tape speed multiplier from semitone offset: 2^(semitones / 12).
inline double semitonesToSpeedRatio(double semitones) noexcept
{
    return std::pow(2.0, semitones / 12.0);
}

} // namespace riseit
