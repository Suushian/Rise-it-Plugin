#include "common/ExportNaming.h"

#include "common/DeterministicRng.h"
#include "common/RiseItConfig.h"
#include "common/Timing.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>
#include <thread>

namespace riseit
{
namespace
{

std::string sanitizeToken(std::string_view raw, std::string_view fallback)
{
    std::string out;
    out.reserve(raw.size());
    for (char rawCh : raw)
    {
        const auto ch = static_cast<unsigned char>(rawCh);
        if (std::isalnum(ch) || ch == '-' || ch == '_')
            out.push_back(rawCh);
    }
    if (out.empty())
        return std::string(fallback);
    return out;
}

std::string formatBpmToken(double bpm)
{
    const double safe = clampBpm(bpm);
    const double roundedInt = std::round(safe);
    if (std::abs(safe - roundedInt) < 0.05)
        return std::to_string(static_cast<int>(roundedInt));

    // Use 'p' instead of '.' so filenames stay unambiguous across hosts and shells.
    const int tenths = static_cast<int>(std::llround(safe * 10.0));
    const int whole = tenths / 10;
    const int frac = tenths % 10;
    if (frac == 0)
        return std::to_string(whole);
    return std::to_string(whole) + "p" + std::to_string(frac);
}

std::string makeUniqueTempSuffix()
{
    const auto now = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    SplitMix64 rng(now ^ 0x517cc1b727220a95ULL);
    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << rng.nextU64();
    return oss.str();
}

} // namespace

std::string formatExportFilename(const ExportNameSpec& spec)
{
    const int safeBars = std::max(1, spec.bars);
    const int safeVersion = std::max(1, spec.version);
    const std::string modeToken = sanitizeToken(spec.mode, "Stretch");

    std::ostringstream oss;
    oss << kPluginName
        << '_' << safeBars << "bar"
        << '_' << formatBpmToken(spec.bpm) << "bpm"
        << '_' << modeToken;

    if (!spec.suffix.empty())
        oss << '_' << sanitizeToken(spec.suffix, "tag");

    oss << "_v" << std::setw(2) << std::setfill('0') << safeVersion
        << "_seed" << std::setw(3) << std::setfill('0') << spec.seed
        << ".wav";

    return oss.str();
}

std::filesystem::path allocateUniqueExportPath(const std::filesystem::path& directory,
                                               ExportNameSpec spec)
{
    spec.version = std::max(1, spec.version);
    std::error_code ec;
    for (int attempt = 0; attempt < 9999; ++attempt)
    {
        auto candidate = directory / formatExportFilename(spec);
        ec.clear();
        const bool exists = std::filesystem::exists(candidate, ec);
        if (!exists && !ec)
            return candidate;
        ++spec.version;
    }
    return directory / formatExportFilename(spec);
}

int allocateUniqueBatchVersion(const std::filesystem::path& directory,
                               const ExportNameSpec& baseSpec,
                               int count)
{
    const int safeCount = std::max(1, count);
    int version = std::max(1, baseSpec.version);
    std::error_code ec;

    for (int attempt = 0; attempt < 9999; ++attempt)
    {
        bool anyExists = false;
        for (int i = 0; i < safeCount; ++i)
        {
            ExportNameSpec item = baseSpec;
            item.version = version;
            item.seed = baseSpec.seed + static_cast<std::uint32_t>(i);
            ec.clear();
            if (std::filesystem::exists(directory / formatExportFilename(item), ec) || ec)
            {
                anyExists = true;
                break;
            }
        }
        if (!anyExists)
            return version;
        ++version;
    }

    return version;
}

AtomicWriteResult writeFileAtomic(const std::filesystem::path& targetPath,
                                  std::span<const std::uint8_t> bytes,
                                  bool allowOverwrite)
{
    AtomicWriteResult result;
    result.path = targetPath;

    const auto parent = targetPath.parent_path();
    std::error_code ec;
    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, ec);
        if (ec)
        {
            result.error = "Could not create export directory: " + ec.message();
            return result;
        }
    }

    if (!allowOverwrite && std::filesystem::exists(targetPath, ec))
    {
        result.error = "Target file already exists (overwrite refused): " + targetPath.string();
        return result;
    }

    std::filesystem::path tempPath;
    for (int i = 0; i < 16; ++i)
    {
        auto candidate = targetPath;
        candidate += ".tmp." + makeUniqueTempSuffix();
        ec.clear();
        if (!std::filesystem::exists(candidate, ec))
        {
            tempPath = std::move(candidate);
            break;
        }
    }

    if (tempPath.empty())
    {
        result.error = "Could not allocate unique temporary filename.";
        return result;
    }

    {
        std::ofstream ofs(tempPath, std::ios::binary | std::ios::trunc);
        if (!ofs)
        {
            result.error = "Could not open temporary file for writing.";
            return result;
        }

        if (!bytes.empty())
        {
            ofs.write(reinterpret_cast<const char*>(bytes.data()),
                      static_cast<std::streamsize>(bytes.size()));
        }
        ofs.flush();
        if (!ofs.good())
        {
            ofs.close();
            std::filesystem::remove(tempPath, ec);
            result.error = "Failed while flushing data to temporary file.";
            return result;
        }
    }

    // Retry briefly on transient sharing/permission errors (e.g. OneDrive sync or AV
    // scanning the freshly flushed temp file on Windows — recorded in Phase 0 report).
    constexpr int kRetryDelaysMs[] { 15, 30, 50, 80, 120 };
    constexpr int kMaxAttempts = 1 + static_cast<int>(sizeof(kRetryDelaysMs) / sizeof(kRetryDelaysMs[0]));

    for (int attempt = 0; attempt < kMaxAttempts; ++attempt)
    {
        ec.clear();
        if (!allowOverwrite && std::filesystem::exists(targetPath, ec))
        {
            std::filesystem::remove(tempPath, ec);
            result.error = "Target file appeared concurrently (overwrite refused).";
            return result;
        }

        if (allowOverwrite && std::filesystem::exists(targetPath, ec))
        {
            std::filesystem::remove(targetPath, ec);
        }

        ec.clear();
        std::filesystem::rename(tempPath, targetPath, ec);
        if (!ec)
        {
            result.ok = true;
            return result;
        }

        const bool isTransient =
            (ec == std::errc::permission_denied)
            || (ec == std::errc::device_or_resource_busy)
            || (ec == std::errc::resource_unavailable_try_again)
            || (ec.value() == 5)   // Windows ERROR_ACCESS_DENIED
            || (ec.value() == 32)  // Windows ERROR_SHARING_VIOLATION
            || (ec.value() == 33); // Windows ERROR_LOCK_VIOLATION

        if (!isTransient || attempt + 1 >= kMaxAttempts)
            break;

        std::this_thread::sleep_for(std::chrono::milliseconds(kRetryDelaysMs[attempt]));
    }

    std::error_code rmEc;
    std::filesystem::remove(tempPath, rmEc);
    result.error = "Could not commit WAV file atomically: " + ec.message();
    return result;
}

} // namespace riseit
