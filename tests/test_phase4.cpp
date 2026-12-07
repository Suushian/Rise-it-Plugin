#include <doctest/doctest.h>

#include "common/PaletteTokens.h"
#include "common/SettingsManager.h"
#include "dsp/Curves.h"
#include "dsp/PresetLibrary.h"
#include "dsp/PreviewPlayer.h"
#include "dsp/SourceManager.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <numbers>

namespace
{

std::filesystem::path makeTempDirP4(const std::string& tag)
{
    const auto dir = std::filesystem::temp_directory_path() / ("riseit_p4_" + tag);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    return dir;
}

} // namespace

TEST_CASE("Phase 4 Palette: WCAG 2.1 AA contrast (>= 4.5:1) on all UI surfaces")
{
    using namespace riseit::palette;

    // Reference check: pure white on pure black = 21:1
    CHECK(contrastRatio(0xffffffffU, 0xff000000U) == doctest::Approx(21.0).epsilon(0.005));
    CHECK(contrastRatio(kBg, kBg) == doctest::Approx(1.0).epsilon(0.001));

    const std::array<std::uint32_t, 4> surfaces { kWell, kBg, kSurface, kSurfaceAlt };
    const std::array<std::uint32_t, 10> foregrounds {
        kTextPrimary,
        kTextMuted,
        kTextLabel,
        kTextDim,
        kAccent,
        kAccentText,
        kCurveAlt,
        kOk,
        kWarn,
        kDanger
    };

    for (std::uint32_t bg : surfaces)
    {
        for (std::uint32_t fg : foregrounds)
        {
            const double ratio = contrastRatio(fg, bg);
            CAPTURE(fg);
            CAPTURE(bg);
            CHECK(ratio >= 4.5);
        }
    }

    // Dark ink on illuminated frosted-cyan LED segment / Drag buttons must pass WCAG AAA (>= 7:1).
    CHECK(contrastRatio(kTextOnAccent, kAccent) >= 9.0);
    CHECK(contrastRatio(kTextOnAccent, kAccentText) >= 11.0);
    CHECK(contrastRatio(kTextOnAccent, kOk) >= 9.0);

    // Primary text should comfortably pass WCAG AAA (>= 7:1) on every surface.
    for (std::uint32_t bg : surfaces)
        CHECK(contrastRatio(kTextPrimary, bg) >= 13.0);

    // Obsidian-navy surfaces are strictly ordered dark -> raised, never pure black.
    CHECK(kWell != 0xff000000U);
    CHECK(kBg != 0xff000000U);
    CHECK(relativeLuminance(kWell) < relativeLuminance(kBg));
    CHECK(relativeLuminance(kBg) < relativeLuminance(kSurface));
    CHECK(relativeLuminance(kSurface) < relativeLuminance(kSurfaceAlt));
}

TEST_CASE("Phase 4 WaveformBucket: dual-layer Peak and RMS accuracy")
{
    using namespace riseit::dsp;

    constexpr double sr = 48000.0;
    constexpr std::size_t frames = 4800U; // 0.1 s = 44 full cycles @ 440 Hz

    StereoAudioBuffer sine(frames, sr);
    for (std::size_t i = 0; i < frames; ++i)
    {
        const float v = 0.8f * std::sin(2.0f * std::numbers::pi_v<float> * 400.0f
                                        * static_cast<float>(i) / static_cast<float>(sr));
        sine.left[i] = v;
        sine.right[i] = v;
    }

    // 10 buckets -> 480 samples/bucket = exact 4 full cycles of 400 Hz @ 48 kHz
    const auto buckets = SourceManager::computeWaveformPeaks(sine, 10U, 0.0, 0.1);
    REQUIRE(buckets.size() == 10U);

    const float expectedRms = 0.8f / std::sqrt(2.0f);
    for (const auto& b : buckets)
    {
        CHECK(b.peakAbs == doctest::Approx(0.8f).epsilon(0.01));
        CHECK(b.rms == doctest::Approx(expectedRms).epsilon(0.015));
        CHECK(b.rms <= b.peakAbs);
        CHECK(b.rms >= 0.0f);
    }

    // Silence must produce exact zero Peak & RMS.
    StereoAudioBuffer silence(1024U, sr);
    const auto silentBuckets = SourceManager::computeWaveformPeaks(silence, 16U, 0.0, silence.durationSec());
    REQUIRE(silentBuckets.size() == 16U);
    for (const auto& b : silentBuckets)
    {
        CHECK(b.peakAbs == 0.0f);
        CHECK(b.rms == 0.0f);
    }

    // Hard-panned signal (L = 1.0, R = 0.0): peak = 1.0, stereo RMS = sqrt(0.5) ~ 0.7071.
    StereoAudioBuffer panned(400U, sr);
    for (std::size_t i = 0; i < 400U; ++i)
        panned.left[i] = 1.0f;
    const auto panBuckets = SourceManager::computeWaveformPeaks(panned, 4U, 0.0, panned.durationSec());
    REQUIRE(panBuckets.size() == 4U);
    for (const auto& b : panBuckets)
    {
        CHECK(b.peakAbs == doctest::Approx(1.0f));
        CHECK(b.rms == doctest::Approx(std::sqrt(0.5f)).epsilon(0.01));
    }
}

