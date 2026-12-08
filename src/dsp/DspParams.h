#pragma once

#include "common/DeterministicRng.h"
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

enum class StutterSource
{
    Moving, // Capture slice from advancing grid groups (default, 03-dsp-spec.md)
    Frozen  // Repeat a single transient-aligned slice across the build
};

enum class StutterRate : int
{
    Off = 0,
    Quarter = 4,
    Eighth = 8,
    Sixteenth = 16,
    ThirtySecond = 32,
    SixtyFourth = 64
};

enum class NoiseType
{
    White,
    Pink
};

enum class DelayDivision
{
    DottedEighth, // 3/16 of a bar (0.75 beats)
    Quarter,      // 1/4 of a bar (1.0 beat)
    Eighth        // 1/8 of a bar (0.5 beats)
};

inline const char* riserModeLabel(RiserMode mode) noexcept
{
    return (mode == RiserMode::Tape) ? "Tape" : "Stretch";
}

inline StutterRate sanitizeStutterRate(int raw) noexcept
{
    switch (raw)
    {
        case 0:  return StutterRate::Off;
        case 4:  return StutterRate::Quarter;
        case 8:  return StutterRate::Eighth;
        case 16: return StutterRate::Sixteenth;
        case 32: return StutterRate::ThirtySecond;
        case 64: return StutterRate::SixtyFourth;
        default: break;
    }
    if (raw <= 0)  return StutterRate::Off;
    if (raw <= 6)  return StutterRate::Quarter;
    if (raw <= 12) return StutterRate::Eighth;
    if (raw <= 24) return StutterRate::Sixteenth;
    if (raw <= 48) return StutterRate::ThirtySecond;
    return StutterRate::SixtyFourth;
}

inline const char* stutterRateLabel(StutterRate rate) noexcept
{
    switch (rate)
    {
        case StutterRate::Off:          return "Off";
        case StutterRate::Quarter:      return "1/4";
        case StutterRate::Eighth:       return "1/8";
        case StutterRate::Sixteenth:    return "1/16";
        case StutterRate::ThirtySecond: return "1/32";
        case StutterRate::SixtyFourth:  return "1/64";
    }
    return "1/64";
}

inline const char* delayDivisionLabel(DelayDivision div) noexcept
{
    switch (div)
    {
        case DelayDivision::DottedEighth: return "1/8d";
        case DelayDivision::Quarter:      return "1/4";
        case DelayDivision::Eighth:       return "1/8";
    }
    return "1/8d";
}

