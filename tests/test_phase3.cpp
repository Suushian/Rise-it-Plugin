#include <doctest/doctest.h>

#include "common/Timing.h"
#include "dsp/DspParams.h"
#include "dsp/Fixtures.h"
#include "dsp/NoiseLane.h"
#include "dsp/PresetLibrary.h"
#include "dsp/RenderEngine.h"
#include "dsp/Safety.h"
#include "dsp/SpaceLane.h"
#include "dsp/StutterLane.h"
#include "dsp/WidthLane.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <numbers>
#include <set>
#include <string>
#include <vector>

namespace
{

using namespace riseit;
using namespace riseit::dsp;

double rangeRms(const StereoAudioBuffer& buf, std::size_t start, std::size_t end)
{
    const std::size_t hi = std::min(end, buf.numFrames());
    if (hi <= start)
        return 0.0;
    double sum = 0.0;
    for (std::size_t i = start; i < hi; ++i)
    {
        const double l = buf.left[i];
        const double r = buf.right[i];
        sum += l * l + r * r;
    }
    return std::sqrt(sum / static_cast<double>((hi - start) * 2U));
}

double sideChannelRms(const StereoAudioBuffer& buf, std::size_t start, std::size_t end)
{
    const std::size_t hi = std::min(end, buf.numFrames());
    if (hi <= start)
        return 0.0;
    double sum = 0.0;
    for (std::size_t i = start; i < hi; ++i)
    {
        const double s = 0.5 * (static_cast<double>(buf.left[i]) - static_cast<double>(buf.right[i]));
        sum += s * s;
    }
    return std::sqrt(sum / static_cast<double>(hi - start));
}

// Single-pole spectral split helper to compare low-band vs high-band energy.
double lowBandRms(const StereoAudioBuffer& buf, double cutoffHz)
{
    const std::size_t n = buf.numFrames();
    if (n == 0U)
        return 0.0;
    const double alpha = 1.0 - std::exp(-2.0 * std::numbers::pi_v<double> * cutoffHz / buf.sampleRate);
    double lpL = 0.0, lpR = 0.0;
    double sum = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        lpL += alpha * (buf.left[i] - lpL);
        lpR += alpha * (buf.right[i] - lpR);
        sum += lpL * lpL + lpR * lpR;
    }
    return std::sqrt(sum / static_cast<double>(n * 2U));
}

struct ScopedTempPresetDir
{
    std::filesystem::path path;

    explicit ScopedTempPresetDir(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name)
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~ScopedTempPresetDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

} // namespace

// ==============================================================================
// 1. StutterLane: Quantized stepped acceleration & 1/64 @ 174 BPM xfade cap
// ==============================================================================
TEST_CASE("StutterLane: stepped grid alignment, bar-line end, and safe xfade cap at 1/64 @ 174 BPM")
{
    constexpr double sr = 48000.0;

    // 4 bars @ 174 BPM with 1/64 max rate and intentionally huge target xfade (10 ms)
    RenderParams p;
    p.bars = 4;
    p.bpm = 174.0;
    p.outputSampleRate = sr;
    p.intensity = 1.0;
    p.stutterAmount = 1.0;
    p.stutterMaxRate = StutterRate::SixtyFourth;
    p.stutterCrossfadeMs = 10.0; // must be clamped <= 25% of ~21.55 ms slice (~5.39 ms)

    const auto buildFrames = static_cast<std::size_t>(buildSampleCount(p.bars, p.bpm, sr));
    const auto schedule = buildStutterSchedule(buildFrames, sr, p);
    REQUIRE_FALSE(schedule.empty());

    // Exact start and bar-line end
    CHECK(schedule.front().startFrame == 0U);
    CHECK(schedule.back().endFrame == buildFrames);

    // Contiguous, monotonic stepped divisions reaching 64, and strict <= 25% xfade cap
    int prevDiv = 0;
    bool saw64 = false;
    for (std::size_t i = 0; i < schedule.size(); ++i)
    {
        const auto& sl = schedule[i];
        REQUIRE(sl.endFrame > sl.startFrame);
        if (i > 0U)
            CHECK(sl.startFrame == schedule[i - 1U].endFrame);
        CHECK(sl.divisor >= prevDiv);
        prevDiv = sl.divisor;
        const std::size_t len = sl.endFrame - sl.startFrame;
        if (sl.divisor > 0)
        {
            CHECK(sl.crossfadeFrames <= len / 4U);
            CHECK(sl.crossfadeFrames >= 1U);
        }
        if (sl.divisor == 64)
            saw64 = true;
    }
    CHECK(saw64);

    // Extreme tempo test: 1/64 @ 400 BPM (~9.375 ms slice)
    RenderParams fast = p;
    fast.bars = 1;
    fast.bpm = 400.0;
    const auto fastFrames = static_cast<std::size_t>(buildSampleCount(1, 400.0, sr));
    const auto fastSched = buildStutterSchedule(fastFrames, sr, fast);
    REQUIRE_FALSE(fastSched.empty());
    CHECK(fastSched.back().endFrame == fastFrames);
    for (const auto& sl : fastSched)
    {
        if (sl.divisor > 0)
            CHECK(sl.crossfadeFrames <= (sl.endFrame - sl.startFrame) / 4U);
    }

    // Apply both Moving and Frozen modes to percussive audio; verify finite & distinct
    auto drumsMov = fixtures::makePercussiveLoop(static_cast<double>(buildFrames) / sr, sr, 4.0);
    REQUIRE(drumsMov.numFrames() == buildFrames);
    auto drumsFrz = drumsMov;

    p.stutterSource = StutterSource::Moving;
    REQUIRE(applyStutterLane(drumsMov, p));
    CHECK(drumsMov.allFinite());
    CHECK(drumsMov.maxAbsPeak() <= 1.5f);

    p.stutterSource = StutterSource::Frozen;
    p.stutterFrozenPos = 0.2;
    REQUIRE(applyStutterLane(drumsFrz, p));
    CHECK(drumsFrz.allFinite());
    CHECK(drumsFrz.left[buildFrames / 2U] != doctest::Approx(drumsMov.left[buildFrames / 2U]).epsilon(1e-4));

    // Bypass on stutterAmount == 0 and on digital silence
    auto silence = fixtures::makeSilence(0.5, sr);
    REQUIRE(applyStutterLane(silence, p));
    CHECK(silence.maxAbsPeak() == 0.0f);

    // Cooperative cancellation
    std::atomic<bool> cancel { true };
    CHECK_FALSE(applyStutterLane(drumsMov, p, &cancel));
}

