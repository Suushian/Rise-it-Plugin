#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace riseit
{

// Global user settings stored outside project .flp state (%APPDATA%/RiseIt/settings.json).
struct GlobalSettings
{
    int schemaVersion = 1;
    // Empty means use platform default (Documents/RiseIt/Exports).
    std::string exportDirectory;
    // 0 = Follow host sample rate; otherwise 44100 or 48000.
    int exportSampleRate = 0;
    // UI scale fallback percent (100, 125, 150, 200).
    int uiScalePercent = 100;
    // Accent LED colour stored as ARGB 0xAARRGGBB (default electric cyan).
    std::uint32_t accentColor = 0xff22c8ffU;
};

struct SettingsSaveResult
{
    bool ok = false;
    std::string error;
};

// Pure C++20 JSON global preferences manager using atomic writes (with OneDrive/AV retry).
class SettingsManager final
{
public:
    SettingsManager(std::filesystem::path settingsFilePath,
                    std::filesystem::path defaultExportDirectory);

    // Loads from disk if present; gracefully keeps defaults if missing or corrupt.
    GlobalSettings load() const;

    // Atomically writes sanitized settings JSON to disk.
    SettingsSaveResult save(const GlobalSettings& settings) const;

    // Returns effective export directory (custom if non-empty, otherwise default).
    std::filesystem::path resolveExportDirectory(const GlobalSettings& settings) const;

    const std::filesystem::path& settingsFilePath() const noexcept { return settingsFilePath_; }
    const std::filesystem::path& defaultExportDirectory() const noexcept { return defaultExportDir_; }

    static GlobalSettings sanitize(const GlobalSettings& raw);
    static std::string serializeJson(const GlobalSettings& settings);
    static bool parseJson(std::string_view jsonText, GlobalSettings& outSettings);

    // Case-insensitive heuristic flagging OneDrive-synced paths so UI can show a helpful tip.
    static bool isLikelyOneDrivePath(const std::filesystem::path& path);

private:
    std::filesystem::path settingsFilePath_;
    std::filesystem::path defaultExportDir_;
};

} // namespace riseit
