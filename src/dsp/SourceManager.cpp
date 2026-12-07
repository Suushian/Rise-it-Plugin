#include "dsp/SourceManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <system_error>

namespace riseit::dsp
{
namespace
{

std::uint16_t readU16LE(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint16_t>(p[0])
         | static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U);
}

std::uint32_t readU32LE(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint32_t>(p[0])
         | (static_cast<std::uint32_t>(p[1]) << 8U)
         | (static_cast<std::uint32_t>(p[2]) << 16U)
         | (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::uint64_t readU64LE(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint64_t>(readU32LE(p))
         | (static_cast<std::uint64_t>(readU32LE(p + 4)) << 32U);
}

std::uint16_t readU16BE(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[0]) << 8U)
         | static_cast<std::uint16_t>(p[1]);
}

std::uint32_t readU32BE(const std::uint8_t* p) noexcept
{
    return (static_cast<std::uint32_t>(p[0]) << 24U)
         | (static_cast<std::uint32_t>(p[1]) << 16U)
         | (static_cast<std::uint32_t>(p[2]) << 8U)
         | static_cast<std::uint32_t>(p[3]);
}

float readS24LE(const std::uint8_t* p) noexcept
{
    std::int32_t v = static_cast<std::int32_t>(p[0])
                   | (static_cast<std::int32_t>(p[1]) << 8)
                   | (static_cast<std::int32_t>(p[2]) << 16);
    if ((v & 0x800000) != 0)
        v |= ~0xFFFFFF;
    return static_cast<float>(static_cast<double>(v) / 8388608.0);
}

float readS24BE(const std::uint8_t* p) noexcept
{
    std::int32_t v = (static_cast<std::int32_t>(p[0]) << 16)
                   | (static_cast<std::int32_t>(p[1]) << 8)
                   | static_cast<std::int32_t>(p[2]);
    if ((v & 0x800000) != 0)
        v |= ~0xFFFFFF;
    return static_cast<float>(static_cast<double>(v) / 8388608.0);
}

float readF32FromBits(std::uint32_t bits) noexcept
{
    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(out));
    return std::isfinite(out) ? out : 0.0f;
}

float readF64FromBits(std::uint64_t bits) noexcept
{
    double out = 0.0;
    std::memcpy(&out, &bits, sizeof(out));
    return std::isfinite(out) ? static_cast<float>(out) : 0.0f;
}

bool tagEquals(const std::uint8_t* p, const char (&tag)[5]) noexcept
{
    return std::memcmp(p, tag, 4) == 0;
}

// Decodes 80-bit IEEE 754 big-endian extended float (AIFF COMM chunk sample rate).
double decodeIeeeExtended80(const std::uint8_t* p) noexcept
{
    const bool negative = (p[0] & 0x80U) != 0;
    const int exponent = ((static_cast<int>(p[0] & 0x7FU) << 8) | static_cast<int>(p[1]));
    const std::uint32_t hiMant = readU32BE(p + 2);
    const std::uint32_t loMant = readU32BE(p + 6);

    if (exponent == 0 && hiMant == 0 && loMant == 0)
        return 0.0;
    if (exponent == 0x7FFF)
        return 0.0; // Inf/NaN rejected as invalid sample rate

    const int e = exponent - 16383;
    double value = std::ldexp(static_cast<double>(hiMant), e - 31)
                 + std::ldexp(static_cast<double>(loMant), e - 63);
    return negative ? -value : value;
}

float decodeSampleLE(const std::uint8_t* p, int bitsPerSample, bool isFloat) noexcept
{
    if (isFloat)
    {
        if (bitsPerSample == 32)
            return readF32FromBits(readU32LE(p));
        if (bitsPerSample == 64)
            return readF64FromBits(readU64LE(p));
        return 0.0f;
    }

    switch (bitsPerSample)
    {
        case 8:
            return (static_cast<float>(p[0]) - 128.0f) / 128.0f;
        case 16:
            return static_cast<float>(static_cast<std::int16_t>(readU16LE(p))) / 32768.0f;
        case 24:
            return readS24LE(p);
        case 32:
            return static_cast<float>(static_cast<double>(static_cast<std::int32_t>(readU32LE(p))) / 2147483648.0);
        default:
            return 0.0f;
    }
}

