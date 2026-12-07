#include "dsp/StutterLane.h"

#include "common/Timing.h"
#include "dsp/Curves.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{
namespace
{

constexpr std::array<int, 5> kDivisors { 4, 8, 16, 32, 64 };

int divisorToIndex(StutterRate rate) noexcept
{
    switch (rate)
    {
        case StutterRate::Quarter:      return 0;
        case StutterRate::Eighth:       return 1;
        case StutterRate::Sixteenth:    return 2;
        case StutterRate::ThirtySecond: return 3;
        case StutterRate::SixtyFourth:  return 4;
        case StutterRate::Off:
        default:                        return -1;
    }
}

// Finds a local transient onset near `targetCenter` within +/- searchRadius so
// Frozen stutter locks onto a real drum hit / syllable instead of a quiet gap.
std::size_t findBestTransientAnchor(const StereoAudioBuffer& buffer,
                                    std::size_t targetCenter,
                                    std::size_t maxSliceLen,
                                    double sampleRate) noexcept
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U)
        return 0U;

    const std::size_t safeMaxStart = (n > maxSliceLen) ? (n - maxSliceLen) : 0U;
    const std::size_t clampedCenter = std::min(targetCenter, safeMaxStart);
    const auto winLen = static_cast<std::size_t>(std::max<double>(16.0, std::round(sampleRate * 0.010)));
    const auto hop = std::max<std::size_t>(8U, winLen / 4U);
    const auto searchRadius = static_cast<std::size_t>(std::min<double>(
        static_cast<double>(n) * 0.25,
        std::round(sampleRate * 0.50)));

    const std::size_t lo = (clampedCenter > searchRadius) ? (clampedCenter - searchRadius) : 0U;
    const std::size_t hi = std::min(safeMaxStart, clampedCenter + searchRadius);
    if (hi <= lo + winLen)
        return clampedCenter;

    double bestEnergy = -1.0;
    std::size_t bestPos = clampedCenter;

    for (std::size_t pos = lo; pos + winLen <= std::min(n, hi + winLen); pos += hop)
    {
        double e = 0.0;
        for (std::size_t k = 0; k < winLen; ++k)
        {
            const double l = buffer.left[pos + k];
            const double r = buffer.right[pos + k];
            e += l * l + r * r;
        }
        if (e > bestEnergy)
        {
            bestEnergy = e;
            bestPos = pos;
        }
    }

    // Back up slightly (~3 ms) to preserve the leading transient edge if energy drops smoothly.
    const auto preSnap = static_cast<std::size_t>(std::round(sampleRate * 0.003));
    return (bestPos > preSnap) ? (bestPos - preSnap) : 0U;
}

inline void readWrappedSample(const StereoAudioBuffer& src,
                              std::size_t idx,
                              double& outL,
                              double& outR) noexcept
{
    const std::size_t n = src.numFrames();
    if (n == 0U)
    {
        outL = 0.0;
        outR = 0.0;
        return;
    }
    const std::size_t wrapped = (idx < n) ? idx : (idx % n);
    outL = static_cast<double>(src.left[wrapped]);
    outR = static_cast<double>(src.right[wrapped]);
}

} // namespace

