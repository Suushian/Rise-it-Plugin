#pragma once

#include "common/PaletteTokens.h"

#include <RiseItAssets.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>

namespace riseit::ui
{

// Deep obsidian-navy luminous palette (backed by pure-C++20 PaletteTokens.h,
// unit-tested for WCAG 2.1 AA+/AAA >= 4.5:1 across all four surface tokens).
namespace colours
{
inline const juce::Colour well         { palette::kWell };
inline const juce::Colour bg           { palette::kBg };
inline const juce::Colour surface      { palette::kSurface };
inline const juce::Colour surfaceAlt   { palette::kSurfaceAlt };
inline const juce::Colour surfaceHover { palette::kSurfaceHover };
inline const juce::Colour border       { palette::kBorder };
inline const juce::Colour borderLight  { palette::kBorderLight };
inline const juce::Colour accent       { palette::kAccent };
inline const juce::Colour accentDeep   { palette::kAccentDeep };
inline const juce::Colour accentText   { palette::kAccentText };
inline const juce::Colour accentSoft   { palette::kAccentSoft };
inline const juce::Colour textOnAccent { palette::kTextOnAccent };
inline const juce::Colour curveAlt     { palette::kCurveAlt };
inline const juce::Colour indigoGlow   { palette::kIndigoGlow };
inline const juce::Colour ok           { palette::kOk };
inline const juce::Colour warn         { palette::kWarn };
inline const juce::Colour danger       { palette::kDanger };
inline const juce::Colour textPrimary  { palette::kTextPrimary };
inline const juce::Colour textMuted    { palette::kTextMuted };
inline const juce::Colour textLabel    { palette::kTextLabel };
inline const juce::Colour textDim      { palette::kTextDim };
inline const juce::Colour waveDim      { palette::kWaveDim };
inline const juce::Colour waveDimRms   { palette::kWaveDimRms };
inline const juce::Colour wavePeak     { palette::kWavePeak };
inline const juce::Colour waveRms      { palette::kWaveRms };
inline const juce::Colour waveActive   { palette::kWavePeak };
} // namespace colours

// Slider custom property keys read by RiseItLookAndFeel::drawRotarySlider.
inline constexpr const char* kPresetNormProp = "riseit_preset_norm";
inline constexpr const char* kAnimNormProp   = "riseit_anim_norm";
inline constexpr const char* kHoverAnimProp  = "riseit_hover_anim";
inline constexpr const char* kDragAnimProp   = "riseit_drag_anim";
inline constexpr const char* kRippleAnimProp = "riseit_ripple_anim";
inline constexpr const char* kKnobAccentProp = "riseit_knob_accent"; // optional ARGB override

// ==============================================================================
// Embedded Stylized Sci-Fi Audio Typography (SIL OFL 1.1):
//   - Orbitron v2.001 (SemiBold / Bold / ExtraBold): iconic futuristic display
//     typeface for RISEIT wordmark, SUSHIAN signature, Hero Orb %, CTA titles,
//     and orbital macro labels.
//   - Oxanium v2.000 (Regular / Medium / SemiBold / Bold): harmonized geometric
//     synth-hardware UI family with native 578-unit zero-jitter tabular digits
//     for all numeric readouts, buttons, preset lists, tooltips, and menus.
//   - JetBrains Mono (Medium): crisp monospace for OS export file paths.
//
// Optical cap-height calibration (JUCE portable asc+desc metrics):
//   - Oxanium hhea (790, -210) -> capH/(asc+desc) = 0.690  -> scale 0.82f
//   - Orbitron hhea (1011, -243) -> capH/(asc+desc) = 0.574 -> scale 0.95f
//   - JetBrains Mono hhea (1020, -300) -> capH/(asc+desc) = 0.553 -> scale 1.0f
//
// Managed via juce::SharedResourcePointer so typefaces are parsed once per
// active editor lifetime and released cleanly with zero JUCE leak alerts.
// ==============================================================================
inline constexpr float kOxaniumOpticalScale  = 0.82f;
inline constexpr float kOrbitronOpticalScale = 0.95f;

struct FontBundle
{
    juce::Typeface::Ptr displaySemiBold;
    juce::Typeface::Ptr displayBold;
    juce::Typeface::Ptr displayExtraBold;
    juce::Typeface::Ptr sansRegular;
    juce::Typeface::Ptr sansMedium;
    juce::Typeface::Ptr sansSemiBold;
    juce::Typeface::Ptr sansBold;
    juce::Typeface::Ptr pathMonoMedium;

    // Lock-free fast-path pointer kept valid while RiseItLookAndFeel holds
    // a SharedResourcePointer<FontBundle>, avoiding per-call SpinLock contention
    // during 60-240 Hz VBlank painting.
    static std::atomic<const FontBundle*>& activeInstance() noexcept
    {
        static std::atomic<const FontBundle*> ptr { nullptr };
        return ptr;
    }

    FontBundle()
    {
        displaySemiBold = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OrbitronSemiBold_ttf,
            static_cast<std::size_t>(RiseItAssets::OrbitronSemiBold_ttfSize));
        displayBold = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OrbitronBold_ttf,
            static_cast<std::size_t>(RiseItAssets::OrbitronBold_ttfSize));
        displayExtraBold = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OrbitronExtraBold_ttf,
            static_cast<std::size_t>(RiseItAssets::OrbitronExtraBold_ttfSize));
        sansRegular = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OxaniumRegular_ttf,
            static_cast<std::size_t>(RiseItAssets::OxaniumRegular_ttfSize));
        sansMedium = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OxaniumMedium_ttf,
            static_cast<std::size_t>(RiseItAssets::OxaniumMedium_ttfSize));
        sansSemiBold = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OxaniumSemiBold_ttf,
            static_cast<std::size_t>(RiseItAssets::OxaniumSemiBold_ttfSize));
        sansBold = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::OxaniumBold_ttf,
            static_cast<std::size_t>(RiseItAssets::OxaniumBold_ttfSize));
        pathMonoMedium = juce::Typeface::createSystemTypefaceFor(
            RiseItAssets::JetBrainsMonoMedium_ttf,
            static_cast<std::size_t>(RiseItAssets::JetBrainsMonoMedium_ttfSize));
        activeInstance().store(this, std::memory_order_release);
    }

    ~FontBundle()
    {
        const FontBundle* expected = this;
        activeInstance().compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
    }
};

inline juce::Font makeFontFromTypeface(const juce::Typeface::Ptr& tf,
                                       float heightPx,
                                       float tracking = 0.0f)
{
    if (tf != nullptr)
    {
        auto opts = juce::FontOptions(tf).withHeight(heightPx);
        if (std::abs(tracking) > 1e-4f)
            opts = opts.withKerningFactor(tracking);
        return juce::Font(opts);
    }
    auto opts = juce::FontOptions(heightPx);
    if (std::abs(tracking) > 1e-4f)
        opts = opts.withKerningFactor(tracking);
    return juce::Font(opts);
}

inline juce::Font makeFont(float sizePt, bool bold = false)
{
    const float h = sizePt * kOxaniumOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(bold ? fb->sansBold : fb->sansRegular, h);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(bold ? fb->sansBold : fb->sansRegular, h);
}