float decodeSampleBE(const std::uint8_t* p, int bitsPerSample, bool isFloat) noexcept
{
    if (isFloat)
    {
        if (bitsPerSample == 32)
            return readF32FromBits(readU32BE(p));
        return 0.0f;
    }

    switch (bitsPerSample)
    {
        case 8:
            return static_cast<float>(static_cast<std::int8_t>(p[0])) / 128.0f;
        case 16:
            return static_cast<float>(static_cast<std::int16_t>(readU16BE(p))) / 32768.0f;
        case 24:
            return readS24BE(p);
        case 32:
            return static_cast<float>(static_cast<double>(static_cast<std::int32_t>(readU32BE(p))) / 2147483648.0);
        default:
            return 0.0f;
    }
}

SourceLoadResult finalizeLoadedBuffer(StereoAudioBuffer buffer,
                                      const std::string& filename,
                                      const std::string& format,
                                      int originalChannels,
                                      int originalBitDepth,
                                      bool isFloatingPoint,
                                      std::uint64_t fileSizeBytes,
                                      const SourceLimits& limits)
{
    SourceLoadResult res;

    if (buffer.sampleRate < 8000.0 || buffer.sampleRate > 384000.0 || !std::isfinite(buffer.sampleRate))
    {
        res.error = "Unsupported or invalid sample rate.";
        return res;
    }

    const std::size_t frames = buffer.numFrames();
    if (frames == 0U)
    {
        res.error = "Audio file contains no samples.";
        return res;
    }

    const double durSec = static_cast<double>(frames) / buffer.sampleRate;
    if (limits.maxDurationSec > 0.0 && durSec > limits.maxDurationSec + 1e-4)
    {
        res.error = "Source exceeds maximum allowed duration ("
                  + std::to_string(static_cast<int>(std::round(limits.maxDurationSec))) + " s).";
        return res;
    }

    // Sanitize any non-finite samples and compute exact peak & headroom gainScale.
    float peak = 0.0f;
    for (std::size_t i = 0; i < frames; ++i)
    {
        if (!std::isfinite(buffer.left[i]))
            buffer.left[i] = 0.0f;
        if (!std::isfinite(buffer.right[i]))
            buffer.right[i] = 0.0f;
        peak = std::max({ peak, std::abs(buffer.left[i]), std::abs(buffer.right[i]) });
    }

    res.metadata.filename = filename;
    res.metadata.format = format;
    res.metadata.sampleRate = buffer.sampleRate;
    res.metadata.originalChannels = originalChannels;
    res.metadata.originalBitDepth = originalBitDepth;
    res.metadata.isFloatingPoint = isFloatingPoint;
    res.metadata.numFrames = frames;
    res.metadata.durationSec = durSec;
    res.metadata.fileSizeBytes = fileSizeBytes;
    res.metadata.peakLinear = peak;
    res.metadata.peakDbfs = (peak > 1e-9f) ? 20.0 * std::log10(static_cast<double>(peak)) : -180.0;
    res.metadata.gainScale = (peak > 1.0f) ? peak : 1.0f;

    res.audio = std::make_shared<const StereoAudioBuffer>(std::move(buffer));
    res.ok = true;
    return res;
}

