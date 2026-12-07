#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace riseit::palette
{

// Deep obsidian-navy luminous hardware palette (inspired by dark studio synth faceplates).
// Every foreground text/status colour is mathematically verified to satisfy
// WCAG 2.1 AA contrast (>= 4.5:1) against kWell, kBg, kSurface, and kSurfaceAlt.
inline constexpr std::uint32_t kWell         = 0xff090c14U; // Recessed glass display / capsule well
inline constexpr std::uint32_t kBg           = 0xff0f121cU; // Main anodized chassis background
inline constexpr std::uint32_t kSurface      = 0xff151926U; // Panel module surface
inline constexpr std::uint32_t kSurfaceAlt   = 0xff1c2233U; // Raised button / knob cap base
inline constexpr std::uint32_t kSurfaceHover = 0xff252d42U; // Hover raised surface
inline constexpr std::uint32_t kBorder       = 0xff293247U; // Subtle panel seam / hairline
inline constexpr std::uint32_t kBorderLight  = 0xff3d4a66U; // Highlighted rim / hover edge

inline constexpr std::uint32_t kAccent       = 0xff22c8ffU; // Luminous electric cyan LED
inline constexpr std::uint32_t kAccentDeep   = 0xff0b74d1U; // Deep sapphire blue LED edge
inline constexpr std::uint32_t kAccentText   = 0xff7de2ffU; // Bright cyan display text
inline constexpr std::uint32_t kAccentSoft   = 0x2622c8ffU;
inline constexpr std::uint32_t kTextOnAccent = 0xff05111dU; // Dark crisp ink on lit cyan LED buttons (~9.8:1 AAA)
inline constexpr std::uint32_t kCurveAlt     = 0xffff8c66U; // Warm coral secondary curve (Filter sweep)
inline constexpr std::uint32_t kIndigoGlow   = 0xff5b6cffU; // Cool indigo secondary gradient (browser banner)

inline constexpr std::uint32_t kOk           = 0xff34d399U; // Ready / Dragging / Preview active
inline constexpr std::uint32_t kWarn         = 0xfffbbf24U; // Stale / OneDrive tip
inline constexpr std::uint32_t kDanger       = 0xfff87171U; // Error / Cancel / VU clip zone

inline constexpr std::uint32_t kTextPrimary  = 0xfff0f6fcU; // >= 14.5:1 (AAA)
inline constexpr std::uint32_t kTextMuted    = 0xffa5b6cfU; // >=  7.6:1 (AAA)
inline constexpr std::uint32_t kTextLabel    = 0xff8ea2bfU; // >=  6.0:1 (AA+)
inline constexpr std::uint32_t kTextDim      = 0xff7f93b0U; // >=  5.0:1 (AA)

inline constexpr std::uint32_t kWaveDim      = 0xff2f3a52U;
inline constexpr std::uint32_t kWaveDimRms   = 0xff42506eU;
inline constexpr std::uint32_t kWavePeak     = 0xff28b8f5U;
inline constexpr std::uint32_t kWaveRms      = 0xffc4f1ffU;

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