// Immutable parameter snapshot handed to RenderEngine per job (02-architecture.md).
// Phase 3 fields default to neutral bypass values so Phase 1/2 unit tests and
// schemaVersion=1 saved states remain 100% backward compatible.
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

    // Primary sound macros (7 top-level controls per 04-ux-spec.md)
    double intensity = 1.0;          // [0..1] scales lane endpoints
    double pitchStartSemitones = 0.0;
    double pitchEndSemitones = 0.0;  // [-24..+24] 0 = pure in-key reverse-reverb pull
    double stutterAmount = 0.0;      // [0..1] 0 = bypass
    double filterAmount = 0.5;       // [0..1] top-level Filter macro depth
    double spaceAmount = 0.0;        // [0..1] 0 = bypass (reverb + delay send/wet)
    double widthAmount = 0.0;        // [0..1] 0 = neutral stereo
    double level = 1.0;              // [0..2.0] linear output gain before Safety

    // Automation curve
    CurveType curve = CurveType::Exponential;
    double curveBend = 0.0; // [-1..+1]

    // Reverse-Reverb Base (core foundation of every riser in v1.1+):
    // Auto-slices the initial sliceSec of the sample (optionally skipping leading silence),
    // applies dense 100%-wet modulated FDN reverb (+ optional octave shimmer), and reverses it
    // aligned directly to the drop climax.
    double sliceSec = 0.75;           // [0.20..2.00] seconds captured from sample onset
    bool skipLeadingSilence = true;   // auto-skip leading silence before slicing
    double revTone = 0.62;            // [0..1] pre-reverse reverb brightness / damping
    double revShimmer = 0.0;          // [0..1] octave-up shimmer fed into reverb tank
    double revDensity = 0.62;         // [0.20..1.0] tail sustain fullness across bars

    // Stutter advanced controls (FR-14, 03-dsp-spec.md)
    StutterRate stutterMaxRate = StutterRate::SixtyFourth;
    StutterSource stutterSource = StutterSource::Moving;
    double stutterFrozenPos = 0.25;  // [0..0.9] normalized anchor for Frozen mode
    double stutterCrossfadeMs = 3.0; // [1..5] ms, strictly capped <= 25% of slice length

    // Filter lane advanced controls (FR-15, 03-dsp-spec.md)
    bool hpEnabled = true;
    double hpStartHz = 40.0;   // [20..2000]
    double hpEndHz = 600.0;    // [20..2000]

    bool lpEnabled = true;
    double lpStartHz = 1200.0;  // [200..20000]
    double lpEndHz = 19000.0;   // [200..20000]

    double resonance = 0.15; // [0..0.88], gain-compensated, no self-oscillation

    // Noise layer controls (FR-19, 03-dsp-spec.md)
    bool noiseEnabled = false;
    NoiseType noiseType = NoiseType::White;
    double noiseAmount = 0.25; // [0..1] subtle filtered wash injected post-source-filter

    // Space (Reverb + tempo-synced Delay) advanced controls (FR-16, AD-10)
    double spaceMixBalance = 0.45; // [0..1] 0 = Reverb only, 0.5 = balanced, 1 = Delay only
    double reverbDecay = 0.65;     // [0.1..1.0] maps to RT60 ~1.2..5.5 s
    DelayDivision delayDivision = DelayDivision::DottedEighth;
    double delayFeedback = 0.42;   // [0..0.78] strictly bounded below unity

    // Width (M/S + Low-End Mono Safety) advanced controls (FR-17, 03-dsp-spec.md)
    double widthStart = 0.35;      // [0..1.5] side gain at t=0 when widthAmount=1
    double widthEnd = 1.75;        // [0..2.0] side gain at t=1 when widthAmount=1
    bool lowEndMonoSafety = true;  // 24 dB/oct Butterworth HPF on Side channel
    double lowEndMonoHz = 120.0;   // [40..300] Hz (default 120 Hz)

    // Amplitude envelope
    double ampStartGain = 0.02; // [0..1]
    double ampEndGain = 1.0;    // [0..1]

    // Loop & safety
    double loopCrossfadeMs = 6.0; // [2..10] ms (auto-capped to <= 25% of region)
    double edgeFadeMs = 3.0;      // [1..5] ms
    double ceilingDbtp = kTargetCeilingDbtp; // -1.0 dBTP downward-only
    bool enableDcRemoval = true;
    bool enableDither = true;

    // Optional label for preset tracking / metadata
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
        p.pitchEndSemitones = clampFinite(p.pitchEndSemitones, -24.0, 24.0, 0.0);
        p.stutterAmount = clampFinite(p.stutterAmount, 0.0, 1.0, 0.0);
        p.filterAmount = clampFinite(p.filterAmount, 0.0, 1.0, 0.5);
        p.spaceAmount = clampFinite(p.spaceAmount, 0.0, 1.0, 0.0);
        p.widthAmount = clampFinite(p.widthAmount, 0.0, 1.0, 0.0);
        p.level = clampFinite(p.level, 0.0, 2.0, 1.0);
        p.curveBend = clampFinite(p.curveBend, -1.0, 1.0, 0.0);

        p.sliceSec = clampFinite(p.sliceSec, 0.20, 2.00, 0.75);
        p.revTone = clampFinite(p.revTone, 0.0, 1.0, 0.62);
        p.revShimmer = clampFinite(p.revShimmer, 0.0, 1.0, 0.0);
        p.revDensity = clampFinite(p.revDensity, 0.20, 1.0, 0.62);

        p.stutterMaxRate = sanitizeStutterRate(static_cast<int>(p.stutterMaxRate));
        p.stutterFrozenPos = clampFinite(p.stutterFrozenPos, 0.0, 0.9, 0.25);
        p.stutterCrossfadeMs = clampFinite(p.stutterCrossfadeMs, 0.5, 10.0, 3.0);

        const double nyquistSafe = p.outputSampleRate * 0.45;
        p.hpStartHz = clampFinite(p.hpStartHz, 20.0, std::min(2000.0, nyquistSafe), 40.0);
        p.hpEndHz = clampFinite(p.hpEndHz, 20.0, std::min(2000.0, nyquistSafe), 600.0);
        p.lpStartHz = clampFinite(p.lpStartHz, 200.0, std::min(20000.0, nyquistSafe), 1200.0);
        p.lpEndHz = clampFinite(p.lpEndHz, 200.0, std::min(20000.0, nyquistSafe), std::min(19000.0, nyquistSafe));
        p.resonance = clampFinite(p.resonance, 0.0, 0.88, 0.15);

        p.noiseAmount = clampFinite(p.noiseAmount, 0.0, 1.0, 0.25);

        p.spaceMixBalance = clampFinite(p.spaceMixBalance, 0.0, 1.0, 0.45);
        p.reverbDecay = clampFinite(p.reverbDecay, 0.1, 1.0, 0.65);
        p.delayFeedback = clampFinite(p.delayFeedback, 0.0, 0.78, 0.42);

        p.widthStart = clampFinite(p.widthStart, 0.0, 1.5, 0.35);
        p.widthEnd = clampFinite(p.widthEnd, 0.0, 2.0, 1.75);
        p.lowEndMonoHz = clampFinite(p.lowEndMonoHz, 40.0, std::min(300.0, nyquistSafe), 120.0);

        p.ampStartGain = clampFinite(p.ampStartGain, 0.0, 1.0, 0.02);
        p.ampEndGain = clampFinite(p.ampEndGain, 0.0, 1.0, 1.0);
        p.loopCrossfadeMs = clampFinite(p.loopCrossfadeMs, 0.0, 50.0, 6.0);
        p.edgeFadeMs = clampFinite(p.edgeFadeMs, 0.0, 25.0, 3.0);
        p.ceilingDbtp = clampFinite(p.ceilingDbtp, -24.0, -0.1, kTargetCeilingDbtp);
        if (p.presetName.empty())
            p.presetName = "Default";
        return p;
    }

    // Effective pitch endpoint scaled by Intensity around pitchStartSemitones.
    double effectivePitchEndSemitones() const noexcept
    {
        return pitchStartSemitones + (pitchEndSemitones - pitchStartSemitones) * intensity;
    }
};

