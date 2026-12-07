#pragma once

#include "common/RiseItConfig.h"
#include "common/Timing.h"
#include "dsp/Curves.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace riseit::dsp
{

enum class RiserMode
{
    Stretch, // Signalsmith Stretch spectral/phase-vocoder (AD-06)
    Tape     // Coupled speed and pitch resampling
};

inline const char* riserModeLabel(RiserMode mode) noexcept
{
    return (mode == RiserMode::Tape) ? "Tape" : "Stretch";
}

// Immutable parameter snapshot handed to RenderEngine per job (02-architecture.md).
struct RenderParams
{
    // Timing & format
    int bars = 4;
    double bpm = kDefaultBpm;
    int beatsPerBar = kDefaultBeatsPerBar;
    double outputSampleRate = kDefaultSampleRate;

    // Source region (-1.0 for regionEndSec means end of source)
    double regionStartSec = 0.0;
    double regionEndSec = -1.0;

    // Mode & end behavior
    RiserMode mode = RiserMode::Stretch;
    EndBehavior endBehavior = EndBehavior::Cut;
    double tailSec = 1.5; // 0.5..4.0 s when endBehavior == Ring

    // Determinism & batch
    std::uint32_t seed = 1;
    int batchCount = 1; // 1, 3, or 5

    // Primary sound macros
    double intensity = 1.0;       // [0..1] scales lane endpoints
    double pitchStartSemitones = 0.0;
    double pitchEndSemitones = 12.0; // [-24..+24]
    double filterAmount = 0.5;    // [0..1] top-level Filter macro depth
    double level = 1.0;           // [0..2.0] linear output gain before Safety

    // Automation curve
    CurveType curve = CurveType::Exponential;
    double curveBend = 0.0; // [-1..+1]

    // Filter lane advanced controls (03-dsp-spec.md)
    bool hpEnabled = true;
    double hpStartHz = 40.0;   // [20..2000]
    double hpEndHz = 600.0;    // [20..2000]

    bool lpEnabled = true;
    double lpStartHz = 1200.0;  // [200..20000]
    double lpEndHz = 19000.0;   // [200..20000]

    double resonance = 0.15; // [0..0.88], gain-compensated, no self-oscillation

    // Amplitude envelope
    double ampStartGain = 0.02; // [0..1]
    double ampEndGain = 1.0;    // [0..1]

    // Loop & safety
    double loopCrossfadeMs = 6.0; // [2..10] ms (auto-capped to <= 25% of region)
    double edgeFadeMs = 3.0;      // [1..5] ms
    double ceilingDbtp = kTargetCeilingDbtp; // -1.0 dBTP downward-only
    bool enableDcRemoval = true;
    bool enableDither = true;

    // Optional label for export naming / presets
    std::string presetName = "Default";

    // Returns a clamped, NaN-free copy safe for DSP consumption.
    RenderParams sanitized() const
    {
        auto clampFinite = [](double v, double lo, double hi, double fallback) -> double
        {
            if (!std::isfinite(v))
                return fallback;
            return std::clamp(v, lo, hi);
        };

        RenderParams p = *this;
        p.bars = std::clamp(p.bars, 1, 16);
        p.bpm = clampBpm(p.bpm);
        p.beatsPerBar = std::clamp(p.beatsPerBar, 1, 16);
        p.outputSampleRate = clampFinite(p.outputSampleRate, 8000.0, 192000.0, kDefaultSampleRate);
        p.regionStartSec = std::max(0.0, std::isfinite(p.regionStartSec) ? p.regionStartSec : 0.0);
        if (!std::isfinite(p.regionEndSec))
            p.regionEndSec = -1.0;
        p.tailSec = clampFinite(p.tailSec, 0.0, 4.0, 1.5);
        p.batchCount = (p.batchCount == 3 || p.batchCount == 5) ? p.batchCount : 1;

        p.intensity = clampFinite(p.intensity, 0.0, 1.0, 1.0);
        p.pitchStartSemitones = clampFinite(p.pitchStartSemitones, -24.0, 24.0, 0.0);
        p.pitchEndSemitones = clampFinite(p.pitchEndSemitones, -24.0, 24.0, 12.0);
        p.filterAmount = clampFinite(p.filterAmount, 0.0, 1.0, 0.5);
        p.level = clampFinite(p.level, 0.0, 2.0, 1.0);
        p.curveBend = clampFinite(p.curveBend, -1.0, 1.0, 0.0);

        const double nyquistSafe = p.outputSampleRate * 0.45;
        p.hpStartHz = clampFinite(p.hpStartHz, 20.0, std::min(2000.0, nyquistSafe), 40.0);
        p.hpEndHz = clampFinite(p.hpEndHz, 20.0, std::min(2000.0, nyquistSafe), 600.0);
        p.lpStartHz = clampFinite(p.lpStartHz, 200.0, std::min(20000.0, nyquistSafe), 1200.0);
        p.lpEndHz = clampFinite(p.lpEndHz, 200.0, std::min(20000.0, nyquistSafe), std::min(19000.0, nyquistSafe));
        p.resonance = clampFinite(p.resonance, 0.0, 0.88, 0.15);

        p.ampStartGain = clampFinite(p.ampStartGain, 0.0, 1.0, 0.02);
        p.ampEndGain = clampFinite(p.ampEndGain, 0.0, 1.0, 1.0);
        p.loopCrossfadeMs = clampFinite(p.loopCrossfadeMs, 0.0, 50.0, 6.0);
        p.edgeFadeMs = clampFinite(p.edgeFadeMs, 0.0, 25.0, 3.0);
        p.ceilingDbtp = clampFinite(p.ceilingDbtp, -24.0, -0.1, kTargetCeilingDbtp);
        return p;
    }

    // Effective pitch endpoint scaled by Intensity around pitchStartSemitones.
    double effectivePitchEndSemitones() const noexcept
    {
        return pitchStartSemitones + (pitchEndSemitones - pitchStartSemitones) * intensity;
    }
};

// Generates deterministic, subtle variation around baseParams for batch index [0..count-1].
// Phase 1 keeps variation minimal and well-bounded; Phase 3 expands with stutter/space/width/noise.
inline RenderParams makeBatchVariation(const RenderParams& base, int variationIndex)
{
    RenderParams v = base.sanitized();
    v.seed = base.seed + static_cast<std::uint32_t>(std::max(0, variationIndex));
    if (variationIndex <= 0)
        return v;

    // Gentle symmetric offsets in curveBend and filterAmount driven deterministically by index/seed.
    const int sign = (variationIndex % 2 == 1) ? 1 : -1;
    const double step = 0.14 * static_cast<double>((variationIndex + 1) / 2);
    v.curveBend = std::clamp(v.curveBend + sign * step, -1.0, 1.0);
    v.filterAmount = std::clamp(v.filterAmount + (-sign) * (step * 0.45), 0.0, 1.0);
    return v;
}

} // namespace riseit::dsp