inline juce::Font makeMediumFont(float sizePt, float tracking = 0.0f)
{
    const float h = sizePt * kOxaniumOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(fb->sansMedium, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(fb->sansMedium, h, tracking);
}

inline juce::Font makeSemiBoldFont(float sizePt, float tracking = 0.0f)
{
    const float h = sizePt * kOxaniumOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(fb->sansSemiBold, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(fb->sansSemiBold, h, tracking);
}

inline juce::Font makeDisplayFont(float sizePt, float tracking = 0.0f)
{
    const float h = sizePt * kOrbitronOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(fb->displayBold, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(fb->displayBold, h, tracking);
}

inline juce::Font makeBrandFont(float sizePt, float tracking = 0.0f, bool extraBold = false)
{
    const float h = sizePt * kOrbitronOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(extraBold ? fb->displayExtraBold : fb->displayBold, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(extraBold ? fb->displayExtraBold : fb->displayBold, h, tracking);
}

inline juce::Font makeOrbitronLabelFont(float sizePt, float tracking = 0.11f, bool bold = false)
{
    const float h = sizePt * kOrbitronOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(bold ? fb->displayBold : fb->displaySemiBold, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(bold ? fb->displayBold : fb->displaySemiBold, h, tracking);
}

inline juce::Font makeTrackedLabelFont(float sizePt, bool bold = true)
{
    const float h = sizePt * kOxaniumOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(bold ? fb->sansBold : fb->sansSemiBold, h, 0.11f);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(bold ? fb->sansBold : fb->sansSemiBold, h, 0.11f);
}

// Oxanium features exact 578-unit native tabular digits across all weights,
// giving zero-jitter numeric readouts fully harmonized with Orbitron.
inline juce::Font makeMonoFont(float sizePt, float tracking = 0.0f)
{
    const float h = sizePt * kOxaniumOpticalScale;
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(fb->sansSemiBold, h, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(fb->sansSemiBold, h, tracking);
}

// True fixed-width monospace retained for OS folder/settings file paths.
inline juce::Font makePathMonoFont(float sizePt, float tracking = 0.0f)
{
    if (const auto* fb = FontBundle::activeInstance().load(std::memory_order_acquire))
        return makeFontFromTypeface(fb->pathMonoMedium, sizePt, tracking);
    juce::SharedResourcePointer<FontBundle> fb;
    return makeFontFromTypeface(fb->pathMonoMedium, sizePt, tracking);
}

// Smooth cubic-out easing for fluid deceleration on reveals, slides, and ripples.
inline float easeOutCubic(float t) noexcept
{
    const float u = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - u * u * u;
}

// Smooth frame-rate-independent exponential damping (supports 20..360+ Hz VBlank
// with tight settle epsilon to avoid visible end-of-curve snapping).
inline float dampTowards(float current, float target, float speed, float dtSec) noexcept
{
    if (std::abs(target - current) < 0.0002f)
        return target;
    const float alpha = 1.0f - std::exp(-speed * std::clamp(dtSec, 0.0005f, 0.1f));
    const float next = current + (target - current) * alpha;
    return (std::abs(target - next) < 0.0002f) ? target : next;
}

// ==============================================================================
// Subtle Luminous Glass & Lighting Primitives
// ==============================================================================
inline void drawSoftGlowRect(juce::Graphics& g,
                             juce::Rectangle<float> rect,
                             float cornerRadius,
                             juce::Colour colour,
                             float intensity = 0.65f,
                             float spreadPx = 6.0f)
{
    if (intensity <= 0.01f || rect.isEmpty())
        return;
    constexpr int kSteps = 4;
    for (int i = kSteps; i >= 1; --i)
    {
        const float frac = static_cast<float>(i) / static_cast<float>(kSteps);
        const float expand = spreadPx * frac;
        const float alpha = intensity * (1.0f - frac * 0.72f) * 0.11f;
        g.setColour(colour.withAlpha(std::clamp(alpha, 0.0f, 1.0f)));
        g.fillRoundedRectangle(rect.expanded(expand), cornerRadius + expand * 0.65f);
    }
}

inline void drawSoftGlowArc(juce::Graphics& g,
                            const juce::Path& arcPath,
                            juce::Colour colour,
                            float coreWidth,
                            float intensity = 0.85f)
{
    if (intensity <= 0.01f)
        return;
    g.setColour(colour.withAlpha(std::clamp(0.08f * intensity, 0.0f, 1.0f)));
    g.strokePath(arcPath, juce::PathStrokeType(coreWidth + 9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.17f * intensity, 0.0f, 1.0f)));
    g.strokePath(arcPath, juce::PathStrokeType(coreWidth + 4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.32f * intensity, 0.0f, 1.0f)));
    g.strokePath(arcPath, juce::PathStrokeType(coreWidth + 1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawSpecularTopEdge(juce::Graphics& g,
                                juce::Rectangle<float> rect,
                                float insetX,
                                float alpha = 0.085f,
                                juce::Colour tint = juce::Colours::white)
{
    const float x0 = rect.getX() + insetX;
    const float x1 = rect.getRight() - insetX;
    if (x1 - x0 < 6.0f || alpha <= 0.005f)
        return;
    const float y = rect.getY() + 0.85f;
    juce::ColourGradient grad(juce::Colours::transparentWhite, x0, y,
                              juce::Colours::transparentWhite, x1, y, false);
    grad.addColour(0.5, tint.withAlpha(std::clamp(alpha, 0.0f, 1.0f)));
    g.setGradientFill(grad);
    g.fillRect(x0, y, x1 - x0, 1.0f);
}

inline void drawDiagonalSheen(juce::Graphics& g,
                              juce::Rectangle<float> rect,
                              float cornerRadius,
                              float phase01,
                              float alpha = 0.28f)
{
    if (phase01 <= 0.0f || phase01 >= 1.0f || alpha <= 0.005f || rect.isEmpty())
        return;

    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(rect, cornerRadius);
    g.reduceClipRegion(clip);

    const float span = rect.getWidth() + rect.getHeight() * 1.4f + 72.0f;
    const float bandX = rect.getX() - rect.getHeight() - 36.0f + phase01 * span;
    const float bandW = 46.0f;
    const float skew = rect.getHeight() * 0.55f;

    juce::Path band;
    band.startNewSubPath(bandX, rect.getBottom());
    band.lineTo(bandX + skew, rect.getY());
    band.lineTo(bandX + skew + bandW, rect.getY());
    band.lineTo(bandX + bandW, rect.getBottom());
    band.closeSubPath();

    const float env = std::sin(phase01 * std::numbers::pi_v<float>);
    juce::ColourGradient grad(juce::Colours::transparentWhite, bandX, rect.getCentreY(),
                              juce::Colours::transparentWhite, bandX + bandW + skew * 0.5f, rect.getCentreY(), false);
    grad.addColour(0.5, juce::Colours::white.withAlpha(std::clamp(alpha * env, 0.0f, 1.0f)));
    g.setGradientFill(grad);
    g.fillPath(band);
}

inline float drawTagChip(juce::Graphics& g,
                         float x,
                         float cy,
                         const juce::String& text,
                         juce::Colour accentTint = colours::textLabel,
                         bool highlighted = false,
                         bool useOrbitron = false)
{
    const auto font = useOrbitron ? makeOrbitronLabelFont(8.2f, 0.13f, true)
                                  : makeTrackedLabelFont(8.3f, true);
    const float textW = std::ceil(juce::TextLayout::getStringWidth(font, text));
    const float w = textW + (useOrbitron ? 16.0f : 13.0f);
    const float h = 17.5f;
    const juce::Rectangle<float> r(x, cy - h * 0.5f, w, h);

    if (highlighted && useOrbitron)
        drawSoftGlowRect(g, r, h * 0.5f, accentTint, 0.24f, 3.0f);

    g.setColour(highlighted ? accentTint.withAlpha(0.15f) : colours::surfaceAlt.withAlpha(0.68f));
    g.fillRoundedRectangle(r, h * 0.5f);
    g.setColour(highlighted ? accentTint.withAlpha(0.50f) : colours::border.withAlpha(0.50f));
    g.drawRoundedRectangle(r, h * 0.5f, 0.75f);

    g.setFont(font);
    g.setColour(highlighted ? accentTint : colours::textLabel);
    g.drawText(text, r, juce::Justification::centred, false);
    return w;
}

inline float measureKeycapBadgeWidth(const juce::String& keyText,
                                     const juce::String& descText,
                                     bool includeTrailingGap = true)
{
    const auto kFont = makeMonoFont(9.0f);
    const auto dFont = makeFont(9.8f, false);
    const float kw = std::max(18.0f, std::ceil(juce::TextLayout::getStringWidth(kFont, keyText)) + 10.0f);
    const float dw = std::ceil(juce::TextLayout::getStringWidth(dFont, descText));
    return kw + 5.0f + dw + 2.0f + (includeTrailingGap ? 12.0f : 0.0f);
}

inline float drawKeycapBadge(juce::Graphics& g,
                             float x,
                             float cy,
                             const juce::String& keyText,
                             const juce::String& descText)
{
    const auto kFont = makeMonoFont(9.0f);
    const auto dFont = makeFont(9.8f, false);
    const float kw = std::max(18.0f, std::ceil(juce::TextLayout::getStringWidth(kFont, keyText)) + 10.0f);
    const float kh = 17.5f;
    const juce::Rectangle<float> kr(x, cy - kh * 0.5f, kw, kh);

    g.setColour(juce::Colours::black.withAlpha(0.42f));
    g.fillRoundedRectangle(kr.translated(0.0f, 1.1f), 4.0f);
    g.setColour(colours::surfaceAlt);
    g.fillRoundedRectangle(kr, 4.0f);
    g.setColour(colours::borderLight.withAlpha(0.65f));
    g.drawRoundedRectangle(kr, 4.0f, 0.75f);
    g.setFont(kFont);
    g.setColour(colours::textPrimary);
    g.drawText(keyText, kr, juce::Justification::centred, false);

    const float dw = std::ceil(juce::TextLayout::getStringWidth(dFont, descText));
    const juce::Rectangle<float> dr(kr.getRight() + 5.0f, cy - kh * 0.5f, dw + 2.0f, kh);
    g.setFont(dFont);
    g.setColour(colours::textMuted);
    g.drawText(descText, dr, juce::Justification::centredLeft, false);

    return (dr.getRight() - x) + 12.0f;
}

// ==============================================================================
// Pure-Vector Monochrome & Illuminated UI Icons (Zero emoji glyphs - AD-11)
// ==============================================================================
inline void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto r = bounds.reduced(0.8f);
    const float rad = 6.5f;
    drawSoftGlowRect(g, r, rad, colours::accent, 0.50f, 4.0f);

    juce::ColourGradient bgGrad(juce::Colour(0xff101829), r.getX(), r.getY(),
                                juce::Colour(0xff070b14), r.getRight(), r.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(r, rad);
    g.setColour(colours::accent.withAlpha(0.55f));
    g.drawRoundedRectangle(r, rad, 0.9f);

    // Minimal soaring exponential riser curve + bright spark climax dot
    const auto inner = r.reduced(r.getWidth() * 0.22f, r.getHeight() * 0.23f);
    juce::Path sweep;
    sweep.startNewSubPath(inner.getX(), inner.getBottom());
    sweep.cubicTo(inner.getX() + inner.getWidth() * 0.56f, inner.getBottom(),
                  inner.getRight() - inner.getWidth() * 0.08f, inner.getY() + inner.getHeight() * 0.48f,
                  inner.getRight(), inner.getY());

    g.setColour(colours::accent.withAlpha(0.32f));
    g.strokePath(sweep, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colours::accentText);
    g.strokePath(sweep, juce::PathStrokeType(1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(colours::textPrimary);
    g.fillEllipse(inner.getRight() - 2.1f, inner.getY() - 2.1f, 4.2f, 4.2f);
}

inline void drawGearIconRotated(juce::Graphics& g,
                                juce::Rectangle<float> bounds,
                                juce::Colour colour,
                                float angleOffsetRad = 0.0f)
{
    const auto c = bounds.getCentre();
    const float rOuter = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.44f;
    const float rInner = rOuter * 0.72f;
    const float rHole  = rOuter * 0.35f;
    constexpr int kTeeth = 8;
    const float twoPi = 2.0f * std::numbers::pi_v<float>;

    juce::Path p;
    for (int i = 0; i < kTeeth; ++i)
    {
        const float a0 = angleOffsetRad + twoPi * static_cast<float>(i) / static_cast<float>(kTeeth);
        const float a1 = a0 + twoPi * 0.045f;
        const float a2 = a0 + twoPi * 0.080f;
        const float a3 = a0 + twoPi * 0.115f;
        const auto pt = [&](float ang, float rad)
        {
            return juce::Point<float>(c.x + std::cos(ang) * rad, c.y + std::sin(ang) * rad);
        };
        if (i == 0) p.startNewSubPath(pt(a0, rInner));
        else        p.lineTo(pt(a0, rInner));
        p.lineTo(pt(a1, rOuter));
        p.lineTo(pt(a2, rOuter));
        p.lineTo(pt(a3, rInner));
    }
    p.closeSubPath();
    p.addEllipse(c.x - rHole, c.y - rHole, rHole * 2.0f, rHole * 2.0f);
    p.setUsingNonZeroWinding(false);

    g.setColour(colour);
    g.fillPath(p);
}

inline void drawGearIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    drawGearIconRotated(g, bounds, colour, 0.0f);
}

inline void drawFolderIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto r = bounds.reduced(bounds.getWidth() * 0.14f, bounds.getHeight() * 0.21f);
    juce::Path p;
    const float tabW = r.getWidth() * 0.42f;
    const float tabH = r.getHeight() * 0.24f;
    p.startNewSubPath(r.getX(), r.getY() + tabH);
    p.lineTo(r.getX(), r.getY());
    p.lineTo(r.getX() + tabW * 0.82f, r.getY());
    p.lineTo(r.getX() + tabW, r.getY() + tabH);
    p.lineTo(r.getRight(), r.getY() + tabH);
    p.lineTo(r.getRight(), r.getBottom());
    p.lineTo(r.getX(), r.getBottom());
    p.closeSubPath();

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawRefreshIcon(juce::Graphics& g,
                            juce::Rectangle<float> bounds,
                            juce::Colour colour,
                            float angleOffsetRad = 0.0f)
{
    const auto c = bounds.getCentre();
    const float rad = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.37f;
    const float startA = angleOffsetRad + 0.55f;
    const float endA = angleOffsetRad + 2.0f * std::numbers::pi_v<float> - 0.55f;

    juce::Path arc;
    arc.addCentredArc(c.x, c.y, rad, rad, 0.0f, startA, endA, true);
    g.setColour(colour);
    g.strokePath(arc, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Crisp tangent arrowhead at endA
    const float tipX = c.x + std::sin(endA) * rad;
    const float tipY = c.y - std::cos(endA) * rad;
    const float tx = std::cos(endA);
    const float ty = std::sin(endA);
    const float nx = -ty;
    const float ny = tx;
    const float sz = 3.6f;

    juce::Path arrow;
    arrow.startNewSubPath(tipX - tx * sz + nx * (sz * 0.72f), tipY - ty * sz + ny * (sz * 0.72f));
    arrow.lineTo(tipX + tx * 0.8f, tipY + ty * 0.8f);
    arrow.lineTo(tipX - tx * sz - nx * (sz * 0.72f), tipY - ty * sz - ny * (sz * 0.72f));
    g.strokePath(arrow, juce::PathStrokeType(1.55f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawDragGripIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    g.setColour(colour);
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float dx = 2.6f;
    const float dy = 3.5f;
    const float d = 2.15f;
    for (int row = -1; row <= 1; ++row)
    {
        for (int col = -1; col <= 1; col += 2)
        {
            g.fillEllipse(cx + static_cast<float>(col) * dx - d * 0.5f,
                          cy + static_cast<float>(row) * dy - d * 0.5f,
                          d, d);
        }
    }
}

inline void drawArrowRightIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hw = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.34f;
    juce::Path p;
    p.startNewSubPath(c.x - hw, c.y);
    p.lineTo(c.x + hw, c.y);
    p.startNewSubPath(c.x + hw * 0.25f, c.y - hw * 0.68f);
    p.lineTo(c.x + hw, c.y);
    p.lineTo(c.x + hw * 0.25f, c.y + hw * 0.68f);

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.75f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawChevronHorizontal(juce::Graphics& g,
                                  juce::Rectangle<float> bounds,
                                  bool pointingLeft,
                                  juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hh = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.28f;
    const float hw = hh * 0.60f;
    const float dir = pointingLeft ? -1.0f : 1.0f;

    juce::Path p;
    p.startNewSubPath(c.x - dir * hw, c.y - hh);
    p.lineTo(c.x + dir * hw, c.y);
    p.lineTo(c.x - dir * hw, c.y + hh);

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawLockIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float s = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.42f;
    const juce::Rectangle<float> body(c.x - s * 0.72f, c.y - s * 0.08f, s * 1.44f, s * 1.05f);

    juce::Path shackle;
    shackle.addCentredArc(c.x, body.getY(), s * 0.44f, s * 0.56f, 0.0f,
                          -std::numbers::pi_v<float> * 0.5f,
                          std::numbers::pi_v<float> * 0.5f, true);
    g.setColour(colour);
    g.strokePath(shackle, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawRoundedRectangle(body, 1.8f, 1.35f);
}

inline void drawChevronIcon(juce::Graphics& g,
                            juce::Rectangle<float> bounds,
                            bool pointingUp,
                            juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float w = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.30f;
    const float h = w * 0.58f;
    juce::Path p;
    if (pointingUp)
    {
        p.startNewSubPath(c.x - w, c.y + h);
        p.lineTo(c.x, c.y - h);
        p.lineTo(c.x + w, c.y + h);
    }
    else
    {
        p.startNewSubPath(c.x - w, c.y - h);
        p.lineTo(c.x, c.y + h);
        p.lineTo(c.x + w, c.y - h);
    }
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawAnimatedUploadWaveIcon(juce::Graphics& g,
                                       juce::Rectangle<float> bounds,
                                       juce::Colour colour,
                                       float phaseRad = 0.0f,
                                       float liftAmount = 0.0f)
{
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY() - liftAmount * 2.5f;
    constexpr int kBars = 9;
    constexpr std::array<float, kBars> kBaseHeights { 0.24f, 0.44f, 0.72f, 0.56f, 0.96f, 0.56f, 0.72f, 0.44f, 0.24f };
    const float spacing = 5.2f;
    const float barW = 2.4f;
    const float maxH = bounds.getHeight() * (0.76f + 0.14f * liftAmount);
    const float startX = cx - (static_cast<float>(kBars - 1) * spacing) * 0.5f;

    for (int i = 0; i < kBars; ++i)
    {
        const float wave = 0.80f + 0.20f * std::sin(phaseRad + static_cast<float>(i) * 0.62f);
        const float h = std::max(3.0f, maxH * kBaseHeights[static_cast<std::size_t>(i)] * wave);
        const float bx = startX + static_cast<float>(i) * spacing - barW * 0.5f;
        const float alpha = 0.36f + 0.64f * kBaseHeights[static_cast<std::size_t>(i)];

        g.setColour(colour.withAlpha(alpha * (0.20f + 0.24f * liftAmount)));
        g.fillRoundedRectangle(bx - 1.1f, cy - h * 0.5f - 1.1f, barW + 2.2f, h + 2.2f, 2.2f);
        g.setColour(colour.withAlpha(alpha));
        g.fillRoundedRectangle(bx, cy - h * 0.5f, barW, h, barW * 0.5f);
    }
}

inline void drawStarIcon(juce::Graphics& g,
                         juce::Rectangle<float> bounds,
                         bool filled,
                         juce::Colour colour,
                         float scale = 1.0f)
{
    const auto c = bounds.getCentre();
    const float rOut = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.46f * scale;
    const float rIn  = rOut * 0.44f;
    juce::Path p;
    for (int i = 0; i < 10; ++i)
    {
        const float ang = -std::numbers::pi_v<float> * 0.5f
                          + static_cast<float>(i) * std::numbers::pi_v<float> / 5.0f;
        const float rad = (i % 2 == 0) ? rOut : rIn;
        const float px = c.x + std::cos(ang) * rad;
        const float py = c.y + std::sin(ang) * rad;
        if (i == 0) p.startNewSubPath(px, py);
        else        p.lineTo(px, py);
    }
    p.closeSubPath();
    g.setColour(colour);
    if (filled) g.fillPath(p);
    else        g.strokePath(p, juce::PathStrokeType(1.15f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawSearchIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre().translated(-1.2f, -1.2f);
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.28f;
    g.setColour(colour);
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.35f);
    g.drawLine(c.x + r * 0.72f, c.y + r * 0.72f,
               c.x + r * 1.55f, c.y + r * 1.55f, 1.55f);
}

inline void drawGridDotsIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float step = 3.8f;
    const float d = 1.9f;
    g.setColour(colour);
    for (int ry = -1; ry <= 1; ++ry)
        for (int rx = -1; rx <= 1; ++rx)
            g.fillEllipse(c.x + static_cast<float>(rx) * step - d * 0.5f,
                          c.y + static_cast<float>(ry) * step - d * 0.5f,
                          d, d);
}

inline void drawCloseIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.26f;
    g.setColour(colour);
    g.drawLine(c.x - r, c.y - r, c.x + r, c.y + r, 1.55f);
    g.drawLine(c.x + r, c.y - r, c.x - r, c.y + r, 1.55f);
}

inline void drawPlayStopIcon(juce::Graphics& g,
                             juce::Rectangle<float> bounds,
                             bool isPlaying,
                             juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.34f;
    g.setColour(colour);
    if (isPlaying)
    {
        g.fillRoundedRectangle(c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f, 2.0f);
    }
    else
    {
        juce::Path tri;
        tri.startNewSubPath(c.x - r * 0.56f, c.y - r * 0.88f);
        tri.lineTo(c.x + r * 0.92f, c.y);
        tri.lineTo(c.x - r * 0.56f, c.y + r * 0.88f);
        tri.closeSubPath();
        g.fillPath(tri);
    }
}

inline void drawRenderSparkIcon(juce::Graphics& g,
                                juce::Rectangle<float> bounds,
                                juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.42f;
    const float inner = r * 0.26f;
    juce::Path p;
    p.startNewSubPath(c.x, c.y - r);
    p.quadraticTo(c.x + inner * 0.2f, c.y - inner * 0.2f, c.x + r, c.y);
    p.quadraticTo(c.x + inner * 0.2f, c.y + inner * 0.2f, c.x, c.y + r);
    p.quadraticTo(c.x - inner * 0.2f, c.y + inner * 0.2f, c.x - r, c.y);
    p.quadraticTo(c.x - inner * 0.2f, c.y - inner * 0.2f, c.x, c.y - r);
    p.closeSubPath();
    g.setColour(colour);
    g.fillPath(p);
}

// ==============================================================================
// Reusable Right-Click Context Menu for any Slider (Reset / Preset / Copy)
// ==============================================================================
class SliderContextMenu final : private juce::MouseListener
{
public:
    using FormatFn = std::function<juce::String(double)>;
    using PresetValueFn = std::function<std::optional<double>()>;

    SliderContextMenu(juce::Slider& slider,
                      juce::String paramLabel,
                      double defaultValue,
                      FormatFn formatter = {},
                      PresetValueFn presetValueGetter = {})
        : slider_(slider),
          paramLabel_(std::move(paramLabel)),
          defaultValue_(defaultValue),
          formatter_(std::move(formatter)),
          presetValueGetter_(std::move(presetValueGetter))
    {
        slider_.addMouseListener(this, false);
    }

    ~SliderContextMenu() override
    {
        slider_.removeMouseListener(this);
    }

private:
    juce::String formatVal(double v) const
    {
        if (formatter_)
            return formatter_(v);
        return slider_.getTextFromValue(v);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!event.mods.isPopupMenu() || !slider_.isEnabled())
            return;

        juce::PopupMenu menu;
        menu.addSectionHeader(paramLabel_);

        const bool atDefault = std::abs(slider_.getValue() - defaultValue_) < 1e-4;
        menu.addItem(1, "Reset to Default (" + formatVal(defaultValue_) + ")", !atDefault);

        std::optional<double> presetVal;
        if (presetValueGetter_)
        {
            presetVal = presetValueGetter_();
            if (presetVal.has_value())
            {
                const bool atPreset = std::abs(slider_.getValue() - *presetVal) < 1e-4;
                menu.addItem(2, "Reset to Preset (" + formatVal(*presetVal) + ")", !atPreset);
            }
        }

        menu.addSeparator();
        const juce::String curText = formatVal(slider_.getValue());
        menu.addItem(3, "Copy Value (" + curText + ")");

        juce::Component::SafePointer<juce::Slider> safeSlider(&slider_);
        const double defVal = defaultValue_;
        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetComponent(&slider_)
                .withTargetScreenArea(juce::Rectangle<int>(event.getScreenX(), event.getScreenY(), 1, 1)),
            [safeSlider, defVal, presetVal, curText](int choice)
            {
                if (safeSlider == nullptr)
                    return;
                if (choice == 1)
                    safeSlider->setValue(defVal, juce::sendNotificationSync);
                else if (choice == 2 && presetVal.has_value())
                    safeSlider->setValue(*presetVal, juce::sendNotificationSync);
                else if (choice == 3)
                    juce::SystemClipboard::copyTextToClipboard(curText);
            });
    }

    juce::Slider& slider_;
    juce::String paramLabel_;
    double defaultValue_ = 0.0;
    FormatFn formatter_;
    PresetValueFn presetValueGetter_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SliderContextMenu)
};

// ==============================================================================
// RiseItLookAndFeel v4 - Obsidian glass + Orbitron & Oxanium synth typography
// Zero stroked focus circles around dragged knobs!
// ==============================================================================
class RiseItLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RiseItLookAndFeel()
    {
        if (fonts_->sansRegular != nullptr)
            setDefaultSansSerifTypeface(fonts_->sansRegular);

        applyAccentColours(accentColour_);
    }

    // Dynamically override the electric-cyan accent LED colour at runtime
    // (used by Settings -> Accent Color picker). Re-applies all JUCE colour IDs.
    void setAccentColor(juce::Colour newAccent) noexcept
    {
        accentColour_ = newAccent;
        applyAccentColours(accentColour_);
    }

    juce::Colour getAccentColor() const noexcept { return accentColour_; }

private:
    juce::Colour accentColour_ { colours::accent };

    void applyAccentColours(juce::Colour accent) noexcept
    {
        setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
        setColour(juce::Label::textColourId, colours::textPrimary);
        setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);

        setColour(juce::TextButton::buttonColourId, colours::surfaceAlt.darker(0.14f));
        setColour(juce::TextButton::buttonOnColourId, accent.withAlpha(0.18f));
        setColour(juce::TextButton::textColourOffId, colours::textPrimary);
        setColour(juce::TextButton::textColourOnId, colours::accentText);

        setColour(juce::ComboBox::backgroundColourId, colours::well.brighter(0.06f));
        setColour(juce::ComboBox::textColourId, colours::textPrimary);
        setColour(juce::ComboBox::outlineColourId, colours::border.withAlpha(0.65f));
        setColour(juce::ComboBox::arrowColourId, colours::textMuted);

        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff0d111c));
        setColour(juce::PopupMenu::textColourId, colours::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.20f));
        setColour(juce::PopupMenu::highlightedTextColourId, colours::textPrimary);
        setColour(juce::PopupMenu::headerTextColourId, colours::accentText);

        setColour(juce::Slider::backgroundColourId, colours::well);
        setColour(juce::Slider::trackColourId, accent);
        setColour(juce::Slider::thumbColourId, colours::textPrimary);
        setColour(juce::Slider::rotarySliderFillColourId, accent);
        setColour(juce::Slider::rotarySliderOutlineColourId, colours::border);
        setColour(juce::Slider::textBoxTextColourId, colours::textPrimary);
        setColour(juce::Slider::textBoxBackgroundColourId, colours::well);
        setColour(juce::Slider::textBoxOutlineColourId, colours::border.withAlpha(0.55f));
        setColour(juce::Slider::textBoxHighlightColourId, accent.withAlpha(0.32f));

        setColour(juce::TextEditor::backgroundColourId, colours::well);
        setColour(juce::TextEditor::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::outlineColourId, colours::border.withAlpha(0.65f));
        setColour(juce::TextEditor::focusedOutlineColourId, accent.withAlpha(0.85f));
        setColour(juce::TextEditor::highlightColourId, accent.withAlpha(0.32f));
        setColour(juce::CaretComponent::caretColourId, colours::accentText);

        setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff0a0e18));
        setColour(juce::TooltipWindow::textColourId, colours::textPrimary);
        setColour(juce::TooltipWindow::outlineColourId, colours::borderLight.withAlpha(0.70f));
    }

    juce::Typeface::Ptr getTypefaceForFont(const juce::Font& f) override
    {
        if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName()
            || f.getTypefaceName().isEmpty())
        {
            if (f.isBold() && fonts_->sansBold != nullptr)
                return fonts_->sansBold;
            if (fonts_->sansRegular != nullptr)
                return fonts_->sansRegular;
        }
        return LookAndFeel_V4::getTypefaceForFont(f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        const float h = std::clamp(static_cast<float>(buttonHeight) * 0.44f, 10.2f, 12.6f);
        return makeMediumFont(h);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        const float h = std::clamp(static_cast<float>(box.getHeight()) * 0.48f, 10.5f, 12.2f);
        return makeMediumFont(h);
    }

    juce::Font getPopupMenuFont() override
    {
        return makeMediumFont(12.2f);
    }

    juce::Font getLabelFont(juce::Label& label) override
    {
        return label.getFont();
    }

    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox(slider);
        const bool isBar = (slider.getSliderStyle() == juce::Slider::LinearBar
                            || slider.getSliderStyle() == juce::Slider::LinearBarVertical);
        l->setFont(makeMonoFont(isBar ? 11.4f : 10.6f, 0.01f));
        return l;
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.75f);
        if (bounds.getWidth() < 4.0f || bounds.getHeight() < 4.0f)
            return;

        const float rad = std::min(7.0f, bounds.getHeight() * 0.36f);
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        auto base = backgroundColour;
        if (toggled)
            base = button.findColour(juce::TextButton::buttonOnColourId);

        if (!enabled)
            base = colours::well.withAlpha(0.55f);
        else if (shouldDrawButtonAsDown)
            base = base.darker(0.14f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter(0.16f);

        if (enabled && toggled)
            drawSoftGlowRect(g, bounds, rad, button.findColour(juce::ComboBox::outlineColourId), 0.30f, 3.6f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, rad);

        if (enabled && (toggled || shouldDrawButtonAsHighlighted))
            drawSpecularTopEdge(g, bounds, 6.0f, toggled ? 0.20f : 0.11f);

        auto outline = button.findColour(juce::ComboBox::outlineColourId);
        if (!enabled)
            outline = colours::border.withAlpha(0.32f);
        else if (toggled)
            outline = outline.withAlpha(0.80f);
        else if (shouldDrawButtonAsHighlighted)
            outline = colours::borderLight.withAlpha(0.85f);
        else
            outline = outline.withAlpha(0.58f);

        g.setColour(outline);
        g.drawRoundedRectangle(bounds, rad, 0.85f);

        if (button.hasKeyboardFocus(true))
            drawSoftGlowRect(g, bounds, rad, colours::accent, 0.45f, 3.2f);
    }

    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int /*buttonX*/,
                      int /*buttonY*/,
                      int /*buttonW*/,
                      int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float>(0.0f, 0.0f,
                                                   static_cast<float>(width),
                                                   static_cast<float>(height)).reduced(0.75f);
        const float rad = 6.0f;
        const bool enabled = box.isEnabled();
        const bool hover = enabled && box.isMouseOver();

        g.setColour(enabled ? (isButtonDown ? colours::well : colours::well.brighter(hover ? 0.14f : 0.07f))
                            : colours::well.withAlpha(0.55f));
        g.fillRoundedRectangle(bounds, rad);

        if (hover)
            drawSpecularTopEdge(g, bounds, 5.0f, 0.10f);

        g.setColour(!enabled ? colours::border.withAlpha(0.35f)
                             : (hover ? colours::borderLight : colours::border.withAlpha(0.62f)));
        g.drawRoundedRectangle(bounds, rad, 0.85f);

        if (box.hasKeyboardFocus(true))
            drawSoftGlowRect(g, bounds, rad, colours::accent, 0.45f, 3.2f);

        drawChevronIcon(g, { bounds.getRight() - 18.0f, bounds.getY(), 14.0f, bounds.getHeight() },
                        false, enabled ? colours::textMuted : colours::textDim);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(8, 1, juce::jmax(1, box.getWidth() - 24), juce::jmax(1, box.getHeight() - 2));
        label.setFont(getComboBoxFont(box));
    }

    // Rounded recessed obsidian glass TextEditor (matches capsules & cards across RiseIt).
    void fillTextEditorBackground(juce::Graphics& g,
                                  int width,
                                  int height,
                                  juce::TextEditor& textEditor) override
    {
        const auto r = juce::Rectangle<float>(0.0f, 0.0f,
                                              static_cast<float>(width),
                                              static_cast<float>(height)).reduced(0.75f);
        const float rad = std::min(7.5f, r.getHeight() * 0.36f);
        const auto base = textEditor.findColour(juce::TextEditor::backgroundColourId);
        juce::ColourGradient bgGrad(base.darker(0.08f), r.getX(), r.getY(),
                                    base.brighter(0.04f), r.getX(), r.getBottom(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(r, rad);
    }

    void drawTextEditorOutline(juce::Graphics& g,
                               int width,
                               int height,
                               juce::TextEditor& textEditor) override
    {
        if (!textEditor.isEnabled())
            return;

        const auto r = juce::Rectangle<float>(0.0f, 0.0f,
                                              static_cast<float>(width),
                                              static_cast<float>(height)).reduced(0.75f);
        const float rad = std::min(7.5f, r.getHeight() * 0.36f);
        const bool focused = textEditor.hasKeyboardFocus(true) && !textEditor.isReadOnly();
        const bool hovered = textEditor.isMouseOver();

        if (focused)
        {
            g.setColour(colours::accent.withAlpha(0.16f));
            g.drawRoundedRectangle(r.expanded(0.6f), rad + 0.6f, 2.2f);
            g.setColour(textEditor.findColour(juce::TextEditor::focusedOutlineColourId));
            g.drawRoundedRectangle(r, rad, 1.15f);
        }
        else
        {
            const auto rim = hovered
                                 ? colours::borderLight.withAlpha(0.78f)
                                 : textEditor.findColour(juce::TextEditor::outlineColourId);
            g.setColour(rim);
            g.drawRoundedRectangle(r, rad, 0.85f);
        }
    }

    // Harmonized midnight obsidian-sapphire PopupMenu panel (replaces JUCE V3 bright square outline).
    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override
    {
        const auto full = juce::Rectangle<float>(0.0f, 0.0f,
                                                 static_cast<float>(width),
                                                 static_cast<float>(height));
        juce::ColourGradient grad(juce::Colour(0xff13192a), full.getX(), full.getY(),
                                  juce::Colour(0xff090d17), full.getX(), full.getBottom(), false);
        grad.addColour(0.45, juce::Colour(0xff0e1321));
        g.setGradientFill(grad);
        g.fillRect(full);

        drawSpecularTopEdge(g, full.reduced(0.5f), 10.0f, 0.16f,
                            colours::accentText.interpolatedWith(juce::Colours::white, 0.45f));

        g.setColour(colours::borderLight.interpolatedWith(colours::accent, 0.20f).withAlpha(0.74f));
        g.drawRect(full.reduced(0.5f), 1.0f);
    }

    // Luminous smoked-obsidian hover tooltip card (paired with TooltipWindow::setOpaque(false)
    // and VBlank fade-in in PluginEditor so rounded glass & soft drop shadow blend cleanly).
    static constexpr int kTipMarginX   = 10;
    static constexpr int kTipMarginTop = 8;
    static constexpr int kTipMarginBot = 14;

    static juce::TextLayout buildTooltipLayout(const juce::String& rawText)
    {
        const auto trimmed = rawText.trim();
        juce::String body = trimmed;
        juce::String hint;

        // Style trailing parenthesized shortcuts/hints in soft luminous cyan for crisp hierarchy.
        const bool endsParen = trimmed.endsWithChar(')') || trimmed.endsWith(").");
        if (endsParen)
        {
            const int openIdx = trimmed.lastIndexOfChar('(');
            const int closeIdx = trimmed.lastIndexOfChar(')');
            if (openIdx > 4 && closeIdx > openIdx + 2)
            {
                const auto candidateBody = trimmed.substring(0, openIdx).trimEnd();
                const auto candidateHint = trimmed.substring(openIdx + 1, closeIdx).trim();
                const bool looksLikeHint = candidateHint.containsIgnoreCase("shortcut")
                                           || candidateHint.containsIgnoreCase("double-click")
                                           || candidateHint.containsIgnoreCase("right-click")
                                           || candidateHint.containsIgnoreCase("shift")
                                           || candidateHint.containsIgnoreCase("ctrl+")
                                           || candidateHint.containsIgnoreCase("esc")
                                           || candidateHint.containsIgnoreCase("space")
                                           || candidateHint.containsIgnoreCase("enter")
                                           || candidateHint.containsIgnoreCase("keys ");
                if (looksLikeHint && candidateBody.isNotEmpty())
                {
                    body = candidateBody;
                    hint = candidateHint;
                }
            }
        }

        juce::AttributedString as;
        as.setJustification(juce::Justification::centredLeft);
        as.setWordWrap(juce::AttributedString::byWord);
        as.setLineSpacing(2.6f);

        as.append(body, makeMediumFont(11.15f), colours::textPrimary);
        if (hint.isNotEmpty())
        {
            const bool separateLine = (body.length() + hint.length() > 46);
            as.append(separateLine ? ("\n" + hint) : ("  " + hint),
                      makeFont(10.05f, false),
                      colours::accentText.withAlpha(0.86f));
        }

        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths(as, 266.0f);
        return tl;
    }

    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText,
                                          juce::Point<int> screenPos,
                                          juce::Rectangle<int> parentArea) override
    {
        const auto tl = buildTooltipLayout(tipText);
        const int cardW = std::max(56, static_cast<int>(std::ceil(tl.getWidth())) + 29);
        const int cardH = std::max(28, static_cast<int>(std::ceil(tl.getHeight())) + 16);
        const int totalW = cardW + kTipMarginX * 2;
        const int totalH = cardH + kTipMarginTop + kTipMarginBot;

        const bool placeLeft = (screenPos.x > parentArea.getX() + (parentArea.getWidth() * 62) / 100);
        const bool placeAbove = (screenPos.y > parentArea.getY() + (parentArea.getHeight() * 62) / 100);

        const int x = placeLeft ? (screenPos.x - cardW - 10 - kTipMarginX)
                                : (screenPos.x + 14 - kTipMarginX);
        const int y = placeAbove ? (screenPos.y - cardH - 12 - kTipMarginTop)
                                 : (screenPos.y + 18 - kTipMarginTop);

        const auto safeArea = parentArea.getWidth() > 40 ? parentArea.reduced(2) : parentArea;
        return juce::Rectangle<int>(x, y, totalW, totalH).constrainedWithin(safeArea);
    }

    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        const bool hasMargins = (width > kTipMarginX * 2 + 28 && height > kTipMarginTop + kTipMarginBot + 18);
        const juce::Rectangle<float> card = hasMargins
            ? juce::Rectangle<float>(static_cast<float>(kTipMarginX),
                                     static_cast<float>(kTipMarginTop),
                                     static_cast<float>(width - kTipMarginX * 2),
                                     static_cast<float>(height - kTipMarginTop - kTipMarginBot))
            : juce::Rectangle<float>(0.5f, 0.5f,
                                     static_cast<float>(width) - 1.0f,
                                     static_cast<float>(height) - 1.0f);

        const float rad = 8.5f;

        if (hasMargins)
        {
            // Whisper-soft ambient cyan aura matching the Hero Orb & overlays
            drawSoftGlowRect(g, card, rad, colours::accent, 0.22f, 5.5f);

            // Multi-layer deep obsidian elevation shadow (no harsh square edges)
            for (int s = 3; s >= 1; --s)
            {
                const float sf = static_cast<float>(s);
                const float expand = sf * 1.15f;
                const float offY = 1.6f + sf * 1.6f;
                g.setColour(juce::Colours::black.withAlpha(0.32f / sf));
                g.fillRoundedRectangle(card.expanded(expand).translated(0.0f, offY), rad + expand * 0.5f);
            }
        }

        // Smoked obsidian-sapphire vertical glass gradient matching main plugin chassis
        juce::ColourGradient glassGrad(juce::Colour(0xf7141b2e), card.getX(), card.getY(),
                                       juce::Colour(0xfc090d17), card.getX(), card.getBottom(), false);
        glassGrad.addColour(0.48, juce::Colour(0xfa0f1422));
        g.setGradientFill(glassGrad);
        g.fillRoundedRectangle(card, rad);

        // Subtle cyan ambient catchlight wash near the leading edge
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(card, rad);
            g.reduceClipRegion(clip);
            const float glowR = std::max(44.0f, card.getWidth() * 0.45f);
            juce::ColourGradient wash(colours::accent.withAlpha(0.085f), card.getX() + 10.0f, card.getY() + 4.0f,
                                      juce::Colours::transparentBlack, card.getX() + glowR, card.getY() + glowR * 0.6f, true);
            g.setGradientFill(wash);
            g.fillRect(card);
        }

        // Delicate specular top edge highlight
        drawSpecularTopEdge(g, card, 10.0f, 0.20f,
                            colours::accentText.interpolatedWith(juce::Colours::white, 0.50f));

        // Signature luminous cyan-to-indigo left accent pill bar
        const float barH = std::max(8.0f, card.getHeight() - 12.0f);
        const juce::Rectangle<float> accentBar(card.getX() + 6.5f,
                                               card.getCentreY() - barH * 0.5f,
                                               2.3f, barH);
        juce::ColourGradient barGrad(colours::accentText, accentBar.getX(), accentBar.getY(),
                                     colours::indigoGlow.brighter(0.15f), accentBar.getX(), accentBar.getBottom(), false);
        g.setGradientFill(barGrad);
        g.fillRoundedRectangle(accentBar, 1.15f);

        // Crisp beveled cyan-kissed hairline border
        g.setColour(colours::borderLight.interpolatedWith(colours::accent, 0.25f).withAlpha(0.76f));
        g.drawRoundedRectangle(card, rad, 0.95f);

        // Embedded Oxanium text layout
        const auto tl = buildTooltipLayout(text);
        const auto textArea = card.withTrimmedLeft(16.0f).withTrimmedRight(12.0f);
        const float textY = textArea.getCentreY() - tl.getHeight() * 0.5f;
        tl.draw(g, { textArea.getX(), textY, textArea.getWidth(), tl.getHeight() + 2.0f });
    }

    void drawPopupMenuSectionHeader(juce::Graphics& g,
                                    const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override
    {
        g.setFont(makeTrackedLabelFont(8.5f, true));
        g.setColour(colours::accentText);
        g.drawFittedText(sectionName.toUpperCase(),
                         area.reduced(12, 0),
                         juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuItem(juce::Graphics& g,
                           const juce::Rectangle<int>& area,
                           bool isSeparator,
                           bool isActive,
                           bool isHighlighted,
                           bool isTicked,
                           bool /*hasSubMenu*/,
                           const juce::String& text,
                           const juce::String& shortcutKeyText,
                           const juce::Drawable* /*icon*/,
                           const juce::Colour* textColourToUse) override
    {
        if (isSeparator)
        {
            const auto r = area.reduced(10, 0);
            g.setColour(colours::border.withAlpha(0.45f));
            g.fillRect(r.getX(), r.getCentreY(), r.getWidth(), 1);
            return;
        }

        auto r = area.reduced(5, 1);
        if (isHighlighted && isActive)
        {
            g.setColour(colours::accent.withAlpha(0.18f));
            g.fillRoundedRectangle(r.toFloat(), 5.0f);
            g.setColour(colours::accentText);
            g.fillRoundedRectangle(static_cast<float>(r.getX()),
                                   static_cast<float>(r.getY() + 4),
                                   2.5f,
                                   static_cast<float>(r.getHeight() - 8), 1.25f);
        }

        const auto fg = textColourToUse != nullptr
                            ? *textColourToUse
                            : (!isActive ? colours::textDim
                                         : (isHighlighted ? colours::textPrimary : colours::textMuted));
        g.setColour(fg);
        g.setFont(makeMediumFont(12.0f));
        auto textR = r.reduced(10, 0);
        if (isTicked)
        {
            g.setColour(colours::accentText);
            g.fillEllipse(static_cast<float>(textR.getX()),
                          static_cast<float>(textR.getCentreY()) - 2.5f, 5.0f, 5.0f);
            textR.removeFromLeft(11);
            g.setColour(colours::textPrimary);
        }
        g.drawFittedText(text, textR, juce::Justification::centredLeft, 1);

        if (shortcutKeyText.isNotEmpty())
        {
            g.setFont(makeMonoFont(10.0f));
            g.setColour(colours::textDim);
            g.drawText(shortcutKeyText, textR, juce::Justification::centredRight, false);
        }
    }

    // Modern sculpted satellite rotary knob: smooth glowing arc + fine outer ticks +
    // concave obsidian brushed aluminum dial. ZERO blue stroked focus circle!
    void drawRotarySlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        if (width < 12 || height < 12)
            return;

        const bool enabled = slider.isEnabled();
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float maxR = std::min(static_cast<float>(width), static_cast<float>(height)) * 0.5f;
        if (maxR < 8.0f)
            return;

        float norm = sliderPosProportional;
        if (slider.getProperties().contains(kAnimNormProp))
            norm = static_cast<float>(static_cast<double>(slider.getProperties()[kAnimNormProp]));
        norm = std::clamp(norm, 0.0f, 1.0f);

        const float hover = slider.getProperties().contains(kHoverAnimProp)
                                ? static_cast<float>(static_cast<double>(slider.getProperties()[kHoverAnimProp]))
                                : (enabled && slider.isMouseOverOrDragging() ? 1.0f : 0.0f);
        const float drag = slider.getProperties().contains(kDragAnimProp)
                               ? static_cast<float>(static_cast<double>(slider.getProperties()[kDragAnimProp]))
                               : 0.0f;
        const float ripple = slider.getProperties().contains(kRippleAnimProp)
                                 ? static_cast<float>(static_cast<double>(slider.getProperties()[kRippleAnimProp]))
                                 : 0.0f;
        const float kbdBoost = (enabled && slider.hasKeyboardFocus(true)) ? 0.36f : 0.0f;

        juce::Colour accentCol = accentColour_;
        if (slider.getProperties().contains(kKnobAccentProp))
            accentCol = juce::Colour(static_cast<juce::uint32>(static_cast<juce::int64>(slider.getProperties()[kKnobAccentProp])));

        const float angle = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle);
        const float arcR = maxR - 4.2f;
        const float capR = arcR * (0.715f - drag * 0.022f);

        // Expanding soft reset/preset ripple ring
        if (enabled && ripple > 0.002f && ripple < 0.998f)
        {
            const float ease = easeOutCubic(ripple);
            const float rr = capR + (maxR + 3.0f - capR) * ease;
            const float fade = 1.0f - ripple;
            const float ra = (fade * std::sqrt(fade)) * 0.48f;
            g.setColour(accentCol.withAlpha(ra));
            g.drawEllipse(cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.35f);
        }

        // Whisper-soft ambient radial halo (hover / drag / keyboard-only Tab focus; NEVER a stroked ring!)
        const float aura = std::max({ hover * 0.55f, drag * 1.0f, kbdBoost });
        if (enabled && aura > 0.01f)
        {
            const float auraR = maxR + 2.0f;
            juce::ColourGradient halo(accentCol.withAlpha(0.17f * aura), cx, cy,
                                      juce::Colours::transparentBlack, cx + auraR, cy, true);
            g.setGradientFill(halo);
            g.fillEllipse(cx - auraR, cy - auraR, auraR * 2.0f, auraR * 2.0f);
        }

        // Clean recessed background track arc (270 deg)
        const float trackW = 2.6f;
        juce::Path trackPath;
        trackPath.addCentredArc(cx, cy, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xff1c2436).withAlpha(enabled ? 0.90f : 0.42f));
        g.strokePath(trackPath, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Subtle endpoint reference ticks (start, 12 o'clock, end)
        for (int ti = 0; ti < 3; ++ti)
        {
            const float tf = static_cast<float>(ti) * 0.5f;
            const float ta = rotaryStartAngle + tf * (rotaryEndAngle - rotaryStartAngle);
            const float r0 = arcR + 2.4f;
            const float r1 = arcR + 3.9f;
            g.setColour(colours::borderLight.withAlpha(enabled ? 0.32f : 0.14f));
            g.drawLine(cx + std::sin(ta) * r0, cy - std::cos(ta) * r0,
                       cx + std::sin(ta) * r1, cy - std::cos(ta) * r1, 0.9f);
        }

        // Luminous smooth active value arc (supports bipolar -24..+24 st smoothly too!)
        const bool isBipolar = (slider.getMinimum() < -0.01 && slider.getMaximum() > 0.01);
        const float zeroNorm = isBipolar
                                   ? static_cast<float>(std::clamp(slider.valueToProportionOfLength(0.0), 0.0, 1.0))
                                   : 0.0f;
        const float zeroAngle = rotaryStartAngle + zeroNorm * (rotaryEndAngle - rotaryStartAngle);
        const float aFrom = std::min(zeroAngle, angle);
        const float aTo   = std::max(zeroAngle, angle);

        if (aTo - aFrom > 0.015f)
        {
            juce::Path valArc;
            valArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, aFrom, aTo, true);
            if (enabled)
            {
                drawSoftGlowArc(g, valArc, accentCol, trackW, 0.52f + 0.36f * hover + 0.34f * drag);
                const auto tipCol = accentCol.interpolatedWith(juce::Colours::white, 0.28f + 0.22f * drag);
                juce::ColourGradient arcGrad(colours::accentDeep.brighter(0.20f), cx - arcR, cy + arcR * 0.5f,
                                             tipCol, cx + arcR, cy - arcR * 0.5f, false);
                g.setGradientFill(arcGrad);
            }
            else
            {
                g.setColour(colours::textDim.withAlpha(0.45f));
            }
            g.strokePath(valArc, juce::PathStrokeType(trackW + drag * 0.45f,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

            if (enabled)
            {
                const float tx = cx + std::sin(angle) * arcR;
                const float ty = cy - std::cos(angle) * arcR;
                const float dotR = 2.0f + drag * 0.65f;
                g.setColour(colours::textPrimary.withAlpha(0.92f));
                g.fillEllipse(tx - dotR, ty - dotR, dotR * 2.0f, dotR * 2.0f);
            }
        }

        // Delicate coral preset reference pip when knob deviates from factory preset
        if (enabled && slider.getProperties().contains(kPresetNormProp))
        {
            const float pNorm = std::clamp(
                static_cast<float>(static_cast<double>(slider.getProperties()[kPresetNormProp])), 0.0f, 1.0f);
            if (std::abs(pNorm - norm) > 0.018f)
            {
                const float pa = rotaryStartAngle + pNorm * (rotaryEndAngle - rotaryStartAngle);
                const float px = cx + std::sin(pa) * (arcR + 0.2f);
                const float py = cy - std::cos(pa) * (arcR + 0.2f);
                g.setColour(colours::curveAlt.withAlpha(0.90f));
                g.fillEllipse(px - 1.75f, py - 1.75f, 3.5f, 3.5f);
            }
        }

        // Soft 3-layer cast shadow beneath sculpted aluminum knob cap
        for (int s = 3; s >= 1; --s)
        {
            const float sf = static_cast<float>(s);
            const float offY = 1.6f * sf;
            const float sr = capR + sf * 0.9f;
            g.setColour(juce::Colours::black.withAlpha(0.24f / sf));
            g.fillEllipse(cx - sr, cy - sr + offY, sr * 2.0f, sr * 2.0f);
        }

        // Outer beveled obsidian metallic skirt
        juce::ColourGradient skirtGrad(juce::Colour(0xff2b344a), cx - capR * 0.45f, cy - capR * 0.75f,
                                       juce::Colour(0xff0b0f18), cx + capR * 0.55f, cy + capR * 0.85f, false);
        g.setGradientFill(skirtGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        // Inner concave matte-obsidian top dish
        const float dishR = capR * 0.84f;
        juce::ColourGradient dishGrad(juce::Colour(0xff0e1320), cx - dishR * 0.28f, cy - dishR * 0.45f,
                                      juce::Colour(0xff1e2638), cx + dishR * 0.42f, cy + dishR * 0.58f, false);
        g.setGradientFill(dishGrad);
        g.fillEllipse(cx - dishR, cy - dishR, dishR * 2.0f, dishR * 2.0f);

        // Crisp hairline rim catchlight (softly kissed with cyan while hovering/dragging)
        const auto rimCol = juce::Colours::white.withAlpha(0.11f + 0.07f * hover)
                                .interpolatedWith(accentCol.withAlpha(0.45f), drag * 0.85f);
        g.setColour(rimCol);
        g.drawEllipse(cx - capR + 0.5f, cy - capR + 0.5f, (capR - 0.5f) * 2.0f, (capR - 0.5f) * 2.0f, 0.85f);

        // Illuminated machined radial indicator notch
        const float n0 = dishR * 0.36f;
        const float n1 = dishR * 0.84f;
        const float x0 = cx + std::sin(angle) * n0;
        const float y0 = cy - std::cos(angle) * n0;
        const float x1 = cx + std::sin(angle) * n1;
        const float y1 = cy - std::cos(angle) * n1;

        if (enabled)
        {
            g.setColour(accentCol.withAlpha(0.32f + 0.38f * drag));
            g.drawLine(x0, y0, x1, y1, 3.8f);
            g.setColour(colours::textPrimary.interpolatedWith(colours::accentText, 0.35f + 0.40f * drag));
            g.drawLine(x0, y0, x1, y1, 1.9f);
        }
        else
        {
            g.setColour(colours::textDim.withAlpha(0.50f));
            g.drawLine(x0, y0, x1, y1, 1.6f);
        }
    }

    // Minimalist horizontal linear slider (recessed hairline + smooth cyan fill + circular bead)
    void drawLinearSlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPos,
                          float /*minSliderPos*/,
                          float /*maxSliderPos*/,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearBar)
        {
            const auto r = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                  static_cast<float>(width), static_cast<float>(height)).reduced(0.75f);
            const bool en = slider.isEnabled();
            const bool hov = en && slider.isMouseOverOrDragging();
            const float rad = r.getHeight() * 0.42f;
            g.setColour(colours::well.brighter(hov ? 0.14f : 0.05f));
            g.fillRoundedRectangle(r, rad);
            g.setColour(en ? (hov ? colours::accent.withAlpha(0.65f) : colours::border.withAlpha(0.65f))
                           : colours::border.withAlpha(0.35f));
            g.drawRoundedRectangle(r, rad, 0.85f);
            if (slider.hasKeyboardFocus(true))
                drawSoftGlowRect(g, r, rad, colours::accent, 0.42f, 3.0f);
            return;
        }

        const bool enabled = slider.isEnabled();
        const bool active = enabled && slider.isMouseOverOrDragging();
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float x0 = static_cast<float>(x) + 5.0f;
        const float x1 = static_cast<float>(x + width) - 5.0f;
        if (x1 <= x0 + 2.0f)
            return;

        const float trackH = 3.0f;
        g.setColour(colours::well.darker(0.15f));
        g.fillRoundedRectangle(x0, cy - trackH * 0.5f, x1 - x0, trackH, trackH * 0.5f);
        g.setColour(colours::border.withAlpha(0.45f));
        g.drawRoundedRectangle(x0, cy - trackH * 0.5f, x1 - x0, trackH, trackH * 0.5f, 0.6f);

        const float clampedPos = std::clamp(sliderPos, x0, x1);
        const float fillW = clampedPos - x0;
        if (fillW > 1.0f)
        {
            g.setColour(enabled ? colours::accent.withAlpha(0.88f) : colours::textDim.withAlpha(0.4f));
            g.fillRoundedRectangle(x0, cy - trackH * 0.5f, fillW, trackH, trackH * 0.5f);
        }

        const float beadR = active ? 5.2f : 4.2f;
        if (active)
        {
            g.setColour(colours::accent.withAlpha(0.28f));
            g.fillEllipse(clampedPos - beadR - 2.6f, cy - beadR - 2.6f,
                          (beadR + 2.6f) * 2.0f, (beadR + 2.6f) * 2.0f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(clampedPos - beadR, cy - beadR + 1.0f, beadR * 2.0f, beadR * 2.0f);
        g.setColour(enabled ? (active ? colours::accentText : colours::textPrimary) : colours::textDim);
        g.fillEllipse(clampedPos - beadR, cy - beadR, beadR * 2.0f, beadR * 2.0f);
    }

private:
    juce::SharedResourcePointer<FontBundle> fonts_;
};

} // namespace riseit::ui