// Generates platform-independent deterministic musical variations around baseParams
// for batch index [0..count-1] using SplitMix64 (AD-15, AD-17, FR-22).
inline RenderParams makeBatchVariation(const RenderParams& base, int variationIndex)
{
    RenderParams v = base.sanitized();
    const int safeIdx = std::max(0, variationIndex);
    v.seed = base.seed + static_cast<std::uint32_t>(safeIdx);
    if (safeIdx == 0)
        return v;

    const std::uint64_t rngSeed = (static_cast<std::uint64_t>(base.seed) << 32U)
                                  ^ (static_cast<std::uint64_t>(safeIdx) * static_cast<std::uint64_t>(0x9e3779b97f4a7c15ULL))
                                  ^ static_cast<std::uint64_t>(0xBA7C4D351A9F0E23ULL);
    SplitMix64 rng(rngSeed);

    const double sign = (safeIdx % 2 == 1) ? 1.0 : -1.0;
    const double tier = (safeIdx <= 2) ? 1.0 : 1.45;

    // 1. Curve bend & optional curve shape tweak for higher-index variations
    const double bendJitter = sign * (0.14 * tier + 0.08 * rng.nextDouble01());
    v.curveBend = std::clamp(v.curveBend + bendJitter, -1.0, 1.0);
    if (safeIdx == 3)
    {
        v.curve = (v.curve == CurveType::Exponential) ? CurveType::SCurve : CurveType::Exponential;
    }
    else if (safeIdx == 4)
    {
        v.curve = (v.curve == CurveType::Linear) ? CurveType::Exponential : CurveType::SCurve;
    }

    // 2. Filter sweep depth & subtle resonance movement
    const double filterDelta = (-sign) * (0.07 * tier + 0.06 * rng.nextDouble01());
    v.filterAmount = std::clamp(v.filterAmount + filterDelta, 0.0, 1.0);
    if (v.filterAmount > 0.05)
        v.resonance = std::clamp(v.resonance + 0.07 * rng.nextDoubleSigned(), 0.0, 0.85);

    // 3. Stutter density variation (only when stutter is active in the base preset)
    if (v.stutterAmount > 0.02 && v.stutterMaxRate != StutterRate::Off)
    {
        v.stutterAmount = std::clamp(v.stutterAmount + 0.14 * tier * rng.nextDoubleSigned(), 0.08, 1.0);
        if (v.stutterSource == StutterSource::Frozen)
            v.stutterFrozenPos = std::clamp(v.stutterFrozenPos + 0.12 * rng.nextDoubleSigned(), 0.05, 0.80);
    }

    // 4. Space wet & Reverb/Delay balance variation (respects Space == 0 bypass)
    if (v.spaceAmount > 0.02)
    {
        v.spaceAmount = std::clamp(v.spaceAmount + 0.12 * tier * rng.nextDoubleSigned(), 0.05, 1.0);
        v.spaceMixBalance = std::clamp(v.spaceMixBalance + 0.16 * rng.nextDoubleSigned(), 0.05, 0.95);
    }

    // 5. Width excursion variation (respects Width == 0 neutral bypass)
    if (v.widthAmount > 0.02)
    {
        v.widthAmount = std::clamp(v.widthAmount + 0.14 * rng.nextDoubleSigned(), 0.05, 1.0);
    }

    // 6. Noise level variation (respects Noise Off switch)
    if (v.noiseEnabled)
    {
        v.noiseAmount = std::clamp(v.noiseAmount + 0.09 * rng.nextDoubleSigned(), 0.05, 0.90);
    }

    // 7. Subtle organic Reverse-Reverb Base variation (keeps key & musical identity intact)
    v.sliceSec = std::clamp(v.sliceSec + 0.09 * tier * rng.nextDoubleSigned(), 0.20, 2.00);
    v.revTone = std::clamp(v.revTone + 0.09 * tier * rng.nextDoubleSigned(), 0.05, 0.98);
    v.revDensity = std::clamp(v.revDensity + 0.08 * tier * rng.nextDoubleSigned(), 0.20, 0.98);
    if (v.revShimmer > 0.02)
        v.revShimmer = std::clamp(v.revShimmer + 0.09 * rng.nextDoubleSigned(), 0.02, 0.95);

    return v.sanitized();
}

} // namespace riseit::dsp
