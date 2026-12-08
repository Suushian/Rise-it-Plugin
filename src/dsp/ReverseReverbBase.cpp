#include "dsp/ReverseReverbBase.h"

#include "common/DeterministicRng.h"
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

inline bool isCanceled(const std::atomic<bool>* flag) noexcept
{
    return flag != nullptr && flag->load(std::memory_order_relaxed);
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
    std::size_t c = std::max<std::size_t>(3U, x | 1U);
    while (!isPrime(c))
        c += 2U;
    return c;
}

// Smooth Schroeder allpass diffuser for silky, non-metallic transient smearing.
struct AllpassStage
{
    std::vector<double> buf;
    std::size_t idx = 0;
    double coeff = 0.65;

    void init(std::size_t length, double g)
    {
        buf.assign(std::max<std::size_t>(4U, length), 0.0);
        idx = 0;
        coeff = std::clamp(g, -0.78, 0.78);
    }

    inline double process(double x) noexcept
    {
        const double delayed = buf[idx];
        const double v = x + coeff * delayed;
        buf[idx] = v;
        if (++idx >= buf.size())
            idx = 0;
        return delayed - coeff * v;
    }
};

// Modulated fractional delay line (linear interpolation) that dissolves metallic comb modes.
struct ModDelayLine
{
    std::vector<double> buf;
    std::size_t writeIdx = 0;
    double baseDelay = 1000.0;
    double modDepth = 16.0;
    double lfoPhase = 0.0;
    double lfoInc = 0.0;

    void init(std::size_t baseLen, double depthSamples, double rateHz, double initialPhaseRad, double sr)
    {
        const auto safeDepth = std::max(0.0, std::min(depthSamples, static_cast<double>(baseLen) * 0.25));
        const auto pad = static_cast<std::size_t>(std::ceil(safeDepth)) + 8U;
        buf.assign(baseLen + pad, 0.0);
        writeIdx = 0;
        baseDelay = static_cast<double>(baseLen);
        modDepth = safeDepth;
        lfoPhase = initialPhaseRad;
        lfoInc = (sr > 0.0) ? (2.0 * std::numbers::pi_v<double> * rateHz / sr) : 0.0;
    }

    inline double read() noexcept
    {
        const double n = static_cast<double>(buf.size());
        const double d = baseDelay + modDepth * std::sin(lfoPhase);
        lfoPhase += lfoInc;
        if (lfoPhase >= 2.0 * std::numbers::pi_v<double>)
            lfoPhase -= 2.0 * std::numbers::pi_v<double>;

        double rPos = static_cast<double>(writeIdx) - d;
        while (rPos < 0.0)
            rPos += n;

        const auto i0 = static_cast<std::size_t>(rPos) % buf.size();
        const auto i1 = (i0 + 1U < buf.size()) ? (i0 + 1U) : 0U;
        const double frac = rPos - std::floor(rPos);
        return buf[i0] + (buf[i1] - buf[i0]) * frac;
    }

    inline void writeAndAdvance(double x) noexcept
    {
        buf[writeIdx] = x;
        if (++writeIdx >= buf.size())
            writeIdx = 0;
    }
};

// Lightweight deterministic dual-head octave-up (+12 st) granular shifter for Valhalla-style shimmer.
// Uses two 180-degree offset heads advancing at 2x speed with sin(pi*phase) constant-energy window
// plus a silky 1-pole smoothing LPF so upper harmonics stay airy and glassy without graininess.
struct OctaveShimmer
{
    std::vector<double> ring;
    std::size_t writeIdx = 0;
    double grainLen = 2800.0;
    double phaseA = 0.0;
    double lpState = 0.0;
    double lpCoeff = 0.5;

    void init(double sr, double grainMs, double startPhase)
    {
        const auto len = std::max<std::size_t>(256U, static_cast<std::size_t>(std::llround(grainMs * 0.001 * sr)));
        ring.assign(len * 2U + 16U, 0.0);
        writeIdx = 0;
        grainLen = static_cast<double>(len);
        phaseA = startPhase - std::floor(startPhase);
        lpState = 0.0;
        const double fc = std::min(7200.0, sr * 0.35);
        lpCoeff = 1.0 - std::exp(-2.0 * std::numbers::pi_v<double> * fc / std::max(8000.0, sr));
    }

