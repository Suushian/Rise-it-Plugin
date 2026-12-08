#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace riseit
{

inline constexpr std::string_view kPluginName = "RiseIt";
inline constexpr std::string_view kPluginVersion = "1.1.0";
inline constexpr std::string_view kPluginAuthor = "SUSHIAN";

// Binary state container header ("RSIT", version 1 — AD-05, AD-16).
inline constexpr std::array<char, 4> kStateMagic { 'R', 'S', 'I', 'T' };
inline constexpr std::uint32_t kStateContainerVersion = 1;
inline constexpr std::uint32_t kStateSchemaVersion = 2;

// Persistent user paths (AD-03, AD-16).
inline constexpr std::string_view kExportFolderName = "Exports";
inline constexpr std::string_view kPresetsFolderName = "Presets";
inline constexpr std::string_view kPhase0SpikeSubfolder = "Phase0Spike";
inline constexpr std::string_view kSettingsFilename = "settings.json";

// Input & safety limits (FR-06, NFR-05).
inline constexpr double kMaxSourceDurationSec = 60.0;
inline constexpr std::uint64_t kMaxSourceFileBytes = 50ULL * 1024ULL * 1024ULL;
inline constexpr double kDefaultBpm = 128.0;
inline constexpr double kMinBpm = 20.0;
inline constexpr double kMaxBpm = 400.0;
inline constexpr int kDefaultBeatsPerBar = 4;
inline constexpr double kDefaultSampleRate = 48000.0;
inline constexpr int kExportBitDepth = 24;
inline constexpr double kTargetCeilingDbtp = -1.0;

// Allowed bar counts (FR-10) and batch counts (FR-22, AD-17).
inline constexpr std::array<int, 5> kAllowedBars { 1, 2, 4, 8, 16 };
inline constexpr std::array<int, 3> kAllowedBatchCounts { 1, 3, 5 };

} // namespace riseit