SourceLoadResult decodeWav(std::span<const std::uint8_t> bytes,
                           const std::string& filename,
                           const SourceLimits& limits)
{
    SourceLoadResult err;
    if (bytes.size() < 44U)
    {
        err.error = "WAV file is truncated or too small.";
        return err;
    }

    bool hasFmt = false;
    bool hasData = false;
    std::uint16_t formatTag = 0;
    std::uint16_t numChannels = 0;
    std::uint32_t sampleRate = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bitsPerSample = 0;
    std::size_t dataOffset = 0;
    std::size_t dataSize = 0;

    std::size_t pos = 12U;
    while (pos + 8U <= bytes.size())
    {
        const std::uint8_t* hdr = bytes.data() + pos;
        const std::uint32_t chunkSize = readU32LE(hdr + 4);
        const std::size_t payloadPos = pos + 8U;

        if (chunkSize > bytes.size() - payloadPos)
        {
            // Strict rejection of truncated fmt or data chunks.
            if (tagEquals(hdr, "fmt ") || tagEquals(hdr, "data"))
            {
                err.error = "WAV file is truncated inside a required chunk.";
                return err;
            }
            break;
        }

        if (tagEquals(hdr, "fmt "))
        {
            if (chunkSize < 16U)
            {
                err.error = "Invalid WAV fmt chunk size.";
                return err;
            }
            const std::uint8_t* f = bytes.data() + payloadPos;
            formatTag = readU16LE(f + 0);
            numChannels = readU16LE(f + 2);
            sampleRate = readU32LE(f + 4);
            blockAlign = readU16LE(f + 12);
            bitsPerSample = readU16LE(f + 14);

            if (formatTag == 0xFFFEU) // WAVE_FORMAT_EXTENSIBLE
            {
                if (chunkSize < 40U)
                {
                    err.error = "Invalid WAVE_FORMAT_EXTENSIBLE chunk.";
                    return err;
                }
                formatTag = readU16LE(f + 24); // First 2 bytes of SubFormat GUID (1=PCM, 3=IEEE float)
            }
            hasFmt = true;
        }
        else if (tagEquals(hdr, "data"))
        {
            dataOffset = payloadPos;
            dataSize = chunkSize;
            hasData = true;
        }

        const std::size_t paddedSize = static_cast<std::size_t>(chunkSize) + (chunkSize & 1U);
        if (paddedSize > bytes.size() - payloadPos)
            break;
        pos = payloadPos + paddedSize;
    }

    if (!hasFmt || !hasData)
    {
        err.error = "WAV file is missing required fmt or data chunk.";
        return err;
    }

    const bool isFloat = (formatTag == 3U);
    const bool isPcm = (formatTag == 1U);
    if (!isFloat && !isPcm)
    {
        err.error = "Unsupported WAV encoding (only uncompressed PCM and IEEE float are supported).";
        return err;
    }

    if (numChannels == 0U || numChannels > 16U)
    {
        err.error = "Unsupported WAV channel count.";
        return err;
    }

    const bool validDepth = isFloat
        ? (bitsPerSample == 32U || bitsPerSample == 64U)
        : (bitsPerSample == 8U || bitsPerSample == 16U || bitsPerSample == 24U || bitsPerSample == 32U);
    if (!validDepth)
    {
        err.error = "Unsupported WAV bit depth.";
        return err;
    }

    const std::size_t bytesPerSample = bitsPerSample / 8U;
    const std::size_t expectedFrameBytes = bytesPerSample * numChannels;
    if (blockAlign == 0U || blockAlign < expectedFrameBytes)
    {
        err.error = "Invalid WAV block alignment.";
        return err;
    }

    if (dataSize % blockAlign != 0U)
    {
        err.error = "WAV data chunk length is not aligned to whole frames.";
        return err;
    }

    const std::size_t numFrames = dataSize / blockAlign;
    const double sr = static_cast<double>(sampleRate);
    if (sr < 8000.0 || sr > 384000.0)
    {
        err.error = "Unsupported WAV sample rate.";
        return err;
    }

    // Check duration before allocating full planar buffer.
    if (limits.maxDurationSec > 0.0 && (static_cast<double>(numFrames) / sr) > limits.maxDurationSec + 1e-4)
    {
        err.error = "Source exceeds maximum allowed duration ("
                  + std::to_string(static_cast<int>(std::round(limits.maxDurationSec))) + " s).";
        return err;
    }

    StereoAudioBuffer out(numFrames, sr);
    const std::uint8_t* src = bytes.data() + dataOffset;

    for (std::size_t i = 0; i < numFrames; ++i)
    {
        const std::uint8_t* frame = src + i * blockAlign;
        if (numChannels == 1U)
        {
            const float m = decodeSampleLE(frame, bitsPerSample, isFloat);
            out.left[i] = m;
            out.right[i] = m;
        }
        else if (numChannels == 2U)
        {
            out.left[i] = decodeSampleLE(frame, bitsPerSample, isFloat);
            out.right[i] = decodeSampleLE(frame + bytesPerSample, bitsPerSample, isFloat);
        }
        else
        {
            // Fold multi-channel sources evenly into stereo.
            float sumL = 0.0f;
            float sumR = 0.0f;
            int cntL = 0;
            int cntR = 0;
            for (std::uint16_t c = 0; c < numChannels; ++c)
            {
                const float s = decodeSampleLE(frame + c * bytesPerSample, bitsPerSample, isFloat);
                if ((c & 1U) == 0U)
                {
                    sumL += s;
                    ++cntL;
                }
                else
                {
                    sumR += s;
                    ++cntR;
                }
            }
            out.left[i] = (cntL > 0) ? sumL / static_cast<float>(cntL) : 0.0f;
            out.right[i] = (cntR > 0) ? sumR / static_cast<float>(cntR) : out.left[i];
        }
    }

    return finalizeLoadedBuffer(std::move(out),
                                filename,
                                "WAV",
                                static_cast<int>(numChannels),
                                static_cast<int>(bitsPerSample),
                                isFloat,
                                static_cast<std::uint64_t>(bytes.size()),
                                limits);
}

