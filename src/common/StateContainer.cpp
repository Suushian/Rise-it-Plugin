#include "common/StateContainer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace riseit
{
namespace
{

void appendU32LE(std::vector<std::uint8_t>& out, std::uint32_t v)
{
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

bool readU32LE(std::span<const std::uint8_t> bytes, std::size_t& offset, std::uint32_t& out) noexcept
{
    if (offset > bytes.size() || (bytes.size() - offset) < 4U)
        return false;

    out = static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U)
        | (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U)
        | (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
    offset += 4U;
    return true;
}

} // namespace

std::vector<std::uint8_t> packStateContainer(std::string_view metadataJson,
                                             std::span<const std::uint8_t> embeddedAudio)
{
    if (metadataJson.size() > kMaxStateMetadataBytes
        || embeddedAudio.size() > kMaxStateEmbeddedAudioBytes)
    {
        return {};
    }

    const auto jsonLen = static_cast<std::uint32_t>(metadataJson.size());
    const auto audioLen = static_cast<std::uint32_t>(embeddedAudio.size());

    // Header: 4 (magic) + 4 (version) + 4 (jsonLen) + N + 4 (audioLen) + M
    std::vector<std::uint8_t> out;
    out.reserve(16U + metadataJson.size() + embeddedAudio.size());

    for (char c : kStateMagic)
        out.push_back(static_cast<std::uint8_t>(c));

    appendU32LE(out, kStateContainerVersion);
    appendU32LE(out, jsonLen);
    if (!metadataJson.empty())
    {
        const auto* p = reinterpret_cast<const std::uint8_t*>(metadataJson.data());
        out.insert(out.end(), p, p + metadataJson.size());
    }

    appendU32LE(out, audioLen);
    if (!embeddedAudio.empty())
        out.insert(out.end(), embeddedAudio.begin(), embeddedAudio.end());

    return out;
}

StateUnpackResult unpackStateContainer(std::span<const std::uint8_t> bytes)
{
    StateUnpackResult res;
    if (bytes.size() < 16U)
    {
        res.error = "State chunk too small to contain RSIT header.";
        return res;
    }

    if (std::memcmp(bytes.data(), kStateMagic.data(), kStateMagic.size()) != 0)
    {
        res.error = "Invalid state container magic (expected RSIT).";
        return res;
    }

    std::size_t offset = kStateMagic.size();
    std::uint32_t version = 0;
    if (!readU32LE(bytes, offset, version))
    {
        res.error = "Truncated container version.";
        return res;
    }

    if (version != kStateContainerVersion)
    {
        res.error = "Unsupported RSIT container version: " + std::to_string(version);
        return res;
    }

    std::uint32_t jsonLen = 0;
    if (!readU32LE(bytes, offset, jsonLen))
    {
        res.error = "Truncated metadata length.";
        return res;
    }

    if (jsonLen == 0U || jsonLen > kMaxStateMetadataBytes || jsonLen > (bytes.size() - offset))
    {
        res.error = "Invalid or out-of-bounds metadata JSON length.";
        return res;
    }

    res.data.containerVersion = version;
    res.data.metadataJson.assign(reinterpret_cast<const char*>(bytes.data() + offset), jsonLen);
    offset += jsonLen;

    std::uint32_t audioLen = 0;
    if (!readU32LE(bytes, offset, audioLen))
    {
        res.error = "Truncated embedded audio length.";
        return res;
    }

    if (audioLen > kMaxStateEmbeddedAudioBytes || audioLen > (bytes.size() - offset))
    {
        res.error = "Invalid or out-of-bounds embedded audio length.";
        return res;
    }

    if (audioLen > 0U)
    {
        const auto* aPtr = bytes.data() + offset;
        res.data.embeddedAudio.assign(aPtr, aPtr + audioLen);
    }

    res.ok = true;
    return res;
}

float computeEmbedGainScale(float peakLinear) noexcept
{
    if (!std::isfinite(peakLinear) || peakLinear <= 1.0f)
        return 1.0f;
    return peakLinear;
}

} // namespace riseit