    inline double readTap(double phase) const noexcept
    {
        // Delay shrinks from grainLen down to 1 sample as phase sweeps 0 -> 1, giving read rate = 2.0x.
        const double delay = 1.0 + (1.0 - phase) * grainLen;
        const double n = static_cast<double>(ring.size());
        double pos = static_cast<double>(writeIdx) - delay;
        while (pos < 0.0)
            pos += n;
        const auto i0 = static_cast<std::size_t>(pos) % ring.size();
        const auto i1 = (i0 + 1U < ring.size()) ? (i0 + 1U) : 0U;
        const double frac = pos - std::floor(pos);
        const double s = ring[i0] + (ring[i1] - ring[i0]) * frac;
        const double w = std::sin(std::numbers::pi_v<double> * phase);
        return s * w * w;
    }

    inline double process(double x) noexcept
    {
        ring[writeIdx] = x;
        const double phaseB = (phaseA >= 0.5) ? (phaseA - 0.5) : (phaseA + 0.5);
        const double raw = readTap(phaseA) + readTap(phaseB);
        if (++writeIdx >= ring.size())
            writeIdx = 0;
        phaseA += 1.0 / grainLen;
        if (phaseA >= 1.0)
            phaseA -= 1.0;

        lpState += lpCoeff * (raw - lpState);
        return lpState;
    }
};

// Exact normalized 8x8 Walsh-Hadamard orthogonal matrix (||H||_2 == 1.0).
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

inline double catmullRom(double y0, double y1, double y2, double y3, double t) noexcept
{
    const double t2 = t * t;
    const double t3 = t2 * t;
    return 0.5 * ((2.0 * y1)
                  + (-y0 + y2) * t
                  + (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3) * t2
                  + (-y0 + 3.0 * y1 - 3.0 * y2 + y3) * t3);
}

inline double sampleClamped(const std::vector<float>& ch, std::int64_t idx) noexcept
{
    if (ch.empty() || idx < 0)
        return 0.0;
    const auto u = static_cast<std::size_t>(idx);
    if (u >= ch.size())
        return 0.0;
    return static_cast<double>(ch[u]);
}

inline double pitchAtT(const RenderParams& params, double t) noexcept
{
    const double startSt = params.pitchStartSemitones;
    const double endSt = params.effectivePitchEndSemitones();
    return evaluateLane(t, startSt, endSt, params.curve, params.curveBend);
}

} // namespace

