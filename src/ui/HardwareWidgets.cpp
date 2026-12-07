#include "ui/HardwareWidgets.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::ui
{

// ==============================================================================
// BacklitSegmentBar
// ==============================================================================
BacklitSegmentBar::BacklitSegmentBar(std::vector<juce::String> labels, juce::Colour activeColour)
    : labels_(std::move(labels)),
      activeColour_(activeColour)
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void BacklitSegmentBar::setSelectedIndex(int index, bool animate)
{
    if (labels_.empty())
        return;
    const int clamped = std::clamp(index, 0, static_cast<int>(labels_.size()) - 1);
    selectedIndex_ = clamped;
    if (!animate)
    {
        animIndex_ = static_cast<float>(clamped);
        animVelStretch_ = 0.0f;
    }
    repaint();
}

void BacklitSegmentBar::setActiveColour(juce::Colour c)
{
    if (activeColour_ == c)
        return;
    activeColour_ = c;
    repaint();
}

void BacklitSegmentBar::setSegmentLabel(int index, const juce::String& label)
{
    if (index >= 0 && index < static_cast<int>(labels_.size()))
    {
        auto& dst = labels_[static_cast<std::size_t>(index)];
        if (dst != label)
        {
            dst = label;
            repaint();
        }
    }
}

void BacklitSegmentBar::setBarEnabled(bool enabled)
{
    if (enabled_ == enabled)
        return;
    enabled_ = enabled;
    setMouseCursor(enabled_ ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

bool BacklitSegmentBar::tickAnimation(float dtSec)
{
    const float targetIdx = static_cast<float>(selectedIndex_);
    const float prevIdx = animIndex_;
    const float nextIdx = dampTowards(animIndex_, targetIdx, 21.0f, dtSec);

    // Subtle fluid width stretch proportional to sliding velocity (Dynamic-Island feel)
    const float speed = std::abs(nextIdx - prevIdx) / std::max(0.004f, dtSec);
    const float tgtStretch = std::clamp(speed * 0.022f, 0.0f, 0.22f);
    const float nextStretch = dampTowards(animVelStretch_, tgtStretch, 22.0f, dtSec);

    const float targetHover = (enabled_ && hoverIndex_ >= 0) ? 1.0f : 0.0f;
    const float nextHover = dampTowards(hoverGlow_, targetHover, 14.0f, dtSec);

    const bool spotVisible = (enabled_ && hoverIndex_ >= 0 && hoverIndex_ != selectedIndex_);
    const float tgtSpotIdx = (hoverIndex_ >= 0) ? static_cast<float>(hoverIndex_) : hoverSpotIdx_;
    const float nextSpotIdx = (hoverSpotAlpha_ < 0.02f && spotVisible)
                                  ? tgtSpotIdx
                                  : dampTowards(hoverSpotIdx_, tgtSpotIdx, 24.0f, dtSec);
    const float nextSpotA = dampTowards(hoverSpotAlpha_, spotVisible ? 1.0f : 0.0f, 16.0f, dtSec);

    const bool changed = (nextIdx != animIndex_) || (nextStretch != animVelStretch_)
                         || (nextHover != hoverGlow_)
                         || (nextSpotIdx != hoverSpotIdx_) || (nextSpotA != hoverSpotAlpha_);
    animIndex_ = nextIdx;
    animVelStretch_ = nextStretch;
    hoverGlow_ = nextHover;
    hoverSpotIdx_ = nextSpotIdx;
    hoverSpotAlpha_ = nextSpotA;
    if (changed)
        repaint();
    return changed;
}

int BacklitSegmentBar::indexAtX(float x) const noexcept
{
    if (labels_.empty() || getWidth() <= 4)
        return -1;
    const float innerW = static_cast<float>(getWidth() - 4);
    const float segW = innerW / static_cast<float>(labels_.size());
    const int idx = static_cast<int>(std::floor((x - 2.0f) / std::max(1.0f, segW)));
    return std::clamp(idx, 0, static_cast<int>(labels_.size()) - 1);
}

void BacklitSegmentBar::paint(juce::Graphics& g)
{
    if (labels_.empty() || getWidth() < 16 || getHeight() < 12)
        return;

    const auto trough = getLocalBounds().toFloat().reduced(3.0f, 3.0f);
    const int count = static_cast<int>(labels_.size());
    const float segW = (trough.getWidth() - 4.0f) / static_cast<float>(count);
    const float segH = trough.getHeight() - 4.0f;
    const float baseX = trough.getX() + 2.0f;
    const float baseY = trough.getY() + 2.0f;
    const float corner = 6.5f;

    // Subtle soft recess shadow
    g.setColour(juce::Colours::black.withAlpha(0.38f));
    g.fillRoundedRectangle(trough.translated(0.0f, 1.3f), corner);

    // Deep obsidian glass trough
    juce::ColourGradient wellGrad(juce::Colour(0xff070a11), trough.getX(), trough.getY(),
                                  juce::Colour(0xff101522), trough.getX(), trough.getBottom(), false);
    g.setGradientFill(wellGrad);
    g.fillRoundedRectangle(trough, corner);

    // Smooth cursor-tracking translucent hover spotlight
    if (enabled_ && hoverSpotAlpha_ > 0.01f)
    {
        const juce::Rectangle<float> sr(baseX + hoverSpotIdx_ * segW, baseY, segW, segH);
        g.setColour(colours::surfaceHover.withAlpha(0.45f * hoverSpotAlpha_));
        g.fillRoundedRectangle(sr.reduced(0.8f), 4.6f);
    }

    // Gliding frosted illuminated LED active block with subtle velocity stretch
    const float extraW = segW * animVelStretch_;
    const float rawLitX = baseX + animIndex_ * segW - extraW * 0.5f;
    const float clampedLitX = std::clamp(rawLitX, baseX, baseX + static_cast<float>(count) * segW - (segW + extraW));
    const float litW = std::min(segW + extraW, trough.getWidth() - 4.0f);
    const juce::Rectangle<float> litRect(clampedLitX, baseY, litW, segH);

    if (enabled_)
    {
        drawSoftGlowRect(g, litRect, 4.8f, activeColour_, 0.78f + 0.36f * hoverGlow_, 5.8f);

        juce::ColourGradient litGrad(activeColour_.interpolatedWith(juce::Colours::white, 0.26f),
                                     litRect.getX(), litRect.getY(),
                                     activeColour_.darker(0.16f),
                                     litRect.getX(), litRect.getBottom(), false);
        g.setGradientFill(litGrad);
        g.fillRoundedRectangle(litRect.reduced(0.25f), 4.8f);

        drawSpecularTopEdge(g, litRect, 4.5f, 0.52f);
    }
    else
    {
        g.setColour(colours::surfaceAlt);
        g.fillRoundedRectangle(litRect.reduced(0.25f), 4.8f);
    }

    // Minimalist hairline trough border (subtle bottom inner lip)
    g.setColour(colours::border.withAlpha(enabled_ ? 0.65f : 0.35f));
    g.drawRoundedRectangle(trough, corner, 0.85f);

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, trough, corner, colours::accent, 0.50f, 3.2f);

    // Segment labels (crisp AAA dark ink #05111d on lit frosted-cyan LED block)
    const float fontSize = juce::jlimit(9.8f, 11.4f, segH * 0.49f);
    for (int i = 0; i < count; ++i)
    {
        const juce::Rectangle<float> sr(baseX + static_cast<float>(i) * segW, baseY, segW, segH);
        const float dist = std::abs(animIndex_ - static_cast<float>(i));
        const float litBlend = enabled_ ? std::clamp(1.0f - dist * 1.45f, 0.0f, 1.0f) : 0.0f;
        const bool hovered = (enabled_ && i == hoverIndex_);

        const juce::Colour idleCol = !enabled_
                                         ? colours::textDim
                                         : (hovered ? colours::textPrimary : colours::textMuted);
        g.setColour(idleCol.interpolatedWith(colours::textOnAccent, litBlend));
        g.setFont(makeFont(fontSize, litBlend > 0.42f || i == selectedIndex_));
        g.drawText(labels_[static_cast<std::size_t>(i)], sr, juce::Justification::centred, true);
    }
}

void BacklitSegmentBar::mouseMove(const juce::MouseEvent& event)
{
    if (!enabled_)
        return;
    const int idx = indexAtX(event.position.x);
    if (idx != hoverIndex_)
    {
        hoverIndex_ = idx;
        repaint();
    }
}

void BacklitSegmentBar::mouseExit(const juce::MouseEvent&)
{
    if (hoverIndex_ != -1)
    {
        hoverIndex_ = -1;
        repaint();
    }
}

void BacklitSegmentBar::mouseDown(const juce::MouseEvent& event)
{
    if (!enabled_ || !event.mods.isLeftButtonDown())
        return;
    const int idx = indexAtX(event.position.x);
    if (idx >= 0 && idx != selectedIndex_)
    {
        selectedIndex_ = idx;
        repaint();
        if (onSelectionChanged)
            onSelectionChanged(selectedIndex_);
    }
}

bool BacklitSegmentBar::keyPressed(const juce::KeyPress& key)
{
    if (!enabled_ || labels_.empty())
        return false;
    const int count = static_cast<int>(labels_.size());
    int next = selectedIndex_;
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::downKey)
        next = std::max(0, selectedIndex_ - 1);
    else if (key == juce::KeyPress::rightKey || key == juce::KeyPress::upKey)
        next = std::min(count - 1, selectedIndex_ + 1);
    else
        return false;

    if (next != selectedIndex_)
    {
        selectedIndex_ = next;
        repaint();
        if (onSelectionChanged)
            onSelectionChanged(selectedIndex_);
    }
    return true;
}

// ==============================================================================
// AnimatedActionButton
// ==============================================================================
AnimatedActionButton::AnimatedActionButton(const juce::String& text)
    : juce::Button(text)
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void AnimatedActionButton::setVisualStyle(juce::Colour accentColour,
                                          bool heroFilled,
                                          bool showSheen,
                                          juce::Colour textColour)
{
    if (accentColour_ == accentColour && heroFilled_ == heroFilled
        && showSheen_ == showSheen && textColour_ == textColour)
        return;
    accentColour_ = accentColour;
    heroFilled_ = heroFilled;
    showSheen_ = showSheen;
    textColour_ = textColour;
    repaint();
}

void AnimatedActionButton::setIcon(IconDrawFn drawFn)
{
    iconFn_ = std::move(drawFn);
    repaint();
}

bool AnimatedActionButton::tickAnimation(float dtSec)
{
    const bool enabled = isEnabled();
    const float tgtHover = (enabled && isMouseOver()) ? 1.0f : 0.0f;
    const float tgtPress = (enabled && isDown()) ? 1.0f : 0.0f;

    const float nh = dampTowards(hoverAnim_, tgtHover, 14.0f, dtSec);
    const float np = dampTowards(pressAnim_, tgtPress, 28.0f, dtSec);

    bool dirty = (nh != hoverAnim_) || (np != pressAnim_);
    hoverAnim_ = nh;
    pressAnim_ = np;

    // Gentle periodic diagonal light sheen every 4.6 s (active ribbon lasts 0.72 s)
    if (enabled && showSheen_)
    {
        const float prev = sheenCycle_;
        sheenCycle_ = std::fmod(sheenCycle_ + dtSec, 4.6f);
        if (prev < 0.75f || sheenCycle_ < 0.75f)
            dirty = true;
    }
    else if (sheenCycle_ != 0.0f)
    {
        sheenCycle_ = 0.0f;
    }

    if (dirty)
        repaint();
    return dirty;
}

void AnimatedActionButton::paintButton(juce::Graphics& g, bool, bool)
{
    if (getWidth() < 12 || getHeight() < 12)
        return;

    const bool enabled = isEnabled();
    const float yPush = pressAnim_ * 1.1f;
    const auto area = getLocalBounds().toFloat().reduced(2.5f).translated(0.0f, yPush);
    const float rad = 7.5f;

    if (!enabled)
    {
        g.setColour(colours::well.brighter(0.04f));
        g.fillRoundedRectangle(area, rad);
        g.setColour(colours::border.withAlpha(0.38f));
        g.drawRoundedRectangle(area, rad, 0.85f);
    }
    else if (heroFilled_)
    {
        // Luminous tinted glass CTA button (soft outer halo + subtle inner glow)
        drawSoftGlowRect(g, area, rad, accentColour_, 0.55f + 0.50f * hoverAnim_ - 0.18f * pressAnim_, 6.0f);

        juce::ColourGradient grad(
            accentColour_.withAlpha(0.24f + 0.11f * hoverAnim_),
            area.getX(), area.getY(),
            accentColour_.withAlpha(0.11f + 0.06f * hoverAnim_),
            area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, rad);

        drawSpecularTopEdge(g, area, 8.0f, 0.34f + 0.14f * hoverAnim_, accentColour_.interpolatedWith(juce::Colours::white, 0.5f));
        if (showSheen_ && sheenCycle_ < 0.72f)
            drawDiagonalSheen(g, area, rad, sheenCycle_ / 0.72f, 0.22f);

        g.setColour(accentColour_.withAlpha(0.75f + 0.22f * hoverAnim_));
        g.drawRoundedRectangle(area, rad, 1.05f);
    }
    else
    {
        // Sleek minimal frosted obsidian secondary button
        if (hoverAnim_ > 0.01f)
            drawSoftGlowRect(g, area, rad, accentColour_, 0.22f * hoverAnim_, 4.2f);

        juce::ColourGradient grad(
            colours::surfaceAlt.brighter(0.04f + 0.10f * hoverAnim_),
            area.getX(), area.getY(),
            colours::surface.darker(0.12f),
            area.getX(), area.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(area, rad);

        drawSpecularTopEdge(g, area, 7.0f, 0.07f + 0.08f * hoverAnim_);
        g.setColour(colours::border.interpolatedWith(accentColour_, 0.22f + 0.45f * hoverAnim_).withAlpha(0.85f));
        g.drawRoundedRectangle(area, rad, 0.9f);
    }

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, area, rad, colours::accent, 0.52f, 3.5f);

    const auto ink = enabled ? textColour_.interpolatedWith(colours::textPrimary, hoverAnim_ * 0.25f)
                             : colours::textDim;
    const auto font = makeFont(juce::jlimit(10.5f, 12.2f, area.getHeight() * 0.34f), true);
    const auto txt = getButtonText();

    if (iconFn_)
    {
        const float textW = std::ceil(juce::TextLayout::getStringWidth(font, txt));
        const float iconSz = 13.5f;
        const float gap = txt.isNotEmpty() ? 6.5f : 0.0f;
        const float totalW = iconSz + gap + textW;
        const float sx = area.getCentreX() - totalW * 0.5f;

        iconFn_(g, { sx, area.getCentreY() - iconSz * 0.5f, iconSz, iconSz }, ink);
        if (txt.isNotEmpty())
        {
            g.setFont(font);
            g.setColour(ink);
            g.drawText(txt, juce::Rectangle<float>(sx + iconSz + gap, area.getY(), textW + 4.0f, area.getHeight()),
                       juce::Justification::centredLeft, false);
        }
    }
    else
    {
        g.setFont(font);
        g.setColour(ink);
        g.drawFittedText(txt, area.reduced(8.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1);
    }
}

// ==============================================================================
// IntensityCapsule
// ==============================================================================
IntensityCapsule::IntensityCapsule(PresetValueFn presetValueGetter)
    : contextMenu_(slider_,
                   "INTENSITY",
                   80.0,
                   [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
                   std::move(presetValueGetter))
{
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider_.setRange(0.0, 100.0, 1.0);
    slider_.setValue(80.0, juce::dontSendNotification);
    slider_.setDoubleClickReturnValue(true, 80.0);
    slider_.setVelocityBasedMode(false);
    slider_.setMouseDragSensitivity(165);
    slider_.setWantsKeyboardFocus(true);
    slider_.setMouseClickGrabsKeyboardFocus(false);
    slider_.getProperties().set(kKnobStyleProp, 2);
    slider_.getProperties().set(kAnimNormProp, 0.8);
    slider_.getProperties().set(kHoverAnimProp, 0.0);
    slider_.getProperties().set(kDragAnimProp, 0.0);
    slider_.getProperties().set(kRippleAnimProp, 0.0);
    slider_.setTooltip("Master Intensity: scales the sweep depth of all riser lanes simultaneously. "
                       "(Double-click or right-click to reset; Shift for fine adjust.)");
    slider_.onValueChange = [this]
    {
        const double pct = slider_.getValue();
        const float nextTarget = static_cast<float>(pct * 0.01);
        const bool wasBigJump = !slider_.isMouseButtonDown() && std::abs(nextTarget - targetNorm_) > 0.04f;
        targetNorm_ = nextTarget;
        if (slider_.isMouseButtonDown())
        {
            animNorm_ = targetNorm_;
            slider_.getProperties().set(kAnimNormProp, static_cast<double>(animNorm_));
        }
        else if (wasBigJump)
        {
            triggerResetRipple();
        }
        repaint();
        if (onValueChanged)
            onValueChanged(pct);
    };
    addAndMakeVisible(slider_);
}

void IntensityCapsule::triggerResetRipple()
{
    rippleAnim_ = 0.01f;
    rippleActive_ = true;
}

void IntensityCapsule::setValueSilently(double percent0To100, bool animate)
{
    const double clamped = std::clamp(percent0To100, 0.0, 100.0);
    slider_.setValue(clamped, juce::dontSendNotification);
    const float nextTarget = static_cast<float>(clamped * 0.01);
    if (animate && std::abs(nextTarget - targetNorm_) > 0.04f)
        triggerResetRipple();
    targetNorm_ = nextTarget;
    if (!animate)
    {
        animNorm_ = targetNorm_;
        slider_.getProperties().set(kAnimNormProp, static_cast<double>(animNorm_));
    }
    repaint();
}

void IntensityCapsule::setCapsuleEnabled(bool enabled)
{
    enabled_ = enabled;
    slider_.setEnabled(enabled);
    repaint();
}

void IntensityCapsule::setPresetReferenceValue(std::optional<double> percent0To100)
{
    if (!percent0To100.has_value())
        slider_.getProperties().remove(kPresetNormProp);
    else
        slider_.getProperties().set(kPresetNormProp, std::clamp(*percent0To100 * 0.01, 0.0, 1.0));
    slider_.repaint();
}

bool IntensityCapsule::tickAnimation(float dtSec)
{
    const float nextNorm = dampTowards(animNorm_, targetNorm_, 17.0f, dtSec);
    const float targetHover = (enabled_ && slider_.isMouseOverOrDragging()) ? 1.0f : 0.0f;
    const float targetDrag = (enabled_ && slider_.isMouseButtonDown()) ? 1.0f : 0.0f;
    const float nextHover = dampTowards(hoverAnim_, targetHover, 12.0f, dtSec);
    const float nextDrag = dampTowards(dragAnim_, targetDrag, 18.0f, dtSec);

    bool rippleChanged = false;
    if (rippleActive_)
    {
        rippleAnim_ += dtSec * 3.2f;
        if (rippleAnim_ >= 1.0f)
        {
            rippleAnim_ = 0.0f;
            rippleActive_ = false;
        }
        rippleChanged = true;
    }

    const bool changed = (nextNorm != animNorm_) || (nextHover != hoverAnim_)
                         || (nextDrag != dragAnim_) || rippleChanged;
    if (changed)
    {
        animNorm_ = nextNorm;
        hoverAnim_ = nextHover;
        dragAnim_ = nextDrag;
        slider_.getProperties().set(kAnimNormProp, static_cast<double>(animNorm_));
        slider_.getProperties().set(kHoverAnimProp, static_cast<double>(hoverAnim_));
        slider_.getProperties().set(kDragAnimProp, static_cast<double>(dragAnim_));
        slider_.getProperties().set(kRippleAnimProp, static_cast<double>(rippleAnim_));
        slider_.repaint();
        repaint();
    }
    return changed;
}

void IntensityCapsule::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom(20); // "INTENSITY" footer label
    const auto pill = r.reduced(10, 4);
    const int knobSize = juce::jmax(16, juce::jmin(pill.getWidth() - 8, static_cast<int>(pill.getHeight() * 0.62f)));
    const int knobY = pill.getBottom() - knobSize - 6;
    slider_.setBounds(pill.getCentreX() - knobSize / 2, knobY, knobSize, knobSize);
}

void IntensityCapsule::paint(juce::Graphics& g)
{
    if (getWidth() < 40 || getHeight() < 60)
        return;
    auto r = getLocalBounds();
    const auto footer = r.removeFromBottom(20);
    const auto pill = r.reduced(10, 4).toFloat();
    const float pillRad = pill.getWidth() * 0.5f;
    const float energy = std::clamp(hoverAnim_ * 0.55f + dragAnim_ * 0.70f, 0.0f, 1.2f);

    // Subtle soft cyan outer aura reacting smoothly to hover/drag & live intensity
    if (enabled_ && (energy > 0.01f || animNorm_ > 0.15f))
    {
        const float aura = 0.08f * animNorm_ + 0.34f * energy;
        drawSoftGlowRect(g, pill, pillRad, colours::accent, aura, 8.5f);
    }

    // Deep sculpted stadium-pill recess
    juce::ColourGradient pillGrad(juce::Colour(0xff06080f), pill.getX(), pill.getY(),
                                  juce::Colour(0xff0d121e), pill.getX(), pill.getBottom(), false);
    g.setGradientFill(pillGrad);
    g.fillRoundedRectangle(pill, pillRad);

    // Dynamic internal ambient phosphor backlight scaling with live INTENSITY value!
    if (enabled_)
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(pill.reduced(1.0f), pillRad - 1.0f);
        g.reduceClipRegion(clip);

        const float topGlowA = 0.03f + animNorm_ * 0.13f + dragAnim_ * 0.08f;
        juce::ColourGradient topWash(colours::accent.withAlpha(topGlowA),
                                     pill.getCentreX(), pill.getY() + 36.0f,
                                     juce::Colours::transparentBlack,
                                     pill.getCentreX(), pill.getY() + pill.getHeight() * 0.65f, true);
        g.setGradientFill(topWash);
        g.fillRect(pill);
    }

    // Minimalist hairline bevel rim around stadium pill
    juce::ColourGradient bevel(colours::borderLight.withAlpha(0.45f + 0.30f * energy),
                               pill.getX(), pill.getY(),
                               colours::accent.withAlpha(enabled_ ? (0.18f + animNorm_ * 0.22f + 0.28f * energy) : 0.08f),
                               pill.getX(), pill.getBottom(), false);
    g.setGradientFill(bevel);
    g.drawRoundedRectangle(pill, pillRad, 0.95f);

    // Clean 7-segment glowing cyan LED readout centered harmoniously inside the upper arch
    const float readoutTop = pill.getY() + 14.0f;
    const float availH = juce::jmax(22.0f, static_cast<float>(slider_.getY()) - readoutTop - 6.0f);
    const float ledH = juce::jlimit(22.0f, 34.0f, availH * 0.72f);
    const juce::Rectangle<float> ledArea(pill.getX() + 14.0f,
                                         readoutTop + (availH - ledH) * 0.5f,
                                         pill.getWidth() - 28.0f,
                                         ledH);

    const int displayVal = static_cast<int>(std::llround(animNorm_ * 100.0f));
    const auto ledCol = enabled_
                            ? colours::accentText.interpolatedWith(colours::textPrimary, dragAnim_ * 0.35f)
                            : colours::textDim;
    drawLedPercentReadout(g, ledArea, displayVal, ledCol,
                          enabled_ ? (0.55f + animNorm_ * 0.45f + 0.45f * energy) : 0.0f,
                          true);

    // Whisper-clean tracked label underneath stadium capsule
    g.setColour(enabled_ ? colours::textLabel.interpolatedWith(colours::accentText, 0.45f + 0.45f * energy)
                         : colours::textDim);
    g.setFont(makeTrackedLabelFont(9.4f, true));
    g.drawText("INTENSITY", footer, juce::Justification::centred, false);
}

// ==============================================================================
// MiniVuMeter
// ==============================================================================
MiniVuMeter::MiniVuMeter()
{
    setTooltip("Live stereo Preview VU meter and last rendered True-Peak readout (ceiling -1.0 dBTP).");
}

void MiniVuMeter::setLastTruePeak(std::optional<double> truePeakDbtp)
{
    lastTruePeakDbtp_ = truePeakDbtp;
    repaint();
}

void MiniVuMeter::setRenderMode(bool rendering, double progress0To1)
{
    if (rendering_ == rendering && std::abs(renderProg_ - progress0To1) < 0.004)
        return;
    rendering_ = rendering;
    renderProg_ = std::clamp(progress0To1, 0.0, 1.0);
    repaint();
}

bool MiniVuMeter::tickMeter(float livePeakL, float livePeakR, bool isPlaying, float dtSec)
{
    auto linToNorm = [](float lin) -> float
    {
        if (lin <= 1e-4f)
            return 0.0f;
        const float db = 20.0f * std::log10(std::max(1e-4f, lin));
        return std::clamp((db + 36.0f) / 36.0f, 0.0f, 1.0f);
    };

    const float tgtL = isPlaying ? linToNorm(livePeakL) : 0.0f;
    const float tgtR = isPlaying ? linToNorm(livePeakR) : 0.0f;

    const float spdL = (tgtL > meterL_) ? 34.0f : 8.0f;
    const float spdR = (tgtR > meterR_) ? 34.0f : 8.0f;
    const float nextL = dampTowards(meterL_, tgtL, spdL, dtSec);
    const float nextR = dampTowards(meterR_, tgtR, spdR, dtSec);

    float tgtNeedle = std::max(nextL, nextR);
    if (rendering_)
        tgtNeedle = static_cast<float>(renderProg_);
    else if (!isPlaying && lastTruePeakDbtp_.has_value())
        tgtNeedle = std::clamp((static_cast<float>(*lastTruePeakDbtp_) + 36.0f) / 36.0f, 0.0f, 1.0f);

    const float nextNeedle = dampTowards(needleNorm_, tgtNeedle, isPlaying ? 24.0f : 9.5f, dtSec);
    const float nextTrail = dampTowards(needleTrailNorm_, nextNeedle, 9.0f, dtSec);

    float nextHold = peakHoldNorm_;
    if (isPlaying && tgtNeedle >= nextHold)
    {
        nextHold = tgtNeedle;
        peakHoldTimer_ = 0.80f;
    }
    else if (peakHoldTimer_ > 0.0f)
    {
        peakHoldTimer_ = std::max(0.0f, peakHoldTimer_ - dtSec);
    }
    else
    {
        nextHold = dampTowards(nextHold, 0.0f, 4.5f, dtSec);
    }

    const bool changed = (nextL != meterL_) || (nextR != meterR_)
                         || (nextNeedle != needleNorm_) || (nextTrail != needleTrailNorm_)
                         || (nextHold != peakHoldNorm_) || (playing_ != isPlaying);
    meterL_ = nextL;
    meterR_ = nextR;
    needleNorm_ = nextNeedle;
    needleTrailNorm_ = nextTrail;
    peakHoldNorm_ = nextHold;
    playing_ = isPlaying;

    if (changed)
        repaint();
    return changed;
}

void MiniVuMeter::paint(juce::Graphics& g)
{
    if (getWidth() < 24 || getHeight() < 24)
        return;

    const auto outer = getLocalBounds().toFloat().reduced(1.0f);
    const float rad = 8.0f;

    // Recessed sapphire-glass housing
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRoundedRectangle(outer.translated(0.0f, 1.4f), rad);
    g.setColour(juce::Colour(0xff060911));
    g.fillRoundedRectangle(outer, rad);

    const auto screen = outer.reduced(2.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(screen, rad - 1.5f);
        g.reduceClipRegion(clip);

        // Ambient bottom phosphor backlight reacting to live level
        const auto glowCol = playing_ ? colours::ok : colours::accent;
        const float glowA = (playing_ ? (0.09f + needleNorm_ * 0.14f) : (rendering_ ? 0.14f : 0.07f));
        juce::ColourGradient backlight(glowCol.withAlpha(glowA),
                                       screen.getCentreX(), screen.getBottom() - 2.0f,
                                       juce::Colours::transparentBlack,
                                       screen.getCentreX(), screen.getY(), true);
        g.setGradientFill(backlight);
        g.fillRect(screen);

        // Segmented vertical micro-LED L / R stereo ladders flanking the glass
        constexpr int kSegs = 8;
        const float sideW = 3.0f;
        const float sidePad = 6.5f;
        const float barTop = screen.getY() + 8.0f;
        const float barH = std::max(12.0f, screen.getHeight() - 18.0f);
        const float segGap = 1.6f;
        const float segH = std::max(1.2f, (barH - segGap * static_cast<float>(kSegs - 1)) / static_cast<float>(kSegs));

        auto drawLadder = [&](float bx, float val)
        {
            for (int s = 0; s < kSegs; ++s)
            {
                const float u = static_cast<float>(s + 1) / static_cast<float>(kSegs);
                const float sy = barTop + barH - static_cast<float>(s + 1) * segH - static_cast<float>(s) * segGap;
                const bool lit = (val >= u - 0.06f) && (val > 0.015f);
                if (lit)
                {
                    const auto c = (s == kSegs - 1) ? colours::danger
                                                    : (s == kSegs - 2 ? colours::curveAlt
                                                                      : (playing_ ? colours::ok : colours::accent));
                    g.setColour(c);
                }
                else
                {
                    g.setColour(colours::border.withAlpha(0.26f));
                }
                g.fillRoundedRectangle(bx, sy, sideW, segH, 0.9f);
            }
        };
        drawLadder(screen.getX() + sidePad, meterL_);
        drawLadder(screen.getRight() - sidePad - sideW, meterR_);

        // Curved analog VU arc scale
        const float pivotX = screen.getCentreX();
        const float pivotY = screen.getBottom() - 3.0f;
        const float arcR = std::max(10.0f, juce::jmin(screen.getWidth() * 0.41f, screen.getHeight() * 0.72f));
        constexpr float aStart = -0.90f;
        constexpr float aEnd   =  0.90f;
        constexpr float aSpan  = aEnd - aStart;

        juce::Path safeArc;
        safeArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, aStart, aStart + aSpan * 0.80f, true);
        g.setColour(colours::textMuted.withAlpha(0.32f));
        g.strokePath(safeArc, juce::PathStrokeType(1.15f));

        juce::Path hotArc;
        hotArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, aStart + aSpan * 0.80f, aEnd, true);
        g.setColour(colours::curveAlt.withAlpha(0.75f));
        g.strokePath(hotArc, juce::PathStrokeType(1.75f));

        constexpr int kTicks = 13;
        for (int i = 0; i < kTicks; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(kTicks - 1);
            const float a = aStart + u * aSpan;
            const bool major = (i % 3 == 0);
            const float r0 = arcR - (major ? 4.0f : 2.1f);
            const float r1 = arcR + (major ? 1.6f : 0.7f);
            g.setColour(u >= 0.80f ? (u > 0.94f ? colours::danger : colours::curveAlt) : colours::textLabel.withAlpha(0.75f));
            g.drawLine(pivotX + std::sin(a) * r0, pivotY - std::cos(a) * r0,
                       pivotX + std::sin(a) * r1, pivotY - std::cos(a) * r1,
                       major ? 1.05f : 0.75f);
        }

        // Subtle phosphor wedge trail between needleTrailNorm_ and needleNorm_ during motion
        const float nAng = aStart + std::clamp(needleNorm_, 0.0f, 1.0f) * aSpan;
        const float tAng = aStart + std::clamp(needleTrailNorm_, 0.0f, 1.0f) * aSpan;
        const auto needleCol = rendering_ ? colours::accentText
                                          : (playing_ ? colours::ok : colours::accentText);
        if (std::abs(nAng - tAng) > 0.015f)
        {
            juce::Path trail;
            trail.startNewSubPath(pivotX, pivotY);
            trail.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f,
                                juce::jmin(nAng, tAng), juce::jmax(nAng, tAng), false);
            trail.closeSubPath();
            g.setColour(needleCol.withAlpha(0.11f));
            g.fillPath(trail);
        }

        // Peak-hold dot on arc during live preview
        if (playing_ && peakHoldNorm_ > 0.02f)
        {
            const float ha = aStart + peakHoldNorm_ * aSpan;
            const float hx = pivotX + std::sin(ha) * (arcR + 3.6f);
            const float hy = pivotY - std::cos(ha) * (arcR + 3.6f);
            g.setColour(peakHoldNorm_ > 0.94f ? colours::danger : colours::ok);
            g.fillEllipse(hx - 1.7f, hy - 1.7f, 3.4f, 3.4f);
        }

        // Clean center readout
        juce::String readout = "VU";
        juce::Colour readCol = colours::textDim;
        if (rendering_)
        {
            readout = juce::String(static_cast<int>(std::llround(renderProg_ * 100.0))) + "%";
            readCol = colours::accentText;
        }
        else if (playing_)
        {
            readout = "LIVE";
            readCol = colours::ok;
        }
        else if (lastTruePeakDbtp_.has_value())
        {
            readout = juce::String(*lastTruePeakDbtp_, 1) + " dBTP";
            readCol = colours::accentText;
        }
        g.setColour(readCol);
        g.setFont(makeFont(8.9f, true));
        g.drawText(readout,
                   juce::Rectangle<float>(screen.getX() + 14.0f, screen.getCentreY() + 1.0f,
                                          screen.getWidth() - 28.0f, 13.0f),
                   juce::Justification::centred, false);

        // Glowing needle
        const float nx = pivotX + std::sin(nAng) * (arcR + 1.4f);
        const float ny = pivotY - std::cos(nAng) * (arcR + 1.4f);
        g.setColour(needleCol.withAlpha(0.28f));
        g.drawLine(pivotX, pivotY, nx, ny, 4.2f);
        g.setColour(needleCol);
        g.drawLine(pivotX, pivotY, nx, ny, 1.45f);

        // Minimal jewel pivot dome
        g.setColour(needleCol.withAlpha(0.85f));
        g.fillEllipse(pivotX - 6.5f, pivotY - 4.8f, 13.0f, 9.6f);
        g.setColour(juce::Colour(0xff070a11));
        g.fillEllipse(pivotX - 2.6f, pivotY - 2.1f, 5.2f, 4.2f);

        // Delicate diagonal sapphire-glass glare reflection across top-left corner
        juce::Path glare;
        glare.startNewSubPath(screen.getX(), screen.getY());
        glare.lineTo(screen.getX() + screen.getWidth() * 0.56f, screen.getY());
        glare.lineTo(screen.getX() + screen.getWidth() * 0.24f, screen.getBottom());
        glare.lineTo(screen.getX(), screen.getBottom());
        glare.closeSubPath();
        juce::ColourGradient glareGrad(juce::Colours::white.withAlpha(0.042f), screen.getX(), screen.getY(),
                                       juce::Colours::transparentWhite, screen.getX() + screen.getWidth() * 0.45f,
                                       screen.getBottom(), false);
        g.setGradientFill(glareGrad);
        g.fillPath(glare);
    }

    drawSpecularTopEdge(g, outer, 8.0f, 0.09f);
    g.setColour(colours::border.withAlpha(0.75f));
    g.drawRoundedRectangle(outer, rad, 0.85f);
}

} // namespace riseit::ui
