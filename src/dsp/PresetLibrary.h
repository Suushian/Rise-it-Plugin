#pragma once

#include "dsp/DspParams.h"

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace riseit::dsp
{

struct PresetDefinition
{
    std::string name;
    std::string category;
    std::string description;
    RenderParams params;
};

struct PresetIoResult
{
    bool ok = false;
    std::string error;
};

// Returns the built-in factory preset library (112 curated presets: the 12 core
// classics incl. all 10 required roadmap presets first, followed by 100 unique
// production-ready presets across 13 categories - FR-21).
const std::vector<PresetDefinition>& getFactoryPresets();

// Finds a factory preset by case-insensitive name, or returns -1 if not found.
int findFactoryPresetIndex(std::string_view name);

// Applies sound-design parameters from `preset` into `target` while preserving the
// user's active timing, sample rate, trimmed source region, batch count, and seed.
void applyPresetToParams(const PresetDefinition& preset, RenderParams& target);

// Pure-C++20 deterministic JSON serialization & parsing for user preset files (FR-43)
// and schema v1 -> v2 backward-compatible migration. Zero JUCE dependency.
std::string serializePresetJson(const RenderParams& params, std::string_view presetName = {});
bool parsePresetJson(std::string_view jsonText,
                     RenderParams& inOutParams,
                     std::string* outName = nullptr,
                     int* outSchemaVersion = nullptr);

// Atomic file helpers for saving/loading user presets (uses writeFileAtomic).
PresetIoResult saveUserPresetFile(const std::filesystem::path& filePath,
                                  const RenderParams& params,
                                  std::string_view presetName = {});
PresetIoResult loadUserPresetFile(const std::filesystem::path& filePath,
                                  RenderParams& inOutParams,
                                  std::string* outName = nullptr);

} // namespace riseit::dsp