// ==============================================================================
// 2. NoiseLane: Deterministic White/Pink, spectral tilt, sweep & bypass
// ==============================================================================
TEST_CASE("NoiseLane: deterministic White/Pink generation, spectral tilt, mono correlation, and bypass")
{
    constexpr double sr = 48000.0;

    RenderParams p;
    p.noiseEnabled = false;
    p.noiseAmount = 0.8;
    p.intensity = 1.0;
    p.seed = 55;

    // Disabled noise leaves silence untouched
    auto offBuf = fixtures::makeSilence(1.0, sr);
    REQUIRE(applyNoiseLane(offBuf, p));
    CHECK(offBuf.maxAbsPeak() == 0.0f);

    // Enabled White noise is bit-exact deterministic for identical seed and diverges on new seed
    p.noiseEnabled = true;
    p.noiseType = NoiseType::White;
    p.noiseAmount = 0.7;
    p.curve = CurveType::Linear;

    auto w1 = fixtures::makeSilence(2.0, sr);
    auto w2 = fixtures::makeSilence(2.0, sr);
    auto w3 = fixtures::makeSilence(2.0, sr);
    REQUIRE(applyNoiseLane(w1, p));
    REQUIRE(applyNoiseLane(w2, p));
    p.seed = 56;
    REQUIRE(applyNoiseLane(w3, p));

    CHECK(w1.left == w2.left);
    CHECK(w1.right == w2.right);
    CHECK(w1.left != w3.left);
    CHECK(w1.allFinite());

    // Dedicated build sweep: end louder than start, healthy positive mono correlation
    CHECK(rangeRms(w1, 72000, 95000) > rangeRms(w1, 1000, 20000) * 3.0);
    CHECK(w1.monoCorrelation() > 0.25);

    // Pink noise exhibits significantly higher low-frequency ratio than White noise
    p.seed = 55;
    p.noiseType = NoiseType::Pink;
    auto pk = fixtures::makeSilence(2.0, sr);
    REQUIRE(applyNoiseLane(pk, p));
    CHECK(pk.allFinite());
    CHECK(pk.monoCorrelation() > 0.25);

    const double whiteLowRatio = lowBandRms(w1, 800.0) / std::max(1e-9, w1.rms());
    const double pinkLowRatio = lowBandRms(pk, 800.0) / std::max(1e-9, pk.rms());
    CHECK(pinkLowRatio > whiteLowRatio * 1.45);
}

