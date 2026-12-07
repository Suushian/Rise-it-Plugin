#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "common/DeterministicRng.h"
#include "common/ExportNaming.h"
#include "common/RiseItConfig.h"
#include "common/SpikeWavGenerator.h"
#include "common/Timing.h"

#if defined(RISEIT_HAS_SIGNALSMITH) && RISEIT_HAS_SIGNALSMITH
#include <signalsmith-stretch/signalsmith-stretch.h>
#endif

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace
{

std::uint16_t readU16LE(const std::vector<std::uint8_t>& buf, std::size_t off)
{
    return static_cast<std::uint16_t>(buf[off])
         | static_cast<std::uint16_t>(static_cast<std::uint16_t>(buf[off + 1U]) << 8U);
}

std::uint32_t readU32LE(const std::vector<std::uint8_t>& buf, std::size_t off)
{
    return static_cast<std::uint32_t>(buf[off])
         | (static_cast<std::uint32_t>(buf[off + 1U]) << 8U)
         | (static_cast<std::uint32_t>(buf[off + 2U]) << 16U)
         | (static_cast<std::uint32_t>(buf[off + 3U]) << 24U);
}

std::vector<std::uint8_t> readAllBytes(const std::filesystem::path& path)
{
    std::ifstream ifs(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>() };
}

struct ScopedTempDir
{
    std::filesystem::path path;

    explicit ScopedTempDir(const std::string& tag)
    {
        path = std::filesystem::temp_directory_path() / ("riseit_test_" + tag);
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~ScopedTempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

} // namespace

TEST_CASE("SplitMix64 matches reference golden values across platforms (AD-15)")
{
    // Verified reference sequence for SplitMix64(0).
    riseit::SplitMix64 rng(0ULL);
    CHECK(rng.nextU64() == 0xe220a8397b1dcdafULL);
    CHECK(rng.nextU64() == 0x6e789e6aa1b965f4ULL);
    CHECK(rng.nextU64() == 0x06c45d188009454fULL);

    riseit::SplitMix64 rng2(42ULL);
    for (int i = 0; i < 1000; ++i)
    {
        const double u = rng2.nextDouble01();
        CHECK(u >= 0.0);
        CHECK(u < 1.0);
        const double s = rng2.nextDoubleSigned();
        CHECK(s >= -1.0);
        CHECK(s < 1.0);
    }
}

TEST_CASE("Timing and bar calculations match 03-dsp-spec")
{
    CHECK(riseit::durationSeconds(4, 128.0) == doctest::Approx(7.50));
    CHECK(riseit::buildSampleCount(4, 128.0, 48000.0) == 360000);
    CHECK(riseit::buildSampleCount(4, 128.0, 44100.0) == 330750);

    CHECK(riseit::totalSampleCount(4, 128.0, 48000.0, riseit::EndBehavior::Cut, 2.0) == 360000);
    CHECK(riseit::totalSampleCount(4, 128.0, 48000.0, riseit::EndBehavior::Ring, 1.5) == 432000);

    // 1/64 note at 174 BPM ~= 21.5517 ms; 25% crossfade cap ~= 5.3879 ms.
    const double fastSlice = riseit::stutterSliceMs(174.0, 64);
    CHECK(fastSlice == doctest::Approx(21.551724).epsilon(0.001));
    CHECK(riseit::safeCrossfadeMs(10.0, fastSlice) == doctest::Approx(fastSlice * 0.25));
    CHECK(riseit::safeCrossfadeMs(3.0, fastSlice) == doctest::Approx(3.0));

    // Tape speed ratio checks (+12 st = 2x, +24 st = 4x, -12 st = 0.5x).
    CHECK(riseit::semitonesToSpeedRatio(12.0) == doctest::Approx(2.0));
    CHECK(riseit::semitonesToSpeedRatio(24.0) == doctest::Approx(4.0));
    CHECK(riseit::semitonesToSpeedRatio(-12.0) == doctest::Approx(0.5));
}

TEST_CASE("Export naming formats cleanly and never overwrites existing versions (AD-03)")
{
    riseit::ExportNameSpec spec;
    spec.bars = 4;
    spec.bpm = 128.0;
    spec.mode = "Stretch";
    spec.version = 1;
    spec.seed = 1;

    CHECK(riseit::formatExportFilename(spec) == "RiseIt_4bar_128bpm_Stretch_v01_seed001.wav");

    spec.bpm = 128.5;
    spec.mode = "Tape/Up!";
    spec.version = 12;
    spec.seed = 42;
    CHECK(riseit::formatExportFilename(spec) == "RiseIt_4bar_128p5bpm_TapeUp_v12_seed042.wav");

    ScopedTempDir tmp("naming");
    riseit::ExportNameSpec base;
    base.bars = 4;
    base.bpm = 128.0;
    base.mode = "Stretch";
    base.version = 1;
    base.seed = 1;

    const std::vector<std::uint8_t> payload { 1, 2, 3, 4 };

    const auto p1 = riseit::allocateUniqueExportPath(tmp.path, base);
    CHECK(p1.filename() == "RiseIt_4bar_128bpm_Stretch_v01_seed001.wav");
    REQUIRE(riseit::writeFileAtomic(p1, payload, false).ok);

    // Refuses overwrite on existing path.
    CHECK_FALSE(riseit::writeFileAtomic(p1, payload, false).ok);

    // Allocates v02 next.
    const auto p2 = riseit::allocateUniqueExportPath(tmp.path, base);
    CHECK(p2.filename() == "RiseIt_4bar_128bpm_Stretch_v02_seed001.wav");
    REQUIRE(riseit::writeFileAtomic(p2, payload, false).ok);

    // Ensure no leftover .tmp files exist in export folder.
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(tmp.path))
    {
        CHECK(entry.path().filename().string().find(".tmp.") == std::string::npos);
        ++count;
    }
    CHECK(count == 2);
}

TEST_CASE("Spike WAV generator writes valid deterministic 24-bit stereo WAV under ceiling")
{
    ScopedTempDir tmp("spike_wav");

    riseit::SpikeWavSpec spec;
    spec.bars = 1;
    spec.bpm = 120.0; // 1 bar = 2.0 s = 96000 frames @ 48 kHz
    spec.sampleRate = 48000.0;
    spec.seed = 7;
    spec.modeLabel = "SpikeSingle";

    const auto first = riseit::writeSpikeWavFile(tmp.path, spec);
    REQUIRE(first.ok);
    CHECK(first.numFrames == 96000);
    CHECK(first.durationSec == doctest::Approx(2.0));
    CHECK(first.peakDbfs <= -1.0);
    CHECK(first.peakDbfs > -20.0);

    const auto bytes1 = readAllBytes(first.filePath);
    const std::size_t expectedDataBytes = 96000U * 2U * 3U;
    REQUIRE(bytes1.size() == 44U + expectedDataBytes);

    // Verify RIFF / WAVE / fmt / data header fields.
    CHECK(std::string(bytes1.begin(), bytes1.begin() + 4) == "RIFF");
    CHECK(readU32LE(bytes1, 4) == 36U + expectedDataBytes);
    CHECK(std::string(bytes1.begin() + 8, bytes1.begin() + 12) == "WAVE");
    CHECK(std::string(bytes1.begin() + 12, bytes1.begin() + 16) == "fmt ");
    CHECK(readU32LE(bytes1, 16) == 16U);
    CHECK(readU16LE(bytes1, 20) == 1U);     // PCM
    CHECK(readU16LE(bytes1, 22) == 2U);     // stereo
    CHECK(readU32LE(bytes1, 24) == 48000U); // sample rate
    CHECK(readU32LE(bytes1, 28) == 288000U);// byte rate
    CHECK(readU16LE(bytes1, 32) == 6U);     // block align
    CHECK(readU16LE(bytes1, 34) == 24U);    // bits per sample
    CHECK(std::string(bytes1.begin() + 36, bytes1.begin() + 40) == "data");
    CHECK(readU32LE(bytes1, 40) == expectedDataBytes);

    // First and last sample frames are faded to zero (no edge clicks).
    for (std::size_t b = 0; b < 6; ++b)
    {
        CHECK(bytes1[44U + b] == 0U);
        CHECK(bytes1[bytes1.size() - 6U + b] == 0U);
    }

    // Second render with identical seed lands on v02 with identical audio bytes.
    const auto second = riseit::writeSpikeWavFile(tmp.path, spec);
    REQUIRE(second.ok);
    CHECK(second.filePath != first.filePath);
    CHECK(second.filePath.filename().string().find("_v02_") != std::string::npos);
    CHECK(readAllBytes(second.filePath) == bytes1);

    // Batch generation writes 3 distinct files sharing the same version tag.
    riseit::SpikeWavSpec batchSpec = spec;
    batchSpec.modeLabel = "SpikeBatch";
    batchSpec.seed = 101;
    const auto batch = riseit::writeSpikeBatchWavFiles(tmp.path, batchSpec, 3);
    REQUIRE(batch.size() == 3);
    for (int i = 0; i < 3; ++i)
    {
        REQUIRE(batch[static_cast<std::size_t>(i)].ok);
        CHECK(batch[static_cast<std::size_t>(i)].filePath.filename().string().find("_v01_") != std::string::npos);
    }
    CHECK(readAllBytes(batch[0].filePath) != readAllBytes(batch[1].filePath));
    CHECK(readAllBytes(batch[1].filePath) != readAllBytes(batch[2].filePath));
}

#if defined(RISEIT_HAS_SIGNALSMITH) && RISEIT_HAS_SIGNALSMITH
TEST_CASE("Signalsmith Stretch pinned header initializes cleanly (AD-06)")
{
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    stretch.presetDefault(2, 48000.0f);
    CHECK(stretch.inputLatency() > 0);
    CHECK(stretch.outputLatency() > 0);
}
#endif
