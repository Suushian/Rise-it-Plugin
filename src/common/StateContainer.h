#pragma once

#include "common/RiseItConfig.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace riseit
{

// Hard safety caps against malformed or hostile DAW state chunks (pluginval fuzzing).
inline constexpr std::uint32_t kMaxStateMetadataBytes = 16U * 1024U * 1024U;       // 16 MiB
inline constexpr std::uint32_t kMaxStateEmbeddedAudioBytes = 128U * 1024U * 1024U; // 128 MiB

struct StateContainerData
{
    std::uint32_t containerVersion = kStateContainerVersion;
    std::string metadataJson;
    std::vector<std::uint8_t> embeddedAudio;
};

struct StateUnpackResult
{
    bool ok = false;
    StateContainerData data;
    std::string error;
};

// Serializes metadata UTF-8 JSON and raw compressed audio bytes (FLAC or WAV fallback)
// into the RSIT v1 binary container without Base64 overhead (AD-05, 02-architecture.md).
std::vector<std::uint8_t> packStateContainer(std::string_view metadataJson,
                                             std::span<const std::uint8_t> embeddedAudio);

// Strictly validates magic, version, and bounds (overflow-safe) before unpacking.
StateUnpackResult unpackStateContainer(std::span<const std::uint8_t> bytes);

// Helpers for 32-bit float (>0 dBFS) lossless headroom preservation across 24-bit integer
// FLAC/WAV embedding (AD-05):
//  - computeEmbedGainScale(peak) returns max(1.0f, peak) for finite peaks.
//  - Dividing by gainScale ensures [-1.0, +1.0] prior to integer encoding.
//  - Multiplying restored samples by gainScale recovers original unclipped peak.
float computeEmbedGainScale(float peakLinear) noexcept;

} // namespace riseit