SourceLoadResult decodeAiff(std::span<const std::uint8_t> bytes,
                            const std::string& filename,
                            const SourceLimits& limits)
{
    SourceLoadResult err;
    if (bytes.size() < 46U)
    {
        err.error = "AIFF file is truncated or too small.";
        return err;
    }

    const bool isAifc = tagEquals(bytes.data() + 8, "AIFC");

    bool hasComm = false;
    bool hasSsnd = false;
    std::uint16_t numChannels = 0;
    std::uint32_t numSampleFrames = 0;
    std::uint16_t sampleSize = 0;
    double sampleRate = 0.0;
    bool littleEndian = false;
    bool isFloat = false;

    std::size_t ssndAudioOffset = 0;
    std::size_t ssndAudioBytes = 0;

    std::size_t pos = 12U;
    while (pos + 8U <= bytes.size())
    {
        const std::uint8_t* hdr = bytes.data() + pos;
        const std::uint32_t chunkSize = readU32BE(hdr + 4);
        const std::size_t payloadPos = pos + 8U;

        if (chunkSize > bytes.size() - payloadPos)
        {
            if (tagEquals(hdr, "COMM") || tagEquals(hdr, "SSND"))
            {
                err.error = "AIFF file is truncated inside a required chunk.";
                return err;
            }
            break;
        }

        if (tagEquals(hdr, "COMM"))
        {
            if (chunkSize < 18U)
            {
                err.error = "Invalid AIFF COMM chunk size.";
                return err;
            }
            const std::uint8_t* c = bytes.data() + payloadPos;
            numChannels = readU16BE(c + 0);
            numSampleFrames = readU32BE(c + 2);
            sampleSize = readU16BE(c + 6);
            sampleRate = decodeIeeeExtended80(c + 8);

            if (isAifc && chunkSize >= 22U)
            {
                const std::uint8_t* comp = c + 18;
                if (tagEquals(comp, "NONE"))
                {
                    littleEndian = false;
                    isFloat = false;
                }
                else if (tagEquals(comp, "sowt"))
                {
                    littleEndian = true;
                    isFloat = false;
                }
                else if (tagEquals(comp, "fl32") || tagEquals(comp, "FL32"))
                {
                    littleEndian = false;
                    isFloat = true;
                }
                else
                {
                    err.error = "Unsupported AIFC compression format.";
                    return err;
                }
            }
            hasComm = true;
        }
        else if (tagEquals(hdr, "SSND"))
        {
            if (chunkSize < 8U)
            {
                err.error = "Invalid AIFF SSND chunk size.";
                return err;
            }
            const std::uint8_t* s = bytes.data() + payloadPos;
            const std::uint32_t offset = readU32BE(s + 0);
            if (8U + offset > chunkSize)
            {
                err.error = "AIFF SSND offset exceeds chunk bounds.";
                return err;
            }
            ssndAudioOffset = payloadPos + 8U + offset;
            ssndAudioBytes = chunkSize - 8U - offset;
            hasSsnd = true;
        }

        const std::size_t paddedSize = static_cast<std::size_t>(chunkSize) + (chunkSize & 1U);
        if (paddedSize > bytes.size() - payloadPos)
            break;
        pos = payloadPos + paddedSize;
    }

    if (!hasComm || !hasSsnd)
    {
        err.error = "AIFF file is missing required COMM or SSND chunk.";
        return err;
    }

    if (numChannels == 0U || numChannels > 16U)
    {
        err.error = "Unsupported AIFF channel count.";
        return err;
    }

    const bool validDepth = isFloat
        ? (sampleSize == 32U)
        : (sampleSize == 8U || sampleSize == 16U || sampleSize == 24U || sampleSize == 32U);
    if (!validDepth)
    {
        err.error = "Unsupported AIFF bit depth.";
        return err;
    }

    if (sampleRate < 8000.0 || sampleRate > 384000.0)
    {
        err.error = "Unsupported AIFF sample rate.";
        return err;
    }

    if (limits.maxDurationSec > 0.0
        && (static_cast<double>(numSampleFrames) / sampleRate) > limits.maxDurationSec + 1e-4)
    {
        err.error = "Source exceeds maximum allowed duration ("
                  + std::to_string(static_cast<int>(std::round(limits.maxDurationSec))) + " s).";
        return err;
    }

    const std::size_t bytesPerSample = sampleSize / 8U;
    const std::size_t frameBytes = bytesPerSample * numChannels;
    const std::size_t requiredBytes = static_cast<std::size_t>(numSampleFrames) * frameBytes;
    if (requiredBytes > ssndAudioBytes)
    {
        err.error = "AIFF SSND chunk is truncated.";
        return err;
    }

    StereoAudioBuffer out(numSampleFrames, sampleRate);
    const std::uint8_t* src = bytes.data() + ssndAudioOffset;

    auto readSample = [littleEndian, sampleSize, isFloat](const std::uint8_t* ptr) noexcept -> float
    {
        return littleEndian ? decodeSampleLE(ptr, sampleSize, isFloat)
                            : decodeSampleBE(ptr, sampleSize, isFloat);
    };

    for (std::size_t i = 0; i < numSampleFrames; ++i)
    {
        const std::uint8_t* frame = src + i * frameBytes;
        if (numChannels == 1U)
        {
            const float m = readSample(frame);
            out.left[i] = m;
            out.right[i] = m;
        }
        else
        {
            out.left[i] = readSample(frame);
            out.right[i] = readSample(frame + bytesPerSample);
        }
    }

    return finalizeLoadedBuffer(std::move(out),
                                filename,
                                isAifc ? "AIFC" : "AIFF",
                                static_cast<int>(numChannels),
                                static_cast<int>(sampleSize),
                                isFloat,
                                static_cast<std::uint64_t>(bytes.size()),
                                limits);
}

