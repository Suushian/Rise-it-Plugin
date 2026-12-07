#pragma once

#include "common/RiseItConfig.h"
#include "dsp/AudioBuffer.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace riseit::dsp
{

struct SourceLimits
{
    double maxDurationSec = kMaxSourceDurationSec;
    std::uint64_t maxFileBytes = kMaxSourceFileBytes;
};

struct SourceMetadata
{
    std::string filename;
    std::string format; // "WAV", "AIFF", or "Memory"
    double sampleRate = kDefaultSampleRate;
    int originalChannels = 0;
    int originalBitDepth = 0;
    bool isFloatingPoint = false;
    std::size_t numFrames = 0;
    double durationSec = 0.0;
    std::uint64_t fileSizeBytes = 0;
    float peakLinear = 0.0f;
    double peakDbfs = -180.0;
    // Scale factor >= 1.0 used when embedding >0 dBFS float32 sources into 24-bit integer FLAC (AD-05).
    float gainScale = 1.0f;
};

struct WaveformBucket
{
    float minVal = 0.0f;
    float maxVal = 0.0f;
    float peakAbs = 0.0f;
    float rms = 0.0f;
};

struct SourceLoadResult
{
    bool ok = false;
    SourceMetadata metadata;
    std::shared_ptr<const StereoAudioBuffer> audio;
    std::string error;
};

// Pure C++20 source decoder, validator, region trimmer, resampler, and waveform summarizer.
// Supports WAV (PCM 8/16/24/32 + IEEE float 32/64 + WAVE_FORMAT_EXTENSIBLE) and
// AIFF/AIFC (PCM 16/24/32 BE/LE + float32 BE). Hosts/UI can also feed pre-decoded
// buffers (e.g. FLAC/MP3 from JUCE AudioFormatManager) via loadFromBuffer().
class SourceManager final
{
public:
    SourceLoadResult loadFile(const std::filesystem::path& path,
                              const SourceLimits& limits = {}) const;

    SourceLoadResult loadBytes(std::span<const std::uint8_t> bytes,
                               const std::string& filename,
                               const SourceLimits& limits = {}) const;

    SourceLoadResult loadFromBuffer(StereoAudioBuffer buffer,
                                    const std::string& filename,
                                    int originalChannels = 2,
                                    int originalBitDepth = 32,
                                    bool isFloatingPoint = true,
                                    std::uint64_t fileSizeBytes = 0,
                                    const SourceLimits& limits = {}) const;

    // Extracts trimmed region [startSec, endSec]. endSec < 0 uses the end of the source.
    static StereoAudioBuffer extractRegion(const StereoAudioBuffer& source,
                                           double startSec,
                                           double endSec);

    // Resamples buffer using 4-point cubic Catmull-Rom interpolation when rates differ.
    static StereoAudioBuffer resampleTo(const StereoAudioBuffer& source,
                                        double targetSampleRate);

    // Computes downsampled waveform peaks for UI display across [startSec, endSec].
    static std::vector<WaveformBucket> computeWaveformPeaks(const StereoAudioBuffer& source,
                                                            std::size_t numBuckets,
                                                            double startSec = 0.0,
                                                            double endSec = -1.0);
};

} // namespace riseit::dsp