// ==============================================================================
// 3. SpaceLane & AD-10 Cut vs Ring tail separation
// ==============================================================================
TEST_CASE("SpaceLane: AD-10 Cut vs Ring tail separation, tempo-synced delay echo, and stability")
{
    constexpr double sr = 48000.0;
    auto pad = fixtures::makeHarmonicPad(1.5, sr, 0.55f);

    // Ring mode with active Space generates audible decaying tail past the bar line
    RenderParams ring;
    ring.bars = 2;
    ring.bpm = 128.0;
    ring.mode = RiserMode::Tape;
    ring.endBehavior = EndBehavior::Ring;
    ring.tailSec = 2.0;
    ring.spaceAmount = 0.80;
    ring.spaceMixBalance = 0.30;
    ring.reverbDecay = 0.80;
    ring.intensity = 1.0;

    const auto rRing = renderOffline(pad, ring);
    REQUIRE(rRing.ok);
    REQUIRE(rRing.totalFrames > rRing.buildFrames);
    const double earlyTail = rangeRms(rRing.buffer, rRing.buildFrames + 480, rRing.buildFrames + 24000);
    const double lateTail = rangeRms(rRing.buffer, rRing.totalFrames - 24000, rRing.totalFrames);
    CHECK(earlyTail > 0.015);
    CHECK(lateTail < earlyTail * 0.70);
    CHECK(rRing.buffer.left.back() == 0.0f);
    CHECK(rRing.safety.truePeakDbtp <= -1.0 + 1e-3);

    // Cut mode with identical Space terminates strictly on buildFrames with exact 0.0 endpoint
    RenderParams cut = ring;
    cut.endBehavior = EndBehavior::Cut;
    const auto rCut = renderOffline(pad, cut);
    REQUIRE(rCut.ok);
    CHECK(rCut.totalFrames == rCut.buildFrames);
    CHECK(rCut.buffer.left.back() == 0.0f);
    CHECK(rCut.buffer.right.back() == 0.0f);
    CHECK(rCut.safety.truePeakDbtp <= -1.0 + 1e-3);

    // Pure delay (balance = 1.0) at 120 BPM dotted-1/8 = 0.375 s = 18000 samples
    auto imp = fixtures::makeImpulsePulse(96000, 12000, sr, 0.8f);
    RenderParams dly;
    dly.bpm = 120.0;
    dly.intensity = 1.0;
    dly.spaceAmount = 1.0;
    dly.spaceMixBalance = 1.0; // delay only
    dly.delayDivision = DelayDivision::DottedEighth;
    dly.delayFeedback = 0.55;
    REQUIRE(applySpaceLane(imp, dly, 96000));
    CHECK(imp.allFinite());

    // First echo around 12000 + 18000 = 30000
    std::size_t echoIdx = 25000;
    float echoPeak = 0.0f;
    for (std::size_t i = 25000; i < 36000; ++i)
    {
        const float a = std::abs(imp.left[i]);
        if (a > echoPeak)
        {
            echoPeak = a;
            echoIdx = i;
        }
    }
    CHECK(echoPeak > 0.05f);
    CHECK(std::abs(static_cast<std::int64_t>(echoIdx) - 30000) <= 64);

    // Max feedback & decay stability stress (must decay & stay bounded)
    auto burst = fixtures::makeImpulsePulse(192000, 1000, sr, 0.9f);
    RenderParams maxSpace;
    maxSpace.bpm = 140.0;
    maxSpace.intensity = 1.0;
    maxSpace.spaceAmount = 1.0;
    maxSpace.spaceMixBalance = 0.5;
    maxSpace.reverbDecay = 1.0;
    maxSpace.delayFeedback = 0.78;
    REQUIRE(applySpaceLane(burst, maxSpace, 24000));
    CHECK(burst.allFinite());
    CHECK(burst.maxAbsPeak() < 4.0f);
    CHECK(rangeRms(burst, 160000, 192000) < rangeRms(burst, 24000, 60000));
}