AutoSliceWindow detectAutoSliceWindow(const StereoAudioBuffer& audio,
                                      double sliceSec,
                                      bool skipLeadingSilence,
                                      double regionStartSec,
                                      double regionEndSec)
{
    AutoSliceWindow w;
    const std::size_t n = audio.numFrames();
    const double sr = audio.sampleRate;
    if (n == 0U || sr <= 0.0)
        return w;

    const double clampedSlice = std::clamp(std::isfinite(sliceSec) ? sliceSec : 0.75, 0.20, 2.00);
    const std::size_t regStart = std::min(
        n - 1U,
        static_cast<std::size_t>(std::max<long long>(0LL, std::llround(std::max(0.0, regionStartSec) * sr))));
    const std::size_t regEnd = (regionEndSec < 0.0 || !std::isfinite(regionEndSec))
        ? n
        : std::clamp(static_cast<std::size_t>(std::max<long long>(0LL, std::llround(regionEndSec * sr))),
                     regStart + 1U, n);
    const std::size_t regLen = (regEnd > regStart) ? (regEnd - regStart) : 0U;
    if (regLen == 0U)
        return w;

    std::size_t captureStart = regStart;
    bool skipped = false;

    if (skipLeadingSilence)
    {
        float peakAbs = 0.0f;
        for (std::size_t i = regStart; i < regEnd; ++i)
        {
            const float p = std::max(std::abs(audio.left[i]), std::abs(audio.right[i]));
            if (p > peakAbs)
                peakAbs = p;
        }

        if (peakAbs > 1e-6f)
        {
            // Adaptive threshold (~ -36 dB relative to sample peak, bounded near -54..-28 dBFS)
            // skips quiet digital room noise while reliably catching soft vocal breaths.
            const float thresh = std::clamp(peakAbs * 0.015f, 0.002f, 0.04f);
            const std::size_t winLen = std::max<std::size_t>(1U, static_cast<std::size_t>(std::llround(0.002 * sr)));
            std::size_t onset = regStart;
            bool found = false;

            // Fast block-assisted scan for first 2 ms window above threshold.
            std::size_t hits = 0;
            const std::size_t minHits = std::min<std::size_t>(winLen, 4U);
            for (std::size_t i = regStart; i < regEnd; ++i)
            {
                const float p = std::max(std::abs(audio.left[i]), std::abs(audio.right[i]));
                if (p >= thresh)
                {
                    if (++hits >= minHits)
                    {
                        onset = (i + 1U >= minHits) ? (i + 1U - minHits) : regStart;
                        found = true;
                        break;
                    }
                }
                else
                {
                    hits = 0;
                }
            }

            if (found && onset > regStart)
            {
                const auto preRoll = static_cast<std::size_t>(std::llround(0.008 * sr));
                captureStart = (onset > regStart + preRoll) ? (onset - preRoll) : regStart;
                skipped = (captureStart > regStart);
            }
        }
    }

    const auto desiredFrames = std::max<std::size_t>(
        1U, static_cast<std::size_t>(std::llround(clampedSlice * sr)));
    const std::size_t avail = regEnd - captureStart;
    const std::size_t sliceFrames = std::min(desiredFrames, avail);

    w.startFrame = captureStart;
    w.lengthFrames = sliceFrames;
    w.startSec = static_cast<double>(captureStart) / sr;
    w.endSec = static_cast<double>(captureStart + sliceFrames) / sr;
    w.skippedSilence = skipped;
    return w;
}

