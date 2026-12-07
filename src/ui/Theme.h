#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <numbers>

namespace riseit::ui
{

// Dark minimal charcoal/graphite palette (04-ux-spec.md, WCAG AA text contrast).
namespace colours
{
inline const juce::Colour bg           { 0xff14161b };
inline const juce::Colour surface      { 0xff1c1f26 };
inline const juce::Colour surfaceAlt   { 0xff232730 };
inline const juce::Colour surfaceHover { 0xff2b303c };
inline const juce::Colour border       { 0xff323745 };
inline const juce::Colour borderLight  { 0xff454c5e };
inline const juce::Colour accent       { 0xff38bdf8 }; // Clean cyan primary accent
inline const juce::Colour accentSoft   { 0x2638bdf8 };
inline const juce::Colour ok           { 0xff22c55e };
inline const juce::Colour warn         { 0xfff59e0b }; // Stale / OneDrive hint
inline const juce::Colour danger       { 0xffef4444 }; // Error / Cancel
inline const juce::Colour textPrimary  { 0xfff1f5f9 };
inline const juce::Colour textMuted    { 0xff94a3b8 };
inline const juce::Colour textDim      { 0xff64748b };
inline const juce::Colour waveDim      { 0xff3b4254 };
inline const juce::Colour waveActive   { 0xff7dd3fc };
} // namespace colours

inline juce::Font makeFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions(sizePt, bold ? juce::Font::bold : juce::Font::plain));
}

// Pure-vector ASCII-safe UI icons (never rely on system emoji glyphs).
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
    constexpr float dy = 4.2f;
    constexpr float rad = 1.4f;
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

// Custom minimal dark LookAndFeel for buttons, rotary macro knobs, and Intensity bar.
class RiseItLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RiseItLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
        setColour(juce::TooltipWindow::backgroundColourId, colours::surfaceAlt);
        setColour(juce::TooltipWindow::textColourId, colours::textPrimary);
        setColour(juce::TooltipWindow::outlineColourId, colours::borderLight);
        setColour(juce::PopupMenu::backgroundColourId, colours::surfaceAlt);
        setColour(juce::PopupMenu::textColourId, colours::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.28f));
        setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
        setColour(juce::TextButton::buttonOnColourId, colours::accent.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, colours::textPrimary);
        setColour(juce::TextButton::textColourOnId, colours::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, colours::surfaceAlt);
        setColour(juce::ComboBox::outlineColourId, colours::border);
        setColour(juce::ComboBox::textColourId, colours::textPrimary);
        setColour(juce::ComboBox::arrowColourId, colours::textMuted);
        setColour(juce::Label::textColourId, colours::textPrimary);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        const auto area = button.getLocalBounds().toFloat().reduced(0.75f);
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        juce::Colour bg = backgroundColour;
        if (!enabled)
            bg = colours::surface.withAlpha(0.6f);
        else if (shouldDrawButtonAsDown)
            bg = bg.brighter(0.18f);
        else if (shouldDrawButtonAsHighlighted)
            bg = bg.brighter(0.09f);

        juce::Colour stroke = toggled ? colours::accent : colours::border;
        if (const auto customOutline = button.findColour(juce::ComboBox::outlineColourId);
            customOutline != colours::border)
        {
            stroke = customOutline;
        }
        if (!enabled)
            stroke = colours::border.withAlpha(0.45f);

        g.setColour(bg);
        g.fillRoundedRectangle(area, 6.0f);
        g.setColour(stroke);
        g.drawRoundedRectangle(area, 6.0f, toggled ? 1.4f : 1.0f);

        if (button.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.7f));
            g.drawRoundedRectangle(area.expanded(0.5f), 6.5f, 1.0f);
        }
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeFont(juce::jlimit(10.5f, 13.0f, static_cast<float>(buttonHeight) * 0.44f), true);
    }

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
        const auto bounds = juce::Rectangle<float>(
            static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(width), static_cast<float>(height)).reduced(4.0f);
        const float diam = juce::jmin(bounds.getWidth(), bounds.getHeight());
        const float radius = diam * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const float trackW = juce::jmax(3.0f, radius * 0.16f);
        const float arcR = radius - trackW * 0.5f;
        const bool enabled = slider.isEnabled();

        // Inner dial disc
        const float discR = arcR - trackW * 1.15f;
        g.setColour(enabled ? colours::surfaceAlt : colours::surface);
        g.fillEllipse(centre.x - discR, centre.y - discR, discR * 2.0f, discR * 2.0f);
        g.setColour(colours::border);
        g.drawEllipse(centre.x - discR, centre.y - discR, discR * 2.0f, discR * 2.0f, 1.0f);

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(colours::border);
        g.strokePath(bgArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Value arc (bipolar when minimum < 0 < maximum)
        const bool bipolar = (slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0);
        const float anchorProp = bipolar
            ? static_cast<float>((0.0 - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum()))
            : 0.0f;
        const float anchorAngle = rotaryStartAngle + anchorProp * (rotaryEndAngle - rotaryStartAngle);

        if (std::abs(angle - anchorAngle) > 0.01f)
        {
            juce::Path valArc;
            valArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f,
                                 juce::jmin(anchorAngle, angle),
                                 juce::jmax(anchorAngle, angle),
                                 true);
            g.setColour(enabled ? colours::accent : colours::textDim);
            g.strokePath(valArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Pointer tick
        juce::Path tick;
        const float tickLen = discR * 0.58f;
        tick.addRoundedRectangle(-1.3f, -discR + 2.5f, 2.6f, tickLen, 1.3f);
        g.setColour(enabled ? colours::textPrimary : colours::textDim);
        g.fillPath(tick, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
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
        if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        const bool enabled = slider.isEnabled();
        const float trackH = 8.0f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const juce::Rectangle<float> track(static_cast<float>(x), cy - trackH * 0.5f,
                                           static_cast<float>(width), trackH);

        g.setColour(colours::surfaceAlt);
        g.fillRoundedRectangle(track, trackH * 0.5f);
        g.setColour(colours::border);
        g.drawRoundedRectangle(track, trackH * 0.5f, 0.9f);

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
            g.setColour(enabled ? colours::accent : colours::textDim);
            g.fillRoundedRectangle(fx, track.getY(), fw, trackH, trackH * 0.5f);
        }

        const float thumbR = 6.5f;
        g.setColour(enabled ? colours::textPrimary : colours::textMuted);
        g.fillEllipse(clampedPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
    }
};

} // namespace riseit::ui