// ==============================================================================
// 4. WidthLane: M/S sweep, pure-mono orthogonal safety, 120 Hz Side HPF
// ==============================================================================
TEST_CASE("WidthLane: M/S curve, low-end mono safety (Side HPF <120 Hz), and mono-source compatibility")
{
    constexpr double sr = 48000.0;

    // 1. Out-of-phase 60 Hz tone (100% Side) attenuated strongly (>= 20 dB) by 24 dB/oct 120 Hz HPF
    auto subSide = fixtures::makeSine(60.0, 1.0, sr, 0.5f);
    for (std::size_t i = 0; i < subSide.numFrames(); ++i)
        subSide.right[i] = -subSide.left[i];

    const double preSubSideRms = sideChannelRms(subSide, 12000, 44000);
    RenderParams hpfOnly;
    hpfOnly.widthAmount = 0.0;
    hpfOnly.lowEndMonoSafety = true;
    hpfOnly.lowEndMonoHz = 120.0;
    REQUIRE(applyWidthLane(subSide, hpfOnly, subSide.numFrames()));
    const double postSubSideRms = sideChannelRms(subSide, 12000, 44000);
    const double attenDb = 20.0 * std::log10(std::max(1e-9, postSubSideRms) / preSubSideRms);
    CHECK(attenDb < -20.0);

    // 2. High-band 800 Hz Side signal passes with minimal attenuation (< 1 dB loss)
    auto hiSide = fixtures::makeSine(800.0, 1.0, sr, 0.5f);
    for (std::size_t i = 0; i < hiSide.numFrames(); ++i)
        hiSide.right[i] = -hiSide.left[i];
    const double preHiSide = sideChannelRms(hiSide, 12000, 44000);
    REQUIRE(applyWidthLane(hiSide, hpfOnly, hiSide.numFrames()));
    const double postHiSide = sideChannelRms(hiSide, 12000, 44000);
    CHECK(postHiSide > preHiSide * 0.90);

    // 3. Stereo pad widens from near-mono at start to wide at end
    auto pad = fixtures::makeHarmonicPad(1.5, sr, 0.5f);
    RenderParams wide;
    wide.intensity = 1.0;
    wide.widthAmount = 1.0;
    wide.widthStart = 0.05;
    wide.widthEnd = 1.85;
    wide.curve = CurveType::Linear;
    wide.lowEndMonoSafety = true;
    REQUIRE(applyWidthLane(pad, wide, pad.numFrames()));
    CHECK(sideChannelRms(pad, 55000, 70000) > sideChannelRms(pad, 2000, 14000) * 4.0);

    // 4. Pure-mono source acquires gentle width with zero mono-sum comb cancellation
    auto monoOrig = fixtures::makeSine(1200.0, 0.5, sr, 0.5f);
    auto monoWide = monoOrig;
    REQUIRE(applyWidthLane(monoWide, wide, monoWide.numFrames()));
    CHECK(sideChannelRms(monoWide, 18000, 23000) > 0.01);
    CHECK(monoWide.monoCorrelation() > 0.70);

    // 5. Trailing digital silence remains exact 0.0f
    auto padded = fixtures::makeHarmonicPad(0.5, sr, 0.5f);
    padded.resize(48000, 0.0f);
    REQUIRE(applyWidthLane(padded, wide, 24000));
    CHECK(rangeRms(padded, 24000, 48000) == 0.0);
}