inline float sampleClamped(const std::vector<float>& ch, std::int64_t idx) noexcept
{
    if (ch.empty())
        return 0.0f;
    const auto clamped = std::clamp<std::int64_t>(idx, 0, static_cast<std::int64_t>(ch.size() - 1U));
    return ch[static_cast<std::size_t>(clamped)];
}

inline float cubicCatmullRom(float y0, float y1, float y2, float y3, double frac) noexcept
{
    const double t = frac;
    const double t2 = t * t;
    const double t3 = t2 * t;
    const double a0 = -0.5 * y0 + 1.5 * y1 - 1.5 * y2 + 0.5 * y3;
    const double a1 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double a2 = -0.5 * y0 + 0.5 * y2;
    const double a3 = y1;
    return static_cast<float>(a0 * t3 + a1 * t2 + a2 * t + a3);
}

} // namespace

SourceLoadResult SourceManager::loadFile(const std::filesystem::path& path,
                                         const SourceLimits& limits) const
{
    SourceLoadResult err;
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec)
    {
        err.error = "Source file does not exist.";
        return err;
    }

    const std::uint64_t fileSize = std::filesystem::file_size(path, ec);
    if (ec)
    {
        err.error = "Could not inspect source file size.";
        return err;
    }

    if (fileSize == 0U)
    {
        err.error = "Source file is empty.";
        return err;
    }

    if (limits.maxFileBytes > 0U && fileSize > limits.maxFileBytes)
    {
        err.error = "Source file exceeds maximum allowed size (50 MB).";
        return err;
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs)
    {
        err.error = "Could not open source file for reading.";
        return err;
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fileSize));
    ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(fileSize));
    if (!ifs || static_cast<std::uint64_t>(ifs.gcount()) != fileSize)
    {
        err.error = "Failed to read complete source file.";
        return err;
    }

    return loadBytes(bytes, path.filename().string(), limits);
}

