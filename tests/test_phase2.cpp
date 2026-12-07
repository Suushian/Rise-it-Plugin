#include <doctest/doctest.h>

#include "common/SettingsManager.h"
#include "common/StateContainer.h"
#include "dsp/Fixtures.h"
#include "dsp/PreviewPlayer.h"
#include "dsp/Safety.h"
#include "dsp/SourceManager.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <thread>
#include <vector>

namespace
{

struct ScopedTempFolder
{
    std::filesystem::path path;

    explicit ScopedTempFolder(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name)
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~ScopedTempFolder()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

} // namespace

// ==============================================================================
// 1. RSIT v1 Binary State Container (AD-05)
// ==============================================================================
TEST_CASE("StateContainer: RSIT v1 pack/unpack round-trip and malformed input hardening")
{
    const std::string json = R"({"schemaVersion":1,"bars":4,"bpm":128.0,"source":{"gainScale":2.5}})";
    std::vector<std::uint8_t> payload(512);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<std::uint8_t>(i & 0xFFU);

    // Round-trip with raw binary audio payload
    const auto packed = riseit::packStateContainer(json, payload);
    REQUIRE(packed.size() == 16U + json.size() + payload.size());
    CHECK(packed[0] == 'R');
    CHECK(packed[1] == 'S');
    CHECK(packed[2] == 'I');
    CHECK(packed[3] == 'T');

    const auto unpacked = riseit::unpackStateContainer(packed);
    REQUIRE(unpacked.ok);
    CHECK(unpacked.data.containerVersion == riseit::kStateContainerVersion);
    CHECK(unpacked.data.metadataJson == json);
    CHECK(unpacked.data.embeddedAudio == payload);

    // Round-trip with empty audio payload (Empty state)
    const auto packedEmpty = riseit::packStateContainer(json, {});
    const auto unpackedEmpty = riseit::unpackStateContainer(packedEmpty);
    REQUIRE(unpackedEmpty.ok);
    CHECK(unpackedEmpty.data.metadataJson == json);
    CHECK(unpackedEmpty.data.embeddedAudio.empty());

    // Reject too small / wrong magic / wrong version
    CHECK_FALSE(riseit::unpackStateContainer({}).ok);
    auto badMagic = packed;
    badMagic[0] = 'X';
    CHECK_FALSE(riseit::unpackStateContainer(badMagic).ok);

    auto badVer = packed;
    badVer[4] = 99;
    CHECK_FALSE(riseit::unpackStateContainer(badVer).ok);

    // Reject overflow / out-of-bounds jsonLen (0xFFFFFFFF)
    auto hugeJson = packedEmpty;
    hugeJson[8] = 0xFF;
    hugeJson[9] = 0xFF;
    hugeJson[10] = 0xFF;
    hugeJson[11] = 0xFF;
    CHECK_FALSE(riseit::unpackStateContainer(hugeJson).ok);

    // Reject truncated audio payload
    std::vector<std::uint8_t> truncated(packed.begin(), packed.end() - 10);
    CHECK_FALSE(riseit::unpackStateContainer(truncated).ok);

    // Reject zero jsonLen
    auto zeroJson = packedEmpty;
    zeroJson[8] = zeroJson[9] = zeroJson[10] = zeroJson[11] = 0;
    CHECK_FALSE(riseit::unpackStateContainer(zeroJson).ok);
}

TEST_CASE("StateContainer: 32-bit float >0 dBFS gainScale lossless 24-bit round-trip")
{
    CHECK(riseit::computeEmbedGainScale(0.0f) == doctest::Approx(1.0f));
    CHECK(riseit::computeEmbedGainScale(0.75f) == doctest::Approx(1.0f));
    CHECK(riseit::computeEmbedGainScale(1.0f) == doctest::Approx(1.0f));
    CHECK(riseit::computeEmbedGainScale(2.5f) == doctest::Approx(2.5f));
    CHECK(riseit::computeEmbedGainScale(std::numeric_limits<float>::quiet_NaN()) == doctest::Approx(1.0f));

    // Simulate +8 dBFS float32 source (~2.51 linear) scaled into 24-bit integer WAV container
    auto hot = riseit::dsp::fixtures::makeSine(440.0, 0.05, 48000.0, 2.51f);
    const float scale = riseit::computeEmbedGainScale(hot.maxAbsPeak());
    REQUIRE(scale > 2.5f);

    riseit::dsp::StereoAudioBuffer scaled = hot;
    for (std::size_t i = 0; i < scaled.numFrames(); ++i)
    {
        scaled.left[i] /= scale;
        scaled.right[i] /= scale;
    }
    CHECK(scaled.maxAbsPeak() <= 1.0f + 1e-6f);

    const auto wavBytes = riseit::dsp::encodeStereoWav24Dithered(scaled, false, 0U);
    const auto container = riseit::packStateContainer(R"({"schemaVersion":1})", wavBytes);
    const auto unpacked = riseit::unpackStateContainer(container);
    REQUIRE(unpacked.ok);

    riseit::dsp::SourceManager sm;
    const auto reloaded = sm.loadBytes(unpacked.data.embeddedAudio, "embed.wav");
    REQUIRE(reloaded.ok);
    REQUIRE(reloaded.audio != nullptr);

    double maxErr = 0.0;
    for (std::size_t i = 0; i < hot.numFrames(); ++i)
    {
        const double restoredL = static_cast<double>(reloaded.audio->left[i]) * static_cast<double>(scale);
        maxErr = std::max(maxErr, std::abs(restoredL - static_cast<double>(hot.left[i])));
    }
    CHECK(maxErr < 1e-5);
}

// ==============================================================================
// 2. Global SettingsManager (%APPDATA%/RiseIt/settings.json)
// ==============================================================================
TEST_CASE("SettingsManager: defaults, Windows backslash JSON round-trip, OneDrive detection, corrupt fallback")
{
    ScopedTempFolder tmp("riseit_phase2_settings_test");
    const auto cfgPath = tmp.path / "RiseIt" / "settings.json";
    const auto defExport = tmp.path / "Documents" / "RiseIt" / "Exports";

    riseit::SettingsManager mgr(cfgPath, defExport);

    // Missing file returns clean defaults
    const auto def = mgr.load();
    CHECK(def.schemaVersion == 1);
    CHECK(def.exportDirectory.empty());
    CHECK(def.exportSampleRate == 0);
    CHECK(def.uiScalePercent == 100);
    CHECK(mgr.resolveExportDirectory(def) == defExport);

    // Windows-style path with backslashes, spaces, and custom sample rate
    riseit::GlobalSettings custom;
    custom.exportDirectory = R"(C:\Users\Studio User\RiseIt Exports\Custom "v1")";
    custom.exportSampleRate = 44100;
    custom.uiScalePercent = 150;

    const auto saveRes = mgr.save(custom);
    REQUIRE(saveRes.ok);
    REQUIRE(std::filesystem::exists(cfgPath));

    const auto reloaded = mgr.load();
    CHECK(reloaded.exportDirectory == custom.exportDirectory);
    CHECK(reloaded.exportSampleRate == 44100);
    CHECK(reloaded.uiScalePercent == 150);

    // Invalid values are sanitized cleanly
    riseit::GlobalSettings bogus;
    bogus.exportSampleRate = 99999;
    bogus.uiScalePercent = 333;
    const auto clean = riseit::SettingsManager::sanitize(bogus);
    CHECK(clean.exportSampleRate == 0);
    CHECK(clean.uiScalePercent == 100);

    // Unknown future JSON keys ignored gracefully
    riseit::GlobalSettings future;
    REQUIRE(riseit::SettingsManager::parseJson(
        R"({"schemaVersion":1,"futureObj":{"a":[1,2,3]},"exportSampleRate":48000,"extraBool":true})",
        future));
    CHECK(future.exportSampleRate == 48000);

    // Corrupt JSON file falls back safely to defaults
    {
        std::ofstream ofs(cfgPath, std::ios::binary | std::ios::trunc);
        ofs << "{ not valid json !!!";
    }
    const auto fallback = mgr.load();
    CHECK(fallback.exportDirectory.empty());
    CHECK(fallback.exportSampleRate == 0);

    // OneDrive path heuristic (case-insensitive)
    CHECK(riseit::SettingsManager::isLikelyOneDrivePath(R"(C:\Users\Demo\OneDrive\Documents\RiseIt\Exports)"));
    CHECK(riseit::SettingsManager::isLikelyOneDrivePath("/home/user/onedrive/Exports"));
    CHECK_FALSE(riseit::SettingsManager::isLikelyOneDrivePath(R"(C:\RiseIt\Exports)"));
}

// ==============================================================================
// 3. Lock-Free PreviewPlayer (pass-through mix, SRC, region, fades, hot-swap)
// ==============================================================================
TEST_CASE("PreviewPlayer: pass-through preservation, region playback, SRC, mono mix, and smooth stop")
{
    using namespace riseit::dsp;

    PreviewPlayer player;
    CHECK_FALSE(player.isPlaying());
    CHECK(player.activeKind() == PreviewKind::None);
    CHECK(player.normalizedPosition() < 0.0);

    // When stopped, pass-through buffer is untouched bit-for-bit.
    std::vector<float> busL(256, 0.25f);
    std::vector<float> busR(256, -0.25f);
    player.processAndMix(busL.data(), busR.data(), 256, 48000.0);
    CHECK(busL[100] == 0.25f);
    CHECK(busR[100] == -0.25f);

    // Start a 0.1 s stereo sine (44.1 kHz) played on a 48 kHz host (tests SRC).
    auto clip = std::make_shared<const StereoAudioBuffer>(
        fixtures::makeSine(440.0, 0.2, 44100.0, 0.4f));
    REQUIRE(player.start(clip, PreviewKind::RawSource, 0.05, 0.15, 1.0f));
    CHECK(player.isPlaying());
    CHECK(player.activeKind() == PreviewKind::RawSource);

    // First sample starts faded smoothly at 0 (anti-click fade-in).
    std::vector<float> outL(512, 0.1f);
    std::vector<float> outR(512, 0.1f);
    player.processAndMix(outL.data(), outR.data(), 512, 48000.0);
    CHECK(outL[0] == doctest::Approx(0.1f).epsilon(1e-5)); // pass-through + 0 fade-in
    CHECK(player.normalizedPosition() > 0.25);

    // Verify playback mixes non-zero preview audio after fade-in.
    float maxDiff = 0.0f;
    for (std::size_t i = 200; i < 512; ++i)
        maxDiff = std::max(maxDiff, std::abs(outL[i] - 0.1f));
    CHECK(maxDiff > 0.25f);

    // Pump remaining blocks until 0.1 s region finishes automatically (~4800 host samples).
    for (int b = 0; b < 20 && player.isPlaying(); ++b)
    {
        std::fill(outL.begin(), outL.end(), 0.0f);
        std::fill(outR.begin(), outR.end(), 0.0f);
        player.processAndMix(outL.data(), outR.data(), 512, 48000.0);
    }
    CHECK_FALSE(player.isPlaying());
    CHECK(player.activeKind() == PreviewKind::None);

    // Mono bus mixing (rightChannel == nullptr)
    auto monoClip = std::make_shared<const StereoAudioBuffer>(
        fixtures::makeSine(1000.0, 0.1, 48000.0, 0.5f));
    REQUIRE(player.start(monoClip, PreviewKind::RenderedOutput));
    std::vector<float> monoBus(512, 0.0f);
    player.processAndMix(monoBus.data(), nullptr, 512, 48000.0);
    float monoPeak = 0.0f;
    for (float s : monoBus)
        monoPeak = std::max(monoPeak, std::abs(s));
    CHECK(monoPeak > 0.35f);

    // Manual stop triggers fade-out cleanly
    player.stop();
    CHECK_FALSE(player.isPlaying());
    std::fill(monoBus.begin(), monoBus.end(), 0.0f);
    player.processAndMix(monoBus.data(), nullptr, 512, 48000.0);
    // Tail after ~3 ms (144 samples @ 48 kHz) should be pure silence
    CHECK(monoBus[400] == 0.0f);

    // Collect retired releases shared_ptr off the audio thread
    const std::weak_ptr<const StereoAudioBuffer> weakClip = clip;
    clip.reset();
    monoClip.reset();
    player.collectRetired();
    CHECK(weakClip.expired());
}

TEST_CASE("PreviewPlayer: concurrent rapid hot-swap stress test")
{
    using namespace riseit::dsp;

    PreviewPlayer player;
    std::atomic<bool> done { false };

    // Simulate audio thread running continuously at 48 kHz / 128-sample blocks.
    std::thread audioThread([&]()
    {
        std::vector<float> l(128, 0.0f);
        std::vector<float> r(128, 0.0f);
        while (!done.load(std::memory_order_relaxed))
        {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            player.processAndMix(l.data(), r.data(), l.size(), 48000.0);
        }
    });

    for (int i = 0; i < 60; ++i)
    {
        auto buf = std::make_shared<const StereoAudioBuffer>(
            fixtures::makeSine(220.0 + i * 10.0, 0.08, 48000.0, 0.3f));
        player.start(buf, (i % 2 == 0) ? PreviewKind::RawSource : PreviewKind::RenderedOutput);
        if (i % 5 == 0)
            player.collectRetired();
        if (i % 7 == 0)
            player.stop();
        std::this_thread::yield();
    }

    player.stop();
    done.store(true, std::memory_order_relaxed);
    audioThread.join();
    player.collectRetired();
    CHECK_FALSE(player.isPlaying());
}
