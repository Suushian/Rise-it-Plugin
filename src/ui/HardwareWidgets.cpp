#include "ui/HardwareWidgets.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::ui
{

namespace
{
float linearPeakToMeterNorm(float linearPeak) noexcept
{
    if (!std::isfinite(linearPeak) || linearPeak <= 1e-5f)
        return 0.0f;
    const float db = 20.0f * std::log10(linearPeak);
    return std::clamp((db + 48.0f) / 48.0f, 0.0f, 1.0f);
}
} // namespace

// ==============================================================================
// BacklitSegmentBar
// ==============================================================================
BacklitSegmentBar::BacklitSegmentBar(std::vector<juce::String> labels,
                                     juce::Colour activeColour,
                                     Style style,
                                     bool useMonoLabels)
    : labels_(std::move(labels)),
      activeColour_(activeColour),
      style_(style),
      useMonoLabels_(useMonoLabels)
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
    if (selectedIndex_ == clamped && animate)
        return;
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
    if (activeColour_ != c)
    {
        activeColour_ = c;
        repaint();
    }
}

void BacklitSegmentBar::setSegmentLabel(int index, const juce::String& label)
{
    if (index >= 0 && index < static_cast<int>(labels_.size()))
    {
        labels_[static_cast<std::size_t>(index)] = label;
        repaint();
    }
}