bool generateReverseReverbBase(const StereoAudioBuffer& region,
                               const RenderParams& params,
                               std::size_t targetFrames,
                               StereoAudioBuffer& out,
                               const std::atomic<bool>* cancelFlag,
                               const ProgressCallback& onProgress)
{
    const double sr = region.sampleRate;
    out.sampleRate = sr;
    out.resize(targetFrames, 0.0f);

    if (targetFrames == 0U || region.empty() || sr <= 0.0)
        return true;

    // 1. Auto-slice the first `sliceSec` (0.20..2.00 s, default 0.75 s), optionally skipping silence.
    const AutoSliceWindow win = detectAutoSliceWindow(region, params.sliceSec, params.skipLeadingSilence);
    if (win.lengthFrames == 0U)
        return true;

    std::vector<double> sliceL(win.lengthFrames, 0.0);
    std::vector<double> sliceR(win.lengthFrames, 0.0);
    double slicePeak = 0.0;
    for (std::size_t i = 0; i < win.lengthFrames; ++i)
    {
        const double l = static_cast<double>(region.left[win.startFrame + i]);
        const double r = static_cast<double>(region.right[win.startFrame + i]);
        sliceL[i] = std::isfinite(l) ? l : 0.0;
        sliceR[i] = std::isfinite(r) ? r : 0.0;
        slicePeak = std::max(slicePeak, std::max(std::abs(sliceL[i]), std::abs(sliceR[i])));
    }

    // Preserve exact silence on silent inputs (required by safety & silence contracts).
    if (slicePeak < 1e-7)
        return true;

    // Remove DC offset locally on ONLY the captured slice so unrelated audio later in a long stem
    // never affects the captured slice's zero baseline (AD-17 locality & determinism).
    if (params.enableDcRemoval)
    {
        double sumL = 0.0;
        double sumR = 0.0;
        for (std::size_t i = 0; i < win.lengthFrames; ++i)
        {
            sumL += sliceL[i];
            sumR += sliceR[i];
        }
        const double meanL = sumL / static_cast<double>(win.lengthFrames);
        const double meanR = sumR / static_cast<double>(win.lengthFrames);
        slicePeak = 0.0;
        for (std::size_t i = 0; i < win.lengthFrames; ++i)
        {
            sliceL[i] -= meanL;
            sliceR[i] -= meanR;
            slicePeak = std::max(slicePeak, std::max(std::abs(sliceL[i]), std::abs(sliceR[i])));
        }
        if (slicePeak < 1e-7)
            return true;
    }

    // Pre-normalize internal tank drive to ~1.0 peak so soft vocals and loud drums excite
    // the reverb tank with optimal numerical headroom (we scale gracefully afterward).
    const double driveScale = 1.0 / slicePeak;
    for (std::size_t i = 0; i < win.lengthFrames; ++i)
    {
        sliceL[i] *= driveScale;
        sliceR[i] *= driveScale;
    }

    // 2. Silky anti-click window on the captured slice (soft attack + creamy tail fade-out).
    const std::size_t fadeInLen = std::min(
        static_cast<std::size_t>(std::llround(0.006 * sr)),
        win.lengthFrames / 8U);
    const std::size_t fadeOutLen = std::min(
        static_cast<std::size_t>(std::llround(0.140 * sr)),
        (win.lengthFrames * 35U) / 100U);

    constexpr double pi = std::numbers::pi_v<double>;
    if (fadeInLen > 1U)
    {
        for (std::size_t i = 0; i < fadeInLen; ++i)
        {
            const double u = static_cast<double>(i) / static_cast<double>(fadeInLen - 1U);
            const double w = 0.5 * (1.0 - std::cos(pi * u));
            sliceL[i] *= w;
            sliceR[i] *= w;
        }
    }
    if (fadeOutLen > 1U)
    {
        const std::size_t startOut = win.lengthFrames - fadeOutLen;
        for (std::size_t i = 0; i < fadeOutLen; ++i)
        {
            const double u = static_cast<double>(i) / static_cast<double>(fadeOutLen - 1U);
            const double w = 0.5 * (1.0 + std::cos(pi * u));
            sliceL[startOut + i] *= w;
            sliceR[startOut + i] *= w;
        }
        sliceL.back() = 0.0;
        sliceR.back() = 0.0;
    }

    // Gentle pre-reverb mud-cleaning low shelf (-6 dB below 110 Hz) so plosives don't muddy
    // the reverb while pure sub-bass/808 inputs still retain full harmonic bloom.
    {
        const double fc = std::min(110.0, sr * 0.25);
        const double alpha = 1.0 - std::exp(-2.0 * pi * fc / sr);
        double lpL = 0.0;
        double lpR = 0.0;
        for (std::size_t i = 0; i < win.lengthFrames; ++i)
        {
            lpL += alpha * (sliceL[i] - lpL);
            lpR += alpha * (sliceR[i] - lpR);
            sliceL[i] = (sliceL[i] - lpL) + 0.50 * lpL;
            sliceR[i] = (sliceR[i] - lpR) + 0.50 * lpR;
        }
    }

    // Subtle stereo decorrelation allpass on R so even dead-mono vocals bloom wide.
    AllpassStage monoSpread;
    monoSpread.init(nextPrime(static_cast<std::size_t>(std::llround(0.0009 * sr))), 0.48);

    // 3. 6 cascaded stereo Schroeder allpass diffusers (turns sharp transients into velvety cloud).
    static constexpr std::array<double, 6> kDiffMsL {{ 3.3, 6.1, 10.7, 15.9, 21.3, 27.1 }};
    static constexpr std::array<double, 6> kDiffMsR {{ 3.9, 7.1, 11.9, 17.3, 22.9, 28.9 }};
    static constexpr std::array<double, 6> kDiffGain {{ 0.62, 0.66, 0.69, 0.71, 0.67, 0.64 }};
    std::array<AllpassStage, 6> diffL;
    std::array<AllpassStage, 6> diffR;
    for (std::size_t s = 0; s < 6U; ++s)
    {
        const auto lenL = nextPrime(static_cast<std::size_t>(std::max<long long>(11LL, std::llround(kDiffMsL[s] * 0.001 * sr))));
        const auto lenR = nextPrime(static_cast<std::size_t>(std::max<long long>(13LL, std::llround(kDiffMsR[s] * 0.001 * sr))));
        diffL[s].init(lenL, kDiffGain[s]);
        diffR[s].init(lenR, kDiffGain[s]);
    }

    // 4. 8-line modulated orthogonal Walsh-Hadamard FDN cathedral reverb tank.
    static constexpr std::array<double, 8> kTankMs {{
        37.3, 44.9, 53.7, 63.1, 74.3, 87.7, 101.9, 118.1
    }};
    static constexpr std::array<double, 8> kModHz {{
        0.19, 0.23, 0.29, 0.31, 0.37, 0.41, 0.43, 0.47
    }};
    static constexpr std::array<double, 8> kModDepthMs {{
        0.65, 0.72, 0.79, 0.86, 0.93, 1.00, 1.07, 1.15
    }};

    riseit::SplitMix64 rng(static_cast<std::uint64_t>(params.seed) ^ 0x5245565256423131ULL);

    const double buildSec = static_cast<double>(targetFrames) / sr;
    const double density = std::clamp(params.revDensity, 0.20, 1.0);
    // Target decay across the build duration: ~41 dB (steep suction) down to ~22 dB (thick cathedral wall).
    const double targetDropDb = 46.0 - 24.0 * density;
    const double rt60Sec = std::max(0.45, buildSec * (60.0 / targetDropDb));

    // Per-line tone damping (revTone 0 = warm dark ~1.8 kHz, 1 = airy glass ~17.5 kHz).
    const double tone = std::clamp(params.revTone, 0.0, 1.0);
    const double dampHz = std::min(sr * 0.43, 1800.0 * std::pow(17500.0 / 1800.0, tone));
    const double dampCoeff = 1.0 - std::exp(-2.0 * pi * dampHz / sr);

    // Gentle feedback DC/sub guard (~32 Hz) so very long 16-bar swells never drift.
    const double dcR = std::exp(-2.0 * pi * 32.0 / sr);

    std::array<ModDelayLine, 8> tank;
    std::array<double, 8> fbGain {};
    std::array<double, 8> dampState {};
    std::array<double, 8> dcPrevX {};
    std::array<double, 8> dcPrevY {};

    for (std::size_t k = 0; k < 8U; ++k)
    {
        const auto baseLen = nextPrime(static_cast<std::size_t>(
            std::max<long long>(64LL, std::llround(kTankMs[k] * 0.001 * sr))));
        const double depthSamp = kModDepthMs[k] * 0.001 * sr;
        const double initPhase = rng.nextDouble01() * 2.0 * pi;
        tank[k].init(baseLen, depthSamp, kModHz[k], initPhase, sr);

        const double lineSec = static_cast<double>(baseLen) / sr;
        const double g = std::pow(10.0, -3.0 * lineSec / rt60Sec);
        fbGain[k] = std::clamp(g, 0.0, 0.9994);
    }

    // Optional Valhalla-style octave-up shimmer gently coupled into tank feedback.
    const double shimmerAmt = std::clamp(params.revShimmer, 0.0, 1.0);
    const bool useShimmer = (shimmerAmt > 0.002);
    OctaveShimmer shimL;
    OctaveShimmer shimR;
    if (useShimmer)
    {
        shimL.init(sr, 63.0, rng.nextDouble01());
        shimR.init(sr, 71.0, rng.nextDouble01());
    }
    const double shimSend = 0.28 * shimmerAmt;

    // 5. Run forward 100%-wet reverb for (peakSearchFrames + targetFrames) so we can align
    //    the exact wet bloom peak right onto the end of the reversed riser!
    const auto extraCap = static_cast<std::size_t>(std::llround(0.95 * sr));
    const auto peakSearchFrames = std::min(
        win.lengthFrames + static_cast<std::size_t>(std::llround(0.16 * sr)),
        std::min(extraCap, targetFrames));
    const std::size_t totalFwd = peakSearchFrames + targetFrames;

    std::vector<float> wetL(totalFwd, 0.0f);
    std::vector<float> wetR(totalFwd, 0.0f);

    // Subtle per-line input polarity signs for wide instant decorrelation.
    static constexpr std::array<double, 8> kInSign {{ 1.0, -1.0, 1.0, -1.0, 1.0, 1.0, -1.0, -1.0 }};
    constexpr double inScale = 0.36;
    constexpr double outScale = 0.52;

    std::array<double, 8> readVec {};
    std::size_t checkCounter = 0;

    for (std::size_t i = 0; i < totalFwd; ++i)
    {
        if (++checkCounter >= 4096U)
        {
            checkCounter = 0;
            if (isCanceled(cancelFlag))
                return false;
            if (onProgress)
                onProgress(0.85 * static_cast<double>(i) / static_cast<double>(totalFwd));
        }

        double xL = 0.0;
        double xR = 0.0;
        if (i < win.lengthFrames)
        {
            xL = sliceL[i];
            xR = monoSpread.process(sliceR[i]);
        }

        // 6-stage stereo allpass diffusion (runs continuously for seamless tail bleed).
        for (std::size_t s = 0; s < 6U; ++s)
        {
            xL = diffL[s].process(xL);
            xR = diffR[s].process(xR);
        }

        // Read all 8 modulated delay lines + tone damping + feedback gain.
        for (std::size_t k = 0; k < 8U; ++k)
        {
            double s = tank[k].read();
            // DC / sub-32Hz safety filter
            const double yDc = s - dcPrevX[k] + dcR * dcPrevY[k];
            dcPrevX[k] = s;
            dcPrevY[k] = yDc;
            // Warmth/brightness damping LPF
            dampState[k] += dampCoeff * (yDc - dampState[k]);
            // Flush denormals to zero for consistent CPU speed on silent tails
            if (std::abs(dampState[k]) < 1e-24)
                dampState[k] = 0.0;
            readVec[k] = dampState[k] * fbGain[k];
        }

        // Stereo wet output tap (100% WET - zero dry signal!) with subtle stereo cross-blend
        // for lush wide image AND rock-solid mono/club phase compatibility (corr > 0).
        const double rawL = (readVec[0] - readVec[2] + readVec[4] - readVec[6]) * outScale;
        const double rawR = (readVec[1] - readVec[3] + readVec[5] - readVec[7]) * outScale;
        const double outL = 0.84 * rawL + 0.24 * rawR;
        const double outR = 0.84 * rawR + 0.24 * rawL;
        wetL[i] = static_cast<float>(outL);
        wetR[i] = static_cast<float>(outR);

        // Optional gentle octave-up shimmer injection into the tank
        double shL = 0.0;
        double shR = 0.0;
        if (useShimmer)
        {
            // Keep overall feedback strictly damped below unity when shimmer feeds back
            shL = shimL.process(xL * 0.45 + outL * 0.70) * shimSend;
            shR = shimR.process(xR * 0.45 + outR * 0.70) * shimSend;
        }

        // Orthogonal 8x8 Hadamard energy-preserving mix matrix
        hadamard8(readVec);

        const double fbComp = useShimmer ? (1.0 - 0.14 * shimmerAmt) : 1.0;
        const double injL = (xL + shL) * inScale;
        const double injR = (xR + shR) * inScale;
        for (std::size_t k = 0; k < 8U; ++k)
        {
            const double inj = ((k & 1U) == 0U ? injL : injR) * kInSign[k];
            tank[k].writeAndAdvance(readVec[k] * fbComp + inj);
        }
    }

    if (isCanceled(cancelFlag))
        return false;

    // 6. Locate the lush forward wet bloom peak across [0, peakSearchFrames) via 24 ms sliding energy.
    //    Skipping the initial hollow buildup puts maximum reverb density RIGHT on the final beat!
    std::size_t peakIdx = 0;
    if (peakSearchFrames > 8U)
    {
        const std::size_t rmsWin = std::max<std::size_t>(
            16U, std::min(peakSearchFrames / 2U, static_cast<std::size_t>(std::llround(0.024 * sr))));
        double energy = 0.0;
        for (std::size_t i = 0; i < rmsWin; ++i)
        {
            const double l = wetL[i];
            const double r = wetR[i];
            energy += l * l + r * r;
        }
        double bestEnergy = energy;
        std::size_t bestCenter = rmsWin / 2U;
        for (std::size_t i = rmsWin; i < peakSearchFrames; ++i)
        {
            const double lAdd = wetL[i];
            const double rAdd = wetR[i];
            const double lSub = wetL[i - rmsWin];
            const double rSub = wetR[i - rmsWin];
            energy = std::max(0.0, energy + (lAdd * lAdd + rAdd * rAdd) - (lSub * lSub + rSub * rSub));
            if (energy > bestEnergy)
            {
                bestEnergy = energy;
                bestCenter = i - rmsWin / 2U;
            }
        }
        // Step back slightly (15 ms) so the swelling crescendo crests smoothly right into the cut.
        const auto backOff = static_cast<std::size_t>(std::llround(0.015 * sr));
        peakIdx = (bestCenter > backOff) ? (bestCenter - backOff) : 0U;
        peakIdx = std::min(peakIdx, peakSearchFrames);
    }

    // 7. TRUE SAMPLE-EXACT REVERSE: extract [peakIdx, peakIdx + targetFrames) backwards into `out`.
    double outPeak = 0.0;
    for (std::size_t i = 0; i < targetFrames; ++i)
    {
        const std::size_t srcIdx = peakIdx + (targetFrames - 1U - i);
        const float l = wetL[srcIdx];
        const float r = wetR[srcIdx];
        out.left[i] = l;
        out.right[i] = r;
        const double p = std::max(std::abs(static_cast<double>(l)), std::abs(static_cast<double>(r)));
        if (p > outPeak)
            outPeak = p;
    }

    // Seamless fade-in at the very beginning of the reversed cloud (from the end of the forward tail).
    const std::size_t startFade = std::min(
        static_cast<std::size_t>(std::llround(0.200 * sr)),
        (targetFrames * 12U) / 100U);
    if (startFade > 1U)
    {
        for (std::size_t i = 0; i < startFade; ++i)
        {
            const double u = static_cast<double>(i) / static_cast<double>(startFade - 1U);
            const double w = 0.5 * (1.0 - std::cos(pi * u));
            out.left[i] = static_cast<float>(out.left[i] * w);
            out.right[i] = static_cast<float>(out.right[i] * w);
        }
        out.left[0] = 0.0f;
        out.right[0] = 0.0f;
    }

    // Soft climax micro-ramp at targetFrames - 1 (prevents step before downstream lanes).
    const std::size_t endFade = std::min(
        static_cast<std::size_t>(std::llround(0.004 * sr)),
        targetFrames / 16U);
    if (endFade > 1U)
    {
        const std::size_t startEnd = targetFrames - endFade;
        for (std::size_t i = 0; i < endFade; ++i)
        {
            const double u = static_cast<double>(i) / static_cast<double>(endFade - 1U);
            const double w = 0.5 * (1.0 + std::cos(pi * u));
            out.left[startEnd + i] = static_cast<float>(out.left[startEnd + i] * w);
            out.right[startEnd + i] = static_cast<float>(out.right[startEnd + i] * w);
        }
    }

    // 8. Automatic musical reference loudness normalization (~ -2.85 dBFS pre-FX peak).
    //    Very quiet sub-noise inputs (slicePeak < 0.003) gently preserve natural attenuation.
    if (outPeak > 1e-7)
    {
        const double quietFactor = std::clamp(slicePeak / 0.005, 0.0, 1.0);
        const double targetPeak = 0.72 * quietFactor;
        const double gain = std::min(targetPeak / outPeak, 25.0);
        for (std::size_t i = 0; i < targetFrames; ++i)
        {
            out.left[i] = static_cast<float>(out.left[i] * gain);
            out.right[i] = static_cast<float>(out.right[i] * gain);
        }
    }

    if (onProgress)
        onProgress(1.0);
    return true;
}