SourceLoadResult SourceManager::loadBytes(std::span<const std::uint8_t> bytes,
                                          const std::string& filename,
                                          const SourceLimits& limits) const
{
    SourceLoadResult err;
    if (bytes.size() < 12U)
    {
        err.error = "File is too small to be a valid audio file.";
        return err;
    }

    if (limits.maxFileBytes > 0U && bytes.size() > limits.maxFileBytes)
    {
        err.error = "Source file exceeds maximum allowed size (50 MB).";
        return err;
    }

    const std::uint8_t* hdr = bytes.data();
    if (tagEquals(hdr, "RIFF") && tagEquals(hdr + 8, "WAVE"))
        return decodeWav(bytes, filename, limits);

    if (tagEquals(hdr, "FORM") && (tagEquals(hdr + 8, "AIFF") || tagEquals(hdr + 8, "AIFC")))
        return decodeAiff(bytes, filename, limits);

    err.error = "Unsupported audio format (expected WAV or AIFF).";
    return err;
}

SourceLoadResult SourceManager::loadFromBuffer(StereoAudioBuffer buffer,
                                               const std::string& filename,
                                               int originalChannels,
                                               int originalBitDepth,
                                               bool isFloatingPoint,
                                               std::uint64_t fileSizeBytes,
                                               const SourceLimits& limits) const
{
    if (limits.maxFileBytes > 0U && fileSizeBytes > limits.maxFileBytes)
    {
        SourceLoadResult err;
        err.error = "Source file exceeds maximum allowed size (50 MB).";
        return err;
    }

    return finalizeLoadedBuffer(std::move(buffer),
                                filename,
                                "Memory",
                                originalChannels,
                                originalBitDepth,
                                isFloatingPoint,
                                fileSizeBytes,
                                limits);
}

StereoAudioBuffer SourceManager::extractRegion(const StereoAudioBuffer& source,
                                               double startSec,
                                               double endSec)
{
    const std::size_t total = source.numFrames();
    if (total == 0U || source.sampleRate <= 0.0)
        return StereoAudioBuffer(0U, source.sampleRate);

    const double safeStart = (std::isfinite(startSec) && startSec > 0.0) ? startSec : 0.0;
    const double totalSec = source.durationSec();
    const double safeEnd = (!std::isfinite(endSec) || endSec < 0.0) ? totalSec : std::min(endSec, totalSec);

    std::size_t startIdx = static_cast<std::size_t>(
        std::clamp<std::int64_t>(std::llround(safeStart * source.sampleRate), 0, static_cast<std::int64_t>(total - 1U)));
    std::size_t endIdx = static_cast<std::size_t>(
        std::clamp<std::int64_t>(std::llround(safeEnd * source.sampleRate), 0, static_cast<std::int64_t>(total)));

    if (endIdx <= startIdx)
        endIdx = std::min(total, startIdx + 1U);

    const std::size_t len = endIdx - startIdx;
    StereoAudioBuffer trimmed(len, source.sampleRate);
    std::copy_n(source.left.begin() + static_cast<std::ptrdiff_t>(startIdx), len, trimmed.left.begin());
    std::copy_n(source.right.begin() + static_cast<std::ptrdiff_t>(startIdx), len, trimmed.right.begin());
    return trimmed;
}

