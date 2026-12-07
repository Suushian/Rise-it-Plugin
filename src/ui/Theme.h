#pragma once

#include "common/PaletteTokens.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <functional>
#include <numbers>
#include <optional>

namespace riseit::ui
{

// Dark minimal charcoal/graphite palette (04-ux-spec.md).
// Backed by pure-C++20 PaletteTokens.h (unit-tested for WCAG 2.1 AA >= 4.5:1).
namespace colours
{
inline const juce::Colour bg           { palette::kBg };
inline const juce::Colour surface      { palette::kSurface };
inline const juce::Colour surfaceAlt   { palette::kSurfaceAlt };
inline const juce::Colour surfaceHover { palette::kSurfaceHover };
inline const juce::Colour border       { palette::kBorder };
inline const juce::Colour borderLight  { palette::kBorderLight };
inline const juce::Colour accent       { palette::kAccent };
inline const juce::Colour accentText   { palette::kAccentText };
inline const juce::Colour accentSoft   { palette::kAccentSoft };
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

inline juce::Font makeFont(float sizePt, bool bold = false)
{
    return juce::Font(juce::FontOptions(sizePt, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font makeTrackedLabelFont(float sizePt)
{
    return makeFont(sizePt, true).withExtraKerningFactor(0.06f);
}

// ==============================================================================
// Pure-vector ASCII-safe UI icons (zero dependency on OS emoji glyphs, AD-11)
// ==============================================================================

inline void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto box = bounds.reduced(0.5f);
    g.setColour(colours::accent.withAlpha(0.14f));
    g.fillRoundedRectangle(box, 5.5f);
    g.setColour(colours::accent.withAlpha(0.65f));
    g.drawRoundedRectangle(box, 5.5f, 1.0f);

    const auto inner = box.reduced(4.5f, 4.8f);
    juce::Path curve;
    curve.startNewSubPath(inner.getX(), inner.getBottom());
    curve.cubicTo(inner.getX() + inner.getWidth() * 0.52f, inner.getBottom(),
                  inner.getX() + inner.getWidth() * 0.78f, inner.getY() + inner.getHeight() * 0.42f,
                  inner.getRight(), inner.getY());
    g.setColour(colours::accent);
    g.strokePath(curve, juce::PathStrokeType(1.85f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Peak dot at bar line
    g.setColour(colours::textPrimary);
    g.fillEllipse(inner.getRight() - 1.8f, inner.getY() - 1.8f, 3.6f, 3.6f);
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
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    constexpr float heights[5] = { 0.34f, 0.68f, 1.0f, 0.62f, 0.38f };
    const float maxH = bounds.getHeight() * 0.62f;
    const float stepX = 5.4f;
    const float barW = 2.4f;
    g.setColour(colour);
    for (int i = 0; i < 5; ++i)
    {
        const float x = c.x + static_cast<float>(i - 2) * stepX - barW * 0.5f;
        const float h = maxH * heights[i];
        g.fillRoundedRectangle(x, c.y - h * 0.5f, barW, h, barW * 0.5f);
    }
}

// ==============================================================================
// Non-modal right-click context menu helper for sliders (04-ux-spec.md)
// Provides Reset to Default, Reset to Preset (when available), and Copy Value.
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
// Custom minimal dark LookAndFeel (buttons, combos, menus, rotary & linear bars)
// ==============================================================================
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
        setColour(juce::PopupMenu::headerTextColourId, colours::textLabel);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.24f));
        setColour(juce::PopupMenu::highlightedTextColourId, colours::textPrimary);
        setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
        setColour(juce::TextButton::buttonOnColourId, colours::accent.withAlpha(0.26f));
        setColour(juce::TextButton::textColourOffId, colours::textPrimary);
        setColour(juce::TextButton::textColourOnId, colours::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, colours::surfaceAlt);
        setColour(juce::ComboBox::outlineColourId, colours::border);
        setColour(juce::ComboBox::textColourId, colours::textPrimary);
        setColour(juce::ComboBox::arrowColourId, colours::textMuted);
        setColour(juce::Label::textColourId, colours::textPrimary);
        setColour(juce::TextEditor::backgroundColourId, colours::bg);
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
        const auto area = button.getLocalBounds().toFloat().reduced(0.75f);
        const bool enabled = button.isEnabled();
        const bool toggled = button.getToggleState();

        juce::Colour bg = backgroundColour;
        if (!enabled)
            bg = colours::surface.withAlpha(0.72f);
        else if (shouldDrawButtonAsDown)
            bg = bg.brighter(0.16f);
        else if (shouldDrawButtonAsHighlighted)
            bg = bg.brighter(0.08f);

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
        if (!enabled)
            stroke = colours::border.withAlpha(0.50f);

        g.setColour(bg);
        g.fillRoundedRectangle(area, 5.5f);

        // Subtle top specular hairline on enabled controls
        if (enabled && !shouldDrawButtonAsDown && area.getWidth() > 16.0f)
        {
            g.setColour(juce::Colours::white.withAlpha(toggled ? 0.08f : 0.04f));
            g.drawHorizontalLine(static_cast<int>(std::round(area.getY() + 1.0f)),
                                 area.getX() + 4.0f, area.getRight() - 4.0f);
        }

        g.setColour(stroke);
        g.drawRoundedRectangle(area, 5.5f, toggled ? 1.35f : 1.0f);

        if (button.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.85f));
            g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
        }
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeFont(juce::jlimit(10.4f, 12.8f, static_cast<float>(buttonHeight) * 0.43f), true);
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
            0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.75f);
        const bool enabled = box.isEnabled();
        const bool hovered = box.isMouseOver(true);

