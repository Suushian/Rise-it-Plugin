#include <doctest/doctest.h>

#include "common/ExportNaming.h"
#include "common/Timing.h"
#include "dsp/AmpLane.h"
#include "dsp/AudioBuffer.h"
#include "dsp/Curves.h"
#include "dsp/DspParams.h"
#include "dsp/FilterLane.h"
#include "dsp/Fixtures.h"
#include "dsp/LoopExtender.h"
#include "dsp/RenderEngine.h"
#include "dsp/Safety.h"
#include "dsp/SourceManager.h"
#include "dsp/StretchPitch.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <numbers>
#include <vector>

namespace
{

using namespace riseit;
using namespace riseit::dsp;

std::vector<std::uint8_t> makeWavBytes16(const std::vector<float>& interleaved,
                                         std::uint16_t channels,
                                         std::uint32_t sampleRate)
{
    const auto numSamples = interleaved.size();
    const auto dataBytes = static_cast<std::uint32_t>(numSamples * 2U);
    std::vector<std::uint8_t> out;
    out.reserve(44U + dataBytes);

    auto u16 = [&out](std::uint16_t v)
    {
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
    };
    auto u32 = [&out](std::uint32_t v)
    {
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFU));
    };

    out.insert(out.end(), { 'R', 'I', 'F', 'F' });
    u32(36U + dataBytes);
    out.insert(out.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' });
    u32(16U);
    u16(1U); // PCM
    u16(channels);
    u32(sampleRate);
    u32(sampleRate * channels * 2U);
    u16(static_cast<std::uint16_t>(channels * 2U));
    u16(16U);
    out.insert(out.end(), { 'd', 'a', 't', 'a' });
    u32(dataBytes);

    for (float s : interleaved)
    {
        const auto v = static_cast<std::int16_t>(
            std::clamp<std::int64_t>(std::llround(static_cast<double>(s) * 32767.0), -32768, 32767));
        u16(static_cast<std::uint16_t>(v));
    }
    return out;
}

std::vector<std::uint8_t> makeWavBytesFloat32(const std::vector<float>& interleaved,
                                              std::uint16_t channels,
                                              std::uint32_t sampleRate)
{
    const auto dataBytes = static_cast<std::uint32_t>(interleaved.size() * 4U);
    std::vector<std::uint8_t> out;
    out.reserve(44U + dataBytes);

    auto u16 = [&out](std::uint16_t v)
    {
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
    };
    auto u32 = [&out](std::uint32_t v)
    {
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFU));
    };

    out.insert(out.end(), { 'R', 'I', 'F', 'F' });
    u32(36U + dataBytes);
    out.insert(out.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' });
    u32(16U);
    u16(3U); // IEEE float
    u16(channels);
    u32(sampleRate);
    u32(sampleRate * channels * 4U);
    u16(static_cast<std::uint16_t>(channels * 4U));
    u16(32U);
    out.insert(out.end(), { 'd', 'a', 't', 'a' });
    u32(dataBytes);

    for (float s : interleaved)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &s, sizeof(bits));
        u32(bits);
    }
    return out;
}

std::vector<std::uint8_t> makeAiffBytes16_48k(const std::vector<float>& interleaved,
                                              std::uint16_t channels)
{
    const auto numFrames = static_cast<std::uint32_t>(interleaved.size() / channels);
    const auto pcmBytes = static_cast<std::uint32_t>(interleaved.size() * 2U);
    const auto ssndSize = 8U + pcmBytes;
    const auto commSize = 18U;
    const auto formSize = 4U + (8U + commSize) + (8U + ssndSize);

    std::vector<std::uint8_t> out;
    out.reserve(8U + formSize);

    auto u16be = [&out](std::uint16_t v)
    {
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    };
    auto u32be = [&out](std::uint32_t v)
    {
        out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
        out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    };

    out.insert(out.end(), { 'F', 'O', 'R', 'M' });
    u32be(formSize);
    out.insert(out.end(), { 'A', 'I', 'F', 'F' });

    out.insert(out.end(), { 'C', 'O', 'M', 'M' });
    u32be(commSize);
    u16be(channels);
    u32be(numFrames);
    u16be(16U);
    // 48000.0 in 80-bit IEEE 754 extended big-endian: exp=0x400E, mant=0xBB80000000000000
    out.insert(out.end(), { 0x40, 0x0E, 0xBB, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 });

    out.insert(out.end(), { 'S', 'S', 'N', 'D' });
    u32be(ssndSize);
    u32be(0U); // offset
    u32be(0U); // blockSize

    for (float s : interleaved)
    {
        const auto v = static_cast<std::int16_t>(
            std::clamp<std::int64_t>(std::llround(static_cast<double>(s) * 32767.0), -32768, 32767));
        u16be(static_cast<std::uint16_t>(v));
    }
    return out;
}

