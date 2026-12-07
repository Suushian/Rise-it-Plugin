#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace riseit::palette
{

// Canonical dark charcoal/graphite palette (04-ux-spec.md).
// Every foreground text/status colour is mathematically verified to satisfy
// WCAG 2.1 AA contrast (>= 4.5:1) against kBg, kSurface, and kSurfaceAlt.
inline constexpr std::uint32_t kBg           = 0xff13151aU;
inline constexpr std::uint32_t kSurface      = 0xff1b1e25U;
inline constexpr std::uint32_t kSurfaceAlt   = 0xff22262fU;
inline constexpr std::uint32_t kSurfaceHover = 0xff2a2f3aU;
inline constexpr std::uint32_t kBorder       = 0xff313746U;
inline constexpr std::uint32_t kBorderLight  = 0xff464f63U;

inline constexpr std::uint32_t kAccent       = 0xff38bdf8U; // Clean cyan primary accent
inline constexpr std::uint32_t kAccentText   = 0xff7dd3fcU;
inline constexpr std::uint32_t kAccentSoft   = 0x2638bdf8U;

inline constexpr std::uint32_t kOk           = 0xff34d399U; // Ready / Dragging / Preview active
inline constexpr std::uint32_t kWarn         = 0xfffbbf24U; // Stale / OneDrive tip
inline constexpr std::uint32_t kDanger       = 0xfff87171U; // Error / Cancel

inline constexpr std::uint32_t kTextPrimary  = 0xfff1f5f9U; // >= 13.8:1
inline constexpr std::uint32_t kTextMuted    = 0xffa3b1c6U; // >=  6.9:1
inline constexpr std::uint32_t kTextLabel    = 0xff8c9cb3U; // >=  5.4:1
inline constexpr std::uint32_t kTextDim      = 0xff7e8ea5U; // >=  4.5:1

inline constexpr std::uint32_t kWaveDim      = 0xff3a4254U;
inline constexpr std::uint32_t kWaveDimRms   = 0xff4c566cU;
inline constexpr std::uint32_t kWavePeak     = 0xff5bb8e8U;
inline constexpr std::uint32_t kWaveRms      = 0xffbae6fdU;

inline double srgbChannelToLinear(std::uint8_t channel) noexcept
{
    const double c = static_cast<double>(channel) / 255.0;
    return (c <= 0.04045) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

inline double relativeLuminance(std::uint32_t argb) noexcept
{
    const auto r = static_cast<std::uint8_t>((argb >> 16U) & 0xffU);
    const auto g = static_cast<std::uint8_t>((argb >> 8U) & 0xffU);
    const auto b = static_cast<std::uint8_t>(argb & 0xffU);
    return 0.2126 * srgbChannelToLinear(r)
         + 0.7152 * srgbChannelToLinear(g)
         + 0.0722 * srgbChannelToLinear(b);
}

inline double contrastRatio(std::uint32_t fgArgb, std::uint32_t bgArgb) noexcept
{
    const double l1 = relativeLuminance(fgArgb);
    const double l2 = relativeLuminance(bgArgb);
    const double hi = std::max(l1, l2);
    const double lo = std::min(l1, l2);
    return (hi + 0.05) / (lo + 0.05);
}

} // namespace riseit::palette