std::vector<StutterSlice> buildStutterSchedule(std::size_t buildFrames,
                                               double sampleRate,
                                               const RenderParams& rawParams)
{
    std::vector<StutterSlice> slices;
    if (buildFrames == 0U || sampleRate <= 0.0)
        return slices;

    const RenderParams params = rawParams.sanitized();
    const double eff = std::clamp(params.stutterAmount * params.intensity, 0.0, 1.0);
    const int capIdx = divisorToIndex(params.stutterMaxRate);
    if (eff <= 0.01 || capIdx < 0)
        return slices;

    // Determine peak quantized division from effective stutter amount, capped by stutterMaxRate.
    int desiredPeakIdx = 0;
    if (eff > 0.80)      desiredPeakIdx = 4; // 1/64
    else if (eff > 0.60) desiredPeakIdx = 3; // 1/32
    else if (eff > 0.40) desiredPeakIdx = 2; // 1/16
    else if (eff > 0.20) desiredPeakIdx = 1; // 1/8
    else                 desiredPeakIdx = 0; // 1/4

    const int peakIdx = std::min(desiredPeakIdx, capIdx);

    const int totalBeatsInt = std::max(1, params.bars * params.beatsPerBar);
    const double totalBeats = static_cast<double>(totalBeatsInt);
    const double samplesPerBeat = static_cast<double>(buildFrames) / totalBeats;

    // Build stepped acceleration stages backward from the drop (beat = totalBeats)
    // using exact integer-beat or half-beat blocks so every stage contains an exact
    // integer number of slices and ends precisely on the bar line.
    struct Stage
    {
        double startBeat = 0.0;
        double endBeat = 0.0;
        int divisor = 0; // 0 = pass-through
    };

    std::vector<Stage> revStages;
    double cursorBeat = totalBeats;

    // Total fraction of the build covered by active stutter scales smoothly with eff:
    // low stutter enters near the end (e.g. last 25-50%); high stutter rolls across the whole build.
    const double activeBeatBudget = std::clamp(
        std::round(totalBeats * (0.35 + 0.65 * eff)),
        1.0,
        totalBeats);
    const double minActiveBeat = std::max(0.0, totalBeats - activeBeatBudget);

    // Choose stage durations as doubling blocks moving backward from the drop:
    // e.g. for 16 beats up to 1/64: 2b(1/64), 2b(1/32), 4b(1/16), 4b(1/8), 4b(1/4).
    const int numStages = peakIdx + 1;
    // Smallest tail block at the drop in quarter-note beats (aligned to exact slice grid).
    double tailBlockBeats = 1.0;
    if (totalBeats >= 32.0)      tailBlockBeats = 4.0;
    else if (totalBeats >= 16.0) tailBlockBeats = 2.0;
    else if (totalBeats >= 8.0)  tailBlockBeats = 1.0;
    else if (totalBeats >= 4.0)  tailBlockBeats = (peakIdx >= 2) ? 0.5 : 1.0;
    else                         tailBlockBeats = 0.5;

    for (int s = peakIdx; s >= 0 && cursorBeat > minActiveBeat + 1e-9; --s)
    {
        const int div = kDivisors[static_cast<std::size_t>(s)];
        const double sliceBeats = 4.0 / static_cast<double>(div);
        double remaining = cursorBeat - minActiveBeat;

        double stageBeats = remaining;
        if (s > 0)
        {
            const int distFromPeak = peakIdx - s;
            const double weight = (distFromPeak == 0)
                                      ? tailBlockBeats
                                      : tailBlockBeats * static_cast<double>(1 << std::min(distFromPeak - 1, 4));
            // Ensure earlier stages still get room on short 1-bar builds.
            const double maxAllowed = (numStages > 1)
                                          ? std::max(sliceBeats, remaining - sliceBeats * static_cast<double>(s))
                                          : remaining;
            stageBeats = std::min({ weight, remaining, maxAllowed });
            // Snap stage duration to an exact integer multiple of sliceBeats (at least 1 slice).
            const double count = std::max(1.0, std::floor(stageBeats / sliceBeats + 1e-9));
            stageBeats = std::min(remaining, count * sliceBeats);
        }
        else
        {
            const double count = std::max(1.0, std::floor(remaining / sliceBeats + 1e-9));
            stageBeats = count * sliceBeats;
        }

        const double startBeat = std::max(0.0, cursorBeat - stageBeats);
        if (cursorBeat - startBeat >= sliceBeats * 0.5)
        {
            revStages.push_back({ startBeat, cursorBeat, div });
            cursorBeat = startBeat;
        }
    }

    if (cursorBeat > 1e-9)
        revStages.push_back({ 0.0, cursorBeat, 0 });

    std::reverse(revStages.begin(), revStages.end());

    const auto frozenAnchorRaw = static_cast<std::size_t>(
        std::clamp<std::int64_t>(
            static_cast<std::int64_t>(std::llround(params.stutterFrozenPos * static_cast<double>(buildFrames))),
            0,
            static_cast<std::int64_t>(buildFrames - 1U)));

    for (const auto& st : revStages)
    {
        if (st.divisor == 0)
        {
            const auto f0 = static_cast<std::size_t>(std::llround(st.startBeat * samplesPerBeat));
            const auto f1 = std::min(buildFrames,
                                     static_cast<std::size_t>(std::llround(st.endBeat * samplesPerBeat)));
            if (f1 > f0)
                slices.push_back({ f0, f1, 0, 0U, f0 });
            continue;
        }

        const double sliceBeats = 4.0 / static_cast<double>(st.divisor);
        const int sliceCount = std::max(
            1, static_cast<int>(std::llround((st.endBeat - st.startBeat) / sliceBeats)));
        // In Moving mode, hold each captured slice for a short musical group (2..8 repeats)
        // so the stutter retriggers unmistakably while still tracking the rising pitch sweep.
        const int repeatGroup = (st.divisor >= 64) ? 8
                              : (st.divisor >= 32) ? 6
                              : (st.divisor >= 16) ? 4
                              : (st.divisor >= 8)  ? 2
                                                   : 2;

        for (int j = 0; j < sliceCount; ++j)
        {
            const double b0 = st.startBeat + static_cast<double>(j) * sliceBeats;
            const double b1 = (j + 1 == sliceCount)
                                  ? st.endBeat
                                  : (st.startBeat + static_cast<double>(j + 1) * sliceBeats);
            const auto f0 = slices.empty()
                                ? static_cast<std::size_t>(std::llround(b0 * samplesPerBeat))
                                : slices.back().endFrame;
            const auto f1 = std::min(buildFrames,
                                     static_cast<std::size_t>(std::llround(b1 * samplesPerBeat)));
            if (f1 <= f0)
                continue;

            const std::size_t len = f1 - f0;
            const double sliceMs = static_cast<double>(len) * 1000.0 / sampleRate;
            const double xfadeMs = safeCrossfadeMs(params.stutterCrossfadeMs, sliceMs);
            const auto maxXfade = len / 4U; // Strict <= 25% cap per 03-dsp-spec.md
            const auto xfadeFrames = std::min(
                maxXfade,
                static_cast<std::size_t>(std::max<std::int64_t>(
                    (maxXfade > 0U ? 1 : 0),
                    std::llround(xfadeMs * 0.001 * sampleRate))));

            std::size_t anchor = frozenAnchorRaw;
            if (params.stutterSource == StutterSource::Moving)
            {
                const int groupStartIdx = (j / repeatGroup) * repeatGroup;
                const double groupBeat = st.startBeat + static_cast<double>(groupStartIdx) * sliceBeats;
                anchor = std::min(buildFrames - 1U,
                                  static_cast<std::size_t>(std::llround(groupBeat * samplesPerBeat)));
            }

            slices.push_back({ f0, f1, st.divisor, xfadeFrames, anchor });
        }
    }

    // Guarantee exact bar-line termination at buildFrames.
    if (!slices.empty())
        slices.back().endFrame = buildFrames;

    return slices;
}