double estimateFreqZeroCrossings(const std::vector<float>& ch,
                                 std::size_t start,
                                 std::size_t end,
                                 double sampleRate)
{
    if (end <= start + 2U || end > ch.size())
        return 0.0;
    std::size_t crossings = 0;
    for (std::size_t i = start + 1U; i < end; ++i)
    {
        if (ch[i - 1U] <= 0.0f && ch[i] > 0.0f)
            ++crossings;
    }
    const double durSec = static_cast<double>(end - start) / sampleRate;
    return (durSec > 0.0) ? static_cast<double>(crossings) / durSec : 0.0;
}

double sliceRms(const StereoAudioBuffer& buf, std::size_t start, std::size_t end)
{
    const std::size_t clampedEnd = std::min(end, buf.numFrames());
    if (clampedEnd <= start)
        return 0.0;
    double sum = 0.0;
    for (std::size_t i = start; i < clampedEnd; ++i)
    {
        const double l = buf.left[i];
        const double r = buf.right[i];
        sum += l * l + r * r;
    }
    return std::sqrt(sum / static_cast<double>((clampedEnd - start) * 2U));
}

struct ScopedTempDir
{
    std::filesystem::path path;

    explicit ScopedTempDir(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name)
    {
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

// ==============================================================================
// 1. Automation Curves
// ==============================================================================
TEST_CASE("DSP Curves: exact endpoints, monotonicity, and log lane math")
{
    const CurveType types[] { CurveType::Linear, CurveType::Exponential, CurveType::SCurve };
    const double bends[] { -1.0, -0.5, 0.0, 0.5, 1.0 };

    for (auto type : types)
    {
        for (double bend : bends)
        {
            CHECK(evaluateCurve(0.0, type, bend) == doctest::Approx(0.0));
            CHECK(evaluateCurve(1.0, type, bend) == doctest::Approx(1.0));
            CHECK(evaluateCurve(-0.5, type, bend) == doctest::Approx(0.0));
            CHECK(evaluateCurve(1.5, type, bend) == doctest::Approx(1.0));

            double prev = -1.0;
            for (int i = 0; i <= 100; ++i)
            {
                const double t = static_cast<double>(i) / 100.0;
                const double v = evaluateCurve(t, type, bend);
                CHECK(v >= prev - 1e-12);
                CHECK(v >= 0.0);
                CHECK(v <= 1.0);
                prev = v;
            }
        }
    }

    // Exponential at bend=0 is back-loaded (slower start, faster rise near drop).
    CHECK(evaluateCurve(0.5, CurveType::Exponential, 0.0) < 0.35);
    // S-curve at bend=0 is symmetric at midpoint.
    CHECK(evaluateCurve(0.5, CurveType::SCurve, 0.0) == doctest::Approx(0.5).epsilon(1e-6));
    // Log lane geometric midpoint between 100 Hz and 10000 Hz is 1000 Hz on linear curve.
    CHECK(evaluateLogLane(0.5, 100.0, 10000.0, CurveType::Linear, 0.0)
          == doctest::Approx(1000.0).epsilon(1e-4));
}

// ==============================================================================
// 2. SourceManager (WAV, float32 headroom, AIFF, limits, trim, resample)
// ==============================================================================
TEST_CASE("SourceManager: WAV PCM16 mono upmix, float32 >0 dBFS gainScale, WAV24 round-trip")
{
    SourceManager sm;

    // Mono 16-bit WAV -> stereo upmix
    std::vector<float> mono(480, 0.5f);
    auto wav16 = makeWavBytes16(mono, 1, 48000);
    auto r16 = sm.loadBytes(wav16, "mono.wav");
    REQUIRE(r16.ok);
    REQUIRE(r16.audio != nullptr);
    CHECK(r16.metadata.format == "WAV");
    CHECK(r16.metadata.originalChannels == 1);
    CHECK(r16.metadata.originalBitDepth == 16);
    CHECK(r16.metadata.numFrames == 480U);
    CHECK(r16.metadata.gainScale == doctest::Approx(1.0f));
    CHECK(r16.audio->left[10] == doctest::Approx(0.5f).epsilon(1e-3));
    CHECK(r16.audio->right[10] == doctest::Approx(r16.audio->left[10]));

    // Stereo 32-bit IEEE float WAV with +6 dBFS (+2.0 linear) peak headroom (AD-05)
    std::vector<float> hotStereo(200 * 2, 0.0f);
    hotStereo[20] = 2.0f;
    hotStereo[21] = -1.5f;
    auto wavF32 = makeWavBytesFloat32(hotStereo, 2, 44100);
    auto rf32 = sm.loadBytes(wavF32, "hot.wav");
    REQUIRE(rf32.ok);
    CHECK(rf32.metadata.isFloatingPoint == true);
    CHECK(rf32.metadata.sampleRate == doctest::Approx(44100.0));
    CHECK(rf32.metadata.peakLinear == doctest::Approx(2.0f));
    CHECK(rf32.metadata.gainScale == doctest::Approx(2.0f));
    CHECK(rf32.audio->left[10] == doctest::Approx(2.0f)); // unclipped preservation!

    // 24-bit WAV round-trip via Safety encoder
    auto pad = fixtures::makeHarmonicPad(0.1, 48000.0, 0.6f);
    auto wav24 = encodeStereoWav24Dithered(pad, false, 42);
    auto r24 = sm.loadBytes(wav24, "pad24.wav");
    REQUIRE(r24.ok);
    CHECK(r24.metadata.originalBitDepth == 24);
    CHECK(r24.metadata.numFrames == pad.numFrames());
    CHECK(r24.audio->left[1000] == doctest::Approx(pad.left[1000]).epsilon(1e-5));
}

TEST_CASE("SourceManager: AIFF big-endian decoding, error handling, and 60s/50MB limits")
{
    SourceManager sm;

    std::vector<float> stereo(240 * 2, 0.0f);
    for (std::size_t i = 0; i < 240; ++i)
    {
        stereo[i * 2U] = 0.25f;
        stereo[i * 2U + 1U] = -0.25f;
    }
    auto aiff = makeAiffBytes16_48k(stereo, 2);
    auto ra = sm.loadBytes(aiff, "tone.aiff");
    REQUIRE(ra.ok);
    CHECK(ra.metadata.format == "AIFF");
    CHECK(ra.metadata.sampleRate == doctest::Approx(48000.0));
    CHECK(ra.metadata.numFrames == 240U);
    CHECK(ra.audio->left[5] == doctest::Approx(0.25f).epsilon(1e-3));
    CHECK(ra.audio->right[5] == doctest::Approx(-0.25f).epsilon(1e-3));

    // Corrupt / truncated input
    const std::vector<std::uint8_t> junk { 'B', 'A', 'D', '!', 0, 1, 2, 3 };
    CHECK_FALSE(sm.loadBytes(junk, "junk.wav").ok);
    CHECK_FALSE(sm.loadBytes({}, "empty.wav").ok);

    // File size limit enforcement
    SourceLimits tightSize;
    tightSize.maxFileBytes = 100;
    CHECK_FALSE(sm.loadBytes(aiff, "too_big.aiff", tightSize).ok);

    // Duration limit enforcement
    SourceLimits tightDur;
    tightDur.maxDurationSec = 0.002; // 2 ms < 5 ms (240 frames @ 48k)
    CHECK_FALSE(sm.loadBytes(aiff, "too_long.aiff", tightDur).ok);
}

TEST_CASE("SourceManager: region trim, resample, and waveform summary")
{
    auto sine44 = fixtures::makeSine(440.0, 1.0, 44100.0, 0.5f);

    auto trimmed = SourceManager::extractRegion(sine44, 0.25, 0.75);
    CHECK(trimmed.numFrames() == 22050U);

    auto resampled = SourceManager::resampleTo(sine44, 48000.0);
    CHECK(resampled.sampleRate == doctest::Approx(48000.0));
    CHECK(resampled.numFrames() == 48000U);
    const double estFreq = estimateFreqZeroCrossings(resampled.left, 2000, 46000, 48000.0);
    CHECK(estFreq == doctest::Approx(440.0).epsilon(0.01));

    auto peaks = SourceManager::computeWaveformPeaks(sine44, 64);
    REQUIRE(peaks.size() == 64U);
    CHECK(peaks[10].peakAbs == doctest::Approx(0.5f).epsilon(0.02));
}

// ==============================================================================
// 3. LoopExtender & DC Offset Removal
// ==============================================================================
TEST_CASE("LoopExtender: DC removal preserves silence and reduces bias; equal-power looping")
{
    auto silence = fixtures::makeSilence(0.5, 48000.0);
    removeDcOffset(silence);
    CHECK(silence.maxAbsPeak() == 0.0f);

    auto dcSine = fixtures::makeDcBiasedSine(1.5, 48000.0, 0.4f);
    CHECK(dcSine.meanDcOffset() > 0.35);
    removeDcOffset(dcSine, 10.0);
    CHECK(dcSine.meanDcOffset() < 0.02);

    // Very short one-shot (10 ms = 480 samples) extended to 2000 samples: xfade auto-capped <= 25%
    auto shortSine = fixtures::makeSine(500.0, 0.01, 48000.0, 0.5f);
    auto looped = loopExtendWithCrossfade(shortSine, 2000, 10.0);
    CHECK(looped.numFrames() == 2000U);
    CHECK(looped.allFinite());
    CHECK(looped.maxAbsPeak() <= 0.75f); // equal-power crossfade never explodes
}

// ==============================================================================
// 4. Stretch & Tape Pitch Engines
// ==============================================================================
TEST_CASE("StretchPitch (Stretch): latency compensation aligns impulse and sweeps pitch upward")
{
    constexpr double sr = 48000.0;
    constexpr std::size_t n = 48000; // 1.0 s
    constexpr std::size_t impulsePos = 24000;

    auto impulse = fixtures::makeImpulsePulse(n, impulsePos, sr, 0.8f);
    RenderParams unity;
    unity.mode = RiserMode::Stretch;
    unity.pitchStartSemitones = 0.0;
    unity.pitchEndSemitones = 0.0;
    unity.outputSampleRate = sr;

    StereoAudioBuffer out;
    REQUIRE(renderStretchMode(impulse, unity, n, out));
    REQUIRE(out.numFrames() == n);
    CHECK(out.allFinite());

    // Locate peak frame — raw uncompensated Signalsmith Stretch latency is ~4000-6000 samples.
    // Compensated peak must land tightly aligned with `impulsePos`.
    std::size_t peakIdx = 0;
    float peakVal = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
    {
        const float a = std::abs(out.left[i]);
        if (a > peakVal)
        {
            peakVal = a;
            peakIdx = i;
        }
    }
    const auto offset = std::abs(static_cast<std::int64_t>(peakIdx) - static_cast<std::int64_t>(impulsePos));
    CHECK(peakVal > 0.75f);
    CHECK(offset <= 2);

    // Rising pitch sweep 0 -> +12 semitones doubles frequency of a 220 Hz sine.
    auto sine = fixtures::makeSine(220.0, 1.0, sr, 0.5f);
    RenderParams rise = unity;
    rise.pitchStartSemitones = 0.0;
    rise.pitchEndSemitones = 12.0;
    rise.curve = CurveType::Linear;

    StereoAudioBuffer pitched;
    REQUIRE(renderStretchMode(sine, rise, n, pitched));
    const double fStart = estimateFreqZeroCrossings(pitched.left, 2400, 12000, sr);
    const double fEnd = estimateFreqZeroCrossings(pitched.left, 36000, 45600, sr);
    CHECK(fStart > 210.0);
    CHECK(fStart < 290.0);
    CHECK(fEnd > 360.0);
    CHECK(fEnd < 460.0);
    CHECK(fEnd > fStart * 1.45);

    // Cooperative cancel
    std::atomic<bool> cancel { true };
    StereoAudioBuffer canceledOut;
    CHECK_FALSE(renderStretchMode(sine, rise, n, canceledOut, &cancel));
}

TEST_CASE("StretchPitch (Tape): integral formula, +24 st / -24 st sweeps, and zero-copy looping")
{
    constexpr double sr = 48000.0;
    RenderParams p;
    p.mode = RiserMode::Tape;
    p.curve = CurveType::Linear;

    // Constant +24 st (4x speed) over 16 bars @ 128 BPM (30.0 s = 1,440,000 frames)
    const auto frames16 = static_cast<std::size_t>(buildSampleCount(16, 128.0, sr));
    p.pitchStartSemitones = 24.0;
    p.pitchEndSemitones = 24.0;
    const std::size_t req24 = computeTapeRequiredSourceFrames(p, frames16);
    CHECK(req24 >= frames16 * 4U);
    CHECK(req24 <= frames16 * 4U + 32U);

    // Constant -12 st (0.5x speed)
    p.pitchStartSemitones = -12.0;
    p.pitchEndSemitones = -12.0;
    const std::size_t reqDown = computeTapeRequiredSourceFrames(p, 48000);
    CHECK(reqDown >= 24000U);
    CHECK(reqDown <= 24032U);

    // Render rising 0 -> +24 st from a short 0.5 s sine loop across 1.0 s output
    auto shortSine = fixtures::makeSine(200.0, 0.5, sr, 0.5f);
    p.pitchStartSemitones = 0.0;
    p.pitchEndSemitones = 24.0;
    StereoAudioBuffer upOut;
    REQUIRE(renderTapeMode(shortSine, p, 48000, upOut));
    REQUIRE(upOut.numFrames() == 48000U);
    CHECK(upOut.allFinite());

    const double fUpStart = estimateFreqZeroCrossings(upOut.left, 1000, 9000, sr);
    const double fUpEnd = estimateFreqZeroCrossings(upOut.left, 39000, 47000, sr);
    CHECK(fUpEnd > fUpStart * 2.5);

    // Render falling 0 -> -24 st
    p.pitchStartSemitones = 0.0;
    p.pitchEndSemitones = -24.0;
    StereoAudioBuffer downOut;
    REQUIRE(renderTapeMode(shortSine, p, 48000, downOut));
    CHECK(downOut.allFinite());
    const double fDnStart = estimateFreqZeroCrossings(downOut.left, 1000, 12000, sr);
    const double fDnEnd = estimateFreqZeroCrossings(downOut.left, 36000, 47000, sr);
    CHECK(fDnEnd < fDnStart * 0.5);
}

// ==============================================================================
// 5. FilterLane & AmpLane (Cytomic ZDF SVF + Dry Gate AD-10)
// ==============================================================================
TEST_CASE("FilterLane: HP/LP sweeps attenuate expected bands and stay stable at high resonance")
{
    constexpr double sr = 48000.0;

    // HP sweep 40 -> 1600 Hz removes 80 Hz tone by the end of the sweep
    auto lowTone = fixtures::makeSine(80.0, 1.0, sr, 0.5f);
    RenderParams hp;
    hp.filterAmount = 1.0;
    hp.intensity = 1.0;
    hp.hpEnabled = true;
    hp.hpStartHz = 30.0;
    hp.hpEndHz = 1600.0;
    hp.lpEnabled = false;
    hp.curve = CurveType::Linear;
    REQUIRE(applyFilterLane(lowTone, hp));
    CHECK(sliceRms(lowTone, 40000, 47000) < sliceRms(lowTone, 2000, 9000) * 0.15);

    // LP sweep 300 -> 18000 Hz opens up 6000 Hz tone
    auto highTone = fixtures::makeSine(6000.0, 1.0, sr, 0.5f);
    RenderParams lp;
    lp.filterAmount = 1.0;
    lp.intensity = 1.0;
    lp.hpEnabled = false;
    lp.lpEnabled = true;
    lp.lpStartHz = 300.0;
    lp.lpEndHz = 18000.0;
    lp.curve = CurveType::Linear;
    REQUIRE(applyFilterLane(highTone, lp));
    CHECK(sliceRms(highTone, 2000, 8000) < sliceRms(highTone, 40000, 47000) * 0.15);

    // High resonance (0.88) stress with fast noise sweep: bounded, finite, no self-oscillation
    auto noise = fixtures::makeNoise(1.0, sr, 0.5f);
    RenderParams hiRes;
    hiRes.filterAmount = 1.0;
    hiRes.resonance = 0.88;
    hiRes.hpEnabled = true;
    hiRes.lpEnabled = true;
    REQUIRE(applyFilterLane(noise, hiRes));
    CHECK(noise.allFinite());
    CHECK(noise.maxAbsPeak() < 4.0f);

    // Filter amount == 0 bypasses transparently
    auto orig = fixtures::makeHarmonicPad(0.25, sr, 0.5f);
    auto copy = orig;
    RenderParams bypass;
    bypass.filterAmount = 0.0;
    REQUIRE(applyFilterLane(copy, bypass));
    CHECK(copy.left[1000] == doctest::Approx(orig.left[1000]));
}

TEST_CASE("AmpLane: fade-in and bar-line Dry Gate for Cut vs Ring (AD-10)")
{
    constexpr double sr = 48000.0;
    constexpr std::size_t buildFrames = 24000;
    constexpr std::size_t totalRingFrames = 48000; // +0.5 s tail

    RenderParams p;
    p.ampStartGain = 0.0;
    p.ampEndGain = 1.0;
    p.level = 1.0;
    p.curve = CurveType::Linear;
    p.edgeFadeMs = 3.0;

    // Cut mode
    auto cutBuf = fixtures::makeSine(440.0, 0.5, sr, 0.5f);
    p.endBehavior = EndBehavior::Cut;
    applyAmpAndDryGate(cutBuf, p, buildFrames, buildFrames);
    CHECK(cutBuf.numFrames() == buildFrames);
    CHECK(sliceRms(cutBuf, 18000, 23000) > sliceRms(cutBuf, 0, 4000) * 4.0);
    CHECK(cutBuf.left[buildFrames - 1U] == 0.0f);

    // Ring mode: dry signal gated cleanly to zero past the bar line
    auto ringBuf = fixtures::makeSine(440.0, 0.5, sr, 0.5f);
    p.endBehavior = EndBehavior::Ring;
    applyAmpAndDryGate(ringBuf, p, buildFrames, totalRingFrames);
    CHECK(ringBuf.numFrames() == totalRingFrames);
    CHECK(sliceRms(ringBuf, buildFrames, totalRingFrames) == 0.0);
}

// ==============================================================================
// 6. Safety Stage (4x true-peak, downward-only ceiling, silence auto-mute)
// ==============================================================================
TEST_CASE("Safety: 4x true peak detects inter-sample peaks, never boosts quiet/silence, mutes dither on silence")
{
    constexpr double sr = 48000.0;
    RenderParams p;
    p.ceilingDbtp = -1.0;
    p.edgeFadeMs = 3.0;
    p.enableDcRemoval = true;

    // Inter-sample peak test: fs/4 sine shifted by pi/4 gives samples +/-0.7071 while true peak = 1.0!
    auto isp = fixtures::makeSine(sr * 0.25, 0.1, sr, 1.0f, std::numbers::pi_v<double> * 0.25);
    CHECK(isp.maxAbsPeak() == doctest::Approx(std::sqrt(0.5f)).epsilon(1e-3));
    const float tp = measureTruePeak4x(isp);
    CHECK(tp > 0.99f);
    CHECK(tp < 1.02f);

    // Hot signal (+6 dBFS) limited strictly <= -1.0 dBFS and <= -1.0 dBTP
    auto hot = fixtures::makeSine(440.0, 0.5, sr, 2.0f);
    const auto hotStats = applySafety(hot, p);
    CHECK(hotStats.limiterEngaged == true);
    CHECK(hotStats.samplePeakDbfs <= -1.0 + 1e-3);
    CHECK(hotStats.truePeakDbtp <= -1.0 + 1e-3);
    CHECK(hot.left.front() == 0.0f);
    CHECK(hot.left.back() == 0.0f);

    // Inter-sample hot signal (sample peak ~ -1.3 dBFS, true peak ~ +1.7 dBTP)
    auto ispHot = fixtures::makeSine(sr * 0.25, 0.1, sr, 1.22f, std::numbers::pi_v<double> * 0.25);
    REQUIRE(ispHot.peakDbfs() < -1.0);
    const auto ispStats = applySafety(ispHot, p);
    CHECK(ispStats.limiterEngaged == true);
    CHECK(ispStats.truePeakDbtp <= -1.0 + 1e-3);

    // Quiet signal (-18 dBFS): MUST NOT be boosted upward!
    const float quietAmp = static_cast<float>(std::pow(10.0, -18.0 / 20.0));
    auto quiet = fixtures::makeSine(440.0, 0.5, sr, quietAmp);
    const auto quietStats = applySafety(quiet, p);
    CHECK(quietStats.limiterEngaged == false);
    CHECK(quietStats.samplePeakDbfs == doctest::Approx(-18.0).epsilon(0.05));

    // Digital silence: exact 0.0f AND zero PCM bytes even with dither enabled!
    auto silence = fixtures::makeSilence(0.1, sr);
    const auto silStats = applySafety(silence, p);
    CHECK(silStats.wasSilent == true);
    CHECK(silence.maxAbsPeak() == 0.0f);

    const auto wavSil = encodeStereoWav24Dithered(silence, /*enableDither=*/true, 777);
    REQUIRE(wavSil.size() == 44U + silence.numFrames() * 6U);
    bool anyNonZeroPcm = false;
    for (std::size_t i = 44U; i < wavSil.size(); ++i)
    {
        if (wavSil[i] != 0U)
        {
            anyNonZeroPcm = true;
            break;
        }
    }
    CHECK_FALSE(anyNonZeroPcm);

    // Dither determinism
    const auto wavA = encodeStereoWav24Dithered(quiet, true, 123);
    const auto wavB = encodeStereoWav24Dithered(quiet, true, 123);
    const auto wavC = encodeStereoWav24Dithered(quiet, true, 124);
    CHECK(wavA == wavB);
    CHECK(wavA != wavC);
}

// ==============================================================================
// 7. RenderEngine (offline length matrix, determinism, async batch, rapid cancel, perf)
// ==============================================================================
TEST_CASE("RenderEngine (offline): exact frame counts, byte-for-byte determinism, and golden bounds")
{
    auto pad = fixtures::makeHarmonicPad(1.5, 48000.0, 0.6f);

    // Determinism across Stretch and Tape
    for (auto mode : { RiserMode::Stretch, RiserMode::Tape })
    {
        RenderParams p;
        p.mode = mode;
        p.bars = 2;
        p.bpm = 128.0;
        p.outputSampleRate = 48000.0;
        p.seed = 42;
        p.endBehavior = EndBehavior::Cut;

        const auto r1 = renderOffline(pad, p);
        const auto r2 = renderOffline(pad, p);
        REQUIRE(r1.ok);
        REQUIRE(r2.ok);
        CHECK(r1.totalFrames == static_cast<std::size_t>(buildSampleCount(2, 128.0, 48000.0)));
        CHECK(r1.buffer.allFinite());
        CHECK(r1.safety.samplePeakDbfs <= -1.0 + 1e-3);
        CHECK(r1.safety.truePeakDbtp <= -1.0 + 1e-3);

        const auto wav1 = encodeStereoWav24Dithered(r1.buffer, true, p.seed);
        const auto wav2 = encodeStereoWav24Dithered(r2.buffer, true, p.seed);
        CHECK(wav1 == wav2);
    }

    // Ring tail length & dry gate check at 44.1 kHz
    RenderParams ring;
    ring.mode = RiserMode::Tape;
    ring.bars = 1;
    ring.bpm = 174.0;
    ring.outputSampleRate = 44100.0;
    ring.endBehavior = EndBehavior::Ring;
    ring.tailSec = 1.5;
    const auto rr = renderOffline(pad, ring);
    REQUIRE(rr.ok);
    const auto expectedBuild = static_cast<std::size_t>(buildSampleCount(1, 174.0, 44100.0));
    const auto expectedTotal = static_cast<std::size_t>(
        totalSampleCount(1, 174.0, 44100.0, EndBehavior::Ring, 1.5));
    CHECK(rr.buildFrames == expectedBuild);
    CHECK(rr.totalFrames == expectedTotal);
    CHECK(sliceRms(rr.buffer, expectedBuild + 32, expectedTotal) == 0.0);

    // Out-of-phase stereo fixture remains finite & bounded
    auto oop = fixtures::makeOutOfPhaseStereo(0.5, 48000.0);
    RenderParams oopParams;
    oopParams.bars = 1;
    oopParams.bpm = 140.0;
    oopParams.mode = RiserMode::Tape;
    const auto ro = renderOffline(oop, oopParams);
    REQUIRE(ro.ok);
    CHECK(ro.buffer.allFinite());
    CHECK(ro.safety.truePeakDbtp <= -1.0 + 1e-3);

    // Empty source rejected cleanly
    StereoAudioBuffer emptyBuf;
    const auto re = renderOffline(emptyBuf, oopParams);
    CHECK_FALSE(re.ok);
    CHECK_FALSE(re.error.empty());

    // NFR-01 golden sanity check: 4 bars @ 128 BPM @ 48 kHz Stretch must complete well under 5000 ms
    RenderParams nfr;
    nfr.mode = RiserMode::Stretch;
    nfr.bars = 4;
    nfr.bpm = 128.0;
    nfr.outputSampleRate = 48000.0;
    nfr.endBehavior = EndBehavior::Cut;
    const auto rn = renderOffline(pad, nfr);
    REQUIRE(rn.ok);
    CHECK(rn.totalFrames == 360000U); // exactly 7.5 s @ 48 kHz
    CHECK(rn.safety.truePeakDbtp <= -1.0 + 1e-3);
    CHECK(rn.renderTimeMs < 5000.0);
}

TEST_CASE("RenderEngine (async): batch 3 export, non-overwriting vNN, and rapid cancel with zero .tmp leftovers")
{
    ScopedTempDir tmp("riseit_phase1_test_exports");
    auto src = std::make_shared<const StereoAudioBuffer>(fixtures::makePercussiveLoop(1.0, 48000.0));

    RenderEngine engine;

    // First batch of 3 variations -> v01
    RenderParams p;
    p.bars = 1;
    p.bpm = 140.0;
    p.mode = RiserMode::Tape;
    p.seed = 10;
    p.batchCount = 3;

    std::mutex resMutex;
    RenderJobResult batch1;
    engine.submit(src, p, tmp.path, nullptr, [&](RenderJobResult r)
    {
        std::lock_guard<std::mutex> lock(resMutex);
        batch1 = std::move(r);
    });
    engine.waitForIdle();

    REQUIRE(batch1.ok);
    REQUIRE(batch1.variations.size() == 3U);
    REQUIRE(batch1.primaryPreview != nullptr);

    SourceManager sm;
    for (const auto& v : batch1.variations)
    {
        REQUIRE(std::filesystem::exists(v.filePath));
        CHECK(v.filePath.filename().string().find("_v01_") != std::string::npos);
        auto reloaded = sm.loadFile(v.filePath);
        REQUIRE(reloaded.ok);
        CHECK(reloaded.metadata.originalBitDepth == 24);
        CHECK(reloaded.metadata.numFrames == v.totalFrames);
    }

    // Second identical batch -> v02 (never overwrites v01)
    RenderJobResult batch2;
    engine.submit(src, p, tmp.path, nullptr, [&](RenderJobResult r)
    {
        std::lock_guard<std::mutex> lock(resMutex);
        batch2 = std::move(r);
    });
    engine.waitForIdle();

    REQUIRE(batch2.ok);
    REQUIRE(batch2.variations.size() == 3U);
    CHECK(batch2.variations[0].filePath.filename().string().find("_v02_") != std::string::npos);
    CHECK(std::filesystem::exists(batch1.variations[0].filePath));

    // Rapid-fire submit stress test (supersedes earlier Stretch jobs cleanly)
    RenderParams stress;
    stress.bars = 4;
    stress.bpm = 128.0;
    stress.mode = RiserMode::Stretch;
    stress.batchCount = 1;

    std::atomic<int> completedCount { 0 };
    std::atomic<int> canceledCount { 0 };
    std::uint64_t lastId = 0;
    std::vector<RenderJobResult> stressResults;

    for (int i = 0; i < 8; ++i)
    {
        stress.seed = static_cast<std::uint32_t>(100 + i);
        lastId = engine.submit(src, stress, tmp.path, nullptr, [&](RenderJobResult r)
        {
            if (r.canceled)
                ++canceledCount;
            else if (r.ok)
                ++completedCount;

            std::lock_guard<std::mutex> lock(resMutex);
            stressResults.push_back(std::move(r));
        });
    }
    engine.waitForIdle();

    CHECK(completedCount.load() >= 1);
    CHECK(canceledCount.load() >= 1);
    auto it = std::find_if(stressResults.begin(), stressResults.end(),
                           [lastId](const RenderJobResult& r) { return r.jobId == lastId; });
    REQUIRE(it != stressResults.end());
    REQUIRE(it->ok);
    CHECK(std::filesystem::exists(it->variations[0].filePath));

    // Ensure ZERO stale .tmp.* files remain in export directory
    int tmpCount = 0;
    for (const auto& entry : std::filesystem::directory_iterator(tmp.path))
    {
        if (entry.path().filename().string().find(".tmp.") != std::string::npos)
            ++tmpCount;
    }
    CHECK(tmpCount == 0);
}
