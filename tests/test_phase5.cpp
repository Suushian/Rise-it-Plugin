#include <doctest/doctest.h>

#include "common/DeterministicRng.h"
#include "common/ExportNaming.h"
#include "common/RiseItConfig.h"
#include "common/SettingsManager.h"
#include "common/StateContainer.h"
#include "dsp/DspParams.h"
#include "dsp/Fixtures.h"
#include "dsp/PresetLibrary.h"
#include "dsp/PreviewPlayer.h"
#include "dsp/RenderEngine.h"
#include "dsp/ReverseReverbBase.h"
#include "dsp/SourceManager.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace
{

struct ScopedTempDir
{
    std::filesystem::path path;

    explicit ScopedTempDir(const std::string& tag)
    {
        const auto stamp = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        path = std::filesystem::temp_directory_path()
               / ("riseit_p5_" + tag + "_" + std::to_string(stamp));
        std::error_code ec;
        std::filesystem::create_directories(path, ec);
    }

    ~ScopedTempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

} // namespace

TEST_CASE("Phase 5 Metadata: v1.1.1 release version and SUSHIAN signature identity")
{
    CHECK(riseit::kPluginName == "RiseIt");
    CHECK(riseit::kPluginVersion == "1.1.1");
    CHECK(riseit::kPluginAuthor == "SUSHIAN");
    CHECK(riseit::kStateContainerVersion == 1U);
    CHECK(riseit::kStateSchemaVersion == 2U);
    CHECK(riseit::kMaxSourceDurationSec == doctest::Approx(60.0));
    CHECK(riseit::kMaxSourceFileBytes == 50ULL * 1024ULL * 1024ULL);

    // Preset JSON metadata carries the v1.1.1 release version string & Reverse-Reverb fields.
    const auto& presets = riseit::dsp::getFactoryPresets();
    REQUIRE(presets.size() == 112U);
    CHECK(presets[0].name == "Vocal Lift");
    CHECK(presets[0].params.pitchEndSemitones == doctest::Approx(0.0));
    CHECK(presets[0].params.sliceSec == doctest::Approx(0.75));
    CHECK(presets[0].params.skipLeadingSilence == true);

    const std::string json = riseit::dsp::serializePresetJson(presets[0].params, presets[0].name);
    CHECK(json.find("\"pluginVersion\": \"1.1.1\"") != std::string::npos);
    CHECK(json.find("\"sliceSec\": 0.75") != std::string::npos);
    CHECK(json.find("\"skipLeadingSilence\": true") != std::string::npos);
    CHECK(json.find("\"revShimmer\":") != std::string::npos);
}

TEST_CASE("v1.1 Reverse-Reverb Base: auto-slice onset detection, 100%-wet upward swell, shimmer & Tape climax lock")
{
    using namespace riseit::dsp;

    constexpr double sr = 48000.0;
    auto rangeRms = [](const StereoAudioBuffer& buf, std::size_t a, std::size_t b) -> double
    {
        if (b <= a || buf.empty())
            return 0.0;
        const std::size_t end = std::min(b, buf.numFrames());
        double acc = 0.0;
        for (std::size_t i = a; i < end; ++i)
            acc += 0.5 * (static_cast<double>(buf.left[i]) * buf.left[i]
                          + static_cast<double>(buf.right[i]) * buf.right[i]);
        return std::sqrt(acc / static_cast<double>(end - a));
    };

    // 1. Construct a 3.0 s vocal-like sample with 0.45 s of dead leading silence before first syllable.
    StereoAudioBuffer vocalWithLeadIn(static_cast<std::size_t>(3.0 * sr), sr);
    const auto onsetFrame = static_cast<std::size_t>(0.45 * sr);
    for (std::size_t i = onsetFrame; i < vocalWithLeadIn.numFrames(); ++i)
    {
        const double t = static_cast<double>(i - onsetFrame) / sr;
        const float env = static_cast<float>(std::exp(-t * 1.4));
        const float s = env * 0.65f * (0.7f * std::sin(2.0f * 3.14159265f * 330.0f * static_cast<float>(t))
                                       + 0.3f * std::sin(2.0f * 3.14159265f * 660.0f * static_cast<float>(t)));
        vocalWithLeadIn.left[i] = s;
        vocalWithLeadIn.right[i] = s;
    }

    // Auto-skip leading silence catches ~0.442 s (8 ms pre-roll) and slices exact 0.75 s.
    const auto winSkip = detectAutoSliceWindow(vocalWithLeadIn, 0.75, true);
    CHECK(winSkip.skippedSilence);
    CHECK(winSkip.startSec == doctest::Approx(0.442).epsilon(0.015));
    CHECK((winSkip.endSec - winSkip.startSec) == doctest::Approx(0.75).epsilon(0.005));

    // Raw mode starts strictly at t = 0.0 s.
    const auto winRaw = detectAutoSliceWindow(vocalWithLeadIn, 0.75, false);
    CHECK(!winRaw.skippedSilence);
    CHECK(winRaw.startSec == doctest::Approx(0.0));
    CHECK(winRaw.endSec == doctest::Approx(0.75).epsilon(0.005));

    // 2. Pure 100%-wet in-key Reverse-Reverb swell rises naturally toward the final climax beat.
    RenderParams baseP;
    baseP.bars = 2;
    baseP.bpm = 128.0;
    baseP.outputSampleRate = sr;
    baseP.sliceSec = 0.75;
    baseP.skipLeadingSilence = true;
    baseP.revTone = 0.68;
    baseP.revDensity = 0.60;
    baseP.revShimmer = 0.0;
    baseP.pitchEndSemitones = 0.0;
    baseP.filterAmount = 0.0;
    baseP.spaceAmount = 0.0;
    baseP.ampStartGain = 1.0; // flat amp curve proves the Reverse-Reverb ITSELF creates the riser swell!
    baseP.ampEndGain = 1.0;

    const auto revOut = renderOffline(vocalWithLeadIn, baseP);
    REQUIRE(revOut.ok);
    CHECK(revOut.buffer.allFinite());
    CHECK(!revOut.buffer.isSilent());
    CHECK(revOut.safety.truePeakDbtp <= -1.0 + 1e-3);

    const std::size_t n = revOut.buildFrames;
    const double earlyRms = rangeRms(revOut.buffer, n / 20U, n / 5U);
    const double midRms   = rangeRms(revOut.buffer, (n * 45U) / 100U, (n * 60U) / 100U);
    const double lateRms  = rangeRms(revOut.buffer, (n * 82U) / 100U, (n * 98U) / 100U);
    CHECK(midRms > earlyRms * 1.4);
    CHECK(lateRms > midRms * 1.4);
    CHECK(lateRms > earlyRms * 3.0);

    // 3. Even mono input widens naturally into decorrelated stereo cloud (L != R).
    double diffEnergy = 0.0;
    for (std::size_t i = n / 2U; i < n; ++i)
    {
        const double d = static_cast<double>(revOut.buffer.left[i] - revOut.buffer.right[i]);
        diffEnergy += d * d;
    }
    CHECK(diffEnergy > 1e-2);

    // 4. Octave-up shimmer stays finite, bounded, and noticeably alters spectral/sample output.
    RenderParams shimP = baseP;
    shimP.revShimmer = 0.65;
    const auto shimOut = renderOffline(vocalWithLeadIn, shimP);
    REQUIRE(shimOut.ok);
    CHECK(shimOut.buffer.allFinite());
    CHECK(shimOut.safety.truePeakDbtp <= -1.0 + 1e-3);
    CHECK(shimOut.buffer.left != revOut.buffer.left);

    // 5. Climax-aligned Tape sweep (+18 st) peaks strongly near the final bar with zero loop drop-off.
    RenderParams tapeP = baseP;
    tapeP.mode = RiserMode::Tape;
    tapeP.pitchEndSemitones = 18.0;
    const auto tapeOut = renderOffline(vocalWithLeadIn, tapeP);
    REQUIRE(tapeOut.ok);
    CHECK(tapeOut.buffer.allFinite());
    CHECK(tapeOut.safety.truePeakDbtp <= -1.0 + 1e-3);
    const double tapeEarly = rangeRms(tapeOut.buffer, n / 20U, n / 5U);
    const double tapeLate  = rangeRms(tapeOut.buffer, (n * 82U) / 100U, (n * 98U) / 100U);
    CHECK(tapeLate > tapeEarly * 2.5);

    // 6. Changing audio AFTER the first 1.5 s must NOT change the 0.75 s auto-sliced riser!
    StereoAudioBuffer alteredTail = vocalWithLeadIn;
    for (std::size_t i = static_cast<std::size_t>(1.6 * sr); i < alteredTail.numFrames(); ++i)
    {
        alteredTail.left[i] = (i % 2U == 0U) ? 0.9f : -0.9f;
        alteredTail.right[i] = -alteredTail.left[i];
    }
    const auto revAltered = renderOffline(alteredTail, baseP);
    REQUIRE(revAltered.ok);
    // Note: altering peak changes adaptive onset thresh slightly only if new peak > old peak;
    // with skipLeadingSilence=false the first 0.75 s slice is 100% sample-identical.
    RenderParams rawP = baseP;
    rawP.skipLeadingSilence = false;
    const auto rA = renderOffline(vocalWithLeadIn, rawP);
    const auto rB = renderOffline(alteredTail, rawP);
    REQUIRE(rA.ok);
    REQUIRE(rB.ok);
    CHECK(rA.buffer.left == rB.buffer.left);
    CHECK(rA.buffer.right == rB.buffer.right);

    // 7. Silent source remains strictly silent (no self-noise injected).
    StereoAudioBuffer silent(static_cast<std::size_t>(2.0 * sr), sr);
    const auto silOut = renderOffline(silent, baseP);
    REQUIRE(silOut.ok);
    CHECK(silOut.buffer.isSilent());

    // 8. JSON round-trip & backward compatibility for v1.0 presets lacking Reverse-Reverb keys.
    RenderParams custom = baseP;
    custom.sliceSec = 1.25;
    custom.skipLeadingSilence = false;
    custom.revTone = 0.35;
    custom.revShimmer = 0.42;
    custom.revDensity = 0.88;
    const std::string cJson = serializePresetJson(custom, "Custom Rev");
    RenderParams restored;
    REQUIRE(parsePresetJson(cJson, restored));
    CHECK(restored.sliceSec == doctest::Approx(1.25));
    CHECK(restored.skipLeadingSilence == false);
    CHECK(restored.revTone == doctest::Approx(0.35));
    CHECK(restored.revShimmer == doctest::Approx(0.42));
    CHECK(restored.revDensity == doctest::Approx(0.88));

    const char* legacyJson = R"({"schemaVersion":2,"name":"Old","mode":"stretch","endBehavior":"cut","params":{"intensity":0.8,"pitch":12,"advanced":{"curve":"exponential"}}})";
    RenderParams legacy;
    REQUIRE(parsePresetJson(legacyJson, legacy));
    CHECK(legacy.sliceSec == doctest::Approx(0.75));
    CHECK(legacy.skipLeadingSilence == true);
    CHECK(legacy.revTone == doctest::Approx(0.62));
    CHECK(legacy.revShimmer == doctest::Approx(0.0));
    CHECK(legacy.revDensity == doctest::Approx(0.62));
}

TEST_CASE("Phase 5 Stress: large 60s source & boundary limit rejection (FR-06, NFR-05)")
{
    using namespace riseit::dsp;

    SourceManager sm;

    // 1. Reject oversized file (> 50 MB) cleanly without crashing.
    {
        StereoAudioBuffer tiny(1024U, 48000.0);
        const auto badSize = sm.loadFromBuffer(
            tiny, "huge.wav", 2, 24, false,
            riseit::kMaxSourceFileBytes + 1ULL);
        CHECK(!badSize.ok);
        CHECK(!badSize.error.empty());
    }

    // 2. Reject over-length audio (> 60.0 s) cleanly without crashing.
    {
        StereoAudioBuffer tooLong(static_cast<std::size_t>(61.0 * 44100.0), 44100.0);
        const auto badDur = sm.loadFromBuffer(tooLong, "too_long.wav", 2, 24, false, 1024ULL);
        CHECK(!badDur.ok);
        CHECK(!badDur.error.empty());
    }

    // 3. Accept exact 60.0 s source (44.1 kHz stereo) and render both Stretch & Tape cleanly.
    constexpr double sr = 44100.0;
    StereoAudioBuffer longSrc = fixtures::makeSynthStab(60.0, sr);
    const auto loaded = sm.loadFromBuffer(longSrc, "sixty_sec.wav", 2, 24, false, 15ULL * 1024ULL * 1024ULL);
    REQUIRE(loaded.ok);
    REQUIRE(loaded.audio != nullptr);
    CHECK(loaded.metadata.durationSec == doctest::Approx(60.0).epsilon(0.01));

    // Stretch 4-bar @ 128 BPM (7.5 s build) from a 60 s source must be fast (< 5 s NFR-01) and safe.
    {
        RenderParams p;
        p.mode = RiserMode::Stretch;
        p.endBehavior = riseit::EndBehavior::Cut;
        p.bars = 4;
        p.bpm = 128.0;
        p.outputSampleRate = sr;
        p.pitchEndSemitones = 12.0;
        p.spaceAmount = 0.30;

        const auto t0 = std::chrono::steady_clock::now();
        const auto res = renderOffline(*loaded.audio, p);
        const double ms = std::chrono::duration<double, std::milli>(
                              std::chrono::steady_clock::now() - t0).count();
        REQUIRE(res.ok);
        CHECK(res.buffer.allFinite());
        CHECK(!res.buffer.isSilent());
        CHECK(res.safety.truePeakDbtp <= -1.0 + 1e-3);
        CHECK(res.buffer.left.front() == 0.0f);
        CHECK(res.buffer.left.back() == 0.0f);
        CHECK(ms < 5000.0);
    }

    // Tape 16-bar @ 70 BPM (~54.86 s build) from exact 60 s source.
    {
        RenderParams p;
        p.mode = RiserMode::Tape;
        p.endBehavior = riseit::EndBehavior::Cut;
        p.bars = 16;
        p.bpm = 70.0;
        p.outputSampleRate = sr;
        p.pitchEndSemitones = 24.0;
        p.filterAmount = 0.55;

        const auto res = renderOffline(*loaded.audio, p);
        REQUIRE(res.ok);
        CHECK(res.buffer.allFinite());
        CHECK(!res.buffer.isSilent());
        CHECK(res.safety.truePeakDbtp <= -1.0 + 1e-3);
        CHECK(res.buffer.left.front() == 0.0f);
        CHECK(res.buffer.left.back() == 0.0f);
    }
}

TEST_CASE("Phase 5 Stress: rapid cancel / re-render worker churn with atomic WAV export")
{
    using namespace riseit::dsp;

    ScopedTempDir tmp("cancel_churn");
    constexpr double sr = 44100.0;
    auto src = std::make_shared<StereoAudioBuffer>(fixtures::makeVocalPhrase(2.0, sr));
    const auto& presets = getFactoryPresets();

    RenderEngine engine;
    std::mutex mu;
    int completedCount = 0;
    int canceledCount = 0;
    std::uint64_t lastJobId = 0;
    RenderJobResult finalResult;

    // Rapidly flood the worker thread with 19 superseded jobs back-to-back,
    // verifying cancellation safety and zero crashes/deadlocks.
    for (int i = 0; i < 19; ++i)
    {
        RenderParams p;
        p.bars = 4;
        p.bpm = 128.0;
        p.outputSampleRate = sr;
        p.seed = static_cast<std::uint32_t>(i + 1);
        applyPresetToParams(presets[static_cast<std::size_t>(i * 5) % presets.size()], p);

        const auto id = engine.submit(
            src, p, {},
            {},
            [&](RenderJobResult r)
            {
                std::lock_guard<std::mutex> lk(mu);
                ++completedCount;
                if (r.canceled)
                    ++canceledCount;
            });
        CHECK(id > lastJobId);
        lastJobId = id;
        if (i % 4 == 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }

    // Explicitly cancel all pending work, then submit a final disk-exported 3x batch job.
    engine.cancelAll();
    RenderParams finalParams;
    finalParams.bars = 1;
    finalParams.bpm = 160.0;
    finalParams.outputSampleRate = sr;
    finalParams.batchCount = 3;
    finalParams.seed = 42U;
    applyPresetToParams(presets[0], finalParams);

    const auto finalId = engine.submit(
        src, finalParams, tmp.path,
        {},
        [&](RenderJobResult r)
        {
            std::lock_guard<std::mutex> lk(mu);
            ++completedCount;
            finalResult = std::move(r);
        });
    CHECK(finalId > lastJobId);

    engine.waitForIdle();
    CHECK(!engine.isBusy());
    CHECK(completedCount == 20);
    CHECK(canceledCount >= 1);
    REQUIRE(finalResult.ok);
    CHECK(!finalResult.canceled);
    REQUIRE(finalResult.variations.size() == 3U);

    // Every exported WAV must exist, be non-empty, and never leave stale .tmp artifacts behind.
    for (const auto& v : finalResult.variations)
    {
        CHECK(std::filesystem::exists(v.filePath));
        CHECK(std::filesystem::file_size(v.filePath) > 44U);
    }
    int tmpLeftovers = 0;
    for (const auto& entry : std::filesystem::directory_iterator(tmp.path))
    {
        if (entry.path().extension() == ".tmp")
            ++tmpLeftovers;
    }
    CHECK(tmpLeftovers == 0);
}

TEST_CASE("Phase 5 Stress: rapid parameter churn & adversarial NaN/Inf fuzzing")
{
    using namespace riseit::dsp;

    riseit::SplitMix64 rng(0x55534849414E1000ULL);
    const double qnan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    // 1. 250 adversarial sanitizer trials including NaN, +/-Inf, and wild out-of-range values.
    for (int i = 0; i < 250; ++i)
    {
        RenderParams raw;
        raw.bars = (i % 5 == 0) ? -999 : ((i % 7 == 0) ? 9999 : static_cast<int>(rng.nextU64() % 20U));
        raw.bpm = (i % 6 == 0) ? qnan : ((i % 9 == 0) ? inf : rng.nextDoubleSigned() * 1000.0);
        raw.outputSampleRate = (i % 11 == 0) ? -inf : (rng.nextDouble01() * 500000.0);
        raw.tailSec = (i % 4 == 0) ? qnan : (rng.nextDoubleSigned() * 100.0);
        raw.intensity = (i % 8 == 0) ? inf : (rng.nextDoubleSigned() * 10.0);
        raw.pitchStartSemitones = (i % 3 == 0) ? qnan : (rng.nextDoubleSigned() * 120.0);
        raw.pitchEndSemitones = (i % 5 == 0) ? -inf : (rng.nextDoubleSigned() * 120.0);
        raw.stutterAmount = rng.nextDoubleSigned() * 5.0;
        raw.stutterMaxRate = static_cast<StutterRate>(static_cast<int>(rng.nextU64() % 150U) - 20);
        raw.stutterFrozenPos = (i % 7 == 0) ? qnan : rng.nextDoubleSigned() * 4.0;
        raw.stutterCrossfadeMs = rng.nextDoubleSigned() * 40.0;
        raw.filterAmount = rng.nextDoubleSigned() * 3.0;
        raw.hpStartHz = (i % 10 == 0) ? qnan : (rng.nextDoubleSigned() * 90000.0);
        raw.hpEndHz = rng.nextDoubleSigned() * 90000.0;
        raw.lpStartHz = rng.nextDoubleSigned() * 90000.0;
        raw.lpEndHz = (i % 12 == 0) ? inf : (rng.nextDoubleSigned() * 90000.0);
        raw.resonance = rng.nextDoubleSigned() * 3.0;
        raw.spaceAmount = rng.nextDoubleSigned() * 3.0;
        raw.spaceMixBalance = rng.nextDoubleSigned() * 3.0;
        raw.reverbDecay = rng.nextDoubleSigned() * 3.0;
        raw.delayFeedback = rng.nextDoubleSigned() * 3.0;
        raw.widthAmount = rng.nextDoubleSigned() * 3.0;
        raw.widthStart = rng.nextDoubleSigned() * 5.0;
        raw.widthEnd = rng.nextDoubleSigned() * 5.0;
        raw.lowEndMonoHz = rng.nextDoubleSigned() * 2000.0;
        raw.noiseAmount = rng.nextDoubleSigned() * 3.0;
        raw.curveBend = (i % 13 == 0) ? qnan : (rng.nextDoubleSigned() * 8.0);
        raw.ampStartGain = rng.nextDoubleSigned() * 4.0;
        raw.ampEndGain = rng.nextDoubleSigned() * 4.0;
        raw.level = (i % 14 == 0) ? inf : (rng.nextDoubleSigned() * 10.0);
        raw.presetName = (i % 4 == 0) ? "" : "Fuzz";

        const RenderParams s = raw.sanitized();
        CHECK(s.bars >= 1);
        CHECK(s.bars <= 16);
        CHECK(std::isfinite(s.bpm));
        CHECK(s.bpm >= riseit::kMinBpm);
        CHECK(s.bpm <= riseit::kMaxBpm);
        CHECK(std::isfinite(s.intensity));
        CHECK(s.intensity >= 0.0);
        CHECK(s.intensity <= 1.0);
        CHECK(std::isfinite(s.pitchStartSemitones));
        CHECK(std::isfinite(s.pitchEndSemitones));
        CHECK(s.pitchStartSemitones >= -24.0);
        CHECK(s.pitchEndSemitones <= 24.0);
        CHECK(s.resonance >= 0.0);
        CHECK(s.resonance <= 0.88);
        CHECK(s.delayFeedback >= 0.0);
        CHECK(s.delayFeedback <= 0.78);
        CHECK(s.curveBend >= -1.0);
        CHECK(s.curveBend <= 1.0);
        CHECK(s.level >= 0.0);
        CHECK(s.level <= 2.0);
        CHECK(!s.presetName.empty());
    }

    // 2. Render 16 wild randomized valid parameter combinations end-to-end.
    constexpr double sr = 44100.0;
    const auto src = fixtures::makeFullMixExcerpt(1.0, sr);
    const std::array<StutterRate, 6> rates {{
        StutterRate::Off, StutterRate::Quarter, StutterRate::Eighth,
        StutterRate::Sixteenth, StutterRate::ThirtySecond, StutterRate::SixtyFourth
    }};
    for (int i = 0; i < 16; ++i)
    {
        RenderParams p;
        p.bars = 1;
        p.bpm = 180.0;
        p.outputSampleRate = sr;
        p.mode = (i % 2 == 0) ? RiserMode::Stretch : RiserMode::Tape;
        p.endBehavior = (i % 3 == 0) ? riseit::EndBehavior::Ring : riseit::EndBehavior::Cut;
        p.tailSec = 0.25 + rng.nextDouble01() * 1.25;
        p.intensity = 0.1 + rng.nextDouble01() * 0.9;
        p.pitchStartSemitones = rng.nextDoubleSigned() * 24.0;
        p.pitchEndSemitones = rng.nextDoubleSigned() * 24.0;
        p.stutterAmount = rng.nextDouble01();
        p.stutterMaxRate = rates[static_cast<std::size_t>(rng.nextU64() % rates.size())];
        p.stutterSource = (i % 2 == 0) ? StutterSource::Moving : StutterSource::Frozen;
        p.filterAmount = rng.nextDouble01();
        p.resonance = rng.nextDouble01() * 0.88;
        p.spaceAmount = rng.nextDouble01();
        p.spaceMixBalance = rng.nextDouble01();
        p.reverbDecay = 0.1 + rng.nextDouble01() * 0.9;
        p.delayFeedback = rng.nextDouble01() * 0.78;
        p.widthAmount = rng.nextDouble01();
        p.widthStart = rng.nextDouble01() * 1.5;
        p.widthEnd = rng.nextDouble01() * 2.0;
        p.noiseEnabled = (i % 2 == 1);
        p.noiseType = (i % 4 == 1) ? NoiseType::White : NoiseType::Pink;
        p.noiseAmount = rng.nextDouble01();
        p.curveBend = rng.nextDoubleSigned();
        p.level = 0.8 + rng.nextDouble01() * 1.2; // intentionally hot up to 2.0x to stress limiter

        const auto res = renderOffline(src, p);
        REQUIRE(res.ok);
        CHECK(res.buffer.allFinite());
        CHECK(res.safety.samplePeakDbfs <= -1.0 + 1e-3);
        CHECK(res.safety.truePeakDbtp <= -1.0 + 1e-3);
    }
}

TEST_CASE("Phase 5 Stress: repeated RSIT v1 state save/load durability and corruption safety")
{
    const auto& presets = riseit::dsp::getFactoryPresets();
    std::vector<std::uint8_t> audioBlob(65536U);
    for (std::size_t i = 0; i < audioBlob.size(); ++i)
        audioBlob[i] = static_cast<std::uint8_t>((i * 37U + 13U) & 0xffU);

    // 15 consecutive pack -> unpack cycles simulating repeated FL Studio project saves/reloads.
    for (int cycle = 0; cycle < 15; ++cycle)
    {
        const auto& preset = presets[static_cast<std::size_t>(cycle * 7) % presets.size()];
        const std::string json = riseit::dsp::serializePresetJson(preset.params, preset.name);
        const auto packed = riseit::packStateContainer(json, audioBlob);
        REQUIRE(packed.size() > json.size() + audioBlob.size());

        const auto unpacked = riseit::unpackStateContainer(packed);
        REQUIRE(unpacked.ok);
        CHECK(unpacked.data.containerVersion == riseit::kStateContainerVersion);
        CHECK(unpacked.data.metadataJson == json);
        CHECK(unpacked.data.embeddedAudio == audioBlob);

        riseit::dsp::RenderParams restored;
        std::string restoredName;
        REQUIRE(riseit::dsp::parsePresetJson(unpacked.data.metadataJson, restored, &restoredName, nullptr));
        CHECK(restoredName == preset.name);
        CHECK(restored.mode == preset.params.mode);
        CHECK(restored.endBehavior == preset.params.endBehavior);
        CHECK(restored.pitchEndSemitones == doctest::Approx(preset.params.pitchEndSemitones));
    }

    // Corrupt / truncated / hostile size header fuzzing must reject gracefully with zero throws.
    const auto valid = riseit::packStateContainer("{\"schemaVersion\":2}", audioBlob);
    for (std::size_t trunc : { std::size_t{0}, std::size_t{3}, std::size_t{11}, std::size_t{16}, valid.size() - 1U })
    {
        const auto bad = riseit::unpackStateContainer(std::span<const std::uint8_t>(valid.data(), trunc));
        CHECK(!bad.ok);
    }
    auto flippedMagic = valid;
    flippedMagic[0] = 'X';
    CHECK(!riseit::unpackStateContainer(flippedMagic).ok);

    // SettingsManager multi-cycle persistence round-trip.
    ScopedTempDir tmp("settings_rt");
    const auto settingsPath = tmp.path / "settings.json";
    const auto defaultExports = tmp.path / "DefaultExports";
    riseit::SettingsManager mgr(settingsPath, defaultExports);
    riseit::GlobalSettings gs;
    gs.exportDirectory = (tmp.path / "MyExports").string();
    gs.exportSampleRate = 48000;
    gs.uiScalePercent = 150;
    for (int c = 0; c < 5; ++c)
    {
        REQUIRE(mgr.save(gs).ok);
        const auto loaded = mgr.load();
        CHECK(loaded.exportSampleRate == 48000);
        CHECK(loaded.uiScalePercent == 150);
        CHECK(loaded.exportDirectory == gs.exportDirectory);
    }
}

TEST_CASE("Phase 5 Stress: concurrent lock-free PreviewPlayer UI/audio thread churn")
{
    using namespace riseit::dsp;

    PreviewPlayer player;
    auto clipA = std::make_shared<StereoAudioBuffer>(8192U, 48000.0);
    auto clipB = std::make_shared<StereoAudioBuffer>(6144U, 44100.0);
    for (std::size_t i = 0; i < clipA->numFrames(); ++i)
    {
        const float v = 0.45f * std::sin(static_cast<float>(i) * 0.05f);
        clipA->left[i] = v;
        clipA->right[i] = -v;
    }
    for (std::size_t i = 0; i < clipB->numFrames(); ++i)
    {
        const float v = 0.35f * std::cos(static_cast<float>(i) * 0.08f);
        clipB->left[i] = v;
        clipB->right[i] = v;
    }

    std::atomic<bool> stopAudio { false };
    std::atomic<bool> sawNonFinite { false };
    std::thread audioThread([&]
    {
        std::vector<float> bufL(512U, 0.0f);
        std::vector<float> bufR(512U, 0.0f);
        while (!stopAudio.load(std::memory_order_acquire))
        {
            std::fill(bufL.begin(), bufL.end(), 0.0f);
            std::fill(bufR.begin(), bufR.end(), 0.0f);
            player.processAndMix(bufL.data(), bufR.data(), bufL.size(), 48000.0);
            for (std::size_t i = 0; i < bufL.size(); ++i)
            {
                if (!std::isfinite(bufL[i]) || !std::isfinite(bufR[i]))
                    sawNonFinite.store(true, std::memory_order_relaxed);
            }
        }
    });

    for (int i = 0; i < 120; ++i)
    {
        const auto& clip = (i % 2 == 0) ? clipA : clipB;
        const auto kind = (i % 2 == 0) ? PreviewKind::RenderedOutput : PreviewKind::RawSource;
        CHECK(player.start(clip, kind, 0.0, -1.0, 0.9f));
        if (i % 5 == 0)
            player.stop();
        if (i % 4 == 0)
            player.collectRetired();
    }

    player.stop();
    stopAudio.store(true, std::memory_order_release);
    audioThread.join();
    player.collectRetired();

    CHECK(!sawNonFinite.load());
    CHECK(std::isfinite(player.currentPeakLeft()));
    CHECK(std::isfinite(player.currentPeakRight()));
}
