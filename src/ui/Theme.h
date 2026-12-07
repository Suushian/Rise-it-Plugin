#pragma once

#include "common/PaletteTokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>

namespace riseit::ui
{

// Deep obsidian-navy luminous hardware palette (backed by pure-C++20 PaletteTokens.h,
// unit-tested for WCAG 2.1 AA >= 4.5:1 across all surfaces).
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

inline constexpr const char* kPresetNormProp = "riseit_preset_norm";
inline constexpr const char* kAnimNormProp   = "riseit_anim_norm";
inline constexpr const char* kHoverAnimProp  = "riseit_hover_anim";
inline constexpr const char* kKnobStyleProp  = "riseit_knob_style"; // 0 = dotted LED, 1 = dual arc, 2 = hero big knob

// Frame-rate-independent smooth exponential damping step.
inline float dampTowards(float current, float target, float speed, float dtSec) noexcept
{
    const float clampedDt = std::clamp(dtSec, 0.001f, 0.08f);
    const float alpha = 1.0f - std::exp(-speed * clampedDt);
    const float next = current + (target - current) * alpha;
    return (std::abs(target - next) < 0.0008f) ? target : next;
}

inline juce::Font makeFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions(sizePt, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font makeTrackedLabelFont(float sizePt, bool bold = true)
{
    return makeFont(sizePt, bold).withExtraKerningFactor(0.11f);
}

// ==============================================================================
// Multi-layer GPU/CPU-friendly soft LED glow helpers (zero bitmap blur allocs)
// ==============================================================================

inline void drawSoftGlowRect(juce::Graphics& g,
                             juce::Rectangle<float> rect,
                             float cornerRadius,
                             juce::Colour colour,
                             float intensity = 1.0f,
                             float maxSpread = 9.0f)
{
    if (intensity <= 0.005f)
        return;
    constexpr int kPasses = 4;
    for (int i = kPasses; i >= 1; --i)
    {
        const float u = static_cast<float>(i) / static_cast<float>(kPasses);
        const float spread = maxSpread * u;
        const float alpha = intensity * 0.13f * (1.0f - u * 0.72f);
        g.setColour(colour.withAlpha(std::clamp(alpha, 0.0f, 0.45f)));
        g.fillRoundedRectangle(rect.expanded(spread), cornerRadius + spread * 0.65f);
    }
}

inline void drawSoftGlowArc(juce::Graphics& g,
                            const juce::Path& arc,
                            float baseWidth,
                            juce::Colour colour,
                            float intensity = 1.0f)
{
    if (intensity <= 0.005f)
        return;
    g.setColour(colour.withAlpha(std::clamp(0.08f * intensity, 0.0f, 0.35f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.18f * intensity, 0.0f, 0.50f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 5.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.32f * intensity, 0.0f, 0.70f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Clean pure-vector 7-segment LED numeral renderer for the hero INTENSITY capsule.
inline void drawSevenSegDigit(juce::Graphics& g,
                              juce::Rectangle<float> box,
                              int digit, // 0..9, or -1 for unlit ghost only
                              juce::Colour litColour,
                              juce::Colour ghostColour,
                              float glowStrength)
{
    // Bitmask order: a(top), b(top-right), c(bot-right), d(bot), e(bot-left), f(top-left), g(mid)
    static constexpr std::array<unsigned int, 10> kMasks {
        0b0111111U, // 0
        0b0000110U, // 1
        0b1011011U, // 2
        0b1001111U, // 3
        0b1100110U, // 4
        0b1101101U, // 5
        0b1111101U, // 6
        0b0000111U, // 7
        0b1111111U, // 8
        0b1101111U  // 9
    };
    const unsigned int mask = (digit >= 0 && digit <= 9) ? kMasks[static_cast<std::size_t>(digit)] : 0U;

    const float x = box.getX();
    const float y = box.getY();
    const float w = box.getWidth();
    const float h = box.getHeight();
    const float t = juce::jlimit(2.0f, 4.0f, w * 0.19f);
    const float halfH = h * 0.5f;
    const float gap = t * 0.42f;

    auto makeHSeg = [&](float sy)
    {
        const float ht = t * 0.5f;
        juce::Path p;
        p.startNewSubPath(x + gap, sy);
        p.lineTo(x + gap + ht, sy - ht);
        p.lineTo(x + w - gap - ht, sy - ht);
        p.lineTo(x + w - gap, sy);
        p.lineTo(x + w - gap - ht, sy + ht);
        p.lineTo(x + gap + ht, sy + ht);
        p.closeSubPath();
        return p;
    };
    auto makeVSeg = [&](float sx, float sy0, float sy1)
    {
        const float ht = t * 0.5f;
        juce::Path p;
        p.startNewSubPath(sx, sy0 + gap);
        p.lineTo(sx + ht, sy0 + gap + ht);
        p.lineTo(sx + ht, sy1 - gap - ht);
        p.lineTo(sx, sy1 - gap);
        p.lineTo(sx - ht, sy1 - gap - ht);
        p.lineTo(sx - ht, sy0 + gap + ht);
        p.closeSubPath();
        return p;
    };

    const std::array<juce::Path, 7> segs {
        makeHSeg(y + t * 0.5f),                        // a
        makeVSeg(x + w - t * 0.5f, y, y + halfH),      // b
        makeVSeg(x + w - t * 0.5f, y + halfH, y + h),  // c
        makeHSeg(y + h - t * 0.5f),                    // d
        makeVSeg(x + t * 0.5f, y + halfH, y + h),      // e
        makeVSeg(x + t * 0.5f, y, y + halfH),          // f
        makeHSeg(y + halfH)                            // g
    };

    for (std::size_t i = 0; i < 7U; ++i)
    {
        const bool isLit = ((mask >> i) & 1U) != 0U;
        if (isLit)
        {
            if (glowStrength > 0.01f)
            {
                g.setColour(litColour.withAlpha(0.20f * glowStrength));
                g.strokePath(segs[i], juce::PathStrokeType(t * 1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(litColour.withAlpha(0.10f * glowStrength));
                g.strokePath(segs[i], juce::PathStrokeType(t * 2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour(litColour);
            g.fillPath(segs[i]);
        }
        else
        {
            g.setColour(ghostColour);
            g.fillPath(segs[i]);
        }
    }
}

inline void drawLedPercentReadout(juce::Graphics& g,
                                  juce::Rectangle<float> bounds,
                                  int value0To100,
                                  juce::Colour litColour,
                                  float glowStrength = 1.0f)
{
    const int clamped = std::clamp(value0To100, 0, 100);
    const int dHundreds = (clamped >= 100) ? 1 : -1;
    const int dTens = (clamped >= 10) ? ((clamped / 10) % 10) : -1;
    const int dOnes = clamped % 10;

    const float digitH = juce::jmin(bounds.getHeight(), 34.0f);
    const float digitW = digitH * 0.53f;
    const float gap = digitW * 0.30f;
    const float totalW = digitW * 3.0f + gap * 2.0f;
    const float startX = bounds.getCentreX() - totalW * 0.5f;
    const float startY = bounds.getCentreY() - digitH * 0.5f;

    // Subtle phosphor ambient halo behind active digits
    if (glowStrength > 0.02f)
    {
        juce::ColourGradient halo(litColour.withAlpha(0.14f * glowStrength),
                                  bounds.getCentreX(), bounds.getCentreY(),
                                  litColour.withAlpha(0.0f),
                                  bounds.getCentreX() + totalW * 0.72f, bounds.getCentreY(),
                                  true);
        g.setGradientFill(halo);
        g.fillEllipse(bounds.withSizeKeepingCentre(totalW * 1.45f, digitH * 1.65f));
    }

    const auto ghost = colours::border.withAlpha(0.30f);
    drawSevenSegDigit(g, { startX, startY, digitW, digitH }, dHundreds, litColour, ghost, glowStrength);
    drawSevenSegDigit(g, { startX + digitW + gap, startY, digitW, digitH }, dTens, litColour, ghost, glowStrength);
    drawSevenSegDigit(g, { startX + (digitW + gap) * 2.0f, startY, digitW, digitH }, dOnes, litColour, ghost, glowStrength);
}

// ==============================================================================
// Pure-vector ASCII-safe UI icons (zero dependency on OS emoji glyphs, AD-11)
// ==============================================================================

inline void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto box = bounds.reduced(0.5f);
    drawSoftGlowRect(g, box, 6.0f, colours::accent, 0.45f, 5.0f);

    juce::ColourGradient grad(colours::accent.withAlpha(0.24f), box.getX(), box.getY(),
                              colours::accentDeep.withAlpha(0.20f), box.getRight(), box.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(box, 6.0f);
    g.setColour(colours::accent.withAlpha(0.75f));
    g.drawRoundedRectangle(box, 6.0f, 1.0f);

    const auto inner = box.reduced(4.8f, 5.0f);
    juce::Path curve;
    curve.startNewSubPath(inner.getX(), inner.getBottom());
    curve.cubicTo(inner.getX() + inner.getWidth() * 0.54f, inner.getBottom(),
                  inner.getX() + inner.getWidth() * 0.78f, inner.getY() + inner.getHeight() * 0.36f,
                  inner.getRight(), inner.getY());
    drawSoftGlowArc(g, curve, 1.8f, colours::accent, 0.7f);
    g.setColour(colours::accentText);
    g.strokePath(curve, juce::PathStrokeType(1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(colours::textPrimary);
    g.fillEllipse(inner.getRight() - 2.0f, inner.getY() - 2.0f, 4.0f, 4.0f);
}

inline void drawGearIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float rOuter = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.44f;
    const float rInner = rOuter * 0.72f;
    const float rHole  = rOuter * 0.34f;
    constexpr int kTeeth = 8;
    const float twoPi = 2.0f * std::numbers::pi_v<float>;

    juce::Path p;
    for (int i = 0; i < kTeeth; ++i)
    {
        const float a0 = twoPi * static_cast<float>(i) / static_cast<float>(kTeeth);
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

inline void drawFolderIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto r = bounds.reduced(bounds.getWidth() * 0.14f, bounds.getHeight() * 0.20f);
    juce::Path p;
    const float tabW = r.getWidth() * 0.42f;
    const float tabH = r.getHeight() * 0.24f;
    p.startNewSubPath(r.getX(), r.getY() + 2.0f);
    p.lineTo(r.getX() + tabW * 0.85f, r.getY() + 2.0f);
    p.lineTo(r.getX() + tabW, r.getY() + tabH);
    p.lineTo(r.getRight(), r.getY() + tabH);
    p.lineTo(r.getRight(), r.getBottom());
    p.lineTo(r.getX(), r.getBottom());
    p.closeSubPath();

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawDragGripIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    g.setColour(colour);
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    constexpr float dx = 4.2f;
    constexpr float dy = 4.4f;
    constexpr float rad = 1.45f;
    for (int row = -1; row <= 1; ++row)
    {
        for (int col = -1; col <= 0; ++col)
        {
            const float x = cx + (static_cast<float>(col) + 0.5f) * dx;
            const float y = cy + static_cast<float>(row) * dy;
            g.fillEllipse(x - rad, y - rad, rad * 2.0f, rad * 2.0f);
        }
    }
}

inline void drawArrowRightIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto r = bounds.reduced(bounds.getWidth() * 0.22f, bounds.getHeight() * 0.26f);
    const float cy = r.getCentreY();
    juce::Path p;
    p.startNewSubPath(r.getX(), cy);
    p.lineTo(r.getRight() - 1.0f, cy);
    p.startNewSubPath(r.getRight() - 5.0f, cy - 4.0f);
    p.lineTo(r.getRight() - 0.5f, cy);
    p.lineTo(r.getRight() - 5.0f, cy + 4.0f);

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.65f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawChevronHorizontal(juce::Graphics& g, juce::Rectangle<float> bounds, bool pointingLeft, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hw = 2.4f;
    const float hh = 4.0f;
    juce::Path p;
    if (pointingLeft)
    {
        p.startNewSubPath(c.x + hw, c.y - hh);
        p.lineTo(c.x - hw, c.y);
        p.lineTo(c.x + hw, c.y + hh);
    }
    else
    {
        p.startNewSubPath(c.x - hw, c.y - hh);
        p.lineTo(c.x + hw, c.y);
        p.lineTo(c.x - hw, c.y + hh);
    }
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawLockIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float bw = 9.0f;
    const float bh = 6.8f;
    const juce::Rectangle<float> body(c.x - bw * 0.5f, c.y - 0.8f, bw, bh);

    juce::Path shackle;
    shackle.addCentredArc(c.x, c.y - 1.0f, 3.0f, 3.4f, 0.0f,
                          -std::numbers::pi_v<float> * 0.5f,
                          std::numbers::pi_v<float> * 0.5f,
                          true);
    g.setColour(colour);
    g.strokePath(shackle, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawRoundedRectangle(body, 1.5f, 1.35f);
}

inline void drawChevronIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool pointingUp, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hw = 3.6f;
    const float hh = 2.0f;
    juce::Path p;
    if (pointingUp)
    {
        p.startNewSubPath(c.x - hw, c.y + hh);
        p.lineTo(c.x, c.y - hh);
        p.lineTo(c.x + hw, c.y + hh);
    }
    else
    {
        p.startNewSubPath(c.x - hw, c.y - hh);
        p.lineTo(c.x, c.y + hh);
        p.lineTo(c.x + hw, c.y - hh);
    }
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawUploadWaveIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    constexpr float heights[7] = { 0.24f, 0.52f, 0.82f, 1.0f, 0.72f, 0.44f, 0.28f };
    const float maxH = bounds.getHeight() * 0.78f;
    const float stepX = 5.4f;
    const float barW = 2.4f;
    for (int i = 0; i < 7; ++i)
    {
        const float x = c.x + static_cast<float>(i - 3) * stepX - barW * 0.5f;
        const float h = maxH * heights[i];
        g.setColour(colour.withAlpha(0.22f));
        g.fillRoundedRectangle(x - 1.5f, c.y - h * 0.5f - 1.5f, barW + 3.0f, h + 3.0f, (barW + 3.0f) * 0.5f);
        g.setColour(colour);
        g.fillRoundedRectangle(x, c.y - h * 0.5f, barW, h, barW * 0.5f);
    }
}

inline void drawStarIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool filled, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float rOuter = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.46f;
    const float rInner = rOuter * 0.43f;
    juce::Path star;
    for (int i = 0; i < 10; ++i)
    {
        const float ang = -std::numbers::pi_v<float> * 0.5f
                          + static_cast<float>(i) * (std::numbers::pi_v<float> / 5.0f);
        const float rad = (i % 2 == 0) ? rOuter : rInner;
        const float px = c.x + std::cos(ang) * rad;
        const float py = c.y + std::sin(ang) * rad;
        if (i == 0) star.startNewSubPath(px, py);
        else        star.lineTo(px, py);
    }
    star.closeSubPath();
    g.setColour(colour);
    if (filled)
        g.fillPath(star);
    else
        g.strokePath(star, juce::PathStrokeType(1.15f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawSearchIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre().translated(-1.2f, -1.2f);
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.28f;
    g.setColour(colour);
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.45f);
    const float d = r * 0.72f;
    g.drawLine(c.x + d, c.y + d, c.x + d + 3.8f, c.y + d + 3.8f, 1.55f);
}

inline void drawGridDotsIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    g.setColour(colour);
    constexpr float sp = 4.6f;
    constexpr float sz = 2.6f;
    for (int r = 0; r < 2; ++r)
        for (int col = 0; col < 2; ++col)
            g.fillRoundedRectangle(c.x + (static_cast<float>(col) - 0.5f) * sp - sz * 0.5f,
                                   c.y + (static_cast<float>(r) - 0.5f) * sp - sz * 0.5f,
                                   sz, sz, 0.8f);
}

inline void drawCloseIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto r = bounds.reduced(bounds.getWidth() * 0.30f);
    g.setColour(colour);
    g.drawLine(r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.55f);
    g.drawLine(r.getRight(), r.getY(), r.getX(), r.getBottom(), 1.55f);
}

inline void drawPlayStopIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool isPlaying, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    g.setColour(colour);
    if (isPlaying)
    {
        const float sz = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.44f;
        g.fillRoundedRectangle(c.x - sz * 0.5f, c.y - sz * 0.5f, sz, sz, 1.5f);
    }
    else
    {
        const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.32f;
        juce::Path tri;
        tri.addTriangle(c.x - r * 0.65f, c.y - r,
                        c.x - r * 0.65f, c.y + r,
                        c.x + r * 0.95f, c.y);
        g.fillPath(tri);
    }
}

// ==============================================================================
// Non-modal right-click context menu helper for sliders (04-ux-spec.md)
// ==============================================================================
class SliderContextMenu final : public juce::MouseListener
{
public:
    using FormatFn = std::function<juce::String(double)>;
    using PresetValueFn = std::function<std::optional<double>()>;

    SliderContextMenu(juce::Slider& slider,
                      juce::String label,
                      double defaultValue,
                      FormatFn formatter = {},
                      PresetValueFn presetValueGetter = {})
        : slider_(slider),
          label_(std::move(label)),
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

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (!event.mods.isPopupMenu() || !slider_.isEnabled())
            return;

        const auto fmt = [this](double v) -> juce::String
        {
            if (formatter_)
                return formatter_(v);
            return slider_.getTextFromValue(v);
        };

        const double curVal = slider_.getValue();
        const std::optional<double> presetVal = presetValueGetter_ ? presetValueGetter_() : std::nullopt;
        const bool showPresetReset = presetVal.has_value()
                                     && std::abs(*presetVal - defaultValue_) > 1e-4;

        juce::PopupMenu menu;
        if (label_.isNotEmpty())
            menu.addSectionHeader(label_);

        if (showPresetReset)
        {
            const bool alreadyAtPreset = std::abs(curVal - *presetVal) <= 1e-4;
            menu.addItem(2, "Reset to Preset (" + fmt(*presetVal) + ")", !alreadyAtPreset);
        }

        const bool alreadyDefault = std::abs(curVal - defaultValue_) <= 1e-4;
        menu.addItem(1, "Reset to Default (" + fmt(defaultValue_) + ")", !alreadyDefault);
        menu.addSeparator();
        menu.addItem(3, "Copy Value (" + fmt(curVal) + ")");
        menu.addSeparator();
        menu.addItem(99, "Tip: Hold Shift for fine drag", false);

        const juce::Point<int> screenPos = event.getScreenPosition();
        juce::Component::SafePointer<juce::Slider> safeSlider(&slider_);
        const double defCopy = defaultValue_;
        const double presetCopy = presetVal.value_or(defaultValue_);
        const juce::String copyText = fmt(curVal);

        menu.showMenuAsync(
            juce::PopupMenu::Options()
                .withTargetComponent(&slider_)
                .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1)),
            [safeSlider, defCopy, presetCopy, copyText](int choice)
            {
                if (safeSlider == nullptr)
                    return;
                if (choice == 1)
                    safeSlider->setValue(defCopy, juce::sendNotificationSync);
                else if (choice == 2)
                    safeSlider->setValue(presetCopy, juce::sendNotificationSync);
                else if (choice == 3)
                    juce::SystemClipboard::copyTextToClipboard(copyText);
            });
    }

private:
    juce::Slider& slider_;
    juce::String label_;
    double defaultValue_ = 0.0;
    FormatFn formatter_;
    PresetValueFn presetValueGetter_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SliderContextMenu)
};

// ==============================================================================
// Flagship Obsidian-Navy Luminous Hardware LookAndFeel
// ==============================================================================
class RiseItLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RiseItLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
        setColour(juce::TooltipWindow::backgroundColourId, colours::surfaceAlt);
        setColour(juce::TooltipWindow::textColourId, colours::textPrimary);
        setColour(juce::TooltipWindow::outlineColourId, colours::accent.withAlpha(0.55f));
        setColour(juce::PopupMenu::backgroundColourId, colours::surface);
        setColour(juce::PopupMenu::textColourId, colours::textPrimary);
        setColour(juce::PopupMenu::headerTextColourId, colours::textLabel);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.24f));
        setColour(juce::PopupMenu::highlightedTextColourId, colours::textPrimary);
        setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
        setColour(juce::TextButton::buttonOnColourId, colours::accent.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, colours::textPrimary);
        setColour(juce::TextButton::textColourOnId, colours::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, colours::surfaceAlt);
        setColour(juce::ComboBox::outlineColourId, colours::border);
        setColour(juce::ComboBox::textColourId, colours::textPrimary);
        setColour(juce::ComboBox::arrowColourId, colours::textMuted);
        setColour(juce::Label::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::backgroundColourId, colours::well);
        setColour(juce::TextEditor::outlineColourId, colours::border);
        setColour(juce::TextEditor::focusedOutlineColourId, colours::accent);
        setColour(juce::TextEditor::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::highlightColourId, colours::accent.withAlpha(0.32f));
        setColour(juce::CaretComponent::caretColourId, colours::accent);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto area = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        juce::Colour stroke = toggled ? colours::accent : colours::border;
        if (const auto customOutline = button.findColour(juce::ComboBox::outlineColourId);
            customOutline != colours::border)
        {
            stroke = customOutline;
        }
        else if (shouldDrawButtonAsHighlighted && enabled && !toggled)
        {
            stroke = colours::borderLight;
        }

        // Subtle luminous outer glow when active/highlighted
        if (enabled && toggled)
        {
            drawSoftGlowRect(g, area, 6.0f, stroke,
                             shouldDrawButtonAsHighlighted ? 0.65f : 0.38f, 4.5f);
        }

        juce::Colour topCol = backgroundColour.brighter(0.06f);
        juce::Colour botCol = backgroundColour.darker(0.14f);
        if (!enabled)
        {
            topCol = colours::surface.withAlpha(0.65f);
            botCol = colours::well.withAlpha(0.75f);
            stroke = colours::border.withAlpha(0.45f);
        }
        else if (shouldDrawButtonAsDown)
        {
            topCol = backgroundColour.darker(0.08f);
            botCol = backgroundColour.brighter(0.06f);
        }
        else if (shouldDrawButtonAsHighlighted)
        {
            topCol = topCol.brighter(0.10f);
            botCol = botCol.brighter(0.07f);
        }

        juce::ColourGradient grad(topCol, area.getX(), area.getY(),
                                  botCol, area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, 6.0f);

        if (enabled && !shouldDrawButtonAsDown && area.getWidth() > 16.0f)
        {
            g.setColour(juce::Colours::white.withAlpha(toggled ? 0.14f : 0.055f));
            g.drawHorizontalLine(static_cast<int>(std::round(area.getY() + 1.0f)),
                                 area.getX() + 5.0f, area.getRight() - 5.0f);
        }

        g.setColour(stroke);
        g.drawRoundedRectangle(area, 6.0f, toggled ? 1.3f : 1.0f);

        if (button.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.90f));
            g.drawRoundedRectangle(area.expanded(0.6f), 6.6f, 1.25f);
        }
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeFont(juce::jlimit(10.3f, 12.8f, static_cast<float>(buttonHeight) * 0.41f), true);
    }