        juce::Colour bg = enabled ? colours::surfaceAlt : colours::surface.withAlpha(0.7f);
        if (enabled && isButtonDown)
            bg = bg.brighter(0.14f);
        else if (enabled && hovered)
            bg = colours::surfaceHover;

        g.setColour(bg);
        g.fillRoundedRectangle(area, 5.5f);

        if (enabled)
        {
            g.setColour(juce::Colours::white.withAlpha(0.04f));
            g.drawHorizontalLine(static_cast<int>(std::round(area.getY() + 1.0f)),
                                 area.getX() + 4.0f, area.getRight() - 4.0f);
        }

        const auto stroke = !enabled
                                ? colours::border.withAlpha(0.5f)
                                : (box.isPopupActive() ? colours::accent
                                                       : (hovered ? colours::borderLight : colours::border));
        g.setColour(stroke);
        g.drawRoundedRectangle(area, 5.5f, box.isPopupActive() ? 1.35f : 1.0f);

        if (box.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.85f));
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
        return makeFont(juce::jlimit(10.8f, 12.4f, static_cast<float>(box.getHeight()) * 0.44f), false);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(8, 1, juce::jmax(10, box.getWidth() - 26), box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }

    void drawPopupMenuSectionHeader(juce::Graphics& g,
                                    const juce::Rectangle<int>& area,
                                    const juce::String& sectionName) override
    {
        g.setFont(makeTrackedLabelFont(9.8f));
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
        }

        auto inner = r.reduced(8, 0);
        if (isTicked)
        {
            g.setColour(colours::accent);
            const float cy = static_cast<float>(inner.getCentreY());
            g.fillEllipse(static_cast<float>(inner.getX()), cy - 2.5f, 5.0f, 5.0f);
        }
        inner.removeFromLeft(11);

        if (icon != nullptr)
        {
            const auto iconArea = inner.removeFromLeft(inner.getHeight()).reduced(2).toFloat();
            icon->drawWithin(g, iconArea, juce::RectanglePlacement::centred, isActive ? 1.0f : 0.45f);
            inner.removeFromLeft(6);
        }

        if (hasSubMenu)
        {
            const auto arrow = inner.removeFromRight(12).toFloat();
            drawArrowRightIcon(g, arrow, colours::textMuted);
        }

        if (shortcutKeyText.isNotEmpty())
        {
            g.setFont(makeFont(10.5f));
            g.setColour(colours::textLabel);
            g.drawText(shortcutKeyText, inner, juce::Justification::centredRight, true);
        }

        const juce::Colour tc = (textColourToUse != nullptr)
                                    ? *textColourToUse
                                    : (isActive ? colours::textPrimary : colours::textDim);
        g.setColour(tc);
        g.setFont(makeFont(11.8f, isTicked));
        g.drawFittedText(text, inner, juce::Justification::centredLeft, 1);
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
            static_cast<float>(width), static_cast<float>(height)).reduced(3.5f);
        const float diam = juce::jmin(bounds.getWidth(), bounds.getHeight());
        const float radius = diam * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
        const float trackW = juce::jlimit(2.8f, 4.2f, radius * 0.145f);
        const float arcR = radius - trackW * 0.65f;
        const bool enabled = slider.isEnabled();
        const bool hovered = enabled && (slider.isMouseOverOrDragging());
        const bool focused = slider.hasKeyboardFocus(true);

        // Soft keyboard focus ring
        if (focused)
        {
            g.setColour(colours::accent.withAlpha(0.75f));
            g.drawEllipse(centre.x - radius - 1.5f, centre.y - radius - 1.5f,
                          (radius + 1.5f) * 2.0f, (radius + 1.5f) * 2.0f, 1.25f);
        }

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(colours::bg.brighter(0.14f));
        g.strokePath(bgArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Optional preset-reference tick mark on the outer track
        if (enabled && slider.getProperties().contains(kPresetNormProp))
        {
            const float pNorm = juce::jlimit(
                0.0f, 1.0f, static_cast<float>(static_cast<double>(slider.getProperties()[kPresetNormProp])));
            if (std::abs(pNorm - sliderPosProportional) > 0.015f)
            {
                const float pAng = rotaryStartAngle + pNorm * (rotaryEndAngle - rotaryStartAngle);
                const float dotR = arcR;
                const float px = centre.x + std::sin(pAng) * dotR;
                const float py = centre.y - std::cos(pAng) * dotR;
                g.setColour(colours::textMuted.withAlpha(0.75f));
                g.fillEllipse(px - 1.9f, py - 1.9f, 3.8f, 3.8f);
            }
        }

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
            if (hovered)
            {
                g.setColour(colours::accent.withAlpha(0.24f));
                g.strokePath(valArc, juce::PathStrokeType(trackW + 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour(enabled ? (hovered ? colours::accentText : colours::accent) : colours::textDim);
            g.strokePath(valArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Inner tactile dial disc with subtle vertical shading
        const float discR = arcR - trackW * 1.25f;
        const juce::Rectangle<float> discRect(centre.x - discR, centre.y - discR, discR * 2.0f, discR * 2.0f);
        if (enabled)
        {
            juce::ColourGradient grad(colours::surfaceHover.brighter(hovered ? 0.08f : 0.02f),
                                      centre.x, discRect.getY(),
                                      colours::surface.darker(0.14f),
                                      centre.x, discRect.getBottom(),
                                      false);
            g.setGradientFill(grad);
        }
        else
        {
            g.setColour(colours::surface);
        }
        g.fillEllipse(discRect);
        g.setColour(hovered ? colours::borderLight : colours::border);
        g.drawEllipse(discRect, 1.0f);

        // Pointer tick
        juce::Path tick;
        const float tickLen = discR * 0.56f;
        tick.addRoundedRectangle(-1.35f, -discR + 2.6f, 2.7f, tickLen, 1.35f);
        g.setColour(enabled ? (hovered ? colours::accentText : colours::textPrimary) : colours::textDim);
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
        // Clean numeric pill bar for BPM readout (no thumb painted over text!)
        if (style == juce::Slider::LinearBar)
        {
            const auto area = juce::Rectangle<float>(
                static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(width), static_cast<float>(height)).reduced(0.75f);
            const bool enabled = slider.isEnabled();
            const bool hovered = enabled && slider.isMouseOverOrDragging();

            g.setColour(enabled ? (hovered ? colours::surfaceHover : colours::surfaceAlt)
                                : colours::surface.withAlpha(0.72f));
            g.fillRoundedRectangle(area, 5.5f);

            // Subtle proportional fill bar along the bottom edge
            const double span = slider.getMaximum() - slider.getMinimum();
            const float prop = (span > 0.0)
                ? juce::jlimit(0.0f, 1.0f, static_cast<float>((slider.getValue() - slider.getMinimum()) / span))
                : 0.0f;
            const auto meter = juce::Rectangle<float>(area.getX() + 3.0f, area.getBottom() - 3.0f,
                                                      (area.getWidth() - 6.0f) * prop, 2.0f);
            g.setColour(enabled ? colours::accent.withAlpha(hovered ? 0.85f : 0.45f)
                                : colours::textDim.withAlpha(0.30f));
            g.fillRoundedRectangle(meter, 1.0f);

            g.setColour(hovered ? colours::borderLight : colours::border);
            g.drawRoundedRectangle(area, 5.5f, 1.0f);

            if (slider.hasKeyboardFocus(true))
            {
                g.setColour(colours::accent.withAlpha(0.85f));
                g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
            }
            return;
        }

        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
            return;
        }

        const bool enabled = slider.isEnabled();
        const bool hovered = enabled && slider.isMouseOverOrDragging();
        const bool compact = (height <= 22);
        const float trackH = compact ? 5.5f : 7.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const juce::Rectangle<float> track(static_cast<float>(x), cy - trackH * 0.5f,
                                           static_cast<float>(width), trackH);

        g.setColour(colours::bg.brighter(0.12f));
        g.fillRoundedRectangle(track, trackH * 0.5f);
        g.setColour(hovered ? colours::borderLight : colours::border);
        g.drawRoundedRectangle(track, trackH * 0.5f, 0.85f);

        // Optional preset-reference notch
        if (enabled && slider.getProperties().contains(kPresetNormProp))
        {
            const float pNorm = juce::jlimit(
                0.0f, 1.0f, static_cast<float>(static_cast<double>(slider.getProperties()[kPresetNormProp])));
            const float px = track.getX() + pNorm * track.getWidth();
            g.setColour(colours::textMuted.withAlpha(0.8f));
            g.fillRect(px - 0.8f, track.getY() - 2.5f, 1.6f, trackH + 5.0f);
        }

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
            g.setColour(enabled ? (hovered ? colours::accentText : colours::accent) : colours::textDim);
            g.fillRoundedRectangle(fx, track.getY(), fw, trackH, trackH * 0.5f);
        }

        const float thumbR = compact ? 5.2f : 6.6f;
        if (hovered || slider.hasKeyboardFocus(true))
        {
            g.setColour(colours::accent.withAlpha(0.28f));
            g.fillEllipse(clampedPos - thumbR - 2.5f, cy - thumbR - 2.5f,
                          (thumbR + 2.5f) * 2.0f, (thumbR + 2.5f) * 2.0f);
        }

        g.setColour(enabled ? colours::textPrimary : colours::textDim);
        g.fillEllipse(clampedPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
        g.setColour(colours::bg);
        g.fillEllipse(clampedPos - 1.6f, cy - 1.6f, 3.2f, 3.2f);
    }
};

} // namespace riseit::ui