// ==============================================================================
// 5. PresetLibrary: >=10 required presets, JSON save/load, schema v1->v2 migration
// ==============================================================================
TEST_CASE("PresetLibrary: 112 factory presets (12 core + 100 curated), uniqueness, JSON round-trip (FR-43), and v1->v2 migration")
{
    const auto& presets = getFactoryPresets();
    CHECK(presets.size() >= 10U);
    CHECK(presets.size() == 112U);

    // All 10 mandatory preset names from docs/05-roadmap.md must exist verbatim (core 12 first).
    const std::array<const char*, 12> coreNames {
        "Vocal Lift", "Lead Rise", "Drum Roll", "Tape Up", "Air Wash",
        "Dark Tension", "Wide Bloom", "Snare Build", "Noise Climb",
        "Subtle Transition", "Hyper Tape", "Trap Chopper"
    };
    std::set<std::string> uniqueLowerNames;
    for (const auto& pr : presets)
    {
        CHECK(!pr.name.empty());
        CHECK(!pr.category.empty());
        CHECK(!pr.description.empty());
        std::string lower;
        for (char c : pr.name)
        {
            CHECK(static_cast<unsigned char>(c) < 128U);
            lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        uniqueLowerNames.insert(lower);
    }
    CHECK(uniqueLowerNames.size() == presets.size());
    for (std::size_t i = 0; i < coreNames.size(); ++i)
        CHECK(findFactoryPresetIndex(coreNames[i]) == static_cast<int>(i));

    // Pairwise distinctiveness: every single pair of the 112 presets must differ meaningfully.
    auto presetFeatureDist = [](const RenderParams& a, const RenderParams& b) -> double
    {
        auto sq = [](double x) { return x * x; };
        double d2 = 0.0;
        d2 += (a.mode != b.mode) ? 1.0 : 0.0;
        d2 += (a.endBehavior != b.endBehavior) ? 0.45 : 0.0;
        d2 += (a.curve != b.curve) ? 0.25 : 0.0;
        d2 += (a.noiseEnabled != b.noiseEnabled) ? 0.45 : 0.0;
        d2 += (a.noiseEnabled && b.noiseEnabled && a.noiseType != b.noiseType) ? 0.35 : 0.0;
        d2 += ((a.stutterAmount > 0.01) != (b.stutterAmount > 0.01)) ? 0.70 : 0.0;
        d2 += (a.stutterAmount > 0.01 && b.stutterAmount > 0.01 && a.stutterSource != b.stutterSource) ? 0.45 : 0.0;
        d2 += (a.stutterAmount > 0.01 && b.stutterAmount > 0.01 && a.stutterMaxRate != b.stutterMaxRate) ? 0.30 : 0.0;
        d2 += sq((a.pitchStartSemitones - b.pitchStartSemitones) / 12.0);
        d2 += sq((a.pitchEndSemitones - b.pitchEndSemitones) / 12.0);
        d2 += sq(a.intensity - b.intensity);
        d2 += sq(a.stutterAmount - b.stutterAmount);
        d2 += sq(a.filterAmount - b.filterAmount);
        d2 += sq(a.resonance - b.resonance) * 2.0;
        d2 += sq(a.spaceAmount - b.spaceAmount);
        d2 += sq(a.spaceMixBalance - b.spaceMixBalance);
        d2 += sq(a.reverbDecay - b.reverbDecay);
        d2 += sq(a.delayFeedback - b.delayFeedback);
        d2 += sq(a.widthAmount - b.widthAmount);
        d2 += sq((a.widthStart - b.widthStart) / 1.5);
        d2 += sq((a.widthEnd - b.widthEnd) / 2.0);
        d2 += sq(a.noiseAmount - b.noiseAmount);
        d2 += sq(a.curveBend - b.curveBend);
        d2 += sq(a.ampStartGain - b.ampStartGain);
        d2 += sq(a.ampEndGain - b.ampEndGain);
        d2 += sq((a.tailSec - b.tailSec) / 3.5);
        d2 += sq((a.sliceSec - b.sliceSec) / 0.8);
        d2 += sq(a.revTone - b.revTone);
        d2 += sq(a.revShimmer - b.revShimmer);
        d2 += sq(a.revDensity - b.revDensity);
        d2 += sq(std::log2(std::max(20.0, a.hpEndHz) / std::max(20.0, b.hpEndHz)) / 4.0);
        d2 += sq(std::log2(std::max(200.0, a.lpEndHz) / std::max(200.0, b.lpEndHz)) / 4.0);
        return std::sqrt(d2);
    };

    double minPairDist = 1e9;
    for (std::size_t i = 0; i < presets.size(); ++i)
    {
        for (std::size_t j = i + 1U; j < presets.size(); ++j)
            minPairDist = std::min(minPairDist, presetFeatureDist(presets[i].params, presets[j].params));
    }
    CHECK(minPairDist > 0.40);

    // Every factory preset must survive sanitized() and JSON round-trip cleanly.
    for (const auto& pr : presets)
    {
        const RenderParams s = pr.params.sanitized();
        CHECK(s.intensity == doctest::Approx(pr.params.intensity));
        CHECK(s.pitchStartSemitones == doctest::Approx(pr.params.pitchStartSemitones));
        CHECK(s.pitchEndSemitones == doctest::Approx(pr.params.pitchEndSemitones));
        CHECK(s.resonance == doctest::Approx(pr.params.resonance));
        CHECK(s.delayFeedback == doctest::Approx(pr.params.delayFeedback));
        const std::string json = serializePresetJson(pr.params, pr.name);
        RenderParams parsed;
        std::string parsedName;
        REQUIRE(parsePresetJson(json, parsed, &parsedName, nullptr));
        CHECK(parsedName == pr.name);
        CHECK(parsed.mode == pr.params.mode);
        CHECK(parsed.endBehavior == pr.params.endBehavior);
        CHECK(parsed.pitchStartSemitones == doctest::Approx(pr.params.pitchStartSemitones));
        CHECK(parsed.pitchEndSemitones == doctest::Approx(pr.params.pitchEndSemitones));
    }

    // applyPresetToParams preserves user timing, region, batchCount, and seed
    RenderParams user;
    user.bars = 8;
    user.bpm = 174.0;
    user.outputSampleRate = 44100.0;
    user.regionStartSec = 0.5;
    user.regionEndSec = 2.25;
    user.batchCount = 5;
    user.seed = 77;

    const int snareIdx = findFactoryPresetIndex("Snare Build");
    REQUIRE(snareIdx >= 0);
    applyPresetToParams(presets[static_cast<std::size_t>(snareIdx)], user);
    CHECK(user.presetName == "Snare Build");
    CHECK(user.bars == 8);
    CHECK(user.bpm == doctest::Approx(174.0));
    CHECK(user.outputSampleRate == doctest::Approx(44100.0));
    CHECK(user.regionStartSec == doctest::Approx(0.5));
    CHECK(user.regionEndSec == doctest::Approx(2.25));
    CHECK(user.batchCount == 5);
    CHECK(user.seed == 77U);
    CHECK(user.stutterSource == StutterSource::Frozen);
    CHECK(user.stutterAmount > 0.85);

    // Atomic user preset file save/load round-trip (FR-43)
    ScopedTempPresetDir tmp("riseit_phase3_presets_test");
    const auto filePath = tmp.path / "My Custom Riser.json";
    user.delayDivision = DelayDivision::Quarter;
    user.noiseType = NoiseType::Pink;
    user.lowEndMonoSafety = false;
    user.reverbDecay = 0.77;
    const auto saved = saveUserPresetFile(filePath, user, "My Custom Riser");
    REQUIRE(saved.ok);
    REQUIRE(std::filesystem::exists(filePath));

    RenderParams loaded;
    loaded.bars = 2; // should stay 2
    loaded.bpm = 128.0;
    std::string loadedName;
    const auto loadRes = loadUserPresetFile(filePath, loaded, &loadedName);
    REQUIRE(loadRes.ok);
    CHECK(loadedName == "My Custom Riser");
    CHECK(loaded.bars == 2);
    CHECK(loaded.stutterSource == StutterSource::Frozen);
    CHECK(loaded.stutterMaxRate == StutterRate::SixtyFourth);
    CHECK(loaded.delayDivision == DelayDivision::Quarter);
    CHECK(loaded.noiseType == NoiseType::Pink);
    CHECK(loaded.lowEndMonoSafety == false);
    CHECK(loaded.reverbDecay == doctest::Approx(0.77).epsilon(1e-4));

    // Legacy Phase 2 schemaVersion=1 JSON migrates cleanly with Phase 3 lanes bypassed
    const std::string legacyV1 = R"({
        "schemaVersion": 1,
        "presetName": "Old Phase 2",
        "mode": "tape",
        "endBehavior": "cut",
        "params": {
            "intensity": 0.75,
            "pitch": 12.0,
            "filter": 0.6,
            "level": 0.9,
            "advanced": { "curve": "scurve", "curveBend": 0.25, "resonance": 0.3 }
        }
    })";
    RenderParams migrated;
    migrated.stutterAmount = 0.9; // must be reset to neutral 0.0 on v1 load
    migrated.spaceAmount = 0.9;
    migrated.noiseEnabled = true;
    int ver = 0;
    REQUIRE(parsePresetJson(legacyV1, migrated, nullptr, &ver));
    CHECK(ver == 1);
    CHECK(migrated.mode == RiserMode::Tape);
    CHECK(migrated.curve == CurveType::SCurve);
    CHECK(migrated.curveBend == doctest::Approx(0.25));
    CHECK(migrated.stutterAmount == doctest::Approx(0.0));
    CHECK(migrated.spaceAmount == doctest::Approx(0.0));
    CHECK(migrated.widthAmount == doctest::Approx(0.0));
    CHECK(migrated.noiseEnabled == false);
}

