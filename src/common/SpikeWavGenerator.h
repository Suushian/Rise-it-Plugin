#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace riseit
{

struct SpikeWavSpec
{
    int bars = 4;
    double bpm = 128.0;
    double sampleRate = 48000.0;
    std::uint32_t seed = 1;
    std::string modeLabel = "Spike";
};

struct GeneratedWavInfo
{
    bool ok = false;
    std::filesystem::path filePath;
    std::int64_t numFrames = 0;
    int numChannels = 2;
    int sampleRate = 48000;
    int bitDepth = 24;
    double durationSec = 0.0;
    float peakLinear = 0.0f;
    double peakDbfs = -144.0;
    std::string error;
};

// Encodes stereo interleaved float32 samples in [-1, 1] into a valid 24-bit PCM RIFF/WAVE buffer.
std::vector<std::uint8_t> encodeStereoWav24(const std::vector<float>& left,
                                            const std::vector<float>& right,
                                            int sampleRate);

// Generates a deterministic, click-free synthetic riser WAV file for the Phase 0 FL Studio drag spike.
void synthesizeSpikeRiser(const SpikeWavSpec& spec,
                          std::vector<float>& outLeft,
                          std::vector<float>& outRight,
                          float& outPeakLinear);

// Generates and atomically writes one spike WAV to `directory` without overwriting existing files.
GeneratedWavInfo writeSpikeWavFile(const std::filesystem::path& directory,
                                   const SpikeWavSpec& spec,
                                   int forcedVersion = 0);

// Generates and atomically writes `count` deterministic batch spike WAVs sharing the same vNN tag.
std::vector<GeneratedWavInfo> writeSpikeBatchWavFiles(const std::filesystem::path& directory,
                                                      const SpikeWavSpec& baseSpec,
                                                      int count);

} // namespace riseit