bool applyStutterLane(StereoAudioBuffer& buffer,
                      const RenderParams& rawParams,
                      const std::atomic<bool>* cancelFlag)
{
    const std::size_t n = buffer.numFrames();
    if (n == 0U || buffer.sampleRate <= 0.0)
        return true;

    const RenderParams params = rawParams.sanitized();
    const double eff = std::clamp(params.stutterAmount * params.intensity, 0.0, 1.0);
    if (eff <= 0.01 || params.stutterMaxRate == StutterRate::Off)
        return true;

    if (buffer.isSilent())
        return true;

    auto schedule = buildStutterSchedule(n, buffer.sampleRate, params);
    if (schedule.empty())
        return true;

    // Compute overall reference RMS so Moving stutter avoids locking onto dead silence
    // between sparse drum hits on fast divisions (1/16, 1/32, 1/64).
    const double globalRms = buffer.rms();

    // For Frozen mode, snap the single capture anchor to the strongest nearby transient.
    if (params.stutterSource == StutterSource::Frozen)
    {
        std::size_t longestStutter = 0U;
        for (const auto& sl : schedule)
        {
            if (sl.divisor > 0)
                longestStutter = std::max(longestStutter, sl.endFrame - sl.startFrame);
        }
        const auto target = static_cast<std::size_t>(
            std::llround(params.stutterFrozenPos * static_cast<double>(n)));
        const std::size_t snapped = findBestTransientAnchor(
            buffer, target, std::max<std::size_t>(longestStutter, 256U), buffer.sampleRate);
        for (auto& sl : schedule)
        {
            if (sl.divisor > 0)
                sl.sourceAnchor = snapped;
        }
    }
    else if (globalRms > 1e-6)
    {
        // Smart Moving transient guard: for fast repeat groups (>= 1/16), if the raw
        // grid anchor falls inside a quiet gap between percussive hits, nudge the anchor
        // to the strongest transient in the nearby beat window so drum rolls keep driving.
        std::size_t lastRawAnchor = static_cast<std::size_t>(-1);
        std::size_t lastResolvedAnchor = 0U;
        for (auto& sl : schedule)
        {
            if (sl.divisor < 16)
                continue;
            if (sl.sourceAnchor == lastRawAnchor)
            {
                sl.sourceAnchor = lastResolvedAnchor;
                continue;
            }
            lastRawAnchor = sl.sourceAnchor;
            const std::size_t len = std::max<std::size_t>(1U, sl.endFrame - sl.startFrame);
            double sliceSq = 0.0;
            for (std::size_t k = 0; k < len; ++k)
            {
                double rl = 0.0, rr = 0.0;
                readWrappedSample(buffer, sl.sourceAnchor + k, rl, rr);
                sliceSq += rl * rl + rr * rr;
            }
            const double sliceRms = std::sqrt(sliceSq / static_cast<double>(len * 2U));
            if (sliceRms < globalRms * 0.48)
            {
                lastResolvedAnchor = findBestTransientAnchor(
                    buffer, sl.sourceAnchor, len, buffer.sampleRate);
                sl.sourceAnchor = lastResolvedAnchor;
            }
            else
            {
                lastResolvedAnchor = sl.sourceAnchor;
            }
        }
    }

    const StereoAudioBuffer src = buffer;
    StereoAudioBuffer out(n, buffer.sampleRate);

    // Smooth rhythmic wet blend & subtle per-slice pluck shape so even sustained pads
    // acquire crisp, musical, click-free rhythmic acceleration.
    const double wetMix = std::clamp(eff / 0.12, 0.0, 1.0);
    const double gateDepth = 0.25 + 0.50 * eff; // gentle decay tail within each slice
    const double pi = std::numbers::pi_v<double>;
    const double invTotal = (n > 1U) ? (1.0 / static_cast<double>(n - 1U)) : 1.0;

    std::size_t prevSrcEndPos = 0U;
    bool hadPrevSlice = false;

    for (std::size_t sIdx = 0; sIdx < schedule.size(); ++sIdx)
    {
        if ((sIdx & 31U) == 0U && cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed))
            return false;

        const auto& sl = schedule[sIdx];
        const std::size_t len = sl.endFrame - sl.startFrame;
        if (len == 0U)
            continue;

        if (sl.divisor == 0)
        {
            for (std::size_t k = 0; k < len; ++k)
            {
                const std::size_t dst = sl.startFrame + k;
                out.left[dst] = src.left[dst];
                out.right[dst] = src.right[dst];
            }
            prevSrcEndPos = sl.endFrame;
            hadPrevSlice = true;
            continue;
        }

        const std::size_t xfade = sl.crossfadeFrames;
        const double invLen = (len > 1U) ? (1.0 / static_cast<double>(len - 1U)) : 1.0;

        for (std::size_t k = 0; k < len; ++k)
        {
            const std::size_t dst = sl.startFrame + k;
            const double u = static_cast<double>(k) * invLen;

            double curL = 0.0;
            double curR = 0.0;
            readWrappedSample(src, sl.sourceAnchor + k, curL, curR);

            // Subtle rhythmic articulation inside each slice, slightly tighter at higher divisions.
            const double envDrop = (sl.divisor >= 32) ? (gateDepth * 0.72) : gateDepth;
            double sliceEnv = 1.0 - envDrop * (u * u);

            // Smooth raised-cosine release on the final xfade samples to prevent seam spikes.
            if (xfade > 0U && k >= len - xfade)
            {
                const double relU = static_cast<double>(k - (len - xfade)) / static_cast<double>(xfade);
                const double relW = 0.5 * (1.0 + std::cos(pi * relU));
                sliceEnv *= (0.15 + 0.85 * relW);
            }

            double wetL = curL * sliceEnv;
            double wetR = curR * sliceEnv;

            // Safe boundary crossfade from the previous slice's continuation (<= 25% of slice).
            if (xfade > 0U && k < xfade)
            {
                const double a = static_cast<double>(k) / static_cast<double>(xfade);
                const double fadeIn = 0.5 * (1.0 - std::cos(pi * a));
                const double fadeOut = 1.0 - fadeIn;
                if (hadPrevSlice)
                {
                    double pL = 0.0;
                    double pR = 0.0;
                    readWrappedSample(src, prevSrcEndPos + k, pL, pR);
                    // Attenuate outgoing continuation softly to match release floor.
                    const double outScale = 0.15 * fadeOut;
                    wetL = wetL * fadeIn + pL * outScale;
                    wetR = wetR * fadeIn + pR * outScale;
                }
                else
                {
                    wetL *= fadeIn;
                    wetR *= fadeIn;
                }
            }

            // Gentle build acceleration mix so initial stutter entry is silky.
            const double tNorm = static_cast<double>(dst) * invTotal;
            const double stageWet = wetMix * (0.72 + 0.28 * evaluateCurve(tNorm, params.curve, params.curveBend));
            out.left[dst] = static_cast<float>(src.left[dst] * (1.0 - stageWet) + wetL * stageWet);
            out.right[dst] = static_cast<float>(src.right[dst] * (1.0 - stageWet) + wetR * stageWet);
        }

        prevSrcEndPos = sl.sourceAnchor + len;
        hadPrevSlice = true;
    }

    buffer = std::move(out);
    return true;
}

} // namespace riseit::dsp