void BacklitSegmentBar::setBarEnabled(bool enabled)
{
    if (enabled_ != enabled)
    {
        enabled_ = enabled;
        setMouseCursor(enabled_ ? juce::MouseCursor::PointingHandCursor
                                : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

bool BacklitSegmentBar::tickAnimation(float dtSec)
{
    const float target = static_cast<float>(selectedIndex_);
    const float prevIdx = animIndex_;
    const float nextIdx = dampTowards(animIndex_, target, 21.0f, dtSec);

    const float velocity = std::abs(nextIdx - prevIdx) / std::max(0.0005f, dtSec);
    const float tgtStretch = std::clamp(velocity * 0.016f, 0.0f, 0.16f);
    const float nextStretch = dampTowards(animVelStretch_, tgtStretch, 22.0f, dtSec);

    const float tgtHover = (enabled_ && hoverIndex_ >= 0) ? 1.0f : 0.0f;
    const float nextHover = dampTowards(hoverGlow_, tgtHover, 15.0f, dtSec);

    const float tgtSpotIdx = (hoverIndex_ >= 0) ? static_cast<float>(hoverIndex_) : hoverSpotIdx_;
    const float nextSpotIdx = dampTowards(hoverSpotIdx_, tgtSpotIdx, 24.0f, dtSec);
    const float tgtSpotA = (enabled_ && hoverIndex_ >= 0 && hoverIndex_ != selectedIndex_) ? 1.0f : 0.0f;
    const float nextSpotA = dampTowards(hoverSpotAlpha_, tgtSpotA, 16.0f, dtSec);

    const bool dirty = (nextIdx != animIndex_) || (nextStretch != animVelStretch_)
                       || (nextHover != hoverGlow_) || (nextSpotIdx != hoverSpotIdx_)
                       || (nextSpotA != hoverSpotAlpha_);
    if (dirty)
    {
        animIndex_ = nextIdx;
        animVelStretch_ = nextStretch;
        hoverGlow_ = nextHover;
        hoverSpotIdx_ = nextSpotIdx;
        hoverSpotAlpha_ = nextSpotA;
        repaint();
    }
    return dirty;
}

int BacklitSegmentBar::indexAtX(float x) const noexcept
{
    const int n = static_cast<int>(labels_.size());
    if (n <= 0 || getWidth() <= 0)
        return -1;
    const float innerW = std::max(1.0f, static_cast<float>(getWidth()) - 6.0f);
    const float u = std::clamp((x - 3.0f) / innerW, 0.0f, 0.9999f);
    return static_cast<int>(u * static_cast<float>(n));
}

void BacklitSegmentBar::paint(juce::Graphics& g)
{
    const int n = static_cast<int>(labels_.size());
    if (n <= 0 || getWidth() < 16 || getHeight() < 12)
        return;

    const auto outer = getLocalBounds().toFloat().reduced(0.8f);
    const float rad = outer.getHeight() * 0.46f;

    // Quiet recessed obsidian trough
    g.setColour(juce::Colour(0xff080b13).withAlpha(style_ == Style::SubtleGlass ? 0.85f : 0.96f));
    g.fillRoundedRectangle(outer, rad);
    g.setColour(colours::border.withAlpha(enabled_ ? (style_ == Style::SubtleGlass ? 0.46f : 0.62f) : 0.28f));
    g.drawRoundedRectangle(outer, rad, 0.85f);

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, outer, rad, activeColour_, 0.42f, 3.2f);

    const auto track = outer.reduced(2.5f);
    const float segW = track.getWidth() / static_cast<float>(n);
    const float pillRad = track.getHeight() * 0.45f;

    // Smooth cursor-tracking translucent hover spotlight
    if (enabled_ && hoverSpotAlpha_ > 0.01f)
    {
        const float hx = track.getX() + hoverSpotIdx_ * segW;
        const juce::Rectangle<float> spotR(hx + 1.0f, track.getY(), segW - 2.0f, track.getHeight());
        g.setColour(colours::surfaceHover.withAlpha(0.45f * hoverSpotAlpha_));
        g.fillRoundedRectangle(spotR, pillRad);
    }

    // Gliding active indicator pill with velocity stretch
    const float extraW = segW * animVelStretch_;
    const float pillX = std::clamp(track.getX() + animIndex_ * segW - extraW * 0.5f,
                                   track.getX(),
                                   track.getRight() - segW);
    const float pillW = std::min(track.getRight() - pillX, segW + extraW);
    const juce::Rectangle<float> pill(pillX, track.getY(), pillW, track.getHeight());

    if (enabled_)
    {
        if (style_ == Style::SolidAccent)
        {
            drawSoftGlowRect(g, pill, pillRad, activeColour_, 0.46f + 0.24f * hoverGlow_, 4.2f);
            juce::ColourGradient grad(activeColour_.interpolatedWith(juce::Colours::white, 0.20f + 0.08f * hoverGlow_),
                                      pill.getX(), pill.getY(),
                                      activeColour_.darker(0.14f),
                                      pill.getX(), pill.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(pill, pillRad);
            drawSpecularTopEdge(g, pill, 6.0f, 0.45f);
        }
        else
        {
            // Whisper-quiet elevated tinted glass pill (keeps visual focus on Hero Orb + CTA!)
            g.setColour(colours::surfaceAlt.brighter(0.12f));
            g.fillRoundedRectangle(pill, pillRad);
            g.setColour(activeColour_.withAlpha(0.11f + 0.06f * hoverGlow_));
            g.fillRoundedRectangle(pill, pillRad);
            drawSpecularTopEdge(g, pill, 5.0f, 0.14f);
            g.setColour(activeColour_.withAlpha(0.36f + 0.14f * hoverGlow_));
            g.drawRoundedRectangle(pill, pillRad, 0.75f);
        }
    }
    else
    {
        g.setColour(colours::surfaceAlt.withAlpha(0.45f));
        g.fillRoundedRectangle(pill, pillRad);
    }

    const float fontSize = std::clamp(track.getHeight() * (useMonoLabels_ ? 0.50f : 0.47f), 9.6f, 11.4f);
    for (int i = 0; i < n; ++i)
    {
        const juce::Rectangle<float> cell(track.getX() + static_cast<float>(i) * segW,
                                          track.getY(), segW, track.getHeight());
        const float dist = std::abs(animIndex_ - static_cast<float>(i));
        const float activeAmt = std::clamp(1.0f - dist, 0.0f, 1.0f);
        const bool hovered = (enabled_ && i == hoverIndex_);

        juce::Colour ink = colours::textDim;
        if (enabled_)
        {
            const auto offInk = hovered ? colours::textPrimary : colours::textLabel;
            const auto onInk = (style_ == Style::SolidAccent) ? colours::textOnAccent : colours::accentText;
            ink = offInk.interpolatedWith(onInk, activeAmt);
        }

        g.setColour(ink);
        g.setFont(useMonoLabels_ ? makeMonoFont(fontSize)
                                 : (activeAmt > 0.5f ? makeFont(fontSize, true) : makeMediumFont(fontSize)));
        g.drawFittedText(labels_[static_cast<std::size_t>(i)], cell.toNearestInt(),
                         juce::Justification::centred, 1);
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
    const int n = static_cast<int>(labels_.size());
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::downKey)
    {
        const int next = (selectedIndex_ + n - 1) % n;
        setSelectedIndex(next, true);
        if (onSelectionChanged)
            onSelectionChanged(next);
        return true;
    }
    if (key == juce::KeyPress::rightKey || key == juce::KeyPress::upKey)
    {
        const int next = (selectedIndex_ + 1) % n;
        setSelectedIndex(next, true);
        if (onSelectionChanged)
            onSelectionChanged(next);
        return true;
    }
    return false;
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
    const bool sheenJustOn = (!showSheen_ && showSheen);
    accentColour_ = accentColour;
    heroFilled_ = heroFilled;
    showSheen_ = showSheen;
    textColour_ = textColour;
    if (sheenJustOn)
        sheenCycle_ = 0.0f;
    repaint();
}

void AnimatedActionButton::setSubtitle(const juce::String& subtitle)
{
    if (subtitle_ != subtitle)
    {
        subtitle_ = subtitle;
        repaint();
    }
}

void AnimatedActionButton::setIcon(IconDrawFn drawFn)
{
    iconFn_ = std::move(drawFn);
    repaint();
}

void AnimatedActionButton::setProgressFill(float progress01)
{
    const float clamped = (progress01 < 0.0f) ? -1.0f : std::clamp(progress01, 0.0f, 1.0f);
    if (std::abs(progressFill_ - clamped) > 0.0004f)
    {
        progressFill_ = clamped;
        repaint();
    }
}

bool AnimatedActionButton::tickAnimation(float dtSec)
{
    const bool en = isEnabled();
    const float tgtHover = (en && isMouseOver()) ? 1.0f : 0.0f;
    const float tgtPress = (en && isDown()) ? 1.0f : 0.0f;
    const float nh = dampTowards(hoverAnim_, tgtHover, 16.0f, dtSec);
    const float np = dampTowards(pressAnim_, tgtPress, 28.0f, dtSec);

    bool dirty = (nh != hoverAnim_) || (np != pressAnim_);
    hoverAnim_ = nh;
    pressAnim_ = np;

    if (en && showSheen_ && progressFill_ < 0.0f)
    {
        const float prev = sheenCycle_;
        sheenCycle_ = std::fmod(sheenCycle_ + dtSec, 4.5f);
        if (prev < 0.80f || sheenCycle_ < 0.80f)
            dirty = true;
    }

    if (progressFill_ >= 0.0f)
    {
        progShimmer_ = std::fmod(progShimmer_ + dtSec * 1.45f, 1.0f);
        dirty = true;
    }

    if (dirty)
        repaint();
    return dirty;
}

void AnimatedActionButton::paintButton(juce::Graphics& g,
                                       bool /*shouldDrawButtonAsHighlighted*/,
                                       bool /*shouldDrawButtonAsDown*/)
{
    if (getWidth() < 14 || getHeight() < 12)
        return;

    const bool enabled = isEnabled();
    const float yPush = enabled ? (pressAnim_ * 1.1f) : 0.0f;
    const auto bounds = getLocalBounds().toFloat().reduced(2.0f).translated(0.0f, yPush);
    const float rad = std::min(10.0f, bounds.getHeight() * 0.44f);

    if (progressFill_ >= 0.0f)
    {
        // Live embedded rendering progress button (sleek dark obsidian pill with glowing fill)
        drawSoftGlowRect(g, bounds, rad, colours::accent, 0.35f + 0.18f * hoverAnim_, 6.0f);
        g.setColour(colours::well.brighter(0.04f));
        g.fillRoundedRectangle(bounds, rad);

        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(bounds.reduced(0.8f), rad - 0.8f);
            g.reduceClipRegion(clip);

            const float fw = std::max(6.0f, bounds.getWidth() * progressFill_);
            juce::ColourGradient pGrad(colours::accentDeep.withAlpha(0.65f), bounds.getX(), bounds.getY(),
                                       colours::accent.withAlpha(0.42f), bounds.getX() + fw, bounds.getY(), false);
            g.setGradientFill(pGrad);
            g.fillRect(bounds.withWidth(fw));

            drawDiagonalSheen(g, bounds.withWidth(fw), 0.0f, progShimmer_, 0.34f);

            g.setColour(colours::accentText.withAlpha(0.9f));
            g.fillRect(bounds.getX() + fw - 1.5f, bounds.getY(), 2.0f, bounds.getHeight());
        }

        g.setColour(hoverAnim_ > 0.2f ? colours::danger.withAlpha(0.85f) : colours::accent.withAlpha(0.72f));
        g.drawRoundedRectangle(bounds, rad, 1.0f);
    }
    else if (enabled && heroFilled_)
    {
        drawSoftGlowRect(g, bounds, rad, accentColour_, 0.65f + 0.45f * hoverAnim_, 8.5f);
        const auto topCol = accentColour_.interpolatedWith(juce::Colours::white, 0.22f + 0.12f * hoverAnim_);
        const auto botCol = accentColour_.darker(0.16f - 0.08f * hoverAnim_);
        juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                                  botCol, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, rad);

        drawSpecularTopEdge(g, bounds, 12.0f, 0.55f);
        if (showSheen_ && sheenCycle_ < 0.78f)
            drawDiagonalSheen(g, bounds, rad, sheenCycle_ / 0.78f, 0.35f);

        g.setColour(accentColour_.interpolatedWith(juce::Colours::white, 0.42f).withAlpha(0.78f));
        g.drawRoundedRectangle(bounds, rad, 0.9f);
    }
    else if (enabled)
    {
        const bool colored = (accentColour_ != colours::borderLight && accentColour_ != colours::border);
        if (colored || hoverAnim_ > 0.02f)
            drawSoftGlowRect(g, bounds, rad, colored ? accentColour_ : colours::accent,
                             colored ? (0.34f + 0.26f * hoverAnim_) : (0.16f * hoverAnim_), 4.8f);

        const auto base = colored
                              ? accentColour_.withAlpha(0.16f + 0.09f * hoverAnim_)
                              : colours::surfaceAlt.darker(0.10f).interpolatedWith(
                                    colours::surfaceHover, hoverAnim_ * 0.9f);
        g.setColour(base);
        g.fillRoundedRectangle(bounds, rad);
        drawSpecularTopEdge(g, bounds, 9.0f, 0.09f + 0.10f * hoverAnim_);
        g.setColour(colored ? accentColour_.withAlpha(0.72f + 0.20f * hoverAnim_)
                            : colours::border.withAlpha(0.70f).interpolatedWith(colours::borderLight, hoverAnim_));
        g.drawRoundedRectangle(bounds, rad, 0.9f);
    }
    else
    {
        g.setColour(colours::well.brighter(0.03f));
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(colours::border.withAlpha(0.36f));
        g.drawRoundedRectangle(bounds, rad, 0.85f);
    }

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, bounds, rad, colours::accent, 0.50f, 3.8f);

    const auto ink = enabled ? textColour_ : colours::textDim;
    const auto text = getButtonText();
    const auto font = heroFilled_ ? makeDisplayFont(13.4f, 0.055f) : makeSemiBoldFont(12.2f, 0.01f);
    const float iconSize = iconFn_ ? (heroFilled_ ? 14.5f : 12.5f) : 0.0f;
    const float gap = (iconFn_ && text.isNotEmpty()) ? 7.5f : 0.0f;
    const float maxTextW = std::max(16.0f, bounds.getWidth() - 18.0f - iconSize - gap);
    const float rawTextW = text.isNotEmpty() ? std::ceil(juce::TextLayout::getStringWidth(font, text)) : 0.0f;
    const float textW = std::min(rawTextW, maxTextW);
    const float totalW = iconSize + gap + textW;

    if (subtitle_.isNotEmpty() && bounds.getHeight() >= 38.0f)
    {
        const float topY = bounds.getY() + bounds.getHeight() * 0.14f;
        const float topH = bounds.getHeight() * 0.46f;
        const float startX = bounds.getCentreX() - totalW * 0.5f;
        if (iconFn_)
            iconFn_(g, { startX, topY + (topH - iconSize) * 0.5f, iconSize, iconSize }, ink);
        g.setFont(font);
        g.setColour(ink);
        g.drawFittedText(text, juce::Rectangle<float>(startX + iconSize + gap, topY, textW + 4.0f, topH).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        g.setFont(makeMonoFont(9.5f, 0.015f));
        g.setColour(enabled ? ink.withAlpha(heroFilled_ ? 0.76f : 0.70f) : colours::textDim.withAlpha(0.75f));
        g.drawText(subtitle_, bounds.withTop(bounds.getY() + bounds.getHeight() * 0.58f).reduced(10.0f, 0.0f),
                   juce::Justification::centredTop, true);
    }
    else
    {
        const float startX = bounds.getCentreX() - totalW * 0.5f;
        if (iconFn_)
            iconFn_(g, { startX, bounds.getCentreY() - iconSize * 0.5f, iconSize, iconSize }, ink);
        g.setFont(font);
        g.setColour(ink);
        g.drawFittedText(text, juce::Rectangle<float>(startX + iconSize + gap, bounds.getY(), textW + 4.0f, bounds.getHeight()).toNearestInt(),
                         juce::Justification::centredLeft, 1);
    }
}

// ==============================================================================
// HeroIntensityOrb - Iconic Centerpiece Dial + Integrated Live Stereo Audio Halo
// ==============================================================================
HeroIntensityOrb::HeroIntensityOrb(PresetValueFn presetValueGetter)
    : contextMenu_(slider_, "Intensity", 80.0,
                   [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
                   std::move(presetValueGetter))
{
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider_.setRange(0.0, 100.0, 1.0);
    slider_.setValue(80.0, juce::dontSendNotification);
    slider_.setDoubleClickReturnValue(true, 80.0);
    slider_.setVelocityBasedMode(false);
    slider_.setMouseDragSensitivity(175);
    slider_.setTooltip("Master Intensity (0..100%). Scales all active sweep lanes together. "
                       "Double-click or right-click to reset; hold Shift for fine adjust.");
    slider_.setWantsKeyboardFocus(true);
    // CRITICAL: zero mouse-click focus capture -> zero blue focus ring when dragging!
    slider_.setMouseClickGrabsKeyboardFocus(false);
    // We paint the entire hero orb directly in HeroIntensityOrb::paint()!
    slider_.setAlpha(0.0f);

    slider_.onValueChange = [this]
    {
        const double v = slider_.getValue();
        const float nextNorm = static_cast<float>(std::clamp(v * 0.01, 0.0, 1.0));
        const float jump = std::abs(nextNorm - targetNorm_);
        targetNorm_ = nextNorm;
        if (!slider_.isMouseButtonDown() && jump > 0.05f && std::abs(v - 80.0) < 0.01)
            triggerResetRipple();
        repaint();
        if (onValueChanged)
            onValueChanged(v);
    };
    addAndMakeVisible(slider_);
}

void HeroIntensityOrb::setValueSilently(double percent0To100, bool animate)
{
    const double clamped = std::clamp(percent0To100, 0.0, 100.0);
    slider_.setValue(clamped, juce::dontSendNotification);
    const float nextNorm = static_cast<float>(clamped * 0.01);
    if (animate && std::abs(nextNorm - targetNorm_) > 0.14f)
        triggerResetRipple();
    targetNorm_ = nextNorm;
    if (!animate)
        animNorm_ = targetNorm_;
    repaint();
}

void HeroIntensityOrb::setOrbEnabled(bool enabled)
{
    if (enabled_ != enabled)
    {
        enabled_ = enabled;
        slider_.setEnabled(enabled);
        repaint();
    }
}

void HeroIntensityOrb::setPresetReferenceValue(std::optional<double> percent0To100)
{
    if (percent0To100.has_value())
        presetNorm_ = static_cast<float>(std::clamp(*percent0To100 * 0.01, 0.0, 1.0));
    else
        presetNorm_.reset();
    repaint();
}

void HeroIntensityOrb::setLastTruePeak(std::optional<double> truePeakDbtp)
{
    if (lastTruePeakDbtp_ != truePeakDbtp)
    {
        lastTruePeakDbtp_ = truePeakDbtp;
        repaint();
    }
}

void HeroIntensityOrb::setRenderProgress(bool rendering, double progress0To1)
{
    const float np = static_cast<float>(std::clamp(progress0To1, 0.0, 1.0));
    if (rendering_ != rendering || std::abs(renderProg_ - np) > 0.0004f)
    {
        rendering_ = rendering;
        renderProg_ = np;
        repaint();
    }
}

void HeroIntensityOrb::triggerResetRipple()
{
    rippleActive_ = true;
    rippleAnim_ = 0.005f;
}

bool HeroIntensityOrb::tickAnimation(float livePeakL, float livePeakR, bool isPlaying, float dtSec)
{
    const bool dragging = enabled_ && slider_.isMouseButtonDown();
    // Ultra-responsive sub-step chase while dragging eliminates integer 1% stepping;
    // graceful motorized glide on preset switches and double-click resets.
    const float normSpeed = dragging ? 42.0f : 15.0f;
    const float nextNorm = dampTowards(animNorm_, targetNorm_, normSpeed, dtSec);
    const float tgtHover = (enabled_ && slider_.isMouseOverOrDragging()) ? 1.0f : 0.0f;
    const float tgtDrag = dragging ? 1.0f : 0.0f;
    const float nextHover = dampTowards(hoverAnim_, tgtHover, 14.0f, dtSec);
    const float nextDrag = dampTowards(dragAnim_, tgtDrag, 22.0f, dtSec);

    bool dirty = (nextNorm != animNorm_) || (nextHover != hoverAnim_)
                 || (nextDrag != dragAnim_) || (playing_ != isPlaying);
    animNorm_ = nextNorm;
    hoverAnim_ = nextHover;
    dragAnim_ = nextDrag;
    playing_ = isPlaying;

    if (rippleActive_)
    {
        rippleAnim_ += dtSec * 2.2f;
        if (rippleAnim_ >= 1.0f)
        {
            rippleAnim_ = 0.0f;
            rippleActive_ = false;
        }
        dirty = true;
    }

    // Live stereo audio halo ballistics (fast attack, smooth silky release)
    const float tgtL = isPlaying ? linearPeakToMeterNorm(livePeakL) : 0.0f;
    const float tgtR = isPlaying ? linearPeakToMeterNorm(livePeakR) : 0.0f;
    const float nextL = dampTowards(haloL_, tgtL, tgtL > haloL_ ? 34.0f : 8.5f, dtSec);
    const float nextR = dampTowards(haloR_, tgtR, tgtR > haloR_ ? 34.0f : 8.5f, dtSec);
    if (std::abs(nextL - haloL_) > 0.00025f || std::abs(nextR - haloR_) > 0.00025f)
        dirty = true;
    haloL_ = nextL;
    haloR_ = nextR;

    const float stereoMax = std::max(haloL_, haloR_);
    if (stereoMax >= haloPeak_)
    {
        haloPeak_ = stereoMax;
        haloHoldTimer_ = 0.75f;
    }
    else if (haloHoldTimer_ > 0.0f)
    {
        haloHoldTimer_ -= dtSec;
    }
    else if (haloPeak_ > 0.00025f)
    {
        haloPeak_ = dampTowards(haloPeak_, 0.0f, 6.0f, dtSec);
        dirty = true;
    }

    if (rendering_)
    {
        renderPulse_ = std::fmod(renderPulse_ + dtSec * 4.2f, 2.0f * std::numbers::pi_v<float>);
        dirty = true;
    }

    if (dirty)
        repaint();
    return dirty;
}

void HeroIntensityOrb::resized()
{
    const int d = juce::jmin(getWidth(), getHeight());
    slider_.setBounds(getLocalBounds().withSizeKeepingCentre(d, d));
}

void HeroIntensityOrb::paint(juce::Graphics& g)
{
    if (getWidth() < 48 || getHeight() < 48)
        return;

    const auto bounds = getLocalBounds().toFloat();
    const float cx = bounds.getCentreX();
    const float cy = bounds.getCentreY();
    const float maxR = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;

    constexpr float kStartA = -std::numbers::pi_v<float> * 0.75f; // 225 deg (7:30)
    constexpr float kEndA   =  std::numbers::pi_v<float> * 0.75f; // 135 deg (4:30)
    constexpr float kSweep  = kEndA - kStartA;

    const float audioBoost = (haloL_ + haloR_) * 0.5f;
    const float kbdFocus = (enabled_ && slider_.hasKeyboardFocus(true)) ? 0.35f : 0.0f;
    const float energy = enabled_ ? (0.28f + 0.72f * animNorm_) : 0.10f;

    // 1. Soft atmospheric radial sapphire-cyan corona behind the orb
    {
        const float coronaR = maxR * (0.98f + 0.05f * audioBoost);
        const float alpha = enabled_
                                ? (0.07f + 0.11f * energy + 0.06f * hoverAnim_ + 0.09f * dragAnim_
                                   + 0.14f * audioBoost + 0.08f * kbdFocus)
                                : 0.025f;
        juce::ColourGradient corona(colours::accent.withAlpha(std::clamp(alpha, 0.0f, 0.42f)), cx, cy,
                                    juce::Colours::transparentBlack, cx + coronaR, cy, true);
        g.setGradientFill(corona);
        g.fillEllipse(cx - coronaR, cy - coronaR, coronaR * 2.0f, coronaR * 2.0f);
    }

    const float haloRingR = maxR - 5.0f;
    const float tickOuterR = maxR - 10.5f;
    const float tickInnerR = maxR - 15.2f;
    const float arcR = maxR - 21.5f;
    const float bezelR = arcR * (0.815f - dragAnim_ * 0.016f);
    const float capR = bezelR * 0.855f;

    // 2. Expanding reset/preset concentric wave ripple
    if (enabled_ && rippleActive_ && rippleAnim_ > 0.002f)
    {
        const float ease = easeOutCubic(rippleAnim_);
        const float rr = bezelR + (maxR - bezelR + 2.0f) * ease;
        const float fade = 1.0f - rippleAnim_;
        g.setColour(colours::accentText.withAlpha((fade * std::sqrt(fade)) * 0.52f));
        g.drawEllipse(cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.5f);
    }

    // 3. Outer Concentric Live Stereo Audio Halo Meter (L on left arc, R on right arc!)
    if (haloL_ > 0.008f || haloR_ > 0.008f)
    {
        constexpr float kMeterSpan = std::numbers::pi_v<float> * 0.66f;
        const float botA = std::numbers::pi_v<float>; // 6 o'clock (bottom)

        auto drawChannelArc = [&](float level, float dirSign)
        {
            const float lvl = std::clamp(level, 0.0f, 1.0f);
            if (lvl <= 0.008f)
                return;
            const float a0 = botA + dirSign * 0.24f;
            const float a1 = a0 + dirSign * (lvl * kMeterSpan);
            juce::Path mArc;
            mArc.addCentredArc(cx, cy, haloRingR, haloRingR, 0.0f,
                               std::min(a0, a1), std::max(a0, a1), true);
            const auto col = (lvl > 0.90f) ? colours::curveAlt
                                           : colours::ok.interpolatedWith(colours::accentText, 0.45f);
            drawSoftGlowArc(g, mArc, col, 2.2f, 0.72f * lvl + 0.25f);
            g.setColour(col.withAlpha(0.88f));
            g.strokePath(mArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        drawChannelArc(haloL_, 1.0f);  // left channel climbs up left side
        drawChannelArc(haloR_, -1.0f); // right channel climbs up right side
    }
    else if (rendering_)
    {
        // Subtle sweeping rendering arc around outer perimeter
        const float pEnd = kStartA + renderProg_ * kSweep;
        juce::Path rArc;
        rArc.addCentredArc(cx, cy, haloRingR, haloRingR, 0.0f, kStartA, pEnd, true);
        drawSoftGlowArc(g, rArc, colours::accent, 2.2f, 0.85f);
        g.setColour(colours::accentText);
        g.strokePath(rArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        // Whisper-quiet hairline outer compass ring
        g.setColour(colours::border.withAlpha(0.24f + 0.14f * hoverAnim_));
        g.drawEllipse(cx - haloRingR, cy - haloRingR, haloRingR * 2.0f, haloRingR * 2.0f, 0.75f);
    }

    // 4. Precision 41-tick radial crown (active ticks softly illuminated)
    constexpr int kTicks = 41;
    const float curAngle = kStartA + animNorm_ * kSweep;
    for (int i = 0; i < kTicks; ++i)
    {
        const float tf = static_cast<float>(i) / static_cast<float>(kTicks - 1);
        const float ta = kStartA + tf * kSweep;
        const bool major = (i % 10 == 0);
        const bool lit = enabled_ && (tf <= animNorm_ + 0.008f) && (animNorm_ > 0.005f);
        const float rIn = major ? (tickInnerR - 1.4f) : tickInnerR;
        const float rOut = major ? (tickOuterR + 1.0f) : tickOuterR;

        const float x0 = cx + std::sin(ta) * rIn;
        const float y0 = cy - std::cos(ta) * rIn;
        const float x1 = cx + std::sin(ta) * rOut;
        const float y1 = cy - std::cos(ta) * rOut;

        if (lit)
            g.setColour(colours::accentText.withAlpha(major ? 0.88f : 0.48f));
        else
            g.setColour(colours::borderLight.withAlpha(major ? 0.34f : 0.14f));
        g.drawLine(x0, y0, x1, y1, major ? 1.25f : 0.85f);
    }

    // 5. Recessed power-arc channel + luminous smooth 270-deg electric-cyan fill
    const float trackW = 5.2f;
    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, kStartA, kEndA, true);
    g.setColour(juce::Colour(0xff080c15));
    g.strokePath(bgArc, juce::PathStrokeType(trackW + 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xff1a2234).withAlpha(enabled_ ? 0.90f : 0.45f));
    g.strokePath(bgArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (animNorm_ > 0.004f)
    {
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, arcR, arcR, 0.0f, kStartA, curAngle, true);
        if (enabled_)
        {
            drawSoftGlowArc(g, valArc, colours::accent, trackW,
                            0.62f + 0.32f * hoverAnim_ + 0.42f * dragAnim_ + 0.35f * audioBoost);
            juce::ColourGradient arcGrad(colours::indigoGlow.interpolatedWith(colours::accentDeep, 0.65f),
                                         cx - arcR, cy + arcR * 0.6f,
                                         colours::accentText,
                                         cx + arcR, cy - arcR * 0.5f, false);
            arcGrad.addColour(0.55, colours::accent);
            g.setGradientFill(arcGrad);
        }
        else
        {
            g.setColour(colours::textDim.withAlpha(0.42f));
        }
        g.strokePath(valArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (enabled_)
        {
            const float tx = cx + std::sin(curAngle) * arcR;
            const float ty = cy - std::cos(curAngle) * arcR;
            const float dotR = 3.2f + dragAnim_ * 0.8f;
            g.setColour(colours::accent.withAlpha(0.45f));
            g.fillEllipse(tx - dotR * 1.9f, ty - dotR * 1.9f, dotR * 3.8f, dotR * 3.8f);
            g.setColour(colours::textPrimary);
            g.fillEllipse(tx - dotR, ty - dotR, dotR * 2.0f, dotR * 2.0f);
        }
    }

    // Subtle coral preset reference marker
    if (enabled_ && presetNorm_.has_value() && std::abs(*presetNorm_ - animNorm_) > 0.015f)
    {
        const float pa = kStartA + (*presetNorm_) * kSweep;
        const float px = cx + std::sin(pa) * arcR;
        const float py = cy - std::cos(pa) * arcR;
        g.setColour(colours::curveAlt);
        g.fillEllipse(px - 2.6f, py - 2.6f, 5.2f, 5.2f);
    }

    // 6. Deep multi-layer architectural shadow beneath the hero dial
    for (int s = 4; s >= 1; --s)
    {
        const float sf = static_cast<float>(s);
        const float sr = bezelR + sf * 1.6f;
        g.setColour(juce::Colours::black.withAlpha(0.28f / sf));
        g.fillEllipse(cx - sr, cy - sr + sf * 2.6f, sr * 2.0f, sr * 2.0f);
    }

    // 7. Machined anodized obsidian outer aluminum ring
    juce::ColourGradient bezelGrad(juce::Colour(0xff2c364d), cx - bezelR * 0.5f, cy - bezelR * 0.8f,
                                   juce::Colour(0xff0a0e17), cx + bezelR * 0.55f, cy + bezelR * 0.85f, false);
    g.setGradientFill(bezelGrad);
    g.fillEllipse(cx - bezelR, cy - bezelR, bezelR * 2.0f, bezelR * 2.0f);

    const auto rimTint = juce::Colours::white.withAlpha(0.14f + 0.07f * hoverAnim_)
                             .interpolatedWith(colours::accentText.withAlpha(0.55f), dragAnim_ * 0.85f);
    g.setColour(rimTint);
    g.drawEllipse(cx - bezelR + 0.5f, cy - bezelR + 0.5f,
                  (bezelR - 0.5f) * 2.0f, (bezelR - 0.5f) * 2.0f, 1.0f);

    // Subtle orbiting position notch embedded in the machined bezel ring
    {
        const float midR = (bezelR + capR) * 0.5f;
        const float nx = cx + std::sin(curAngle) * midR;
        const float ny = cy - std::cos(curAngle) * midR;
        const float nr = 2.6f + dragAnim_ * 0.6f;
        if (enabled_)
        {
            g.setColour(colours::accent.withAlpha(0.45f));
            g.fillEllipse(nx - nr * 1.8f, ny - nr * 1.8f, nr * 3.6f, nr * 3.6f);
            g.setColour(colours::accentText);
        }
        else
        {
            g.setColour(colours::textDim);
        }
        g.fillEllipse(nx - nr, ny - nr, nr * 2.0f, nr * 2.0f);
    }

    // 8. Recessed concave obsidian sapphire-glass centerpiece cap
    juce::ColourGradient capGrad(juce::Colour(0xff090d16), cx - capR * 0.2f, cy - capR * 0.6f,
                                 juce::Colour(0xff141c2c), cx + capR * 0.35f, cy + capR * 0.7f, false);
    g.setGradientFill(capGrad);
    g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

    // Soft internal bottom-lit cyan reflection scaled by intensity
    if (enabled_)
    {
        juce::ColourGradient innerGlow(colours::accent.withAlpha(0.06f + 0.10f * animNorm_ + 0.08f * dragAnim_),
                                       cx, cy - capR * 0.08f,
                                       juce::Colours::transparentBlack,
                                       cx + capR * 0.85f, cy + capR * 0.55f, true);
        g.setGradientFill(innerGlow);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
    }

    g.setColour(colours::border.withAlpha(0.55f));
    g.drawEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f, 0.85f);

    // 9. Crisp giant illuminated numeric readout + engraved INTENSITY label inside the heart!
    // Show exact slider value immediately while dragging, and smooth animated count on preset morphs.
    const int pctVal = slider_.isMouseButtonDown()
                           ? static_cast<int>(std::llround(slider_.getValue()))
                           : static_cast<int>(std::llround(animNorm_ * 100.0f));
    const juce::String numStr = rendering_
                                    ? juce::String(static_cast<int>(std::llround(renderProg_ * 100.0f)))
                                    : juce::String(pctVal);

    float numH = std::clamp(capR * 0.72f, 23.0f, 40.0f);
    auto numFont = makeDisplayFont(numH, 0.015f);
    auto pctFont = makeOrbitronLabelFont(numH * 0.36f, 0.02f, false);
    float numW = std::ceil(juce::TextLayout::getStringWidth(numFont, numStr));
    float pctW = std::ceil(juce::TextLayout::getStringWidth(pctFont, "%"));
    float groupW = numW + pctW + 2.0f;
    const float maxGroupW = capR * 1.62f;
    if (groupW > maxGroupW && groupW > 1.0f)
    {
        const float shrink = maxGroupW / groupW;
        numH *= shrink;
        numFont = makeDisplayFont(numH, 0.01f);
        pctFont = makeOrbitronLabelFont(numH * 0.36f, 0.01f, false);
        numW = std::ceil(juce::TextLayout::getStringWidth(numFont, numStr));
        pctW = std::ceil(juce::TextLayout::getStringWidth(pctFont, "%"));
        groupW = numW + pctW + 2.0f;
    }
    const float numX = cx - groupW * 0.5f;
    const float numY = cy - numH * 0.60f;

    const auto numCol = enabled_
                            ? colours::textPrimary.interpolatedWith(colours::accentText, 0.24f + 0.55f * dragAnim_)
                            : colours::textDim;

    if (enabled_)
    {
        g.setFont(numFont);
        g.setColour(colours::accent.withAlpha(0.24f + 0.26f * dragAnim_));
        g.drawText(numStr, juce::Rectangle<float>(numX, numY + 1.2f, numW + 4.0f, numH),
                   juce::Justification::centredLeft, false);
    }

    g.setFont(numFont);
    g.setColour(numCol);
    g.drawText(numStr, juce::Rectangle<float>(numX, numY, numW + 4.0f, numH),
               juce::Justification::centredLeft, false);

    g.setFont(pctFont);
    g.setColour(enabled_ ? colours::accentText.withAlpha(0.80f) : colours::textDim.withAlpha(0.6f));
    g.drawText("%", juce::Rectangle<float>(numX + numW + 2.0f, numY + numH * 0.14f, pctW + 4.0f, numH * 0.45f),
               juce::Justification::centredLeft, false);

    // Tracked uppercase Orbitron micro label directly under the readout
    const juce::String capTitle = rendering_ ? "RENDERING" : "INTENSITY";
    g.setFont(makeOrbitronLabelFont(8.5f, 0.13f, true));
    g.setColour(rendering_ ? colours::accentText
                           : (enabled_ ? colours::textLabel.interpolatedWith(colours::accentText, std::max(hoverAnim_ * 0.5f, dragAnim_))
                                       : colours::textDim));
    g.drawText(capTitle,
               juce::Rectangle<float>(cx - capR * 0.88f, cy + numH * 0.34f, capR * 1.76f, 14.0f),
               juce::Justification::centred, false);

    // Whisper-quiet dBTP indicator tucked at the open 6 o'clock notch of the arc when Ready
    if (!rendering_ && (playing_ || lastTruePeakDbtp_.has_value()))
    {
        const juce::String peakTxt = playing_
                                         ? "LIVE"
                                         : (juce::String(*lastTruePeakDbtp_, 1) + " dBTP");
        g.setFont(makeMonoFont(8.4f));
        g.setColour(playing_ ? colours::ok.withAlpha(0.90f) : colours::textDim.withAlpha(0.82f));
        g.drawText(peakTxt,
                   juce::Rectangle<float>(cx - 42.0f, cy + arcR - 7.0f, 84.0f, 13.0f),
                   juce::Justification::centred, false);
    }
}

} // namespace riseit::ui
