#include "common/SpikeWavGenerator.h"

#include "common/DeterministicRng.h"
#include "common/ExportNaming.h"
#include "common/Timing.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit
{
namespace
{

void appendU16LE(std::vector<std::uint8_t>& buf, std::uint16_t v)
{
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
}

void appendU32LE(std::vector<std::uint8_t>& buf, std::uint32_t v)
{
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFU));
}

void appendS24LE(std::vector<std::uint8_t>& buf, float sample)
{
    const float clamped = std::clamp(sample, -1.0f, 1.0f);
    // Symmetric signed 24-bit full scale: [-8388607, +8388607].
    const auto scaled = static_cast<std::int32_t>(std::llround(static_cast<double>(clamped) * 8388607.0));
    const auto clampedInt = std::clamp<std::int32_t>(scaled, -8388608, 8388607);
    const auto bits = static_cast<std::uint32_t>(clampedInt);
    buf.push_back(static_cast<std::uint8_t>(bits & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((bits >> 8) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((bits >> 16) & 0xFFU));
}

} // namespace

std::vector<std::uint8_t> encodeStereoWav24(const std::vector<float>& left,
                                            const std::vector<float>& right,
                                            int sampleRate)
{
    const std::size_t numFrames = std::min(left.size(), right.size());
    constexpr std::uint16_t numChannels = 2;
    constexpr std::uint16_t bitsPerSample = 24;
    constexpr std::uint16_t bytesPerSample = bitsPerSample / 8;
    constexpr std::uint16_t blockAlign = numChannels * bytesPerSample;
    const auto safeSr = static_cast<std::uint32_t>(std::max(8000, sampleRate));
    const std::uint32_t byteRate = safeSr * blockAlign;
    const auto dataBytes = static_cast<std::uint32_t>(numFrames * blockAlign);
    const std::uint32_t riffChunkSize = 36U + dataBytes;

    std::vector<std::uint8_t> out;
    out.reserve(44U + dataBytes);

    // RIFF header
    out.insert(out.end(), { 'R', 'I', 'F', 'F' });
    appendU32LE(out, riffChunkSize);
    out.insert(out.end(), { 'W', 'A', 'V', 'E' });

    // fmt chunk (PCM = 1)
    out.insert(out.end(), { 'f', 'm', 't', ' ' });
    appendU32LE(out, 16U);
    appendU16LE(out, 1U);
    appendU16LE(out, numChannels);
    appendU32LE(out, safeSr);
    appendU32LE(out, byteRate);
    appendU16LE(out, blockAlign);
    appendU16LE(out, bitsPerSample);

    // data chunk
    out.insert(out.end(), { 'd', 'a', 't', 'a' });
    appendU32LE(out, dataBytes);

    for (std::size_t i = 0; i < numFrames; ++i)
    {
        appendS24LE(out, left[i]);
        appendS24LE(out, right[i]);
    }

    return out;
}

void synthesizeSpikeRiser(const SpikeWavSpec& spec,
                          std::vector<float>& outLeft,
                          std::vector<float>& outRight,
                          float& outPeakLinear)
{
    const double safeSr = (spec.sampleRate > 0.0) ? spec.sampleRate : kDefaultSampleRate;
    const auto numFrames = static_cast<std::size_t>(buildSampleCount(spec.bars, spec.bpm, safeSr));
    outLeft.assign(numFrames, 0.0f);
    outRight.assign(numFrames, 0.0f);

    SplitMix64 rng(static_cast<std::uint64_t>(spec.seed) * 0x9e3779b97f4a7c15ULL + 0x123456789abcdef0ULL);

    // Deterministic variation per seed so batch spike files are clearly audible and distinct.
    const double baseFreqHz = 110.0 + rng.nextDouble01() * 55.0; // A2..A3-ish
    const double riseSemitones = 12.0 + static_cast<double>(spec.seed % 3U) * 6.0; // 12, 18, 24 st
    const double detuneRatio = 1.003 + rng.nextDouble01() * 0.008;
    const double noiseLevel = 0.14 + rng.nextDouble01() * 0.10;
    const double curvePower = 1.6 + rng.nextDouble01() * 0.8;

    const double twoPi = 2.0 * std::numbers::pi_v<double>;
    double phaseL = 0.0;
    double phaseR = 0.0;
    double phaseHarm = 0.0;
    double noiseStateL = 0.0;
    double noiseStateR = 0.0;

    const auto fadeSamples = static_cast<std::size_t>(
        std::min<double>(static_cast<double>(numFrames) * 0.1, std::round(safeSr * 0.005)));

    float peak = 0.0f;
    const double invDenom = (numFrames > 1) ? 1.0 / static_cast<double>(numFrames - 1) : 1.0;

    for (std::size_t i = 0; i < numFrames; ++i)
    {
        const double t = static_cast<double>(i) * invDenom;
        const double shaped = std::pow(t, curvePower);

        const double freq = baseFreqHz * semitonesToSpeedRatio(shaped * riseSemitones);
        const double incL = twoPi * freq / safeSr;
        const double incR = twoPi * (freq * detuneRatio) / safeSr;
        const double incHarm = twoPi * (freq * 1.5) / safeSr; // fifth harmonic

        phaseL = std::fmod(phaseL + incL, twoPi);
        phaseR = std::fmod(phaseR + incR, twoPi);
        phaseHarm = std::fmod(phaseHarm + incHarm, twoPi);

        // Simple rising one-pole lowpass noise sweep.
        const double cutoffHz = 250.0 + shaped * 7500.0;
        const double alpha = std::clamp(twoPi * cutoffHz / (safeSr + twoPi * cutoffHz), 0.001, 0.95);
        noiseStateL += alpha * (rng.nextDoubleSigned() - noiseStateL);
        noiseStateR += alpha * (rng.nextDoubleSigned() - noiseStateR);

        // Stereo width opens from near-mono at t=0 to wide at t=1.
        const double toneL = std::sin(phaseL) + 0.28 * shaped * std::sin(phaseHarm);
        const double toneR = std::sin(phaseR) + 0.28 * shaped * std::sin(phaseHarm + 0.35 * shaped);
        const double rawL = 0.58 * toneL + noiseLevel * noiseStateL;
        const double rawR = 0.58 * toneR + noiseLevel * noiseStateR;

        const double mid = 0.5 * (rawL + rawR);
        const double side = 0.5 * (rawL - rawR) * (0.1 + 0.9 * shaped);

        double env = 0.03 + 0.97 * shaped;
        if (fadeSamples > 0)
        {
            if (i < fadeSamples)
                env *= static_cast<double>(i) / static_cast<double>(fadeSamples);
            if (i >= numFrames - fadeSamples)
                env *= static_cast<double>(numFrames - 1 - i) / static_cast<double>(fadeSamples);
        }

        const auto sampleL = static_cast<float>((mid + side) * env);
        const auto sampleR = static_cast<float>((mid - side) * env);
        outLeft[i] = sampleL;
        outRight[i] = sampleR;
        peak = std::max({ peak, std::abs(sampleL), std::abs(sampleR) });
    }

    // Downward-only safety ceiling at -1.5 dBFS (comfortably below -1.0 dBFS target).
    const float ceiling = std::pow(10.0f, -1.5f / 20.0f);
    if (peak > ceiling && peak > 0.0f)
    {
        const float scale = ceiling / peak;
        for (std::size_t i = 0; i < numFrames; ++i)
        {
            outLeft[i] *= scale;
            outRight[i] *= scale;
        }
        peak = ceiling;
    }

    outPeakLinear = peak;
}

GeneratedWavInfo writeSpikeWavFile(const std::filesystem::path& directory,
                                   const SpikeWavSpec& spec,
                                   int forcedVersion)
{
    GeneratedWavInfo info;
    const int safeSr = static_cast<int>(std::llround((spec.sampleRate > 0.0) ? spec.sampleRate : kDefaultSampleRate));
    info.sampleRate = safeSr;
    info.numChannels = 2;
    info.bitDepth = 24;

    ExportNameSpec nameSpec;
    nameSpec.bars = spec.bars;
    nameSpec.bpm = clampBpm(spec.bpm);
    nameSpec.mode = spec.modeLabel;
    nameSpec.seed = spec.seed;
    nameSpec.version = (forcedVersion > 0) ? forcedVersion : 1;

    const auto targetPath = (forcedVersion > 0)
                                ? (directory / formatExportFilename(nameSpec))
                                : allocateUniqueExportPath(directory, nameSpec);

    std::vector<float> left;
    std::vector<float> right;
    float peak = 0.0f;
    synthesizeSpikeRiser(spec, left, right, peak);

    const auto wavBytes = encodeStereoWav24(left, right, safeSr);
    const auto writeRes = writeFileAtomic(targetPath, wavBytes, /*allowOverwrite=*/false);

    info.filePath = targetPath;
    info.numFrames = static_cast<std::int64_t>(left.size());
    info.durationSec = static_cast<double>(left.size()) / static_cast<double>(safeSr);
    info.peakLinear = peak;
    info.peakDbfs = (peak > 1e-9f) ? 20.0 * std::log10(static_cast<double>(peak)) : -144.0;
    info.ok = writeRes.ok;
    info.error = writeRes.error;
    return info;
}

std::vector<GeneratedWavInfo> writeSpikeBatchWavFiles(const std::filesystem::path& directory,
                                                      const SpikeWavSpec& baseSpec,
                                                      int count)
{
    const int safeCount = std::max(1, count);
    ExportNameSpec nameSpec;
    nameSpec.bars = baseSpec.bars;
    nameSpec.bpm = clampBpm(baseSpec.bpm);
    nameSpec.mode = baseSpec.modeLabel;
    nameSpec.seed = baseSpec.seed;
    nameSpec.version = 1;

    const int version = allocateUniqueBatchVersion(directory, nameSpec, safeCount);

    std::vector<GeneratedWavInfo> results;
    results.reserve(static_cast<std::size_t>(safeCount));
    for (int i = 0; i < safeCount; ++i)
    {
        SpikeWavSpec itemSpec = baseSpec;
        itemSpec.seed = baseSpec.seed + static_cast<std::uint32_t>(i);
        results.push_back(writeSpikeWavFile(directory, itemSpec, version));
    }
    return results;
}

} // namespace riseit
