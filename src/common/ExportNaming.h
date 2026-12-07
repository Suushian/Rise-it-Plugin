#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace riseit
{

struct ExportNameSpec
{
    int bars = 4;
    double bpm = 128.0;
    std::string mode = "Stretch";
    int version = 1;
    std::uint32_t seed = 1;
    std::string suffix; // optional tag, e.g. "spike"
};

// Formats e.g. "RiseIt_4bar_128bpm_Stretch_v01_seed001.wav".
std::string formatExportFilename(const ExportNameSpec& spec);

// Finds the first non-existent version vNN >= spec.version in directory (never overwrites — AD-03).
std::filesystem::path allocateUniqueExportPath(const std::filesystem::path& directory,
                                               ExportNameSpec spec);

// Allocates a single version vNN such that all `count` seeds (baseSeed .. baseSeed + count - 1)
// are unused in `directory`, keeping batch files grouped under the same version tag.
int allocateUniqueBatchVersion(const std::filesystem::path& directory,
                               const ExportNameSpec& baseSpec,
                               int count);

struct AtomicWriteResult
{
    bool ok = false;
    std::filesystem::path path;
    std::string error;
};

// Writes raw bytes to a temp file in the target directory, flushes, and atomically renames
// into targetPath. Refuses to overwrite an existing file when allowOverwrite == false.
AtomicWriteResult writeFileAtomic(const std::filesystem::path& targetPath,
                                  std::span<const std::uint8_t> bytes,
                                  bool allowOverwrite = false);

} // namespace riseit