std::size_t computeTapeCloudFrames(const RenderParams& params, std::size_t buildFrames)
{
    if (buildFrames == 0U)
        return 0U;

    const double invDenom = (buildFrames > 1U) ? 1.0 / static_cast<double>(buildFrames - 1U) : 1.0;
    // Sample every 64 frames for ultra-fast exact numerical integration of speed = 2^(pitch/12).
    double travel = 0.0;
    constexpr std::size_t step = 64U;
    for (std::size_t i = 0; i < buildFrames; i += step)
    {
        const std::size_t count = std::min(step, buildFrames - i);
        const double t = (static_cast<double>(i) + 0.5 * static_cast<double>(count)) * invDenom;
        const double st = pitchAtT(params, std::clamp(t, 0.0, 1.0));
        travel += std::pow(2.0, st / 12.0) * static_cast<double>(count);
    }

    const auto minFrames = buildFrames;
    const auto maxFrames = std::min<std::size_t>(
        static_cast<std::size_t>(std::llround(static_cast<double>(buildFrames) * 2.5)),
        static_cast<std::size_t>(3800000U)); // ~30 MB peak float stereo cap
    const auto needed = static_cast<std::size_t>(std::ceil(travel)) + 8U;
    return std::clamp(needed, minFrames, std::max(minFrames, maxFrames));
}