TEST_CASE("Phase 4 SettingsManager: DPI UI scale persistence (100/125/150/200%)")
{
    const auto dir = makeTempDirP4("ui_scale");
    const auto cfgPath = dir / "settings.json";
    const auto defExport = dir / "Exports";
    riseit::SettingsManager mgr(cfgPath, defExport);

    for (int scale : { 100, 125, 150, 200 })
    {
        riseit::GlobalSettings s;
        s.exportSampleRate = 48000;
        s.uiScalePercent = scale;
        const auto res = mgr.save(s);
        CHECK(res.ok);

        const auto loaded = mgr.load();
        CHECK(loaded.uiScalePercent == scale);
        CHECK(loaded.exportSampleRate == 48000);
    }

    // Invalid scales safely sanitize back to 100%.
    for (int bad : { -100, 0, 50, 110, 133, 175, 250, 400 })
    {
        riseit::GlobalSettings raw;
        raw.uiScalePercent = bad;
        CHECK(riseit::SettingsManager::sanitize(raw).uiScalePercent == 100);
    }

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("Phase 4 UX helpers: curve preview monotonicity & preset reference lookup")
{
    using namespace riseit::dsp;

    // Curve preview drawn over WaveformView must stay strictly bounded & monotonic.
    for (CurveType ct : { CurveType::Linear, CurveType::Exponential, CurveType::SCurve })
    {
        for (double bend : { -1.0, -0.4, 0.0, 0.4, 1.0 })
        {
            CHECK(evaluateCurve(0.0, ct, bend) == doctest::Approx(0.0));
            CHECK(evaluateCurve(1.0, ct, bend) == doctest::Approx(1.0));
            double prev = 0.0;
            for (int step = 1; step <= 48; ++step)
            {
                const double u = static_cast<double>(step) / 48.0;
                const double y = evaluateCurve(u, ct, bend);
                CHECK(y >= prev - 1e-12);
                CHECK(y <= 1.0);
                prev = y;
            }
        }
    }

    // Right-click "Reset to Preset" relies on case-insensitive factory preset lookup.
    const auto& factories = getFactoryPresets();
    REQUIRE(factories.size() >= 10U);
    for (std::size_t i = 0; i < factories.size(); ++i)
    {
        CHECK(findFactoryPresetIndex(factories[i].name) == static_cast<int>(i));
    }
    CHECK(findFactoryPresetIndex("vocal lift") == 0);
    CHECK(findFactoryPresetIndex("VOCAL LIFT") == 0);
    CHECK(findFactoryPresetIndex("nonexistent_preset_xyz") == -1);
}

TEST_CASE("Phase 4 PreviewPlayer: lock-free stereo atomic peak readouts for VU meter")
{
    using namespace riseit::dsp;

    PreviewPlayer player;
    CHECK(player.currentPeakLeft() == doctest::Approx(0.0f));
    CHECK(player.currentPeakRight() == doctest::Approx(0.0f));

    auto clip = std::make_shared<StereoAudioBuffer>(2048U, 48000.0);
    for (std::size_t i = 0; i < 2048U; ++i)
    {
        clip->left[i] = 0.75f;
        clip->right[i] = -0.35f;
    }

    REQUIRE(player.start(clip, PreviewKind::RenderedOutput));

    std::vector<float> outL(512U, 0.0f);
    std::vector<float> outR(512U, 0.0f);
    player.processAndMix(outL.data(), outR.data(), 512U, 48000.0);
    CHECK(player.isPlaying());
    CHECK(player.currentPeakLeft() == doctest::Approx(0.75f).epsilon(0.02));
    CHECK(player.currentPeakRight() == doctest::Approx(0.35f).epsilon(0.02));

    // Drain remainder of clip -> peaks must reset cleanly to 0 when playback ends.
    for (int b = 0; b < 6; ++b)
        player.processAndMix(outL.data(), outR.data(), 512U, 48000.0);
    CHECK_FALSE(player.isPlaying());
    CHECK(player.currentPeakLeft() == doctest::Approx(0.0f));
    CHECK(player.currentPeakRight() == doctest::Approx(0.0f));

    // Re-trigger and test explicit stop reset.
    REQUIRE(player.start(clip, PreviewKind::RawSource));
    player.processAndMix(outL.data(), outR.data(), 512U, 48000.0);
    CHECK(player.currentPeakLeft() > 0.5f);
    player.stop();
    player.processAndMix(outL.data(), outR.data(), 512U, 48000.0);
    player.processAndMix(outL.data(), outR.data(), 512U, 48000.0);
    CHECK(player.currentPeakLeft() == doctest::Approx(0.0f));
    CHECK(player.currentPeakRight() == doctest::Approx(0.0f));
    player.collectRetired();
}
