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
inline constexpr const char* kDragAnimProp   = "riseit_drag_anim";
inline constexpr const char* kRippleAnimProp = "riseit_ripple_anim";
inline constexpr const char* kKnobStyleProp  = "riseit_knob_style"; // 0 = dotted LED, 2 = hero big knob

// Frame-rate-independent smooth exponential damping step.
inline float dampTowards(float current, float target, float speed, float dtSec) noexcept
{
    const float clampedDt = std::clamp(dtSec, 0.001f, 0.08f);
    const float alpha = 1.0f - std::exp(-speed * clampedDt);
    const float next = current + (target - current) * alpha;
    return (std::abs(target - next) < 0.0006f) ? target : next;
}

inline juce::Font makeFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions(sizePt, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font makeTrackedLabelFont(float sizePt, bool bold = true)
{
    return makeFont(sizePt, bold).withExtraKerningFactor(0.125f);
}

// ==============================================================================
// Multi-layer GPU/CPU-friendly soft LED glow & glass helpers (zero blur allocs)
// ==============================================================================

inline void drawSoftGlowRect(juce::Graphics& g,
                             juce::Rectangle<float> rect,
                             float cornerRadius,
                             juce::Colour colour,
                             float intensity = 1.0f,
                             float maxSpread = 9.0f)
{
    if (intensity <= 0.004f)
        return;
    constexpr int kPasses = 4;
    for (int i = kPasses; i >= 1; --i)
    {
        const float u = static_cast<float>(i) / static_cast<float>(kPasses);
        const float spread = maxSpread * u;
        const float alpha = intensity * 0.115f * (1.0f - u * 0.72f);
        g.setColour(colour.withAlpha(std::clamp(alpha, 0.0f, 0.42f)));
        g.fillRoundedRectangle(rect.expanded(spread), cornerRadius + spread * 0.65f);
    }
}

inline void drawSoftGlowArc(juce::Graphics& g,
                            const juce::Path& arc,
                            float baseWidth,
                            juce::Colour colour,
                            float intensity = 1.0f)
{
    if (intensity <= 0.004f)
        return;
    g.setColour(colour.withAlpha(std::clamp(0.07f * intensity, 0.0f, 0.30f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.16f * intensity, 0.0f, 0.48f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 5.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colour.withAlpha(std::clamp(0.30f * intensity, 0.0f, 0.68f)));
    g.strokePath(arc, juce::PathStrokeType(baseWidth + 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Delicate fading specular catchlight along the top edge of anodized glass surfaces.
inline void drawSpecularTopEdge(juce::Graphics& g,
                                juce::Rectangle<float> rect,
                                float insetX,
                                float alpha = 0.085f,
                                juce::Colour tint = juce::Colours::white)
{
    const float x0 = rect.getX() + insetX;
    const float x1 = rect.getRight() - insetX;
    if (x1 - x0 <= 6.0f)
        return;
    juce::ColourGradient edge(juce::Colours::transparentWhite, x0, rect.getY(),
                              juce::Colours::transparentWhite, x1, rect.getY(), false);
    edge.addColour(0.5, tint.withAlpha(std::clamp(alpha, 0.0f, 0.55f)));
    g.setGradientFill(edge);
    g.fillRect(x0, rect.getY() + 0.8f, x1 - x0, 1.0f);
}

// Diagonal sweeping light sheen clipped neatly inside a rounded button rect.
// phase01 in [0..1] sweeps the specular ribbon smoothly left-to-right.
inline void drawDiagonalSheen(juce::Graphics& g,
                              juce::Rectangle<float> rect,
                              float cornerRadius,
                              float phase01,
                              float alpha = 0.28f)
{
    if (phase01 <= 0.0f || phase01 >= 1.0f || rect.getWidth() < 20.0f)
        return;
    juce::Graphics::ScopedSaveState ss(g);
    juce::Path clip;
    clip.addRoundedRectangle(rect, cornerRadius);
    g.reduceClipRegion(clip);

    const float bandW = juce::jlimit(26.0f, 64.0f, rect.getWidth() * 0.30f);
    const float skew = rect.getHeight() * 0.55f;
    const float cx = rect.getX() - bandW - skew + phase01 * (rect.getWidth() + (bandW + skew) * 2.0f);

    juce::Path ribbon;
    ribbon.startNewSubPath(cx - bandW * 0.5f, rect.getBottom() + 2.0f);
    ribbon.lineTo(cx + bandW * 0.5f, rect.getBottom() + 2.0f);
    ribbon.lineTo(cx + bandW * 0.5f + skew, rect.getY() - 2.0f);
    ribbon.lineTo(cx - bandW * 0.5f + skew, rect.getY() - 2.0f);
    ribbon.closeSubPath();

    const float env = std::sin(phase01 * std::numbers::pi_v<float>);
    juce::ColourGradient grad(juce::Colours::transparentWhite, cx - bandW * 0.5f, rect.getCentreY(),
                              juce::Colours::transparentWhite, cx + bandW * 0.5f, rect.getCentreY(), false);
    grad.addColour(0.5, juce::Colours::white.withAlpha(alpha * env));
    g.setGradientFill(grad);
    g.fillPath(ribbon);
}

// Minimal frosted dark tag chip (used in footer/DNA metadata strip and preset browser).
inline float drawTagChip(juce::Graphics& g,
                         float x,
                         float cy,
                         const juce::String& text,
                         juce::Colour accentTint = colours::textLabel,
                         bool highlighted = false)
{
    const auto font = makeTrackedLabelFont(8.2f, true);
    const float textW = std::ceil(juce::TextLayout::getStringWidth(font, text));
    const float w = textW + 13.0f;
    const float h = 16.5f;
    const juce::Rectangle<float> r(x, cy - h * 0.5f, w, h);

    g.setColour(highlighted ? accentTint.withAlpha(0.15f) : colours::well.withAlpha(0.72f));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(highlighted ? accentTint.withAlpha(0.42f) : colours::border.withAlpha(0.48f));
    g.drawRoundedRectangle(r, 4.0f, 0.75f);

    g.setFont(font);
    g.setColour(highlighted ? accentTint : colours::textMuted);
    g.drawText(text, r, juce::Justification::centred, false);
    return w;
}

// Minimalist rounded keycap glyph badge (used in Settings shortcut guide).
inline float drawKeycapBadge(juce::Graphics& g,
                             float x,
                             float cy,
                             const juce::String& keyText,
                             const juce::String& descText)
{
    const auto kf = makeFont(9.2f, true);
    const float kw = std::max(18.0f, std::ceil(juce::TextLayout::getStringWidth(kf, keyText)) + 9.0f);
    const float kh = 16.5f;
    const juce::Rectangle<float> kr(x, cy - kh * 0.5f, kw, kh);

    g.setColour(colours::surfaceAlt);
    g.fillRoundedRectangle(kr, 3.8f);
    g.setColour(colours::borderLight.withAlpha(0.65f));
    g.drawRoundedRectangle(kr, 3.8f, 0.8f);
    g.setFont(kf);
    g.setColour(colours::accentText);
    g.drawText(keyText, kr, juce::Justification::centred, false);

    const auto df = makeFont(9.5f, false);
    const float dw = std::ceil(juce::TextLayout::getStringWidth(df, descText));
    g.setFont(df);
    g.setColour(colours::textMuted);
    g.drawText(descText, juce::Rectangle<float>(kr.getRight() + 4.5f, cy - kh * 0.5f, dw + 4.0f, kh),
               juce::Justification::centredLeft, false);
    return kw + 4.5f + dw + 12.0f;
}

// ==============================================================================
// Clean pure-vector 7-segment LED numeral renderer for hero INTENSITY capsule
// ==============================================================================
inline void drawSevenSegDigit(juce::Graphics& g,
                              juce::Rectangle<float> box,
                              int digit, // 0..9, or -1 for unlit ghost only
                              juce::Colour litColour,
                              juce::Colour ghostColour,
                              float glowStrength)
{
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
    const float t = juce::jlimit(1.9f, 3.6f, w * 0.18f);
    const float halfH = h * 0.5f;
    const float gap = t * 0.44f;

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
                g.setColour(litColour.withAlpha(0.11f * glowStrength));
                g.strokePath(segs[i], juce::PathStrokeType(t * 2.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(litColour.withAlpha(0.24f * glowStrength));
                g.strokePath(segs[i], juce::PathStrokeType(t * 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
                                  float glowStrength = 1.0f,
                                  bool showPercentGlyph = true)
{
    const int clamped = std::clamp(value0To100, 0, 100);
    const int dHundreds = (clamped >= 100) ? 1 : -1;
    const int dTens = (clamped >= 10) ? ((clamped / 10) % 10) : -1;
    const int dOnes = clamped % 10;

    const float digitH = juce::jmin(bounds.getHeight(), 34.0f);
    const float digitW = digitH * 0.52f;
    const float gap = digitW * 0.28f;
    const float pctW = showPercentGlyph ? 10.0f : 0.0f;
    const float totalW = digitW * 3.0f + gap * 2.0f + pctW;
    const float startX = bounds.getCentreX() - totalW * 0.5f;
    const float startY = bounds.getCentreY() - digitH * 0.5f;

    if (glowStrength > 0.02f)
    {
        juce::ColourGradient halo(litColour.withAlpha(0.16f * glowStrength),
                                  bounds.getCentreX(), bounds.getCentreY(),
                                  litColour.withAlpha(0.0f),
                                  bounds.getCentreX() + totalW * 0.78f, bounds.getCentreY(),
                                  true);
        g.setGradientFill(halo);
        g.fillEllipse(bounds.withSizeKeepingCentre(totalW * 1.55f, digitH * 1.85f));
    }

    const auto ghost = colours::border.withAlpha(0.22f);
    drawSevenSegDigit(g, { startX, startY, digitW, digitH }, dHundreds, litColour, ghost, glowStrength);
    drawSevenSegDigit(g, { startX + digitW + gap, startY, digitW, digitH }, dTens, litColour, ghost, glowStrength);
    drawSevenSegDigit(g, { startX + (digitW + gap) * 2.0f, startY, digitW, digitH }, dOnes, litColour, ghost, glowStrength);

    if (showPercentGlyph)
    {
        const float px = startX + digitW * 3.0f + gap * 2.0f + 2.5f;
        g.setColour(litColour.withAlpha(0.62f));
        g.setFont(makeFont(9.0f, true));
        g.drawText("%", juce::Rectangle<float>(px, startY + 1.0f, 10.0f, 12.0f),
                   juce::Justification::centredLeft, false);
    }
}

// ==============================================================================
// Pure-vector ASCII-safe UI icons (zero dependency on OS emoji glyphs, AD-11)
// ==============================================================================

inline void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto box = bounds.reduced(0.5f);
    drawSoftGlowRect(g, box, 6.5f, colours::accent, 0.42f, 5.5f);

    juce::ColourGradient grad(colours::accent.withAlpha(0.22f), box.getX(), box.getY(),
                              colours::accentDeep.withAlpha(0.22f), box.getRight(), box.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(box, 6.5f);
    drawSpecularTopEdge(g, box, 4.0f, 0.30f, colours::accentText);
    g.setColour(colours::accent.withAlpha(0.65f));
    g.drawRoundedRectangle(box, 6.5f, 0.9f);

    const auto inner = box.reduced(4.8f, 5.2f);
    juce::Path curve;
    curve.startNewSubPath(inner.getX(), inner.getBottom());
    curve.cubicTo(inner.getX() + inner.getWidth() * 0.56f, inner.getBottom(),
                  inner.getX() + inner.getWidth() * 0.78f, inner.getY() + inner.getHeight() * 0.34f,
                  inner.getRight(), inner.getY());
    drawSoftGlowArc(g, curve, 1.7f, colours::accent, 0.75f);
    g.setColour(colours::accentText);
    g.strokePath(curve, juce::PathStrokeType(1.85f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour(colours::textPrimary);
    g.fillEllipse(inner.getRight() - 2.0f, inner.getY() - 2.0f, 4.0f, 4.0f);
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
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawDragGripIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    g.setColour(colour);
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    constexpr float dx = 4.0f;
    constexpr float dy = 4.2f;
    constexpr float rad = 1.35f;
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
    p.startNewSubPath(r.getRight() - 4.8f, cy - 3.8f);
    p.lineTo(r.getRight() - 0.5f, cy);
    p.lineTo(r.getRight() - 4.8f, cy + 3.8f);

    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawChevronHorizontal(juce::Graphics& g, juce::Rectangle<float> bounds, bool pointingLeft, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hw = 2.3f;
    const float hh = 3.9f;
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
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawLockIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float bw = 8.6f;
    const float bh = 6.4f;
    const juce::Rectangle<float> body(c.x - bw * 0.5f, c.y - 0.7f, bw, bh);

    juce::Path shackle;
    shackle.addCentredArc(c.x, c.y - 0.9f, 2.8f, 3.2f, 0.0f,
                          -std::numbers::pi_v<float> * 0.5f,
                          std::numbers::pi_v<float> * 0.5f,
                          true);
    g.setColour(colour);
    g.strokePath(shackle, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawRoundedRectangle(body, 1.5f, 1.3f);
}

inline void drawChevronIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool pointingUp, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float hw = 3.5f;
    const float hh = 1.9f;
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
    g.strokePath(p, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Gentle animated breathing equalizer wave for empty WaveformView drop-zone.
inline void drawAnimatedUploadWaveIcon(juce::Graphics& g,
                                       juce::Rectangle<float> bounds,
                                       juce::Colour colour,
                                       float phaseRad = 0.0f,
                                       float liftAmount = 0.0f)
{
    const auto c = bounds.getCentre();
    constexpr float baseH[9] = { 0.22f, 0.42f, 0.68f, 0.90f, 1.0f, 0.84f, 0.58f, 0.36f, 0.20f };
    const float maxH = bounds.getHeight() * (0.76f + 0.14f * liftAmount);
    const float stepX = 5.2f;
    const float barW = 2.2f;
    for (int i = 0; i < 9; ++i)
    {
        const float wave = 0.82f + 0.18f * std::sin(phaseRad - static_cast<float>(i) * 0.62f);
        const float h = std::max(3.5f, maxH * baseH[i] * wave);
        const float x = c.x + static_cast<float>(i - 4) * stepX - barW * 0.5f;
        g.setColour(colour.withAlpha(0.18f + 0.14f * liftAmount));
        g.fillRoundedRectangle(x - 1.6f, c.y - h * 0.5f - 1.6f, barW + 3.2f, h + 3.2f, (barW + 3.2f) * 0.5f);
        g.setColour(colour.interpolatedWith(colours::textPrimary, (i == 4 ? 0.35f : 0.08f) + liftAmount * 0.25f));
        g.fillRoundedRectangle(x, c.y - h * 0.5f, barW, h, barW * 0.5f);
    }
}

inline void drawStarIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool filled, juce::Colour colour, float scale = 1.0f)
{
    const auto c = bounds.getCentre();
    const float rOuter = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.46f * scale;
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
        g.strokePath(star, juce::PathStrokeType(1.1f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

inline void drawSearchIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre().translated(-1.2f, -1.2f);
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.27f;
    g.setColour(colour);
    g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.35f);
    const float d = r * 0.72f;
    g.drawLine(c.x + d, c.y + d, c.x + d + 3.6f, c.y + d + 3.6f, 1.45f);
}

inline void drawGridDotsIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    g.setColour(colour);
    constexpr float sp = 4.6f;
    constexpr float sz = 2.4f;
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
    g.drawLine(r.getX(), r.getY(), r.getRight(), r.getBottom(), 1.5f);
    g.drawLine(r.getRight(), r.getY(), r.getX(), r.getBottom(), 1.5f);
}

inline void drawPlayStopIcon(juce::Graphics& g, juce::Rectangle<float> bounds, bool isPlaying, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    g.setColour(colour);
    if (isPlaying)
    {
        const float sz = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.44f;
        g.fillRoundedRectangle(c.x - sz * 0.5f, c.y - sz * 0.5f, sz, sz, 1.6f);
    }
    else
    {
        const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.33f;
        juce::Path tri;
        tri.addTriangle(c.x - r * 0.58f, c.y - r,
                        c.x - r * 0.58f, c.y + r,
                        c.x + r * 0.92f, c.y);
        g.fillPath(tri);
    }
}

// Clean rising-spark vector emblem for the Render action button.
inline void drawRenderSparkIcon(juce::Graphics& g, juce::Rectangle<float> bounds, juce::Colour colour)
{
    const auto c = bounds.getCentre();
    const float r = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.44f;
    const float ri = r * 0.30f;
    juce::Path spark;
    spark.startNewSubPath(c.x, c.y - r);
    spark.quadraticTo(c.x + ri * 0.4f, c.y - ri * 0.4f, c.x + r, c.y);
    spark.quadraticTo(c.x + ri * 0.4f, c.y + ri * 0.4f, c.x, c.y + r);
    spark.quadraticTo(c.x - ri * 0.4f, c.y + ri * 0.4f, c.x - r, c.y);
    spark.quadraticTo(c.x - ri * 0.4f, c.y - ri * 0.4f, c.x, c.y - r);
    spark.closeSubPath();
    g.setColour(colour);
    g.fillPath(spark);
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
// Ultra-Modern Minimal Luminous Hardware LookAndFeel (v3)
// ==============================================================================
class RiseItLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RiseItLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
        setColour(juce::TooltipWindow::backgroundColourId, colours::surfaceAlt);
        setColour(juce::TooltipWindow::textColourId, colours::textPrimary);
        setColour(juce::TooltipWindow::outlineColourId, colours::borderLight.withAlpha(0.75f));
        setColour(juce::PopupMenu::backgroundColourId, colours::surface);
        setColour(juce::PopupMenu::textColourId, colours::textPrimary);
        setColour(juce::PopupMenu::headerTextColourId, colours::textLabel);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.20f));
        setColour(juce::PopupMenu::highlightedTextColourId, colours::textPrimary);
        setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
        setColour(juce::TextButton::buttonOnColourId, colours::accent.withAlpha(0.24f));
        setColour(juce::TextButton::textColourOffId, colours::textPrimary);
        setColour(juce::TextButton::textColourOnId, colours::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, colours::well.brighter(0.06f));
        setColour(juce::ComboBox::outlineColourId, colours::border.withAlpha(0.75f));
        setColour(juce::ComboBox::textColourId, colours::textPrimary);
        setColour(juce::ComboBox::arrowColourId, colours::textMuted);
        setColour(juce::Label::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::backgroundColourId, colours::well);
        setColour(juce::TextEditor::outlineColourId, colours::border.withAlpha(0.75f));
        setColour(juce::TextEditor::focusedOutlineColourId, colours::accent.withAlpha(0.85f));
        setColour(juce::TextEditor::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::highlightColourId, colours::accent.withAlpha(0.30f));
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
        const float r = 6.5f;

        juce::Colour stroke = toggled ? colours::accent.withAlpha(0.75f) : colours::border.withAlpha(0.65f);
        if (const auto customOutline = button.findColour(juce::ComboBox::outlineColourId);
            customOutline != colours::border && customOutline != colours::border.withAlpha(0.75f))
        {
            stroke = customOutline;
        }
        else if (shouldDrawButtonAsHighlighted && enabled && !toggled)
        {
            stroke = colours::borderLight.withAlpha(0.85f);
        }

        if (enabled && toggled)
            drawSoftGlowRect(g, area, r, stroke, shouldDrawButtonAsHighlighted ? 0.58f : 0.34f, 4.5f);

        juce::Colour topCol = backgroundColour.brighter(0.05f);
        juce::Colour botCol = backgroundColour.darker(0.14f);
        if (!enabled)
        {
            topCol = colours::surface.withAlpha(0.50f);
            botCol = colours::well.withAlpha(0.65f);
            stroke = colours::border.withAlpha(0.32f);
        }
        else if (shouldDrawButtonAsDown)
        {
            topCol = backgroundColour.darker(0.10f);
            botCol = backgroundColour.brighter(0.04f);
        }
        else if (shouldDrawButtonAsHighlighted)
        {
            topCol = topCol.brighter(0.11f);
            botCol = botCol.brighter(0.06f);
        }

        juce::ColourGradient grad(topCol, area.getX(), area.getY(),
                                  botCol, area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, r);

        if (enabled && !shouldDrawButtonAsDown)
            drawSpecularTopEdge(g, area, 6.0f, toggled ? 0.22f : 0.08f);

        g.setColour(stroke);
        g.drawRoundedRectangle(area, r, toggled ? 1.05f : 0.85f);

        // Soft keyboard-only focus cue (mouse clicks don't grab focus via setMouseClickGrabsKeyboardFocus(false))
        if (button.hasKeyboardFocus(true))
            drawSoftGlowRect(g, area, r, colours::accent, 0.55f, 3.5f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeFont(juce::jlimit(10.0f, 12.2f, static_cast<float>(buttonHeight) * 0.40f), true);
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

        juce::Colour topCol = enabled ? colours::surfaceAlt.brighter(hovered ? 0.07f : 0.0f)
                                      : colours::surface.withAlpha(0.55f);
        juce::Colour botCol = enabled ? colours::well.brighter(0.05f) : colours::well;
        if (enabled && isButtonDown)
            topCol = topCol.darker(0.08f);

        juce::ColourGradient grad(topCol, area.getX(), area.getY(),
                                  botCol, area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, 5.5f);

        if (enabled)
            drawSpecularTopEdge(g, area, 5.0f, 0.06f);

        const auto stroke = !enabled
                                ? colours::border.withAlpha(0.35f)
                                : (box.isPopupActive() ? colours::accent.withAlpha(0.82f)
                                                       : (hovered ? colours::borderLight.withAlpha(0.8f) : colours::border.withAlpha(0.65f)));
        g.setColour(stroke);
        g.drawRoundedRectangle(area, 5.5f, box.isPopupActive() ? 1.15f : 0.85f);

        if (box.hasKeyboardFocus(true))
            drawSoftGlowRect(g, area, 5.5f, colours::accent, 0.50f, 3.0f);

        const juce::Rectangle<float> arrowArea(
            static_cast<float>(buttonX), static_cast<float>(buttonY),
            static_cast<float>(buttonW), static_cast<float>(buttonH));
        drawChevronIcon(g, arrowArea, box.isPopupActive(),
                        enabled ? colours::textMuted : colours::textDim);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        return makeFont(juce::jlimit(10.4f, 11.8f, static_cast<float>(box.getHeight()) * 0.44f), false);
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
        g.setFont(makeTrackedLabelFont(8.8f));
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
            g.setColour(colours::border.withAlpha(0.55f));
            g.fillRect(r);
            return;
        }

        auto r = area.reduced(4, 1);
        if (isHighlighted && isActive)
        {
            g.setColour(colours::accent.withAlpha(0.18f));
            g.fillRoundedRectangle(r.toFloat(), 5.0f);
            g.setColour(colours::accent);
            g.fillRoundedRectangle(static_cast<float>(r.getX()), static_cast<float>(r.getY() + 4),
                                   2.2f, static_cast<float>(r.getHeight() - 8), 1.1f);
        }

        auto inner = r.reduced(9, 0);
        if (isTicked)
        {
            g.setColour(colours::accentText);
            const float cy = static_cast<float>(inner.getCentreY());
            g.fillEllipse(static_cast<float>(inner.getX()), cy - 2.3f, 4.6f, 4.6f);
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
            g.setFont(makeFont(10.0f));
            g.setColour(colours::textLabel);
            g.drawText(shortcutKeyText, inner, juce::Justification::centredRight, true);
        }

        const juce::Colour tc = (textColourToUse != nullptr)
                                    ? *textColourToUse
                                    : (isActive ? colours::textPrimary : colours::textDim);
        g.setColour(tc);
        g.setFont(makeFont(11.4f, isTicked));
        g.drawFittedText(text, inner, juce::Justification::centredLeft, 1);
    }

    // Boutique sculpted 3D matte hardware rotary knobs (v3):
    // - ZERO harsh blue stroked focus ring when clicking/dragging!
    // - Soft elliptical floating floor shadow + concave anodized top dish
    // - Dynamic progressive 29-dot radial LED collar w/ leading spark LED
    // - Proportional ambient phosphor bloom while hovering/dragging
    // - Whisper-soft expanding ripple ring on reset / preset morph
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
        const float dragAmt = props.contains(kDragAnimProp)
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kDragAnimProp])))
            : (slider.isMouseButtonDown() ? 1.0f : 0.0f);
        const float rippleAmt = props.contains(kRippleAnimProp)
            ? juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kRippleAnimProp])))
            : 0.0f;
        const int knobStyle = props.contains(kKnobStyleProp) ? static_cast<int>(props[kKnobStyleProp]) : 0;

        const auto bounds = juce::Rectangle<float>(
            static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(width), static_cast<float>(height)).reduced(knobStyle == 2 ? 4.0f : 3.5f);
        const float diam = juce::jmin(bounds.getWidth(), bounds.getHeight());
        const float radius = diam * 0.5f;
        if (radius <= 6.0f)
            return;

        const auto centre = bounds.getCentre();
        const float spanAngle = rotaryEndAngle - rotaryStartAngle;
        const float angle = rotaryStartAngle + displayPos * spanAngle;
        const bool enabled = slider.isEnabled();
        const bool bipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
        const float anchorProp = bipolar
            ? static_cast<float>((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
            : 0.0f;
        const float anchorAngle = rotaryStartAngle + anchorProp * spanAngle;

        // Soft ambient keyboard-only glow (never a harsh stroked blue circle!)
        const float kbdBoost = (enabled && slider.hasKeyboardFocus(true)) ? 0.35f : 0.0f;
        const float energy = std::clamp(hoverAmt * 0.55f + dragAmt * 0.70f + kbdBoost, 0.0f, 1.35f);

        // Whisper-soft expanding ripple ring on reset / preset morph
        if (enabled && rippleAmt > 0.01f && rippleAmt < 0.99f)
        {
            const float ripR = radius * (0.62f + 0.36f * rippleAmt);
            const float ripAlpha = (1.0f - rippleAmt) * (1.0f - rippleAmt) * 0.24f;
            g.setColour(colours::accentText.withAlpha(ripAlpha));
            g.drawEllipse(centre.x - ripR, centre.y - ripR, ripR * 2.0f, ripR * 2.0f, 1.4f * (1.0f - rippleAmt * 0.6f));
        }

        if (knobStyle == 2)
        {
            // ---- HERO BIG KNOB (INTENSITY stadium capsule) ----
            const float ringW = juce::jlimit(4.4f, 6.2f, radius * 0.115f);
            const float collarR = radius - 8.5f;
            const float tickR = radius - 1.8f;

            // Subtle ambient radial cyan wash scaled by live value & drag state
            if (enabled && (displayPos > 0.01f || energy > 0.02f))
            {
                const float washA = 0.05f + displayPos * 0.085f + dragAmt * 0.07f;
                juce::ColourGradient wash(colours::accent.withAlpha(washA), centre.x, centre.y,
                                          juce::Colours::transparentBlack, centre.x + radius, centre.y, true);
                g.setGradientFill(wash);
                g.fillEllipse(centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
            }

            // Fine outer 33-dot radial micro-scale
            constexpr int kTicks = 33;
            for (int i = 0; i < kTicks; ++i)
            {
                const float u = static_cast<float>(i) / static_cast<float>(kTicks - 1);
                const float ta = rotaryStartAngle + u * spanAngle;
                const bool lit = enabled && (u <= displayPos + 0.008f) && (displayPos > 0.005f);
                const float px = centre.x + std::sin(ta) * tickR;
                const float py = centre.y - std::cos(ta) * tickR;
                if (lit)
                {
                    const float tipProx = std::max(0.0f, 1.0f - std::abs(u - displayPos) * 14.0f);
                    g.setColour(colours::accent.interpolatedWith(colours::textPrimary, tipProx * 0.7f + 0.25f)
                                    .withAlpha(0.55f + 0.40f * u + 0.15f * dragAmt));
                }
                else
                {
                    g.setColour(colours::border.withAlpha(0.32f));
                }
                const float dr = (i % 8 == 0) ? 1.4f : 0.85f;
                g.fillEllipse(px - dr, py - dr, dr * 2.0f, dr * 2.0f);
            }

            // Deep recessed well shadow
            g.setColour(juce::Colours::black.withAlpha(0.82f));
            g.fillEllipse(centre.x - collarR - 2.2f, centre.y - collarR + 1.8f,
                          (collarR + 2.2f) * 2.0f, (collarR + 2.2f) * 2.0f);

            // Recessed collar track
            juce::Path bgArc;
            bgArc.addCentredArc(centre.x, centre.y, collarR, collarR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
            g.setColour(juce::Colour(0xff0b0f19));
            g.strokePath(bgArc, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            // Glowing luminous cyan LED collar arc
            if (displayPos > 0.006f)
            {
                juce::Path valArc;
                valArc.addCentredArc(centre.x, centre.y, collarR, collarR, 0.0f, rotaryStartAngle, angle, true);
                if (enabled)
                    drawSoftGlowArc(g, valArc, ringW, colours::accent, 0.85f + 0.65f * energy);

                juce::ColourGradient arcGrad(colours::accentDeep, centre.x - collarR, centre.y + collarR,
                                             colours::accentText.interpolatedWith(colours::textPrimary, 0.22f * dragAmt),
                                             centre.x + collarR, centre.y - collarR, false);
                if (enabled) g.setGradientFill(arcGrad);
                else         g.setColour(colours::textDim);
                g.strokePath(valArc, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // Optional coral preset-reference pip on collar when modified
            if (enabled && props.contains(kPresetNormProp))
            {
                const float pNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kPresetNormProp])));
                if (std::abs(pNorm - displayPos) > 0.015f)
                {
                    const float pAng = rotaryStartAngle + pNorm * spanAngle;
                    const float px = centre.x + std::sin(pAng) * collarR;
                    const float py = centre.y - std::cos(pAng) * collarR;
                    g.setColour(colours::curveAlt.withAlpha(0.92f));
                    g.fillEllipse(px - 2.2f, py - 2.2f, 4.4f, 4.4f);
                }
            }

            // Sculpted brushed anodized aluminum Big Knob cap (subtle 0.8% tactile press squeeze on drag)
            const float capR = (collarR - ringW * 0.90f) * (1.0f - dragAmt * 0.012f);
            const juce::Rectangle<float> capRect(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

            juce::ColourGradient capGrad(juce::Colour(0xff29334b).brighter(energy * 0.07f),
                                         centre.x - capR * 0.62f, centre.y - capR * 0.68f,
                                         juce::Colour(0xff0b0e17),
                                         centre.x + capR * 0.68f, centre.y + capR * 0.76f,
                                         false);
            g.setGradientFill(capGrad);
            g.fillEllipse(capRect);

            // Rotating conical brushed metallic sheen & micro-lathe rings
            {
                juce::Graphics::ScopedSaveState ss(g);
                juce::Path clip;
                clip.addEllipse(capRect.reduced(1.5f));
                g.reduceClipRegion(clip);

                const float coneAng = angle * 0.45f - 0.55f;
                for (int w = 0; w < 2; ++w)
                {
                    const float baseA = coneAng + static_cast<float>(w) * std::numbers::pi_v<float>;
                    juce::Path wedge;
                    wedge.startNewSubPath(centre);
                    wedge.addCentredArc(centre.x, centre.y, capR * 1.18f, capR * 1.18f,
                                        0.0f, baseA - 0.44f, baseA + 0.44f, false);
                    wedge.closeSubPath();
                    g.setColour(juce::Colours::white.withAlpha(0.048f + 0.025f * energy));
                    g.fillPath(wedge);
                }

                // Soft concave inner dish shading
                const auto dish = capRect.reduced(capR * 0.16f);
                juce::ColourGradient dishGrad(juce::Colour(0xff0e1320).withAlpha(0.42f), dish.getX(), dish.getY(),
                                              juce::Colour(0xff2c3752).withAlpha(0.28f), dish.getX(), dish.getBottom(), false);
                g.setGradientFill(dishGrad);
                g.fillEllipse(dish);

                // Ultra-fine concentric lathe grooves
                g.setColour(juce::Colours::white.withAlpha(0.018f));
                for (float rStep = capR * 0.24f; rStep < capR * 0.90f; rStep += 5.0f)
                    g.drawEllipse(centre.x - rStep, centre.y - rStep, rStep * 2.0f, rStep * 2.0f, 0.65f);
            }

            // Crisp luminous rim bevel catchlight
            juce::ColourGradient rimGrad(colours::accentText.withAlpha(enabled ? (0.44f + 0.34f * energy) : 0.10f),
                                         centre.x - capR * 0.35f, capRect.getY(),
                                         colours::border.withAlpha(0.28f),
                                         centre.x + capR * 0.35f, capRect.getBottom(),
                                         false);
            g.setGradientFill(rimGrad);
            g.drawEllipse(capRect.reduced(0.65f), 1.3f);

            // Machined pointer dash + glowing pinpoint LED indicator dot
            const float indR0 = capR * 0.52f;
            const float indR1 = capR * 0.80f;
            const float sx0 = centre.x + std::sin(angle) * indR0;
            const float sy0 = centre.y - std::cos(angle) * indR0;
            const float sx1 = centre.x + std::sin(angle) * indR1;
            const float sy1 = centre.y - std::cos(angle) * indR1;
            if (enabled)
            {
                g.setColour(colours::accent.withAlpha(0.26f + 0.28f * energy));
                g.drawLine(sx0, sy0, sx1, sy1, 5.2f);
                g.setColour(colours::accentText.interpolatedWith(colours::textPrimary, 0.35f + 0.35f * dragAmt));
                juce::Path notch;
                notch.startNewSubPath(sx0, sy0);
                notch.lineTo(sx1, sy1);
                g.strokePath(notch, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
            {
                g.setColour(colours::textDim);
                g.drawLine(sx0, sy0, sx1, sy1, 1.9f);
            }
            return;
        }

        // ---- BOUTIQUE SCULPTED 2x3 MACRO KNOBS (v3 - zero focus stroke circle!) ----
        const float ledR = radius - 2.2f;
        const float capR = radius * (0.64f - dragAmt * 0.012f);
        const float loProp = juce::jmin(anchorProp, displayPos);
        const float hiProp = juce::jmax(anchorProp, displayPos);
        const bool hasSpan = std::abs(displayPos - anchorProp) > 0.008f;

        // Soft diffused ambient halo behind knob when hovering or actively dragging
        if (enabled && energy > 0.01f)
        {
            const float haloR = capR + 13.0f + dragAmt * 5.0f;
            juce::ColourGradient halo(colours::accent.withAlpha(0.11f * energy + 0.07f * dragAmt),
                                      centre.x, centre.y,
                                      juce::Colours::transparentBlack,
                                      centre.x + haloR, centre.y, true);
            g.setGradientFill(halo);
            g.fillEllipse(centre.x - haloR, centre.y - haloR, haloR * 2.0f, haloR * 2.0f);
        }

        // Smooth multi-layer elliptical floating shadow beneath anodized cap
        for (int s = 4; s >= 1; --s)
        {
            const float spread = static_cast<float>(s) * 1.9f;
            const float offY = static_cast<float>(s) * 1.55f;
            g.setColour(juce::Colours::black.withAlpha(0.145f));
            g.fillEllipse(centre.x - capR - spread * 0.35f,
                          centre.y - capR + offY - spread * 0.15f,
                          (capR + spread * 0.35f) * 2.0f,
                          (capR + spread * 0.35f) * 2.0f);
        }

        // 29-dot progressive luminous radial LED ring with leading cyan-white spark dot
        constexpr int kDots = 29;
        for (int i = 0; i < kDots; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kDots - 1);
            const float da = rotaryStartAngle + u * spanAngle;
            const float px = centre.x + std::sin(da) * ledR;
            const float py = centre.y - std::cos(da) * ledR;
            const bool isLit = enabled && hasSpan && (u >= loProp - 0.014f) && (u <= hiProp + 0.014f);

            if (isLit)
            {
                const float distToTip = std::abs(u - displayPos);
                const float tipSpark = std::max(0.0f, 1.0f - distToTip * 16.0f);
                const float gRad = 3.1f + energy * 1.1f + tipSpark * 1.9f;
                g.setColour(colours::accent.withAlpha(0.15f + energy * 0.11f + tipSpark * 0.22f));
                g.fillEllipse(px - gRad, py - gRad, gRad * 2.0f, gRad * 2.0f);

                const auto dotCol = colours::accent
                                        .interpolatedWith(colours::accentText, 0.35f + 0.35f * energy)
                                        .interpolatedWith(colours::textPrimary, tipSpark * (0.65f + 0.25f * dragAmt));
                g.setColour(dotCol);
                const float dRad = 1.28f + tipSpark * 0.52f;
                g.fillEllipse(px - dRad, py - dRad, dRad * 2.0f, dRad * 2.0f);
            }
            else
            {
                g.setColour(colours::border.withAlpha(0.38f));
                g.fillEllipse(px - 0.9f, py - 0.9f, 1.8f, 1.8f);
            }
        }

        // Subtle recessed inner arc groove right around the cap collar
        const float grooveR = capR + 3.0f;
        if (enabled && hasSpan)
        {
            juce::Path innerArc;
            innerArc.addCentredArc(centre.x, centre.y, grooveR, grooveR, 0.0f,
                                   juce::jmin(anchorAngle, angle),
                                   juce::jmax(anchorAngle, angle), true);
            g.setColour(colours::accent.withAlpha(0.22f + 0.28f * energy));
            g.strokePath(innerArc, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Coral preset-reference dot on LED track when value diverges from factory preset
        if (enabled && props.contains(kPresetNormProp))
        {
            const float pNorm = juce::jlimit(0.0f, 1.0f, static_cast<float>(static_cast<double>(props[kPresetNormProp])));
            if (std::abs(pNorm - displayPos) > 0.018f)
            {
                const float pAng = rotaryStartAngle + pNorm * spanAngle;
                const float px = centre.x + std::sin(pAng) * ledR;
                const float py = centre.y - std::cos(pAng) * ledR;
                g.setColour(colours::curveAlt.withAlpha(0.30f));
                g.fillEllipse(px - 3.6f, py - 3.6f, 7.2f, 7.2f);
                g.setColour(colours::curveAlt.withAlpha(0.95f));
                g.fillEllipse(px - 1.85f, py - 1.85f, 3.7f, 3.7f);
            }
        }

        // Sculpted matte anodized 3D knob body
        const juce::Rectangle<float> capRect(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);
        if (enabled)
        {
            juce::ColourGradient bodyGrad(juce::Colour(0xff2c3650).brighter(energy * 0.08f),
                                          centre.x - capR * 0.50f, centre.y - capR * 0.72f,
                                          juce::Colour(0xff101522),
                                          centre.x + capR * 0.50f, centre.y + capR * 0.78f,
                                          false);
            g.setGradientFill(bodyGrad);
        }
        else
        {
            g.setColour(colours::surface);
        }
        g.fillEllipse(capRect);

        // Concave machined inner top dish (gives unmistakable tactile depth!)
        if (enabled)
        {
            const auto dish = capRect.reduced(capR * 0.21f);
            juce::ColourGradient dishGrad(juce::Colour(0xff0d111d).withAlpha(0.45f), dish.getX(), dish.getY(),
                                          juce::Colour(0xff303c58).withAlpha(0.32f), dish.getX(), dish.getBottom(), false);
            g.setGradientFill(dishGrad);
            g.fillEllipse(dish);
        }

        // Luminous reflected cyan catchlight along upper bevel rim
        juce::ColourGradient bevelGrad(
            enabled ? colours::accentText.withAlpha(hasSpan ? (0.48f + 0.34f * energy) : (0.18f + 0.28f * energy))
                    : colours::border.withAlpha(0.28f),
            centre.x - capR * 0.32f, capRect.getY(),
            juce::Colour(0xff080b12).withAlpha(0.90f),
            centre.x + capR * 0.32f, capRect.getBottom(),
            false);
        g.setGradientFill(bevelGrad);
        g.drawEllipse(capRect.reduced(0.6f), 1.2f);

        // Subtle directional internal light bounce behind the glowing LED pip
        if (enabled && (hasSpan || energy > 0.05f))
        {
            const float gx = centre.x + std::sin(angle) * (capR * 0.56f);
            const float gy = centre.y - std::cos(angle) * (capR * 0.56f);
            juce::ColourGradient innerGlow(colours::accent.withAlpha(0.11f + 0.14f * energy),
                                           gx, gy,
                                           colours::accent.withAlpha(0.0f),
                                           centre.x, centre.y, true);
            g.setGradientFill(innerGlow);
            g.fillEllipse(capRect.reduced(1.2f));
        }

        // Crisp glowing cyan pinpoint LED indicator dot on bevel
        const float indR = capR * 0.68f;
        const float ix = centre.x + std::sin(angle) * indR;
        const float iy = centre.y - std::cos(angle) * indR;
        if (enabled)
        {
            const float glowR = 4.2f + energy * 1.8f;
            g.setColour(colours::accent.withAlpha(0.26f + 0.28f * energy));
            g.fillEllipse(ix - glowR, iy - glowR, glowR * 2.0f, glowR * 2.0f);
            g.setColour(colours::accentText);
            g.fillEllipse(ix - 1.95f, iy - 1.95f, 3.9f, 3.9f);
            g.setColour(colours::textPrimary);
            g.fillEllipse(ix - 0.95f, iy - 0.95f, 1.9f, 1.9f);
        }
        else
        {
            g.setColour(colours::textDim);
            g.fillEllipse(ix - 1.6f, iy - 1.6f, 3.2f, 3.2f);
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
        if (style == juce::Slider::LinearBar)
        {
            const auto area = juce::Rectangle<float>(
                static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(width), static_cast<float>(height)).reduced(0.75f);
            const bool enabled = slider.isEnabled();
            const bool hovered = enabled && slider.isMouseOverOrDragging();

            g.setColour(enabled ? (hovered ? colours::surfaceAlt : colours::well.brighter(0.06f))
                                : colours::well.withAlpha(0.82f));
            g.fillRoundedRectangle(area, 6.0f);

            const double span = slider.getMaximum() - slider.getMinimum();
            const float prop = (span > 0.0)
                ? juce::jlimit(0.0f, 1.0f, static_cast<float>((slider.getValue() - slider.getMinimum()) / span))
                : 0.0f;
            const auto meter = juce::Rectangle<float>(area.getX() + 6.0f, area.getBottom() - 2.6f,
                                                      (area.getWidth() - 12.0f) * prop, 1.6f);
            g.setColour(enabled ? colours::accent.withAlpha(hovered ? 0.92f : 0.48f)
                                : colours::ok.withAlpha(0.42f));
            g.fillRoundedRectangle(meter, 0.8f);

            g.setColour(hovered ? colours::accent.withAlpha(0.55f) : colours::border.withAlpha(0.65f));
            g.drawRoundedRectangle(area, 6.0f, 0.85f);
            return;
        }

        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        // Ultra-sleek minimal recessed fader slot with glowing cyan fill & rounded pill cap
        const bool enabled = slider.isEnabled();
        const bool hovered = enabled && slider.isMouseOverOrDragging();
        const bool dragging = enabled && slider.isMouseButtonDown();
        const float trackH = 4.2f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const juce::Rectangle<float> track(static_cast<float>(x) + 2.0f, cy - trackH * 0.5f,
                                           juce::jmax(4.0f, static_cast<float>(width) - 4.0f), trackH);

        g.setColour(colours::well);
        g.fillRoundedRectangle(track, trackH * 0.5f);
        g.setColour(hovered ? colours::borderLight.withAlpha(0.7f) : colours::border.withAlpha(0.55f));
        g.drawRoundedRectangle(track, trackH * 0.5f, 0.7f);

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
            const juce::Rectangle<float> fillR(fx, track.getY() + 0.4f, fw, trackH - 0.8f);
            if (enabled)
            {
                g.setColour(colours::accent.withAlpha(dragging ? 0.34f : (hovered ? 0.24f : 0.14f)));
                g.fillRoundedRectangle(fillR.expanded(1.0f, 2.2f), trackH);
            }
            g.setColour(enabled ? (dragging ? colours::textPrimary : (hovered ? colours::accentText : colours::accent))
                                : colours::textDim);
            g.fillRoundedRectangle(fillR, (trackH - 0.8f) * 0.5f);
        }

        // Minimalist luminous circular thumb bead (feels cleaner & more modern than boxy sliders)
        const float thumbR = dragging ? 5.2f : (hovered ? 4.8f : 4.1f);
        if (hovered || dragging)
        {
            g.setColour(colours::accent.withAlpha(dragging ? 0.38f : 0.22f));
            g.fillEllipse(clampedPos - thumbR - 2.6f, cy - thumbR - 2.6f, (thumbR + 2.6f) * 2.0f, (thumbR + 2.6f) * 2.0f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(clampedPos - thumbR, cy - thumbR + 1.0f, thumbR * 2.0f, thumbR * 2.0f);
        g.setColour(enabled ? colours::surfaceHover.brighter(0.22f) : colours::surface);
        g.fillEllipse(clampedPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
        g.setColour(enabled ? (hovered ? colours::accentText : colours::borderLight) : colours::border);
        g.drawEllipse(clampedPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f, 0.9f);
        if (enabled)
        {
            g.setColour(dragging ? colours::textPrimary : colours::accentText);
            g.fillEllipse(clampedPos - 1.4f, cy - 1.4f, 2.8f, 2.8f);
        }
    }
};

} // namespace riseit::ui