bool applyClimaxAlignedTapeSweep(const StereoAudioBuffer& reversedCloud,
                                 const RenderParams& params,
                                 std::size_t buildFrames,
                                 StereoAudioBuffer& out,
                                 const std::atomic<bool>* cancelFlag,
                                 const ProgressCallback& onProgress)
{
    out.sampleRate = reversedCloud.sampleRate;
    out.resize(buildFrames, 0.0f);

    if (buildFrames == 0U || reversedCloud.empty())
        return true;

    const double invDenom = (buildFrames > 1U) ? 1.0 / static_cast<double>(buildFrames - 1U) : 1.0;
    double readPos = static_cast<double>(reversedCloud.numFrames() - 1U);
    std::size_t checkCounter = 0;

    // Walk backward from the exact climax sample (buildFrames - 1 -> 0) so regardless of
    // speed/pitch acceleration, the lush reverb peak ALWAYS hits right on the final downbeat!
    for (std::size_t revIdx = 0; revIdx < buildFrames; ++revIdx)
    {
        const std::size_t i = buildFrames - 1U - revIdx;
        if (++checkCounter >= 8192U)
        {
            checkCounter = 0;
            if (isCanceled(cancelFlag))
                return false;
            if (onProgress)
                onProgress(static_cast<double>(revIdx) / static_cast<double>(buildFrames));
        }

        if (readPos >= 0.0)
        {
            const auto i1 = static_cast<std::int64_t>(std::floor(readPos));
            const double frac = readPos - static_cast<double>(i1);
            out.left[i] = static_cast<float>(catmullRom(
                sampleClamped(reversedCloud.left, i1 - 1),
                sampleClamped(reversedCloud.left, i1),
                sampleClamped(reversedCloud.left, i1 + 1),
                sampleClamped(reversedCloud.left, i1 + 2),
                frac));
            out.right[i] = static_cast<float>(catmullRom(
                sampleClamped(reversedCloud.right, i1 - 1),
                sampleClamped(reversedCloud.right, i1),
                sampleClamped(reversedCloud.right, i1 + 1),
                sampleClamped(reversedCloud.right, i1 + 2),
                frac));
        }
        else
        {
            out.left[i] = 0.0f;
            out.right[i] = 0.0f;
        }

        const double t = static_cast<double>(i) * invDenom;
        const double st = pitchAtT(params, t);
        const double speed = std::pow(2.0, st / 12.0);
        readPos -= speed;
    }

    if (onProgress)
        onProgress(1.0);
    return true;
}

} // namespace riseit::dsp