// ==============================================================================
// 6. Multi-Lane Deterministic Batch Variations (AD-15, AD-17)
// ==============================================================================
TEST_CASE("Batch Variations: 5-way deterministic multi-lane divergence and exact replay")
{
    const auto& presets = getFactoryPresets();
    const int vocalIdx = findFactoryPresetIndex("Vocal Lift");
    REQUIRE(vocalIdx >= 0);

    RenderParams base;
    base.bars = 1;
    base.bpm = 140.0;
    base.seed = 42;
    applyPresetToParams(presets[static_cast<std::size_t>(vocalIdx)], base);

    auto src = fixtures::makeVocalPhrase(1.0, 48000.0);
    std::vector<std::vector<std::uint8_t>> wavs;
    for (int i = 0; i < 5; ++i)
    {
        const RenderParams vp = makeBatchVariation(base, i);
        const RenderParams vpRepeat = makeBatchVariation(base, i);
        CHECK(vp.seed == base.seed + static_cast<std::uint32_t>(i));
        CHECK(vp.curveBend == doctest::Approx(vpRepeat.curveBend));
        CHECK(vp.spaceAmount == doctest::Approx(vpRepeat.spaceAmount));
        CHECK(vp.widthAmount == doctest::Approx(vpRepeat.widthAmount));

        const auto out = renderOffline(src, vp);
        REQUIRE(out.ok);
        CHECK(out.safety.truePeakDbtp <= -1.0 + 1e-3);
        wavs.push_back(encodeStereoWav24Dithered(out.buffer, true, vp.seed));
    }

    for (std::size_t a = 0; a < wavs.size(); ++a)
    {
        for (std::size_t b = a + 1U; b < wavs.size(); ++b)
            CHECK(wavs[a] != wavs[b]);
    }
}