StereoAudioBuffer SourceManager::resampleTo(const StereoAudioBuffer& source,
                                            double targetSampleRate)
{
    const std::size_t inFrames = source.numFrames();
    if (inFrames == 0U || targetSampleRate <= 0.0 || source.sampleRate <= 0.0)
        return StereoAudioBuffer(0U, targetSampleRate > 0.0 ? targetSampleRate : kDefaultSampleRate);

    if (std::abs(source.sampleRate - targetSampleRate) < 1e-3)
        return source;

    const double ratio = source.sampleRate / targetSampleRate;
    const auto outFrames = static_cast<std::size_t>(
        std::max<std::int64_t>(1, std::llround(static_cast<double>(inFrames) * (targetSampleRate / source.sampleRate))));

    StereoAudioBuffer out(outFrames, targetSampleRate);
    for (std::size_t i = 0; i < outFrames; ++i)
    {
        const double pos = static_cast<double>(i) * ratio;
        const auto base = static_cast<std::int64_t>(std::floor(pos));
        const double frac = pos - static_cast<double>(base);

        out.left[i] = cubicCatmullRom(sampleClamped(source.left, base - 1),
                                      sampleClamped(source.left, base),
                                      sampleClamped(source.left, base + 1),
                                      sampleClamped(source.left, base + 2),
                                      frac);
        out.right[i] = cubicCatmullRom(sampleClamped(source.right, base - 1),
                                       sampleClamped(source.right, base),
                                       sampleClamped(source.right, base + 1),
                                       sampleClamped(source.right, base + 2),
                                       frac);
    }
    return out;
}

std::vector<WaveformBucket> SourceManager::computeWaveformPeaks(const StereoAudioBuffer& source,
                                                                std::size_t numBuckets,
                                                                double startSec,
                                                                double endSec)
{
    std::vector<WaveformBucket> buckets;
    if (numBuckets == 0U || source.empty())
        return buckets;

    const auto region = extractRegion(source, startSec, endSec);
    const std::size_t total = region.numFrames();
    buckets.resize(numBuckets);

    for (std::size_t b = 0; b < numBuckets; ++b)
    {
        const std::size_t i0 = (b * total) / numBuckets;
        const std::size_t i1 = std::max(i0 + 1U, ((b + 1U) * total) / numBuckets);
        const std::size_t clampedEnd = std::min(i1, total);

        float lo = 0.0f;
        float hi = 0.0f;
        float peak = 0.0f;
        double sumSq = 0.0;
        const std::size_t count = (clampedEnd > i0) ? (clampedEnd - i0) : 1U;
        for (std::size_t i = i0; i < clampedEnd; ++i)
        {
            const float l = region.left[i];
            const float r = region.right[i];
            const float mono = 0.5f * (l + r);
            lo = std::min(lo, mono);
            hi = std::max(hi, mono);
            peak = std::max({ peak, std::abs(l), std::abs(r) });
            sumSq += 0.5 * (static_cast<double>(l) * static_cast<double>(l)
                            + static_cast<double>(r) * static_cast<double>(r));
        }
        const float rmsVal = std::min(peak, static_cast<float>(std::sqrt(sumSq / static_cast<double>(count))));
        buckets[b] = WaveformBucket { lo, hi, peak, rmsVal };
    }
    return buckets;
}

} // namespace riseit::dsp