    void drawComboBox(juce::Graphics& g,
                      int width,
                      int height,
                      bool isButtonDown,
                      int buttonX,
                      int buttonY,
                      int buttonW,
                      int buttonH,
                      juce::ComboBox& box) override
    {
        const auto area = juce::Rectangle<float>(
            0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.8f);
        const bool enabled = box.isEnabled();
        const bool hovered = box.isMouseOver(true);

        juce::Colour topCol = enabled ? colours::surfaceAlt.brighter(hovered ? 0.08f : 0.02f)
                                      : colours::surface.withAlpha(0.65f);
        juce::Colour botCol = enabled ? colours::well.brighter(0.08f) : colours::well;
        if (enabled && isButtonDown)
            topCol = topCol.darker(0.08f);

        juce::ColourGradient grad(topCol, area.getX(), area.getY(),
                                  botCol, area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, 5.5f);

        const auto stroke = !enabled
                                ? colours::border.withAlpha(0.45f)
                                : (box.isPopupActive() ? colours::accent
                                                       : (hovered ? colours::borderLight : colours::border));
        g.setColour(stroke);
        g.drawRoundedRectangle(area, 5.5f, box.isPopupActive() ? 1.3f : 1.0f);

        if (box.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.88f));
            g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
        }

        const juce::Rectangle<float> arrowArea(
            static_cast<float>(buttonX), static_cast<float>(buttonY),
            static_cast<float>(buttonW), static_cast<float>(buttonH));
        drawChevronIcon(g, arrowArea, box.isPopupActive(),
                        enabled ? colours::textMuted : colours::textDim);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        return makeFont(juce::jlimit(10.6f, 12.2f, static_cast<float>(box.getHeight()) * 0.44f), false);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(8, 1, juce::jmax(10, box.getWidth() - 24), box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }

    void drawPopupMenuSectionHeader(juce::Graphics& g,
                                    const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override
    {
        g.setFont(makeTrackedLabelFont(9.4f));
        g.setColour(colours::textLabel);
        g.drawFittedText(sectionName.toUpperCase(),
                         area.getX() + 12, area.getY(), area.getWidth() - 18, area.getHeight(),
                         juce::Justification::centredLeft, 1);
    }

    void drawPopupMenuItem(juce::Graphics& g,
                           const juce::Rectangle<int>& area,
                           bool isSeparator,
                           bool isActive,
                           bool isHighlighted,
                           bool isTicked,
                           bool hasSubMenu,
                           const juce::String& text,
                           const juce::String& shortcutKeyText,
                           const juce::Drawable* icon,
                           const juce::Colour* textColourToUse) override
    {
        if (isSeparator)
        {
            auto r = area.reduced(10, 0).withSizeKeepingCentre(area.getWidth() - 20, 1);
            g.setColour(colours::border);
            g.fillRect(r);
            return;
        }

        auto r = area.reduced(4, 1);
        if (isHighlighted && isActive)
        {
            g.setColour(colours::accent.withAlpha(0.22f));
            g.fillRoundedRectangle(r.toFloat(), 4.5f);
            g.setColour(colours::accent);
            g.fillRoundedRectangle(static_cast<float>(r.getX()), static_cast<float>(r.getY() + 3),
                                   2.5f, static_cast<float>(r.getHeight() - 6), 1.2f);
        }

        auto inner = r.reduced(9, 0);
        if (isTicked)
        {
            g.setColour(colours::accent);
            const float cy = static_cast<float>(inner.getCentreY());
            g.fillEllipse(static_cast<float>(inner.getX()), cy - 2.6f, 5.2f, 5.2f);
        }
        inner.removeFromLeft(11);

        if (icon != nullptr)
        {
            const auto iconArea = inner.removeFromLeft(inner.getHeight()).reduced(2).toFloat();
            icon->drawWithin(g, iconArea, juce::RectanglePlacement::centred, isActive ? 1.0f : 0.45f);
            inner.removeFromLeft(6);
        }

        if (hasSubMenu)
            drawArrowRightIcon(g, inner.removeFromRight(12).toFloat(), colours::textMuted);

        if (shortcutKeyText.isNotEmpty())
        {
            g.setFont(makeFont(10.3f));
            g.setColour(colours::textLabel);
            g.drawText(shortcutKeyText, inner, juce::Justification::centredRight, true);
        }

        const juce::Colour tc = (textColourToUse != nullptr)
                                    ? *textColourToUse
                                    : (isActive ? colours::textPrimary : colours::textDim);
        g.setColour(tc);
        g.setFont(makeFont(11.6f, isTicked));
        g.drawFittedText(text, inner, juce::Justification::centredLeft, 1);
    }

    // Sculpted 3D matte hardware rotary knobs with soft ambient shadow,
    // dotted LED halo (style 0) or dual split ring (style 1) or hero Big Knob (style 2).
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
        const auto& props = slider.getProperties();
        const float displayPos = props.contains(kAnimNormProp)
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kAnimNormProp])))
            : sliderPosProportional;
        const float hoverAmt = props.contains(kHoverAnimProp)
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kHoverAnimProp])))
            : (slider.isMouseOverOrDragging() ? 1.0f : 0.0f);
        const int knobStyle = props.contains(kKnobStyleProp) ? static_cast<int>(props[kKnobStyleProp]) : 0;

        const auto bounds = juce::Rectangle<float>(
            static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(width), static_cast<float>(height)).reduced(knobStyle == 2 ? 4.0f : 3.0f);
        const float diam = juce::jmin(bounds.getWidth(), bounds.getHeight());
        const float radius = diam * 0.5f;
        if (radius <= 6.0f)
            return;
        const auto centre = bounds.getCentre();
        const float spanAngle = rotaryEndAngle - rotaryStartAngle;
        const float angle = rotaryStartAngle + displayPos * spanAngle;
        const bool enabled = slider.isEnabled();
        const bool focused = slider.hasKeyboardFocus(true);
        const bool bipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
        const float anchorProp = bipolar
            ? static_cast<float>((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
            : 0.0f;
        const float anchorAngle = rotaryStartAngle + anchorProp * spanAngle;

        if (focused)
        {
            g.setColour(colours::accent.withAlpha(0.75f));
            g.drawEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.3f);
        }

        if (knobStyle == 2)
        {
            // ---- HERO BIG KNOB (INTENSITY stadium capsule, image-3 + image-2 inspired) ----
            const float ringW = juce::jlimit(4.2f, 6.2f, radius * 0.115f);
            const float collarR = radius - 8.5f;
            const float tickR = radius - 2.2f;

            // Subtle outer micro-scale dots
            constexpr int kTicks = 33;
            for (int i = 0; i < kTicks; ++i)
            {
                const float u = static_cast<float>(i) / static_cast<float>(kTicks - 1);
                const float ta = rotaryStartAngle + u * spanAngle;
                const bool lit = enabled && (u <= displayPos + 0.008f) && (displayPos > 0.005f);
                const float px = centre.x + std::sin(ta) * tickR;
                const float py = centre.y - std::cos(ta) * tickR;
                g.setColour(lit ? colours::accentText.withAlpha(0.85f) : colours::border.withAlpha(0.42f));
                const float dr = (i % 4 == 0) ? 1.45f : 0.95f;
                g.fillEllipse(px - dr, py - dr, dr * 2.0f, dr * 2.0f);
            }

            // Deep cast well shadow
            g.setColour(juce::Colours::black.withAlpha(0.78f));
            g.fillEllipse(centre.x - collarR - 2.0f, centre.y - collarR + 1.5f,
                          (collarR + 2.0f) * 2.0f, (collarR + 2.0f) * 2.0f);

            // Recessed background collar track
            juce::Path bgArc;
            bgArc.addCentredArc(centre.x, centre.y, collarR, collarR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour(colours::well.brighter(0.08f));
            g.strokePath(bgArc, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // Glowing thick cyan collar arc
            if (displayPos > 0.006f)
            {
                juce::Path valArc;
                valArc.addCentredArc(centre.x, centre.y, collarR, collarR, 0.0f, rotaryStartAngle, angle, true);
                if (enabled)
                    drawSoftGlowArc(g, valArc, ringW, colours::accent, 0.95f + 0.55f * hoverAmt);

                juce::ColourGradient arcGrad(colours::accentDeep, centre.x - collarR, centre.y + collarR,
                                             colours::accentText, centre.x + collarR, centre.y - collarR, false);
                if (enabled) g.setGradientFill(arcGrad);
                else         g.setColour(colours::textDim);
                g.strokePath(valArc, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // Optional preset-reference pip on collar
            if (enabled && props.contains(kPresetNormProp))
            {
                const float pNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kPresetNormProp])));
                if (std::abs(pNorm - displayPos) > 0.015f)
                {
                    const float pAng = rotaryStartAngle + pNorm * spanAngle;
                    const float px = centre.x + std::sin(pAng) * collarR;
                    const float py = centre.y - std::cos(pAng) * collarR;
                    g.setColour(colours::textPrimary.withAlpha(0.88f));
                    g.fillEllipse(px - 2.3f, py - 2.3f, 4.6f, 4.6f);
                }
            }

            // Sculpted brushed anodized aluminum Big Knob cap
            const float capR = collarR - ringW * 0.92f;
            const juce::Rectangle<float> capRect(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

            // Outer chamfered bezel
            juce::ColourGradient capGrad(juce::Colour(0xff273046).brighter(hoverAmt * 0.08f),
                                         centre.x - capR * 0.65f, centre.y - capR * 0.65f,
                                         juce::Colour(0xff0b0e16),
                                         centre.x + capR * 0.72f, centre.y + capR * 0.75f,
                                         false);
            g.setGradientFill(capGrad);
            g.fillEllipse(capRect);

            // Subtle conical radial reflection sheen (two opposite soft metallic wedges)
            {
                juce::Graphics::ScopedSaveState ss(g);
                juce::Path clip;
                clip.addEllipse(capRect.reduced(1.5f));
                g.reduceClipRegion(clip);

                const float coneAng = angle * 0.35f - 0.55f;
                for (int w = 0; w < 2; ++w)
                {
                    const float baseA = coneAng + static_cast<float>(w) * std::numbers::pi_v<float>;
                    juce::Path wedge;
                    wedge.startNewSubPath(centre);
                    wedge.addCentredArc(centre.x, centre.y, capR * 1.15f, capR * 1.15f,
                                        0.0f, baseA - 0.42f, baseA + 0.42f, false);
                    wedge.closeSubPath();
                    g.setColour(juce::Colours::white.withAlpha(0.048f + 0.025f * hoverAmt));
                    g.fillPath(wedge);
                }

                // Concentric micro-lathe rings
                g.setColour(juce::Colours::white.withAlpha(0.022f));
                for (float rStep = capR * 0.25f; rStep < capR * 0.92f; rStep += 5.5f)
                    g.drawEllipse(centre.x - rStep, centre.y - rStep, rStep * 2.0f, rStep * 2.0f, 0.7f);
            }

            // Luminous cyan reflected rim highlight on top edge of cap
            juce::ColourGradient rimGrad(colours::accentText.withAlpha(enabled ? (0.48f + 0.28f * hoverAmt) : 0.12f),
                                         centre.x - capR * 0.4f, capRect.getY(),
                                         colours::border.withAlpha(0.35f),
                                         centre.x + capR * 0.4f, capRect.getBottom(),
                                         false);
            g.setGradientFill(rimGrad);
            g.drawEllipse(capRect.reduced(0.75f), 1.45f);

            // Glowing pinpoint LED indicator dot + crisp notch on bevel
            const float indR = capR * 0.72f;
            const float ix = centre.x + std::sin(angle) * indR;
            const float iy = centre.y - std::cos(angle) * indR;
            if (enabled)
            {
                g.setColour(colours::accent.withAlpha(0.32f + 0.25f * hoverAmt));
                g.fillEllipse(ix - 5.5f, iy - 5.5f, 11.0f, 11.0f);
                g.setColour(colours::accentText);
                g.fillEllipse(ix - 2.6f, iy - 2.6f, 5.2f, 5.2f);
                g.setColour(colours::textPrimary);
                g.fillEllipse(ix - 1.2f, iy - 1.2f, 2.4f, 2.4f);
            }
            else
            {
                g.setColour(colours::textDim);
                g.fillEllipse(ix - 2.2f, iy - 2.2f, 4.4f, 4.4f);
            }
            return;
        }

        // ---- SCULPTED 2x3 MACRO KNOBS (dotted LED ring - image-2.png inspired!) ----
        const float ledR = radius - 3.0f;
        const float capR = radius * 0.67f;

        // Ambient soft drop shadow beneath knob body so it floats above faceplate
        for (int s = 3; s >= 1; --s)
        {
            const float spread = static_cast<float>(s) * 2.1f;
            const float offY = static_cast<float>(s) * 1.45f;
            g.setColour(juce::Colours::black.withAlpha(0.18f));
            g.fillEllipse(centre.x - capR - spread * 0.4f,
                          centre.y - capR + offY - spread * 0.2f,
                          (capR + spread * 0.4f) * 2.0f,
                          (capR + spread * 0.4f) * 2.0f);
        }

        // 27-dot luminous radial LED collar around knob
        constexpr int kDots = 27;
        const float loProp = juce::jmin(anchorProp, displayPos);
        const float hiProp = juce::jmax(anchorProp, displayPos);
        const bool hasSpan = std::abs(displayPos - anchorProp) > 0.008f;

        for (int i = 0; i < kDots; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kDots - 1);
            const float da = rotaryStartAngle + u * spanAngle;
            const float px = centre.x + std::sin(da) * ledR;
            const float py = centre.y - std::cos(da) * ledR;
            const bool isLit = enabled && hasSpan && (u >= loProp - 0.015f) && (u <= hiProp + 0.015f);

            if (isLit)
            {
                const float gRad = 3.4f + hoverAmt * 1.2f;
                g.setColour(colours::accent.withAlpha(0.18f + hoverAmt * 0.14f));
                g.fillEllipse(px - gRad, py - gRad, gRad * 2.0f, gRad * 2.0f);
                g.setColour(colours::accent.interpolatedWith(colours::accentText, u * 0.5f + hoverAmt * 0.35f));
                g.fillEllipse(px - 1.45f, py - 1.45f, 2.9f, 2.9f);
            }
            else
            {
                g.setColour(colours::border.withAlpha(0.55f));
                g.fillEllipse(px - 1.05f, py - 1.05f, 2.1f, 2.1f);
            }
        }

        // Subtle inner split arc ring right around the cap groove (echoing image-2 right knobs)
        const float grooveR = capR + 2.8f;
        if (enabled && hasSpan)
        {
            juce::Path innerArc;
            innerArc.addCentredArc(centre.x, centre.y, grooveR, grooveR, 0.0f,
                                   juce::jmin(anchorAngle, angle),
                                   juce::jmax(anchorAngle, angle), true);
            g.setColour(colours::accent.withAlpha(0.24f + 0.22f * hoverAmt));
            g.strokePath(innerArc, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Optional preset reference marker dot just outside the cap groove
        if (enabled && props.contains(kPresetNormProp))
        {
            const float pNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kPresetNormProp])));
            if (std::abs(pNorm - displayPos) > 0.018f)
            {
                const float pAng = rotaryStartAngle + pNorm * spanAngle;
                const float px = centre.x + std::sin(pAng) * ledR;
                const float py = centre.y - std::cos(pAng) * ledR;
                g.setColour(colours::curveAlt.withAlpha(0.92f));
                g.fillEllipse(px - 2.0f, py - 2.0f, 4.0f, 4.0f);
            }
        }

        // Matte sculpted 3D knob body with diagonal cyan rim light
        const juce::Rectangle<float> capRect(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);
        if (enabled)
        {
            juce::ColourGradient bodyGrad(juce::Colour(0xff2c3650).brighter(hoverAmt * 0.10f),
                                          centre.x - capR * 0.55f, centre.y - capR * 0.72f,
                                          juce::Colour(0xff111623),
                                          centre.x + capR * 0.55f, centre.y + capR * 0.78f,
                                          false);
            g.setGradientFill(bodyGrad);
        }
        else
        {
            g.setColour(colours::surface);
        }
        g.fillEllipse(capRect);

        // Luminous top-left bevel catchlight
        juce::ColourGradient bevelGrad(
            enabled ? colours::accentText.withAlpha(hasSpan ? (0.58f + 0.28f * hoverAmt) : (0.22f + 0.22f * hoverAmt))
                    : colours::border.withAlpha(0.35f),
            centre.x - capR * 0.35f, capRect.getY(),
            juce::Colour(0xff0b0e17).withAlpha(0.85f),
            centre.x + capR * 0.35f, capRect.getBottom(),
            false);
        g.setGradientFill(bevelGrad);
        g.drawEllipse(capRect.reduced(0.65f), 1.35f);

        // Subtle inner soft glow tinted toward active pointer side
        if (enabled && hasSpan)
        {
            const float gx = centre.x + std::sin(angle) * (capR * 0.55f);
            const float gy = centre.y - std::cos(angle) * (capR * 0.55f);
            juce::ColourGradient innerGlow(colours::accent.withAlpha(0.14f + 0.12f * hoverAmt),
                                           gx, gy,
                                           colours::accent.withAlpha(0.0f),
                                           centre.x, centre.y, true);
            g.setGradientFill(innerGlow);
            g.fillEllipse(capRect.reduced(1.5f));
        }

        // Glowing cyan pinpoint indicator LED on cap bevel (signature look of image-2.png!)
        const float indR = capR * 0.68f;
        const float ix = centre.x + std::sin(angle) * indR;
        const float iy = centre.y - std::cos(angle) * indR;
        if (enabled)
        {
            g.setColour(colours::accent.withAlpha(0.30f + 0.25f * hoverAmt));
            g.fillEllipse(ix - 4.4f, iy - 4.4f, 8.8f, 8.8f);
            g.setColour(colours::accentText);
            g.fillEllipse(ix - 2.0f, iy - 2.0f, 4.0f, 4.0f);
            g.setColour(colours::textPrimary);
            g.fillEllipse(ix - 0.95f, iy - 0.95f, 1.9f, 1.9f);
        }
        else
        {
            g.setColour(colours::textDim);
            g.fillEllipse(ix - 1.8f, iy - 1.8f, 3.6f, 3.6f);
        }
    }

    void drawLinearSlider(juce::Graphics& g,
                          int x,
                          int y,
                          int width,
                          int height,
                          float sliderPos,
                          float minSliderPos,
                          float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override
    {
        // Clean recessed glass pill readout for header BPM control (never paints a thumb over text!)
        if (style == juce::Slider::LinearBar)
        {
            const auto area = juce::Rectangle<float>(
                static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(width), static_cast<float>(height)).reduced(0.75f);
            const bool enabled = slider.isEnabled();
            const bool hovered = enabled && slider.isMouseOverOrDragging();

            g.setColour(enabled ? (hovered ? colours::surfaceAlt : colours::well.brighter(0.05f))
                                : colours::well.withAlpha(0.85f));
            g.fillRoundedRectangle(area, 5.5f);

            const double span = slider.getMaximum() - slider.getMinimum();
            const float prop = (span > 0.0)
                ? juce::jlimit(0.0f, 1.0f, static_cast<float>((slider.getValue() - slider.getMinimum()) / span))
                : 0.0f;
            const auto meter = juce::Rectangle<float>(area.getX() + 4.0f, area.getBottom() - 3.0f,
                                                      (area.getWidth() - 8.0f) * prop, 2.0f);
            g.setColour(enabled ? colours::accent.withAlpha(hovered ? 0.90f : 0.50f)
                                : colours::ok.withAlpha(0.45f));
            g.fillRoundedRectangle(meter, 1.0f);

            g.setColour(hovered ? colours::accent.withAlpha(0.65f) : colours::border);
            g.drawRoundedRectangle(area, 5.5f, 1.0f);

            if (slider.hasKeyboardFocus(true))
            {
                g.setColour(colours::accent.withAlpha(0.88f));
                g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
            }
            return;
        }

        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        // Sleek recessed slot fader with glowing cyan LED line (image-2 + image-3 inspired)
        const bool enabled = slider.isEnabled();
        const bool hovered = enabled && slider.isMouseOverOrDragging();
        const float trackH = 5.0f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const juce::Rectangle<float> track(static_cast<float>(x) + 1.0f, cy - trackH * 0.5f,
                                           juce::jmax(4.0f, static_cast<float>(width) - 2.0f), trackH);

        g.setColour(colours::well);
        g.fillRoundedRectangle(track, trackH * 0.5f);
        g.setColour(hovered ? colours::borderLight : colours::border.withAlpha(0.85f));
        g.drawRoundedRectangle(track, trackH * 0.5f, 0.85f);

        const float clampedPos = juce::jlimit(track.getX(), track.getRight(), sliderPos);
        const bool bipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
        const float anchorX = bipolar
            ? track.getX() + track.getWidth()
                * static_cast<float>((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
            : track.getX();

        const float fx = juce::jmin(anchorX, clampedPos);
        const float fw = std::abs(clampedPos - anchorX);
        if (fw > 0.5f)
        {
            const juce::Rectangle<float> fillR(fx, track.getY() + 0.5f, fw, trackH - 1.0f);
            if (enabled)
            {
                g.setColour(colours::accent.withAlpha(hovered ? 0.28f : 0.16f));
                g.fillRoundedRectangle(fillR.expanded(1.2f, 2.4f), trackH);
            }
            g.setColour(enabled ? (hovered ? colours::accentText : colours::accent) : colours::textDim);
            g.fillRoundedRectangle(fillR, (trackH - 1.0f) * 0.5f);
        }

        // Machined dark hardware fader cap with bright cyan center stripe
        const float capW = 7.5f;
        const float capH = 13.5f;
        const juce::Rectangle<float> cap(clampedPos - capW * 0.5f, cy - capH * 0.5f, capW, capH);
        if (hovered || slider.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.32f));
            g.fillRoundedRectangle(cap.expanded(2.0f), 3.6f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(cap.translated(0.0f, 1.2f), 2.5f);
        g.setColour(enabled ? colours::surfaceHover.brighter(0.14f) : colours::surface);
        g.fillRoundedRectangle(cap, 2.5f);
        g.setColour(enabled ? (hovered ? colours::accentText : colours::borderLight) : colours::border);
        g.drawRoundedRectangle(cap, 2.5f, 0.85f);
        g.setColour(enabled ? colours::accentText : colours::textDim);
        g.fillRect(clampedPos - 0.65f, cap.getY() + 2.5f, 1.3f, capH - 5.0f);
    }
};

} // namespace riseit::ui