// ==============================================================================
// 7. 30-Scenario Representative Coverage Matrix (6 genres x 5 sources >= 27/30)
// ==============================================================================
TEST_CASE("Phase 3 Coverage Matrix: 30 representative scenarios (6 genres x 5 sources, target >= 27/30)")
{
    constexpr double sr = 48000.0;
    const auto srcVocal = fixtures::makeVocalPhrase(2.0, sr);
    const auto srcSynth = fixtures::makeSynthStab(2.0, sr);
    const auto srcDrums = fixtures::makePercussiveLoop(2.0, sr, 4.0);
    const auto srcNoise = fixtures::makeTextureField(2.0, sr);
    const auto srcMix   = fixtures::makeFullMixExcerpt(2.0, sr);

    const std::array<const StereoAudioBuffer*, 5> sources {
        &srcVocal, &srcSynth, &srcDrums, &srcNoise, &srcMix
    };

    struct GenreSpec
    {
        const char* name;
        double bpm;
        int bars;
        std::array<const char*, 5> presetsBySource; // Vocal, Synth, Drums, Noise, FullMix
    };

    // Keep bars compact (1-4) inside unit test so the full 30-render matrix runs fast in CI
    // while covering representative genre BPMs (124..174), all 12 factory presets,
    // both Stretch & Tape, Cut & Ring, Stutter Moving & Frozen, White & Pink noise!
    const std::array<GenreSpec, 6> genres {{
        { "House / Tech House",       126.0, 2, {{ "Vocal Lift",   "Lead Rise",    "Drum Roll",   "Noise Climb", "Subtle Transition" }} },
        { "Melodic Techno / Prog",    124.0, 2, {{ "Air Wash",     "Dark Tension", "Drum Roll",   "Wide Bloom",  "Subtle Transition" }} },
        { "Trance",                   138.0, 2, {{ "Vocal Lift",   "Lead Rise",    "Snare Build", "Air Wash",    "Wide Bloom"        }} },
        { "Hip-hop / Trap",           140.0, 2, {{ "Trap Chopper", "Tape Up",      "Snare Build", "Noise Climb", "Subtle Transition" }} },
        { "Drum & Bass",              174.0, 2, {{ "Vocal Lift",   "Hyper Tape",   "Drum Roll",   "Noise Climb", "Tape Up"           }} },
        { "Dubstep / Bass Music",     150.0, 2, {{ "Dark Tension", "Hyper Tape",   "Snare Build", "Noise Climb", "Trap Chopper"      }} },
    }};

    const auto& presets = getFactoryPresets();
    int passed = 0;
    int total = 0;

    for (std::size_t g = 0; g < genres.size(); ++g)
    {
        for (std::size_t s = 0; s < sources.size(); ++s)
        {
            ++total;
            const int pIdx = findFactoryPresetIndex(genres[g].presetsBySource[s]);
            REQUIRE(pIdx >= 0);

            RenderParams p;
            p.bars = genres[g].bars;
            p.bpm = genres[g].bpm;
            p.outputSampleRate = sr;
            p.seed = static_cast<std::uint32_t>(100U + g * 10U + s);
            applyPresetToParams(presets[static_cast<std::size_t>(pIdx)], p);

            const auto res = renderOffline(*sources[s], p);
            const auto expBuild = static_cast<std::size_t>(buildSampleCount(p.bars, p.bpm, sr));
            const auto expTotal = static_cast<std::size_t>(
                totalSampleCount(p.bars, p.bpm, sr, p.endBehavior, p.tailSec));

            bool ok = res.ok
                      && res.buildFrames == expBuild
                      && res.totalFrames == expTotal
                      && res.buffer.allFinite()
                      && !res.buffer.isSilent()
                      && res.safety.samplePeakDbfs <= -1.0 + 1e-3
                      && res.safety.truePeakDbtp <= -1.0 + 1e-3
                      && res.buffer.meanDcOffset() < 0.015
                      && res.buffer.left.front() == 0.0f
                      && res.buffer.right.front() == 0.0f
                      && res.buffer.left.back() == 0.0f
                      && res.buffer.right.back() == 0.0f
                      && res.buffer.monoCorrelation() >= 0.0;

            // Dynamic build rise check: final quarter of build carries more energy than first quarter.
            const double q1 = rangeRms(res.buffer, 0U, expBuild / 4U);
            const double q4 = rangeRms(res.buffer, (expBuild * 3U) / 4U, expBuild);
            ok = ok && (q4 > q1 * 1.15);

            // Ring tail check when Space is enabled.
            if (p.endBehavior == EndBehavior::Ring && p.spaceAmount > 0.1)
            {
                const double tailEarly = rangeRms(res.buffer, expBuild + 256U, std::min(expTotal, expBuild + 16000U));
                const double tailEnd = rangeRms(res.buffer, expTotal - std::min<std::size_t>(8000U, expTotal - expBuild), expTotal);
                ok = ok && (tailEarly > 0.002) && (tailEnd < tailEarly);
            }

            if (ok)
                ++passed;
            else
                MESSAGE("Matrix scenario failed: " << std::string(genres[g].name) << " x src=" << s
                        << " preset=" << p.presetName
                        << " peak=" << res.safety.samplePeakDbfs
                        << " tp=" << res.safety.truePeakDbtp
                        << " corr=" << res.buffer.monoCorrelation()
                        << " q1=" << q1 << " q4=" << q4);
        }
    }

    CHECK(total == 30);
    CHECK(passed >= 27);
    CHECK(passed == 30);
}

TEST_CASE("Curated 100 presets: render safety across all 13 categories including downlifters and extremes")
{
    constexpr double sr = 44100.0;
    const auto src = fixtures::makeVocalPhrase(1.5, sr);
    const auto& presets = getFactoryPresets();

    const std::array<const char*, 16> spotlight {{
        "Ghost Harmony",        // Vocal (-12 -> +12 st, long Ring)
        "Acid 303 Scream",      // Synth (high resonance 0.78, Cut)
        "Machine Gun 1/64",     // Drums (100% frozen 1/64 roll)
        "Vinyl Spin-Up",        // Tape (-12 -> 0 st spin-up)
        "Analog Deck Revive",   // Tape (-24 -> 0 st deep revive)
        "Oceanic Swell",        // Atmosphere (0 -> 0 st pure pink surf + hall)
        "Late Rush Panic",      // Tension (extreme bend +0.82 + 1/32)
        "Mono Collapse Drop",   // Stereo (reverse width 1.50 -> 0.05)
        "Phased Whistle Wash",  // Noise (resonance 0.82 whistling white sweep)
        "Tearout Shredder",     // Bass (+24 st moving 1/64 + white noise)
        "Drill Slide Rise",     // Trap (Tape +15 st glide)
        "Clean Filter Open",    // Utility (pure LP open, 0 st)
        "Dry Octave Pure",      // Utility (pure Stretch +12 st, all FX off)
        "Sci-Fi Hyperdrive",    // Cinematic (Tape -5 -> +24 st + 1/64)
        "Tape Stop Brake",      // Downlifter (Tape 0 -> -24 st fade-out)
        "Reverse Air Fall",     // Downlifter (Stretch +12 -> -7 st LP close Ring)
    }};

    for (const char* name : spotlight)
    {
        const int idx = findFactoryPresetIndex(name);
        REQUIRE_MESSAGE(idx >= 12, "Missing curated preset: " << name);

        RenderParams p;
        p.bars = 1;
        p.bpm = 160.0; // compact 1.5 s build for fast CI verification
        p.outputSampleRate = sr;
        applyPresetToParams(presets[static_cast<std::size_t>(idx)], p);

        const auto res = renderOffline(src, p);
        REQUIRE_MESSAGE(res.ok, "Render failed for: " << name);
        CHECK(res.buffer.allFinite());
        CHECK(!res.buffer.isSilent());
        CHECK(res.safety.samplePeakDbfs <= -1.0 + 1e-3);
        CHECK(res.safety.truePeakDbtp <= -1.0 + 1e-3);
        CHECK(res.safety.samplePeakDbfs > -30.0);
        CHECK(res.buffer.left.front() == 0.0f);
        CHECK(res.buffer.right.front() == 0.0f);
        CHECK(res.buffer.left.back() == 0.0f);
        CHECK(res.buffer.right.back() == 0.0f);

        // Downlifters invert the envelope: first quarter must carry more energy than final build quarter.
        if (presets[static_cast<std::size_t>(idx)].category == "Downlifter")
        {
            const std::size_t buildFrames = res.buildFrames;
            const double q1 = rangeRms(res.buffer, 0U, buildFrames / 4U);
            const double q4 = rangeRms(res.buffer, (buildFrames * 3U) / 4U, buildFrames);
            CHECK_MESSAGE(q1 > q4 * 1.3, "Expected falling envelope for " << name << " q1=" << q1 << " q4=" << q4);
        }
    }
}

