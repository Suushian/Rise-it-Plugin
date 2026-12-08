#include "plugin/PluginEditor.h"

#include "common/RiseItConfig.h"
#include "common/Timing.h"
#include "dsp/PresetLibrary.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <random>

namespace riseit
{

namespace
{
constexpr std::array<int, 5> kBarChoices { 1, 2, 4, 8, 16 };
constexpr std::array<int, 3> kBatchChoices { 1, 3, 5 };

juce::String formatDurationClock(double sec)
{
    if (!std::isfinite(sec) || sec < 0.0)
        sec = 0.0;
    const int mins = static_cast<int>(sec) / 60;
    const double rem = sec - static_cast<double>(mins * 60);
    return juce::String(mins).paddedLeft('0', 2) + ":"
           + juce::String(rem, 2).paddedLeft('0', 5);
}

juce::String formatHz(double hz)
{
    if (hz >= 1000.0)
        return juce::String(hz / 1000.0, 1) + "k";
    return juce::String(static_cast<int>(std::llround(hz))) + "Hz";
}

juce::String formatPercent(double v)
{
    return juce::String(static_cast<int>(std::llround(v))) + "%";
}

juce::String formatSemitones(double v)
{
    const int st = static_cast<int>(std::llround(v));
    if (st > 0)
        return "+" + juce::String(st) + " st";
    return juce::String(st) + " st";
}

juce::String formatTailSec(double v)
{
    return juce::String(v, 1) + "s";
}

juce::String formatStutterRate(int id)
{
    switch (id)
    {
        case 1: return "Off";
        case 2: return "1/4";
        case 3: return "1/8";
        case 4: return "1/16";
        case 5: return "1/32";
        case 6: return "1/64";
        default: return "1/64";
    }
}

int stutterRateToComboId(dsp::StutterRate r)
{
    switch (r)
    {
        case dsp::StutterRate::Off:          return 1;
        case dsp::StutterRate::Quarter:      return 2;
        case dsp::StutterRate::Eighth:       return 3;
        case dsp::StutterRate::Sixteenth:    return 4;
        case dsp::StutterRate::ThirtySecond: return 5;
        case dsp::StutterRate::SixtyFourth:  return 6;
    }
    return 6;
}

dsp::StutterRate comboIdToStutterRate(int id)
{
    switch (id)
    {
        case 1: return dsp::StutterRate::Off;
        case 2: return dsp::StutterRate::Quarter;
        case 3: return dsp::StutterRate::Eighth;
        case 4: return dsp::StutterRate::Sixteenth;
        case 5: return dsp::StutterRate::ThirtySecond;
        default: return dsp::StutterRate::SixtyFourth;
    }
}

int delayDivToComboId(dsp::DelayDivision d)
{
    switch (d)
    {
        case dsp::DelayDivision::DottedEighth: return 1;
        case dsp::DelayDivision::Quarter:      return 2;
        case dsp::DelayDivision::Eighth:       return 3;
    }
    return 1;
}

dsp::DelayDivision comboIdToDelayDiv(int id)
{
    switch (id)
    {
        case 2: return dsp::DelayDivision::Quarter;
        case 3: return dsp::DelayDivision::Eighth;
        default: return dsp::DelayDivision::DottedEighth;
    }
}

void drawCompactLabel(juce::Graphics& g,
                      juce::Rectangle<int> area,
                      const juce::String& text,
                      juce::Justification just = juce::Justification::centredLeft,
                      juce::Colour col = ui::colours::textDim)
{
    g.setColour(col);
    g.setFont(ui::makeTrackedLabelFont(8.2f, true));
    g.drawText(text, area, just, false);
}

void setupMiniSlider(juce::Slider& s, double minV, double maxV, double step, double defV,
                     const juce::String& suffix, const juce::String& tip, int textBoxW = 46)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxW, 18);
    s.setRange(minV, maxV, step);
    s.setValue(defV, juce::dontSendNotification);
    s.setDoubleClickReturnValue(true, defV);
    s.setVelocityBasedMode(false);
    s.setTextValueSuffix(suffix);
    s.setTooltip(tip);
    s.setWantsKeyboardFocus(true);
    s.setMouseClickGrabsKeyboardFocus(false);
    s.setColour(juce::Slider::textBoxTextColourId, ui::colours::textPrimary);
    s.setColour(juce::Slider::textBoxBackgroundColourId, ui::colours::well);
    s.setColour(juce::Slider::textBoxOutlineColourId, ui::colours::border.withAlpha(0.50f));
}

void drawDrawerGlass(juce::Graphics& g, juce::Rectangle<float> rect, float radius = 11.0f)
{
    if (rect.getWidth() < 4.0f || rect.getHeight() < 4.0f)
        return;
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.fillRoundedRectangle(rect.translated(0.0f, 2.0f), radius);

    juce::ColourGradient grad(ui::colours::surface.darker(0.10f), rect.getX(), rect.getY(),
                              ui::colours::well.brighter(0.04f), rect.getX(), rect.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(rect, radius);
    ui::drawSpecularTopEdge(g, rect, radius + 6.0f, 0.09f);
    g.setColour(ui::colours::border.withAlpha(0.55f));
    g.drawRoundedRectangle(rect, radius, 0.85f);
}
} // namespace

// ==============================================================================
// VectorIconButton
// ==============================================================================
VectorIconButton::VectorIconButton(const juce::String& name, DrawFn drawFn)
    : juce::Button(name),
      drawFn_(std::move(drawFn))
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void VectorIconButton::setRotationAngles(float hoverRad, float toggledRad) noexcept
{
    hoverAngleRad_ = hoverRad;
    toggledAngleRad_ = toggledRad;
}

bool VectorIconButton::tickAnimation(float dtSec)
{
    const bool enabled = isEnabled();
    const float tgtHover = (enabled && isMouseOver()) ? 1.0f : 0.0f;
    const float tgtPress = (enabled && isDown()) ? 1.0f : 0.0f;
    const float tgtAngle = enabled ? (getToggleState() ? toggledAngleRad_
                                                       : (isMouseOver() ? hoverAngleRad_ : 0.0f))
                                   : 0.0f;

    const float nh = ui::dampTowards(hoverAnim_, tgtHover, 16.0f, dtSec);
    const float np = ui::dampTowards(pressAnim_, tgtPress, 28.0f, dtSec);
    const float na = ui::dampTowards(angleAnim_, tgtAngle, 14.0f, dtSec);
    const bool dirty = (nh != hoverAnim_) || (np != pressAnim_) || (na != angleAnim_);
    if (dirty)
    {
        hoverAnim_ = nh;
        pressAnim_ = np;
        angleAnim_ = na;
        repaint();
    }
    return dirty;
}

void VectorIconButton::paintButton(juce::Graphics& g,
                                   bool /*shouldDrawButtonAsHighlighted*/,
                                   bool /*shouldDrawButtonAsDown*/)
{
    const float yPush = pressAnim_ * 0.8f;
    const auto area = getLocalBounds().toFloat().reduced(1.0f).translated(0.0f, yPush);
    const float rad = std::min(8.0f, area.getHeight() * 0.36f);
    const bool enabled = isEnabled();
    const bool toggled = getToggleState();

    if (!frameless_ || hoverAnim_ > 0.02f || toggled)
    {
        if (enabled && (toggled || hoverAnim_ > 0.02f))
            ui::drawSoftGlowRect(g, area, rad, ui::colours::accent,
                                 toggled ? 0.42f : (0.18f * hoverAnim_), 4.0f);

        juce::Colour bg = toggled
                              ? ui::colours::accent.withAlpha(0.19f + 0.06f * hoverAnim_)
                              : (frameless_
                                     ? ui::colours::surfaceHover.withAlpha(0.70f * hoverAnim_)
                                     : ui::colours::surfaceAlt.darker(0.14f).interpolatedWith(
                                           ui::colours::surfaceHover, hoverAnim_ * 0.85f));
        if (!enabled)
            bg = ui::colours::well.withAlpha(0.50f);

        g.setColour(bg);
        g.fillRoundedRectangle(area, rad);

        if (enabled && (toggled || (!frameless_ && hoverAnim_ > 0.05f)))
            ui::drawSpecularTopEdge(g, area, 5.0f, toggled ? 0.22f : (0.12f * hoverAnim_));

        if (!frameless_ || toggled)
        {
            const auto borderCol = !enabled
                                       ? ui::colours::border.withAlpha(0.32f)
                                       : (toggled
                                              ? ui::colours::accent.withAlpha(0.82f)
                                              : ui::colours::border.withAlpha(0.58f).interpolatedWith(
                                                    ui::colours::borderLight, hoverAnim_));
            g.setColour(borderCol);
            g.drawRoundedRectangle(area, rad, toggled ? 1.0f : 0.85f);
        }
    }

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.48f, 3.2f);

    if (drawFn_)
    {
        const auto iconCol = !enabled
                                 ? ui::colours::textDim
                                 : (toggled
                                        ? ui::colours::accentText
                                        : ui::colours::textMuted.interpolatedWith(
                                              ui::colours::textPrimary, hoverAnim_));
        drawFn_(g, area.reduced(area.getWidth() * 0.22f, area.getHeight() * 0.22f), iconCol, angleAnim_);
    }
}

// ==============================================================================
// PresetPillButton (clean floating capsule + smooth directional slide-fade)
// ==============================================================================
PresetPillButton::PresetPillButton()
    : juce::Button("PresetBrowser")
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Open Preset Browser with search & favorites (Shortcut: P).");
}

void PresetPillButton::setPresetDisplay(const juce::String& name,
                                        const juce::String& category,
                                        bool modified,
                                        bool browserOpen,
                                        int slideDirection)
{
    if (name_ == name && category_ == category && modified_ == modified && browserOpen_ == browserOpen)
        return;

    if (name_ != name && slideDirection != 0)
    {
        prevName_ = name_;
        slideDir_ = (slideDirection > 0) ? 1 : -1;
        slideAnim_ = 0.0f;
    }
    else if (name_ != name)
    {
        prevName_ = name_;
        slideDir_ = 0;
        slideAnim_ = 0.25f;
    }

    name_ = name;
    category_ = category;
    modified_ = modified;
    browserOpen_ = browserOpen;
    repaint();
}

bool PresetPillButton::tickAnimation(float dtSec)
{
    const float tgtHover = (isEnabled() && (isMouseOver() || browserOpen_)) ? 1.0f : 0.0f;
    const float nh = ui::dampTowards(hoverAnim_, tgtHover, 15.0f, dtSec);
    const float ns = ui::dampTowards(slideAnim_, 1.0f, 18.0f, dtSec);
    const bool dirty = (nh != hoverAnim_) || (ns != slideAnim_);
    if (dirty)
    {
        hoverAnim_ = nh;
        slideAnim_ = ns;
        if (slideAnim_ >= 0.9995f)
        {
            slideAnim_ = 1.0f;
            prevName_.clear();
        }
        repaint();
    }
    return dirty;
}

void PresetPillButton::paintButton(juce::Graphics& g,
                                   bool /*shouldDrawButtonAsHighlighted*/,
                                   bool shouldDrawButtonAsDown)
{
    const auto area = getLocalBounds().toFloat().reduced(1.0f);
    const float rad = area.getHeight() * 0.48f;
    const bool enabled = isEnabled();

    if (enabled && (browserOpen_ || hoverAnim_ > 0.02f))
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent,
                             browserOpen_ ? 0.44f : (0.20f * hoverAnim_), 4.5f);

    g.setColour(shouldDrawButtonAsDown
                    ? ui::colours::well
                    : ui::colours::well.brighter(0.06f + 0.09f * hoverAnim_));
    g.fillRoundedRectangle(area, rad);

    if (enabled)
        ui::drawSpecularTopEdge(g, area, 12.0f, 0.07f + 0.09f * hoverAnim_);

    const auto borderCol = !enabled
                               ? ui::colours::border.withAlpha(0.32f)
                               : (browserOpen_
                                      ? ui::colours::accent.withAlpha(0.86f)
                                      : ui::colours::border.withAlpha(0.56f).interpolatedWith(
                                            ui::colours::accent.withAlpha(0.62f), hoverAnim_));
    g.setColour(borderCol);
    g.drawRoundedRectangle(area, rad, browserOpen_ ? 1.1f : 0.85f);

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.48f, 3.5f);

    auto inner = area.reduced(13.0f, 0.0f);
    ui::drawChevronIcon(g, inner.removeFromRight(12.0f), browserOpen_,
                        enabled ? ui::colours::textMuted : ui::colours::textDim);
    inner.removeFromLeft(12.0f); // optical balance opposite right chevron for centered title

    const float ease = ui::easeOutCubic(slideAnim_);
    const float travel = (slideDir_ != 0) ? (20.0f * static_cast<float>(slideDir_)) : 0.0f;
    const auto titleFont = ui::makeSemiBoldFont(13.0f, 0.025f);
    const auto textColour = enabled
                                ? (modified_ ? ui::colours::accentText : ui::colours::textPrimary)
                                : ui::colours::textDim;
    g.setFont(titleFont);

    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(inner.toNearestInt());

        if (prevName_.isNotEmpty() && slideAnim_ < 0.996f)
        {
            const auto outR = inner.translated(-travel * ease, 0.0f);
            g.setColour(ui::colours::textMuted.withAlpha((1.0f - ease) * 0.68f));
            g.drawText(prevName_, outR, juce::Justification::centred, true);
        }

        const auto inR = inner.translated(travel * (1.0f - ease), 0.0f);
        g.setColour(textColour.withAlpha(0.25f + 0.75f * ease));
        g.drawText(name_, inR, juce::Justification::centred, true);

        if (modified_ && enabled)
        {
            const float nameW = std::min(inner.getWidth() - 12.0f,
                                         juce::TextLayout::getStringWidth(titleFont, name_));
            const float dx = inR.getCentreX() + nameW * 0.5f + 6.5f;
            const float dy = inner.getCentreY();
            if (dx < inner.getRight() - 2.0f)
            {
                g.setColour(ui::colours::accent.withAlpha(0.32f * ease));
                g.fillEllipse(dx - 3.4f, dy - 3.4f, 6.8f, 6.8f);
                g.setColour(ui::colours::accentText.withAlpha(ease));
                g.fillEllipse(dx - 1.7f, dy - 1.7f, 3.4f, 3.4f);
            }
        }
    }
}

// ==============================================================================
// ChevronToggleButton
// ==============================================================================
ChevronToggleButton::ChevronToggleButton(const juce::String& label)
    : juce::Button(label),
      label_(label)
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void ChevronToggleButton::setExpanded(bool expanded)
{
    if (expanded_ != expanded)
    {
        expanded_ = expanded;
        repaint();
    }
}

void ChevronToggleButton::setBadgeText(const juce::String& badge)
{
    if (badge_ != badge)
    {
        badge_ = badge;
        repaint();
    }
}

bool ChevronToggleButton::tickAnimation(float dtSec)
{
    const float tgtHover = (isEnabled() && isMouseOver()) ? 1.0f : 0.0f;
    const float tgtExp = expanded_ ? 1.0f : 0.0f;
    const float nh = ui::dampTowards(hoverAnim_, tgtHover, 16.0f, dtSec);
    const float ne = ui::dampTowards(expandAnim_, tgtExp, 18.0f, dtSec);
    const bool dirty = (nh != hoverAnim_) || (ne != expandAnim_);
    if (dirty)
    {
        hoverAnim_ = nh;
        expandAnim_ = ne;
        repaint();
    }
    return dirty;
}

void ChevronToggleButton::paintButton(juce::Graphics& g,
                                      bool /*shouldDrawButtonAsHighlighted*/,
                                      bool shouldDrawButtonAsDown)
{
    const auto area = getLocalBounds().toFloat().reduced(0.8f);
    const bool enabled = isEnabled();
    const float rad = area.getHeight() * 0.48f;

    if (enabled && expanded_)
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.24f, 3.6f);

    juce::Colour bg = expanded_
                          ? ui::colours::accent.withAlpha(0.15f + 0.05f * hoverAnim_)
                          : (shouldDrawButtonAsDown
                                 ? ui::colours::surfaceAlt
                                 : ui::colours::well.brighter(0.04f).interpolatedWith(
                                       ui::colours::surfaceHover, hoverAnim_ * 0.80f));
    if (!enabled)
        bg = ui::colours::well.withAlpha(0.55f);

    g.setColour(bg);
    g.fillRoundedRectangle(area, rad);
    g.setColour(!enabled
                    ? ui::colours::border.withAlpha(0.30f)
                    : (expanded_
                           ? ui::colours::accent.withAlpha(0.70f)
                           : ui::colours::border.withAlpha(0.46f).interpolatedWith(
                                 ui::colours::borderLight, hoverAnim_)));
    g.drawRoundedRectangle(area, rad, 0.85f);

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.42f, 3.0f);

    const auto textCol = !enabled
                             ? ui::colours::textDim
                             : (expanded_
                                    ? ui::colours::accentText
                                    : ui::colours::textLabel.interpolatedWith(
                                          ui::colours::textPrimary, hoverAnim_));
    auto inner = area.reduced(10.0f, 0.0f);
    const auto chevArea = inner.removeFromRight(10.0f);

    const auto cc = chevArea.getCentre();
    const float hw = 3.4f;
    const float tipOff = (1.0f - 2.0f * expandAnim_) * 2.0f;
    juce::Path cp;
    cp.startNewSubPath(cc.x - hw, cc.y - tipOff);
    cp.lineTo(cc.x, cc.y + tipOff);
    cp.lineTo(cc.x + hw, cc.y - tipOff);
    g.setColour(textCol);
    g.strokePath(cp, juce::PathStrokeType(1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

    const juce::String caption = badge_.isEmpty()
                                     ? label_.toUpperCase()
                                     : (label_.toUpperCase() + " " + badge_);
    g.setColour(textCol);
    g.setFont(ui::makeTrackedLabelFont(8.4f, true));
    g.drawText(caption, inner, juce::Justification::centredLeft, false);
}

// ==============================================================================
// MacroKnob (minimal orbital sculpted knob, tabular mono pill, zero blue ring)
// ==============================================================================
MacroKnob::MacroKnob(const juce::String& labelText,
                     double minVal,
                     double maxVal,
                     double step,
                     double defaultVal,
                     FormatFn formatter,
                     const juce::String& tooltipText,
                     PresetValueFn presetValueGetter,
                     std::optional<juce::Colour> accentOverride)
    : labelText_(labelText),
      defaultVal_(defaultVal),
      formatter_(std::move(formatter)),
      accentCol_(accentOverride.value_or(ui::colours::accent)),
      contextMenu_(slider_, labelText, defaultVal, formatter_, std::move(presetValueGetter))
{
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider_.setRange(minVal, maxVal, step);
    slider_.setValue(defaultVal, juce::dontSendNotification);
    slider_.setDoubleClickReturnValue(true, defaultVal);
    slider_.setVelocityBasedMode(false);
    slider_.setMouseDragSensitivity(155);
    slider_.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    slider_.setTooltip(tooltipText + " (Double-click or right-click to reset; hold Shift for fine adjust.)");
    slider_.setWantsKeyboardFocus(true);
    // CRITICAL: zero mouse-click focus capture -> zero blue focus ring when dragging!
    slider_.setMouseClickGrabsKeyboardFocus(false);

    const float initNorm = static_cast<float>(std::clamp(slider_.valueToProportionOfLength(defaultVal), 0.0, 1.0));
    animNorm_ = initNorm;
    targetNorm_ = initNorm;
    slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
    slider_.getProperties().set(ui::kHoverAnimProp, 0.0);
    slider_.getProperties().set(ui::kDragAnimProp, 0.0);
    slider_.getProperties().set(ui::kRippleAnimProp, 0.0);
    if (accentOverride.has_value())
        slider_.getProperties().set(ui::kKnobAccentProp, static_cast<juce::int64>(accentOverride->getARGB()));

    slider_.onValueChange = [this]
    {
        const double v = slider_.getValue();
        const float nextNorm = static_cast<float>(std::clamp(slider_.valueToProportionOfLength(v), 0.0, 1.0));
        const float jump = std::abs(nextNorm - targetNorm_);
        targetNorm_ = nextNorm;
        if (!slider_.isMouseButtonDown() && jump > 0.04f && std::abs(v - defaultVal_) < 1e-4)
        {
            triggerResetRipple();
        }
        valueLabel_.setText(formatter_(v), juce::dontSendNotification);
        if (onValueChanged)
            onValueChanged(v);
    };
    addAndMakeVisible(slider_);

    valueLabel_.setJustificationType(juce::Justification::centred);
    valueLabel_.setFont(ui::makeMonoFont(10.4f, 0.01f));
    valueLabel_.setColour(juce::Label::textColourId, ui::colours::textMuted);
    valueLabel_.setText(formatter_(defaultVal), juce::dontSendNotification);
    valueLabel_.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(valueLabel_);
}

void MacroKnob::setValueSilently(double value, bool animate)
{
    slider_.setValue(value, juce::dontSendNotification);
    const float nextNorm = static_cast<float>(std::clamp(slider_.valueToProportionOfLength(slider_.getValue()), 0.0, 1.0));
    if (animate && std::abs(nextNorm - targetNorm_) > 0.14f)
        triggerResetRipple();
    targetNorm_ = nextNorm;
    if (!animate)
    {
        animNorm_ = targetNorm_;
        slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
    }
    valueLabel_.setText(formatter_(slider_.getValue()), juce::dontSendNotification);
}

void MacroKnob::setKnobEnabled(bool enabled)
{
    enabled_ = enabled;
    slider_.setEnabled(enabled);
    valueLabel_.setColour(juce::Label::textColourId,
                          enabled ? ui::colours::textMuted : ui::colours::textDim);
    repaint();
}

void MacroKnob::setPresetReferenceValue(std::optional<double> presetValue)
{
    if (!presetValue.has_value())
        slider_.getProperties().remove(ui::kPresetNormProp);
    else
        slider_.getProperties().set(ui::kPresetNormProp,
                                    std::clamp(slider_.valueToProportionOfLength(*presetValue), 0.0, 1.0));
    slider_.repaint();
}

void MacroKnob::triggerResetRipple()
{
    rippleActive_ = true;
    rippleAnim_ = 0.01f;
}

juce::Point<float> MacroKnob::getDialCentreInParent() const noexcept
{
    const auto sb = slider_.getBounds();
    return { static_cast<float>(getX() + sb.getCentreX()),
             static_cast<float>(getY() + sb.getCentreY()) };
}

bool MacroKnob::tickAnimation(float dtSec)
{
    const bool dragging = enabled_ && slider_.isMouseButtonDown();
    // Ultra-responsive sub-step chase while dragging eliminates coarse notch jumps
    // (e.g. PITCH integer semitones); graceful motorized glide on presets & resets.
    const float normSpeed = dragging ? 42.0f : 15.0f;
    const float nextNorm = ui::dampTowards(animNorm_, targetNorm_, normSpeed, dtSec);
    const float tgtHover = (enabled_ && slider_.isMouseOverOrDragging()) ? 1.0f : 0.0f;
    const float tgtDrag = dragging ? 1.0f : 0.0f;
    const float nextHover = ui::dampTowards(hoverAnim_, tgtHover, 14.0f, dtSec);
    const float nextDrag = ui::dampTowards(dragAnim_, tgtDrag, 22.0f, dtSec);

    bool rippleDirty = false;
    if (rippleActive_)
    {
        rippleAnim_ += dtSec * 2.3f;
        if (rippleAnim_ >= 1.0f)
        {
            rippleAnim_ = 0.0f;
            rippleActive_ = false;
        }
        slider_.getProperties().set(ui::kRippleAnimProp, static_cast<double>(rippleAnim_));
        rippleDirty = true;
    }

    const bool normChanged = (nextNorm != animNorm_);
    const bool interactChanged = (nextHover != hoverAnim_) || (nextDrag != dragAnim_);
    if (normChanged || interactChanged || rippleDirty)
    {
        animNorm_ = nextNorm;
        hoverAnim_ = nextHover;
        dragAnim_ = nextDrag;
        slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
        slider_.getProperties().set(ui::kHoverAnimProp, static_cast<double>(hoverAnim_));
        slider_.getProperties().set(ui::kDragAnimProp, static_cast<double>(dragAnim_));

        if (interactChanged)
        {
            if (enabled_)
            {
                const auto hiCol = accentCol_.interpolatedWith(ui::colours::textPrimary, 0.35f);
                valueLabel_.setColour(juce::Label::textColourId,
                                      ui::colours::textMuted.interpolatedWith(ui::colours::textPrimary, hoverAnim_ * 0.85f)
                                          .interpolatedWith(hiCol, dragAnim_));
            }
            repaint();
        }
        else
        {
            slider_.repaint();
        }
    }
    return interactChanged;
}

void MacroKnob::resized()
{
    auto r = getLocalBounds();
    valueLabel_.setBounds(r.removeFromBottom(16));
    r.removeFromBottom(13); // crisp uppercase label sits right under dial
    const int d = juce::jmin(r.getWidth(), r.getHeight());
    slider_.setBounds(r.withSizeKeepingCentre(d, d));
}

void MacroKnob::paint(juce::Graphics& g)
{
    auto r = getLocalBounds();
    const auto valArea = r.removeFromBottom(16).toFloat();
    const auto lblArea = r.removeFromBottom(13);

    // Floating elevated frosted value pill on hover / drag
    if (enabled_ && (hoverAnim_ > 0.02f || dragAnim_ > 0.02f))
    {
        const float w = 52.0f + dragAnim_ * 9.0f;
        const auto vb = valArea.withSizeKeepingCentre(w, 15.0f);
        if (dragAnim_ > 0.04f)
            ui::drawSoftGlowRect(g, vb, 7.5f, accentCol_, 0.30f * dragAnim_, 3.2f);
        g.setColour(accentCol_.withAlpha(0.10f * hoverAnim_ + 0.14f * dragAnim_));
        g.fillRoundedRectangle(vb, 7.5f);
        if (dragAnim_ > 0.04f)
        {
            g.setColour(accentCol_.withAlpha(0.55f * dragAnim_));
            g.drawRoundedRectangle(vb, 7.5f, 0.75f);
        }
    }

    const float labelBoost = std::max(hoverAnim_ * 0.65f, dragAnim_);
    g.setColour(enabled_
                    ? ui::colours::textPrimary.withAlpha(0.86f).interpolatedWith(
                          accentCol_.interpolatedWith(juce::Colours::white, 0.4f), labelBoost)
                    : ui::colours::textDim);
    g.setFont(ui::makeOrbitronLabelFont(8.8f, 0.11f, false));
    g.drawText(labelText_, lblArea, juce::Justification::centred, false);
}

// ==============================================================================
// RiseItAudioProcessorEditor (v4 Orbital Center-Stage Single-Flow UI)
// ==============================================================================
RiseItAudioProcessorEditor::RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef)
    : AudioProcessorEditor(&processorRef),
      processor_(processorRef),
      presetPrevBtn_("PrevPreset", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float)
                     { ui::drawChevronHorizontal(g, r, true, c); }),
      presetNextBtn_("NextPreset", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float)
                     { ui::drawChevronHorizontal(g, r, false, c); }),
      settingsBtn_("Settings", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float angle)
                   { ui::drawGearIconRotated(g, r, c, angle); }),
      clearBtn_("ClearSource", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float)
                { ui::drawCloseIcon(g, r, c); }),
      barsBar_({ "1", "2", "4", "8", "16" }, ui::colours::accent,
               ui::BacklitSegmentBar::Style::SolidAccent, true),
      modeBar_({ "Stretch", "Tape" }, ui::colours::accent,
               ui::BacklitSegmentBar::Style::SubtleGlass, false),
      endBar_({ "Cut", "Ring" }, ui::colours::accent,
              ui::BacklitSegmentBar::Style::SubtleGlass, false),
      noiseBar_({ "Off", "White", "Pink" }, ui::colours::accent,
                ui::BacklitSegmentBar::Style::SubtleGlass, false),
      morphModeBar_({ "Off", "A", "Blend", "B" }, colours::accent,
                    BacklitSegmentBar::Style::SubtleGlass, false),
      batchBar_({ "1x", "3x", "5x" }, ui::colours::accent,
                ui::BacklitSegmentBar::Style::SubtleGlass, true),
      reRenderIconBtn_("ReRenderQuick", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float angle)
                       { ui::drawRefreshIcon(g, r, c, angle); }),
      revealBtn_("RevealFolder", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float)
                 { ui::drawFolderIcon(g, r, c); })
{
    setOpaque(true);
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);

    // ---- Airy Header ----
    presetPrevBtn_.setSubtleFrameless(true);
    presetPrevBtn_.setTooltip("Previous factory preset.");
    presetPrevBtn_.onClick = [this] { stepFactoryPreset(-1); };
    addAndMakeVisible(presetPrevBtn_);

    presetPillBtn_.onClick = [this] { togglePresetBrowser(); };
    addAndMakeVisible(presetPillBtn_);

    presetNextBtn_.setSubtleFrameless(true);
    presetNextBtn_.setTooltip("Next factory preset.");
    presetNextBtn_.onClick = [this] { stepFactoryPreset(1); };
    addAndMakeVisible(presetNextBtn_);

    bpmSlider_.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider_.setRange(kMinBpm, kMaxBpm, 0.1);
    bpmSlider_.setValue(kDefaultBpm, juce::dontSendNotification);
    bpmSlider_.setDoubleClickReturnValue(true, kDefaultBpm);
    bpmSlider_.setTextValueSuffix(" BPM");
    bpmSlider_.setNumDecimalPlacesToDisplay(1);
    bpmSlider_.setTooltip("Project tempo (40..240 BPM). Turn off SYNC to edit manually.");
    bpmSlider_.setWantsKeyboardFocus(true);
    bpmSlider_.setMouseClickGrabsKeyboardFocus(false);
    bpmSlider_.setColour(juce::Slider::textBoxTextColourId, ui::colours::textPrimary);
    bpmSlider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    bpmSlider_.setColour(juce::Slider::trackColourId, juce::Colours::transparentBlack);
    bpmSlider_.onValueChange = [this]
    {
        if (!snapshot_.syncToHostBpm)
            processor_.setManualBpm(bpmSlider_.getValue());
    };
    addAndMakeVisible(bpmSlider_);
    attachContextMenu(bpmSlider_, "Manual BPM", kDefaultBpm,
                      [](double v) { return juce::String(v, 1) + " BPM"; });

    bpmSyncBtn_.setClickingTogglesState(true);
    bpmSyncBtn_.setMouseClickGrabsKeyboardFocus(false);
    bpmSyncBtn_.setTooltip("Sync length to FL Studio host tempo. Click to switch to manual BPM.");
    bpmSyncBtn_.onClick = [this] { processor_.setSyncToHostBpm(bpmSyncBtn_.getToggleState()); };
    addAndMakeVisible(bpmSyncBtn_);

    settingsBtn_.setSubtleFrameless(true);
    settingsBtn_.setRotationAngles(0.32f, std::numbers::pi_v<float> * 0.25f);
    settingsBtn_.setTooltip("Settings: Export Folder, Sample Rate, UI Scale & Keyboard Shortcuts.");
    settingsBtn_.onClick = [this]
    {
        if (presetBrowser_.isOpenOrAnimating())
            presetBrowser_.closeAnimated();
        if (settingsOverlay_.isOpenOrAnimating())
        {
            settingsOverlay_.closeAnimated();
        }
        else
        {
            const auto snap = processor_.getUiSnapshot();
            settingsOverlay_.syncFromSettings(snap.settings,
                                              snap.resolvedExportDir,
                                              RiseItAudioProcessor::getDefaultSettingsPath());
            settingsOverlay_.openAnimated();
        }
        settingsBtn_.setToggleState(settingsOverlay_.isOpenOrAnimating(), juce::dontSendNotification);
    };
    addAndMakeVisible(settingsBtn_);

    // ---- Wide Obsidian Drop-Zone & Oscilloscope Waveform ----
    waveformView_.onRegionChanged = [this](double startSec, double endSec)
    {
        processor_.setRegion(startSec, endSec);
    };
    waveformView_.onBrowseRequested = [this] { openBrowseDialog(); };
    waveformView_.onClearRequested = [this] { processor_.clearSource(); };
    waveformView_.onPreviewSourceRequested = [this] { processor_.togglePreview(true); };
    addAndMakeVisible(waveformView_);

    browseBtn_.setMouseClickGrabsKeyboardFocus(false);
    browseBtn_.setTooltip("Replace source audio file (Ctrl+O).");
    browseBtn_.setColour(juce::TextButton::buttonColourId, ui::colours::surfaceAlt.withAlpha(0.75f));
    browseBtn_.onClick = [this] { openBrowseDialog(); };
    addChildComponent(browseBtn_);

    clearBtn_.setTooltip("Clear current source sample.");
    clearBtn_.onClick = [this] { processor_.clearSource(); };
    addChildComponent(clearBtn_);

    // ---- Calm Single Timing Line: BARS ----
    barsBar_.setTooltip("Riser build length in musical bars (Shortcuts: keys 1-5).");
    barsBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kBarChoices.size()))
            return;
        const int bars = kBarChoices[static_cast<std::size_t>(idx)];
        processor_.mutateParams([bars](dsp::RenderParams& p) { p.bars = bars; },
                                "Length changed. Re-render required.", false);
    };
    addAndMakeVisible(barsBar_);

    // ---- Giant Centerpiece Hero INTENSITY Orb ----
    intensityOrb_ = std::make_unique<ui::HeroIntensityOrb>(
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->intensity * 100.0);
            return std::nullopt;
        });
    intensityOrb_->onValueChanged = [this](double pct)
    {
        waveformView_.setCurvePreview(snapshot_.params.curve,
                                      snapshot_.params.curveBend,
                                      pct * 0.01,
                                      snapshot_.params.filterAmount,
                                      snapshot_.params.pitchEndSemitones,
                                      true);
        processor_.mutateParams([pct](dsp::RenderParams& p) { p.intensity = pct * 0.01; },
                                "Intensity changed. Re-render required.");
    };
    addAndMakeVisible(*intensityOrb_);

    // ---- 6 Orbital Satellite Knobs (Left: PITCH, STUTTER, FILTER | Right: SPACE, WIDTH, LEVEL) ----
    pitchKnob_ = std::make_unique<MacroKnob>(
        "PITCH", -24.0, 24.0, 1.0, 0.0, formatSemitones,
        "End pitch offset (-24..+24 st). 0 st = pure in-key reverse reverb; non-zero adds Stretch or Tape sweep.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->pitchEndSemitones);
            return std::nullopt;
        });
    pitchKnob_->onValueChanged = [this](double v)
    {
        waveformView_.setCurvePreview(snapshot_.params.curve,
                                      snapshot_.params.curveBend,
                                      snapshot_.params.intensity,
                                      snapshot_.params.filterAmount,
                                      v,
                                      true);
        processor_.mutateParams([v](dsp::RenderParams& p) { p.pitchEndSemitones = v; },
                                "Pitch changed. Re-render required.");
    };
    addAndMakeVisible(*pitchKnob_);

    stutterKnob_ = std::make_unique<MacroKnob>(
        "STUTTER", 0.0, 100.0, 1.0, 0.0,
        [](double v) { return (v < 0.5) ? juce::String("Off") : formatPercent(v); },
        "Tempo-locked accelerating stutter roll (1/4 up to 1/64). 0% = clean bypass.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->stutterAmount * 100.0);
            return std::nullopt;
        });
    stutterKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.stutterAmount = v * 0.01; },
                                "Stutter changed. Re-render required.");
    };
    addAndMakeVisible(*stutterKnob_);

    // Subtle coral tint matches the Filter sweep curve inside the oscilloscope!
    filterKnob_ = std::make_unique<MacroKnob>(
        "FILTER", 0.0, 100.0, 1.0, 50.0, formatPercent,
        "Combined high-pass + low-pass tension sweep depth (coral curve in waveform).",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->filterAmount * 100.0);
            return std::nullopt;
        },
        ui::colours::curveAlt);
    filterKnob_->onValueChanged = [this](double v)
    {
        waveformView_.setCurvePreview(snapshot_.params.curve,
                                      snapshot_.params.curveBend,
                                      snapshot_.params.intensity,
                                      v * 0.01,
                                      snapshot_.params.pitchEndSemitones,
                                      true);
        processor_.mutateParams([v](dsp::RenderParams& p) { p.filterAmount = v * 0.01; },
                                "Filter changed. Re-render required.");
    };
    addAndMakeVisible(*filterKnob_);

    spaceKnob_ = std::make_unique<MacroKnob>(
        "SPACE", 0.0, 100.0, 1.0, 0.0,
        [](double v) { return (v < 0.5) ? juce::String("Off") : formatPercent(v); },
        "Reverb + tempo-synced delay wash growing toward the drop. 0% = dry.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->spaceAmount * 100.0);
            return std::nullopt;
        });
    spaceKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.spaceAmount = v * 0.01; },
                                "Space changed. Re-render required.");
    };
    addAndMakeVisible(*spaceKnob_);

    widthKnob_ = std::make_unique<MacroKnob>(
        "WIDTH", 0.0, 100.0, 1.0, 0.0,
        [](double v) { return (v < 0.5) ? juce::String("Neutral") : formatPercent(v); },
        "M/S stereo width bloom from tight start to wide climax (<120 Hz mono safe).",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->widthAmount * 100.0);
            return std::nullopt;
        });
    widthKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.widthAmount = v * 0.01; },
                                "Width changed. Re-render required.");
    };
    addAndMakeVisible(*widthKnob_);

    levelKnob_ = std::make_unique<MacroKnob>(
        "LEVEL", 0.0, 150.0, 1.0, 100.0, formatPercent,
        "Output gain before the downward-only -1.0 dBTP true-peak safety limiter.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->level * 100.0);
            return std::nullopt;
        });
    levelKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.level = v * 0.01; },
                                "Level changed. Re-render required.");
    };
    addAndMakeVisible(*levelKnob_);

    // ---- Whisper-Quiet Inline Switches ----
    modeBar_.setTooltip("Mode: Stretch preserves timing while climbing; Tape couples speed + pitch.");
    modeBar_.onSelectionChanged = [this](int idx)
    {
        const auto m = (idx == 1) ? dsp::RiserMode::Tape : dsp::RiserMode::Stretch;
        processor_.mutateParams([m](dsp::RenderParams& p) { p.mode = m; },
                                "Mode changed. Re-render required.");
    };
    addAndMakeVisible(modeBar_);

    endBar_.setTooltip("End: Cut stops cleanly on the downbeat; Ring adds a decaying reverb/delay tail.");
    endBar_.onSelectionChanged = [this](int idx)
    {
        const auto eb = (idx == 1) ? EndBehavior::Ring : EndBehavior::Cut;
        processor_.mutateParams([eb](dsp::RenderParams& p) { p.endBehavior = eb; },
                                "End behavior changed. Re-render required.");
    };
    addAndMakeVisible(endBar_);

    // Sleek inline draggable pill for Ring tail (appears quietly next to Cut|Ring without shifting knobs!)
    tailSlider_.setSliderStyle(juce::Slider::LinearBar);
    tailSlider_.setRange(0.5, 4.0, 0.1);
    tailSlider_.setValue(1.5, juce::dontSendNotification);
    tailSlider_.setDoubleClickReturnValue(true, 1.5);
    tailSlider_.setTextValueSuffix("s");
    tailSlider_.setNumDecimalPlacesToDisplay(1);
    tailSlider_.setTooltip("Ring tail length after the downbeat (0.5..4.0 s). Drag or double-click.");
    tailSlider_.setWantsKeyboardFocus(true);
    tailSlider_.setMouseClickGrabsKeyboardFocus(false);
    tailSlider_.setColour(juce::Slider::textBoxTextColourId, ui::colours::accentText);
    tailSlider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    tailSlider_.setColour(juce::Slider::trackColourId, juce::Colours::transparentBlack);
    tailSlider_.onValueChange = [this]
    {
        const double t = tailSlider_.getValue();
        processor_.mutateParams([t](dsp::RenderParams& p) { p.tailSec = t; },
                                "Tail length changed. Re-render required.");
    };
    addChildComponent(tailSlider_);
    attachContextMenu(tailSlider_, "Ring Tail", 1.5, formatTailSec,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams())
                              return pp->tailSec;
                          return std::nullopt;
                      });

    noiseBar_.setTooltip("Noise layer rising toward the drop (Off / White / Pink).");
    noiseBar_.onSelectionChanged = [this](int idx)
    {
        processor_.mutateParams([idx](dsp::RenderParams& p)
        {
            p.noiseEnabled = (idx > 0);
            if (idx == 1) p.noiseType = dsp::NoiseType::White;
            else if (idx == 2) p.noiseType = dsp::NoiseType::Pink;
        }, "Noise layer changed. Re-render required.");
    };
    addAndMakeVisible(noiseBar_);

    // ---- Preset Morphing (A <-> Blend <-> B) ----
    morphSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    morphSlider_.setRange(0.0, 100.0, 1.0);
    morphSlider_.setValue(0.0, juce::dontSendNotification);
    morphSlider_.setTextValueSuffix(" %");
    morphSlider_.setNumDecimalPlacesToDisplay(0);
    morphSlider_.setTooltip("Morph between factory preset A and preset B (0% = A, 100% = B).");
    morphSlider_.onValueChange = [this]
    {
        const float m = static_cast<float>(morphSlider_.getValue());
        if (std::abs(m - morphPercent_) < 0.5f)
            return;
        morphPercent_ = m;
        morphActive_ = (morphPercent_ > 1.0f);
        applyMorphParams();
    };
    addAndMakeVisible(morphSlider_);

    morphModeBar_.setTooltip("Morph mode: Off = no morph, A = preset A only, Blend = interpolate, B = preset B only.");
    morphModeBar_.onSelectionChanged = [this](int idx)
    {
        if (idx == 0) { morphSlider_.setValue(0.0, juce::dontSendNotification); morphPercent_ = 0.0f; morphActive_ = false; }
        else if (idx == 1) { morphSlider_.setValue(0.0, juce::dontSendNotification); morphPercent_ = 0.0f; morphActive_ = false; }
        else if (idx == 2) { /* keep current morphSlider_ value, morphActive_ = morphPercent > 1 */ morphActive_ = (morphPercent_ > 1.0f); }
        else if (idx == 3) { morphSlider_.setValue(100.0, juce::dontSendNotification); morphPercent_ = 100.0f; morphActive_ = true; }
        applyMorphParams();
    };
    addAndMakeVisible(morphModeBar_);

    advancedToggleBtn_.setTooltip("Show/hide fine-tuning controls: Reverse-Reverb slice/tone/shimmer, curves, filter Hz, stutter, space, batch & seed (Shortcut: A).");
    advancedToggleBtn_.onClick = [this] { toggleAdvancedDrawer(); };
    addAndMakeVisible(advancedToggleBtn_);

    // ---- Expandable Advanced Drawer (4 Organized Rows: Reverse-Reverb Base + Curve/Filter/Space) ----
    setupMiniSlider(sliceSecSlider_, 0.20, 2.00, 0.05, 0.75, "s",
                    "Auto-slice length captured from the start of your sample before heavy reverb & reverse (0.20..2.00 s).", 44);
    sliceSecSlider_.setNumDecimalPlacesToDisplay(2);
    sliceSecSlider_.onValueChange = [this]
    {
        const double sec = sliceSecSlider_.getValue();
        waveformView_.setAutoSliceSettings(sec, snapshot_.params.skipLeadingSilence);
        processor_.mutateParams([sec](dsp::RenderParams& p) { p.sliceSec = sec; },
                                "Slice length changed. Re-render required.");
    };
    addChildComponent(sliceSecSlider_);
    attachContextMenu(sliceSecSlider_, "Reverse Slice", 0.75, [](double v) { return juce::String(v, 2) + " s"; });

    setupMiniSlider(revToneSlider_, 0.0, 100.0, 1.0, 62.0, "%",
                    "Brightness / damping of the heavy 100%-wet pre-reverse reverb cloud (0% warm dark .. 100% airy glass).", 38);
    revToneSlider_.onValueChange = [this]
    {
        const double t = revToneSlider_.getValue() * 0.01;
        processor_.mutateParams([t](dsp::RenderParams& p) { p.revTone = t; },
                                "Reverb tone changed. Re-render required.");
    };
    addChildComponent(revToneSlider_);
    attachContextMenu(revToneSlider_, "Reverb Tone", 62.0, formatPercent);

    setupMiniSlider(revShimmerSlider_, 0.0, 100.0, 1.0, 0.0, "%",
                    "Angelic octave-up (+12 st) shimmer blended into the reverse-reverb tank.", 38);
    revShimmerSlider_.onValueChange = [this]
    {
        const double sh = revShimmerSlider_.getValue() * 0.01;
        processor_.mutateParams([sh](dsp::RenderParams& p) { p.revShimmer = sh; },
                                "Shimmer changed. Re-render required.");
    };
    addChildComponent(revShimmerSlider_);
    attachContextMenu(revShimmerSlider_, "Reverb Shimmer", 0.0, formatPercent);

    setupMiniSlider(revDensitySlider_, 20.0, 100.0, 1.0, 62.0, "%",
                    "Reverse-reverb tail sustain fullness across bars (low = steep last-beat suction, high = huge cathedral wall).", 38);
    revDensitySlider_.onValueChange = [this]
    {
        const double d = revDensitySlider_.getValue() * 0.01;
        processor_.mutateParams([d](dsp::RenderParams& p) { p.revDensity = d; },
                                "Tail density changed. Re-render required.");
    };
    addChildComponent(revDensitySlider_);
    attachContextMenu(revDensitySlider_, "Tail Density", 62.0, formatPercent);

    skipSilenceBtn_.setMouseClickGrabsKeyboardFocus(false);
    skipSilenceBtn_.setClickingTogglesState(true);
    skipSilenceBtn_.setTooltip("Automatically skip quiet lead-in silence before slicing the first syllable or transient.");
    skipSilenceBtn_.onClick = [this]
    {
        const bool skip = skipSilenceBtn_.getToggleState();
        skipSilenceBtn_.setButtonText(skip ? "Skip Silence" : "From Start");
        waveformView_.setAutoSliceSettings(snapshot_.params.sliceSec, skip);
        processor_.mutateParams([skip](dsp::RenderParams& p) { p.skipLeadingSilence = skip; },
                                "Silence skip changed. Re-render required.");
    };
    addChildComponent(skipSilenceBtn_);

    curveBox_.setMouseClickGrabsKeyboardFocus(false);
    curveBox_.addItem("Linear", 1);
    curveBox_.addItem("Exponential", 2);
    curveBox_.addItem("S-Curve", 3);
    curveBox_.setTooltip("Global automation curve shaping all sweep lanes.");
    curveBox_.onChange = [this]
    {
        const int id = curveBox_.getSelectedId();
        const auto ct = (id == 1) ? dsp::CurveType::Linear
                                  : (id == 3 ? dsp::CurveType::SCurve : dsp::CurveType::Exponential);
        waveformView_.setCurvePreview(ct, snapshot_.params.curveBend, snapshot_.params.intensity,
                                      snapshot_.params.filterAmount, snapshot_.params.pitchEndSemitones, true);
        processor_.mutateParams([ct](dsp::RenderParams& p) { p.curve = ct; },
                                "Curve changed. Re-render required.");
    };
    addChildComponent(curveBox_);

    setupMiniSlider(bendSlider_, -1.0, 1.0, 0.05, 0.0, "",
                    "Curve bend concavity (-1.0 late rush .. +1.0 early lift).", 38);
    bendSlider_.setNumDecimalPlacesToDisplay(2);
    bendSlider_.onValueChange = [this]
    {
        const double b = bendSlider_.getValue();
        waveformView_.setCurvePreview(snapshot_.params.curve, b, snapshot_.params.intensity,
                                      snapshot_.params.filterAmount, snapshot_.params.pitchEndSemitones, true);
        processor_.mutateParams([b](dsp::RenderParams& p) { p.curveBend = b; },
                                "Curve bend changed. Re-render required.");
    };
    addChildComponent(bendSlider_);
    attachContextMenu(bendSlider_, "Curve Bend", 0.0, [](double v) { return juce::String(v, 2); });

    setupMiniSlider(pitchStartSlider_, -24.0, 24.0, 1.0, 0.0, "st",
                    "Starting pitch offset in semitones (-24..+24 st).", 38);
    pitchStartSlider_.onValueChange = [this]
    {
        const double st = pitchStartSlider_.getValue();
        processor_.mutateParams([st](dsp::RenderParams& p) { p.pitchStartSemitones = st; },
                                "Pitch start changed. Re-render required.");
    };
    addChildComponent(pitchStartSlider_);
    attachContextMenu(pitchStartSlider_, "Pitch Start", 0.0, formatSemitones);

    setupMiniSlider(resonanceSlider_, 0.0, 88.0, 1.0, 15.0, "%",
                    "Filter resonance (0..88%, gain-compensated).", 38);
    resonanceSlider_.onValueChange = [this]
    {
        const double r = resonanceSlider_.getValue() * 0.01;
        processor_.mutateParams([r](dsp::RenderParams& p) { p.resonance = r; },
                                "Resonance changed. Re-render required.");
    };
    addChildComponent(resonanceSlider_);
    attachContextMenu(resonanceSlider_, "Resonance", 15.0, formatPercent);

    batchBar_.setTooltip("Deterministic seeded variations generated per render (1x, 3x, or 5x).");
    batchBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kBatchChoices.size()))
            return;
        const int cnt = kBatchChoices[static_cast<std::size_t>(idx)];
        processor_.mutateParams([cnt](dsp::RenderParams& p) { p.batchCount = cnt; },
                                "Batch count changed. Re-render required.", false);
    };
    addChildComponent(batchBar_);

    setupMiniSlider(seedSlider_, 1.0, 9999.0, 1.0, 1.0, "",
                    "Deterministic RNG seed (identical seed = bit-exact output).", 42);
    seedSlider_.setNumDecimalPlacesToDisplay(0);
    seedSlider_.onValueChange = [this]
    {
        const auto sd = static_cast<std::uint32_t>(std::max(1.0, std::round(seedSlider_.getValue())));
        processor_.mutateParams([sd](dsp::RenderParams& p) { p.seed = sd; },
                                "Seed changed. Re-render required.", false);
    };
    addChildComponent(seedSlider_);
    attachContextMenu(seedSlider_, "Seed", 1.0,
                      [](double v) { return juce::String(static_cast<int>(std::llround(v))); });

    seedRandBtn_.setMouseClickGrabsKeyboardFocus(false);
    seedRandBtn_.setTooltip("Roll a new deterministic random seed.");
    seedRandBtn_.onClick = [this]
    {
        std::random_device rd;
        const auto sd = static_cast<std::uint32_t>(1U + (rd() % 9999U));
        processor_.mutateParams([sd](dsp::RenderParams& p) { p.seed = sd; },
                                "Seed randomized. Re-render required.", false);
    };
    addChildComponent(seedRandBtn_);

    // Row 2: HP/LP + Stutter Rate/Source
    setupMiniSlider(hpStartSlider_, 20.0, 2000.0, 5.0, 40.0, "Hz", "High-pass start frequency (20..2000 Hz).", 44);
    hpStartSlider_.setSkewFactorFromMidPoint(240.0);
    hpStartSlider_.onValueChange = [this]
    {
        const double v = hpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpStartHz = v; }, "HP start changed. Re-render required.");
    };
    addChildComponent(hpStartSlider_);
    attachContextMenu(hpStartSlider_, "HP Start", 40.0, formatHz);

    setupMiniSlider(hpEndSlider_, 20.0, 2000.0, 5.0, 600.0, "Hz", "High-pass climax frequency (20..2000 Hz).", 44);
    hpEndSlider_.setSkewFactorFromMidPoint(400.0);
    hpEndSlider_.onValueChange = [this]
    {
        const double v = hpEndSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpEndHz = v; }, "HP end changed. Re-render required.");
    };
    addChildComponent(hpEndSlider_);
    attachContextMenu(hpEndSlider_, "HP End", 600.0, formatHz);

    setupMiniSlider(lpStartSlider_, 200.0, 20000.0, 10.0, 1200.0, "Hz", "Low-pass start frequency (200..20000 Hz).", 46);
    lpStartSlider_.setSkewFactorFromMidPoint(2400.0);
    lpStartSlider_.onValueChange = [this]
    {
        const double v = lpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.lpStartHz = v; }, "LP start changed. Re-render required.");
    };
    addChildComponent(lpStartSlider_);
    attachContextMenu(lpStartSlider_, "LP Start", 1200.0, formatHz);

    setupMiniSlider(lpEndSlider_, 200.0, 20000.0, 10.0, 19000.0, "Hz", "Low-pass climax frequency (200..20000 Hz).", 46);
    lpEndSlider_.setSkewFactorFromMidPoint(6000.0);
    lpEndSlider_.onValueChange = [this]
    {
        const double v = lpEndSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.lpEndHz = v; }, "LP end changed. Re-render required.");
    };
    addChildComponent(lpEndSlider_);
    attachContextMenu(lpEndSlider_, "LP End", 19000.0, formatHz);

    stutterRateBox_.setMouseClickGrabsKeyboardFocus(false);
    for (int id = 1; id <= 6; ++id)
        stutterRateBox_.addItem(formatStutterRate(id), id);
    stutterRateBox_.setTooltip("Fastest tempo-locked stutter rate reached at the climax.");
    stutterRateBox_.onChange = [this]
    {
        const auto rate = comboIdToStutterRate(stutterRateBox_.getSelectedId());
        processor_.mutateParams([rate](dsp::RenderParams& p) { p.stutterMaxRate = rate; },
                                "Stutter max rate changed. Re-render required.");
    };
    addChildComponent(stutterRateBox_);

    stutterSrcBtn_.setMouseClickGrabsKeyboardFocus(false);
    stutterSrcBtn_.setTooltip("Moving = capture slices along timeline; Frozen = repeat one locked transient.");
    stutterSrcBtn_.onClick = [this]
    {
        const auto next = (snapshot_.params.stutterSource == dsp::StutterSource::Moving)
                              ? dsp::StutterSource::Frozen
                              : dsp::StutterSource::Moving;
        processor_.mutateParams([next](dsp::RenderParams& p) { p.stutterSource = next; },
                                "Stutter source changed. Re-render required.");
    };
    addChildComponent(stutterSrcBtn_);

    // Row 3: Noise Amount, Space Balance, Reverb Decay, Delay Div, Delay FB, Low-End Mono
    setupMiniSlider(noiseAmtSlider_, 0.0, 100.0, 1.0, 25.0, "%",
                    "Noise layer level when Noise is White or Pink.", 38);
    noiseAmtSlider_.onValueChange = [this]
    {
        const double v = noiseAmtSlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.noiseAmount = v; },
                                "Noise amount changed. Re-render required.");
    };
    addChildComponent(noiseAmtSlider_);
    attachContextMenu(noiseAmtSlider_, "Noise Amount", 25.0, formatPercent);

    setupMiniSlider(spaceBalSlider_, 0.0, 100.0, 1.0, 45.0, "%",
                    "Space blend: 0% Reverb only .. 100% Delay only.", 38);
    spaceBalSlider_.onValueChange = [this]
    {
        const double v = spaceBalSlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.spaceMixBalance = v; },
                                "Space balance changed. Re-render required.");
    };
    addChildComponent(spaceBalSlider_);
    attachContextMenu(spaceBalSlider_, "Space Balance", 45.0, formatPercent);

    setupMiniSlider(reverbDecaySlider_, 10.0, 100.0, 1.0, 65.0, "%",
                    "Reverb decay RT60 scaling (~1.2 s .. 5.5 s).", 38);
    reverbDecaySlider_.onValueChange = [this]
    {
        const double v = reverbDecaySlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.reverbDecay = v; },
                                "Reverb decay changed. Re-render required.");
    };
    addChildComponent(reverbDecaySlider_);
    attachContextMenu(reverbDecaySlider_, "Reverb Decay", 65.0, formatPercent);

    delayDivBox_.setMouseClickGrabsKeyboardFocus(false);
    delayDivBox_.addItem("1/8d", 1);
    delayDivBox_.addItem("1/4", 2);
    delayDivBox_.addItem("1/8", 3);
    delayDivBox_.setTooltip("Tempo-synced delay note division.");
    delayDivBox_.onChange = [this]
    {
        const auto d = comboIdToDelayDiv(delayDivBox_.getSelectedId());
        processor_.mutateParams([d](dsp::RenderParams& p) { p.delayDivision = d; },
                                "Delay division changed. Re-render required.");
    };
    addChildComponent(delayDivBox_);

    setupMiniSlider(delayFbSlider_, 0.0, 78.0, 1.0, 42.0, "%",
                    "Delay feedback (capped <= 78% for stability).", 38);
    delayFbSlider_.onValueChange = [this]
    {
        const double v = delayFbSlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.delayFeedback = v; },
                                "Delay feedback changed. Re-render required.");
    };
    addChildComponent(delayFbSlider_);
    attachContextMenu(delayFbSlider_, "Delay Feedback", 42.0, formatPercent);

    monoSafetyBtn_.setClickingTogglesState(true);
    monoSafetyBtn_.setMouseClickGrabsKeyboardFocus(false);
    monoSafetyBtn_.setTooltip("Keep sub/low-end below 120 Hz mono (24 dB/oct Butterworth HPF on Side).");
    monoSafetyBtn_.onClick = [this]
    {
        const bool on = monoSafetyBtn_.getToggleState();
        processor_.mutateParams([on](dsp::RenderParams& p) { p.lowEndMonoSafety = on; },
                                "Low-end mono safety changed. Re-render required.");
    };
    addChildComponent(monoSafetyBtn_);

    // ---- Batch Variation Selector Row (only visible when Ready & variations > 1) ----
    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        auto& btn = varSelectBtns_[i];
        btn.setMouseClickGrabsKeyboardFocus(false);
        btn.setButtonText("#" + juce::String(static_cast<int>(i) + 1));
        btn.setTooltip("Select variation #" + juce::String(static_cast<int>(i) + 1) + " for preview and single drag.");
        btn.onClick = [this, idx = static_cast<int>(i)] { processor_.setSelectedVariation(idx); };
        addChildComponent(btn);
    }

    varSingleDragBtn_.setTooltip("Drag only the selected variation WAV into FL Studio's Playlist.");
    varSingleDragBtn_.onDragStarted = [this] { isDraggingOut_ = true; updateActionBar(); repaint(); };
    varSingleDragBtn_.onDragFinished = [this](bool) { isDraggingOut_ = false; updateActionBar(); repaint(); };
    varSingleDragBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addChildComponent(varSingleDragBtn_);

    // ---- Morphing Single-Flow Action Bar ----
    previewBtn_.setTooltip("Play or stop audio preview (Shortcut: Space).");
    previewBtn_.setIcon([this](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        ui::drawPlayStopIcon(g, r, processor_.isPreviewPlaying(), c);
    });
    previewBtn_.onClick = [this]
    {
        const bool forceSrc = previewSourceOverride_ || snapshot_.state != WorkflowState::Ready;
        processor_.togglePreview(forceSrc);
        updateActionBar();
    };
    addAndMakeVisible(previewBtn_);

    previewSrcToggleBtn_.setClickingTogglesState(true);
    previewSrcToggleBtn_.setMouseClickGrabsKeyboardFocus(false);
    previewSrcToggleBtn_.setTooltip("A/B toggle: listen to raw source instead of rendered riser.");
    previewSrcToggleBtn_.onClick = [this]
    {
        previewSourceOverride_ = previewSrcToggleBtn_.getToggleState();
        if (processor_.isPreviewPlaying())
        {
            processor_.stopPreview();
            processor_.togglePreview(previewSourceOverride_);
        }
        updateActionBar();
    };
    addChildComponent(previewSrcToggleBtn_);

    renderBtn_.setTooltip("Render deterministic 24-bit PCM WAV riser (Shortcut: Enter or Ctrl+R; Esc cancels).");
    renderBtn_.setIcon([this](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        if (snapshot_.state == WorkflowState::Rendering)
            ui::drawCloseIcon(g, r, c);
        else if (snapshot_.state == WorkflowState::Stale)
            ui::drawRefreshIcon(g, r, c, 0.0f);
        else
            ui::drawRenderSparkIcon(g, r, c);
    });
    renderBtn_.onClick = [this]
    {
        if (snapshot_.state == WorkflowState::Rendering)
            processor_.cancelRender();
        else if (snapshot_.state == WorkflowState::Error && !snapshot_.hasSource)
            openBrowseDialog();
        else
            processor_.startRender();
    };
    addAndMakeVisible(renderBtn_);

    dragOutBtn_.setTooltip("Drag rendered 24-bit WAV directly onto FL Studio's Playlist (active only when Ready). Right-click for options.");
    dragOutBtn_.onDragStarted = [this] { isDraggingOut_ = true; updateActionBar(); repaint(); };
    dragOutBtn_.onDragFinished = [this](bool) { isDraggingOut_ = false; updateActionBar(); repaint(); };
    dragOutBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addChildComponent(dragOutBtn_);

    reRenderIconBtn_.setRotationAngles(0.95f, 0.0f);
    reRenderIconBtn_.setTooltip("Re-render riser WAV (Shortcut: Enter or Ctrl+R).");
    reRenderIconBtn_.onClick = [this] { processor_.startRender(); };
    addChildComponent(reRenderIconBtn_);

    revealBtn_.setTooltip("Reveal exported WAV folder in Explorer.");
    revealBtn_.onClick = [this] { revealExportsInExplorer(); };
    addAndMakeVisible(revealBtn_);

    // ---- Non-modal Animated 3-Column Preset Browser Overlay ----
    presetBrowser_.onApplyFactoryPreset = [this](int idx)
    {
        processor_.applyFactoryPreset(idx);
        refreshPresetDisplay(0);
    };
    presetBrowser_.onApplyUserPreset = [this](const juce::File& file)
    {
        std::string err;
        processor_.loadUserPreset(file, err);
        refreshPresetDisplay(0);
    };
    presetBrowser_.onSavePresetRequested = [this] { openSavePresetDialog(); };
    presetBrowser_.onLoadPresetRequested = [this] { openLoadPresetDialog(); };
    presetBrowser_.onOpenFolderRequested = [this] { openPresetsFolderInExplorer(); };
    presetBrowser_.onClosed = [this] { refreshPresetDisplay(0); grabKeyboardFocus(); };
    addChildComponent(presetBrowser_);

    // ---- Non-modal Animated Settings Overlay ----
    settingsOverlay_.onApply = [this](const GlobalSettings& updated)
    {
        std::string err;
        processor_.updateGlobalSettings(updated, err);
        applyUserScalePercent(updated.uiScalePercent);
        lookAndFeel_.setAccentColor(juce::Colour(updated.accentColor));
    };
    settingsOverlay_.onResetExportDir = [this]
    {
        processor_.resetExportDirectoryToDefault();
        const auto snap = processor_.getUiSnapshot();
        settingsOverlay_.syncFromSettings(snap.settings,
                                          snap.resolvedExportDir,
                                          RiseItAudioProcessor::getDefaultSettingsPath());
    };
    settingsOverlay_.onOpenExportDir = [this] { revealExportsInExplorer(); };
    settingsOverlay_.onClose = [this]
    {
        settingsBtn_.setToggleState(false, juce::dontSendNotification);
        grabKeyboardFocus();
    };
    addChildComponent(settingsOverlay_);

    tooltipWindow_ = std::make_unique<juce::TooltipWindow>(this, 480);
    tooltipWindow_->setOpaque(false);
    tooltipWindow_->setInterceptsMouseClicks(false, false);
    tooltipWindow_->setAlpha(0.0f);

    userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
    syncUiFromProcessor(true);
    hasInitializedSync_ = true;

    // CRITICAL: setResizable / setSize MUST remain strictly last in ctor
    // (after all child unique_ptrs exist, because setSize invokes resized()!).
    // Corner resizer handle is disabled for a clean bottom-right bar; scaling
    // remains available via Settings -> UI Scale (100%..200%), and the More
    // drawer expands/collapses programmatically via IPlugFrame::resizeView.
    setResizable(false, false);
    setSize(kDefaultWidth, kCollapsedHeight);

    // Sync animations directly to the monitor's hardware VBlank (DXGI WaitForVBlank on Windows,
    // immediately before Direct2D presentation -> locked 60/120/144/240 Hz with zero phase jitter).
    vblankAttachment_ = std::make_unique<juce::VBlankAttachment>(
        this,
        [this](double timestampSec)
        {
            advanceAnimationFrame(timestampSec, true);
        });

    // Lightweight watchdog/fallback timer: stays idle at 150 ms while hardware VBlank is active,
    // and smoothly takes over at 8 ms (avoiding Windows 16 ms -> 32 Hz quantization!) only if no
    // DXGI VBlank is available (e.g. headless pluginval or virtual display).
    startTimer(100);
}

RiseItAudioProcessorEditor::~RiseItAudioProcessorEditor()
{
    vblankAttachment_.reset();
    stopTimer();
    tooltipWindow_.reset();
    setLookAndFeel(nullptr);
}

void RiseItAudioProcessorEditor::attachContextMenu(juce::Slider& slider,
                                                   const juce::String& label,
                                                   double defaultVal,
                                                   ui::SliderContextMenu::FormatFn formatter,
                                                   ui::SliderContextMenu::PresetValueFn presetGetter)
{
    sliderMenus_.push_back(std::make_unique<ui::SliderContextMenu>(
        slider, label, defaultVal, std::move(formatter), std::move(presetGetter)));
}

void RiseItAudioProcessorEditor::setScaleFactor(float newScale)
{
    if (applyingScale_)
    {
        AudioProcessorEditor::setScaleFactor(newScale);
        return;
    }
    hostScale_ = (std::isfinite(newScale) && newScale > 0.1f) ? newScale : 1.0f;
    applyingScale_ = true;
    AudioProcessorEditor::setScaleFactor(hostScale_ * userScale_);
    applyingScale_ = false;
}

void RiseItAudioProcessorEditor::applyUserScalePercent(int scalePercent)
{
    GlobalSettings tmp;
    tmp.uiScalePercent = scalePercent;
    const int sanitized = SettingsManager::sanitize(tmp).uiScalePercent;
    const float nextUser = static_cast<float>(sanitized) / 100.0f;
    if (std::abs(nextUser - userScale_) < 0.005f)
        return;
    userScale_ = nextUser;
    applyingScale_ = true;
    AudioProcessorEditor::setScaleFactor(hostScale_ * userScale_);
    applyingScale_ = false;
}

std::filesystem::path RiseItAudioProcessorEditor::getFavoritesFilePath()
{
    return RiseItAudioProcessor::getDefaultSettingsPath().parent_path() / "favorites.txt";
}

std::optional<dsp::RenderParams> RiseItAudioProcessorEditor::getActiveFactoryPresetParams() const
{
    if (snapshot_.params.presetName.empty())
        return std::nullopt;
    const int idx = dsp::findFactoryPresetIndex(snapshot_.params.presetName);
    if (idx < 0)
        return std::nullopt;
    const auto& list = dsp::getFactoryPresets();
    if (static_cast<std::size_t>(idx) >= list.size())
        return std::nullopt;
    return list[static_cast<std::size_t>(idx)].params;
}

void RiseItAudioProcessorEditor::updatePresetReferenceTicks()
{
    const auto presetParams = getActiveFactoryPresetParams();
    if (!presetParams.has_value())
    {
        intensityOrb_->setPresetReferenceValue(std::nullopt);
        pitchKnob_->setPresetReferenceValue(std::nullopt);
        stutterKnob_->setPresetReferenceValue(std::nullopt);
        filterKnob_->setPresetReferenceValue(std::nullopt);
        spaceKnob_->setPresetReferenceValue(std::nullopt);
        widthKnob_->setPresetReferenceValue(std::nullopt);
        levelKnob_->setPresetReferenceValue(std::nullopt);
        return;
    }
    intensityOrb_->setPresetReferenceValue(std::round(presetParams->intensity * 100.0));
    pitchKnob_->setPresetReferenceValue(std::round(presetParams->pitchEndSemitones));
    stutterKnob_->setPresetReferenceValue(std::round(presetParams->stutterAmount * 100.0));
    filterKnob_->setPresetReferenceValue(std::round(presetParams->filterAmount * 100.0));
    spaceKnob_->setPresetReferenceValue(std::round(presetParams->spaceAmount * 100.0));
    widthKnob_->setPresetReferenceValue(std::round(presetParams->widthAmount * 100.0));
    levelKnob_->setPresetReferenceValue(std::round(presetParams->level * 100.0));
}

void RiseItAudioProcessorEditor::refreshPresetDisplay(int slideDirection)
{
    const juce::String name = snapshot_.params.presetName.empty()
                                  ? juce::String("Custom")
                                  : juce::String(snapshot_.params.presetName);
    juce::String cat = "User";
    const int fIdx = dsp::findFactoryPresetIndex(snapshot_.params.presetName);
    if (fIdx >= 0)
    {
        const auto& factory = dsp::getFactoryPresets();
        if (static_cast<std::size_t>(fIdx) < factory.size())
            cat = juce::String(factory[static_cast<std::size_t>(fIdx)].category);
    }
    else if (snapshot_.params.presetName.empty())
    {
        cat = "Custom";
    }
    presetPillBtn_.setPresetDisplay(name, cat, snapshot_.presetModified,
                                    presetBrowser_.isOpenOrAnimating(), slideDirection);
}

void RiseItAudioProcessorEditor::stepFactoryPreset(int delta)
{
    if (snapshot_.state == WorkflowState::Rendering)
        return;
    const auto& factory = dsp::getFactoryPresets();
    if (factory.empty())
        return;
    const int n = static_cast<int>(factory.size());
    int cur = dsp::findFactoryPresetIndex(snapshot_.params.presetName);
    if (cur < 0)
        cur = (delta > 0) ? -1 : 0;
    const int next = (cur + delta + n) % n;
    pendingPresetSlideDir_ = (delta >= 0) ? 1 : -1;
    processor_.applyFactoryPreset(next);
}

void RiseItAudioProcessorEditor::togglePresetBrowser()
{
    if (snapshot_.state == WorkflowState::Rendering)
        return;
    if (settingsOverlay_.isOpenOrAnimating())
    {
        settingsOverlay_.closeAnimated();
        settingsBtn_.setToggleState(false, juce::dontSendNotification);
    }
    if (presetBrowser_.isOpenOrAnimating())
    {
        presetBrowser_.closeAnimated();
    }
    else
    {
        userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
        presetBrowser_.openWith(juce::String(snapshot_.params.presetName),
                                userPresetFiles_,
                                getFavoritesFilePath());
    }
    refreshPresetDisplay(0);
}

void RiseItAudioProcessorEditor::toggleAdvancedDrawer()
{
    advancedOpen_ = !advancedOpen_;
    advancedToggleBtn_.setExpanded(advancedOpen_);
    if (advancedOpen_)
        advFadeAnim_ = 0.0f;

    const int targetH = advancedOpen_ ? kExpandedHeight : kCollapsedHeight;
    setSize(kDefaultWidth, targetH);
    resized();
    repaint();
}

void RiseItAudioProcessorEditor::repaintConstellationLink(const MacroKnob& knob)
{
    if (stageRect_.isEmpty() || intensityOrb_ == nullptr)
        return;

    const auto sc = stageRect_.getCentre().toFloat();
    const float orbR = static_cast<float>(intensityOrb_->getWidth()) * 0.47f;
    const auto kp = knob.getDialCentreInParent();
    const float dx = kp.x - sc.x;
    const float dy = kp.y - sc.y;
    const float dist = std::hypot(dx, dy);
    if (dist <= orbR + 28.0f)
        return;

    const float ux = dx / dist;
    const float uy = dy / dist;
    const juce::Point<float> p0(sc.x + ux * (orbR + 3.0f), sc.y + uy * (orbR + 3.0f));
    const juce::Point<float> p1(kp.x - ux * 33.0f, kp.y - uy * 33.0f);
    const juce::Point<float> ctrl((p0.x + p1.x) * 0.5f, p0.y * 0.38f + p1.y * 0.62f);

    const float minX = std::min({ p0.x, p1.x, ctrl.x }) - 5.0f;
    const float maxX = std::max({ p0.x, p1.x, ctrl.x }) + 5.0f;
    const float minY = std::min({ p0.y, p1.y, ctrl.y }) - 5.0f;
    const float maxY = std::max({ p0.y, p1.y, ctrl.y }) + 5.0f;
    repaint(juce::Rectangle<float>(minX, minY, maxX - minX, maxY - minY).getSmallestIntegerContainer());
}

void RiseItAudioProcessorEditor::timerCallback()
{
    const double nowSec = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const bool vblankAlive = (lastVBlankWallSec_ > 0.0) && ((nowSec - lastVBlankWallSec_) < 0.08);
    if (vblankAlive)
    {
        if (getTimerInterval() != 150)
            startTimer(150);
        return;
    }

    if (!isShowing())
    {
        // Hidden/minimized: keep buffer reclamation & state sync alive at low power.
        if (getTimerInterval() != 150)
            startTimer(150);
        processor_.collectRetiredPreviewBuffers();
        processor_.checkHostBpmDrift();
        if (processor_.getStateRevision() != lastRevision_)
            syncUiFromProcessor(false);
        return;
    }

    // Fallback when DXGI VBlank is unavailable: 8 ms stays under Windows 15.625 ms tick
    // so frames run at >= 64-125 Hz instead of quantizing down to 32 Hz.
    if (getTimerInterval() != 8)
        startTimer(8);
    advanceAnimationFrame(nowSec, false);
}

void RiseItAudioProcessorEditor::advanceAnimationFrame(double timestampSec, bool fromVBlank)
{
    if (fromVBlank)
        lastVBlankWallSec_ = juce::Time::getMillisecondCounterHiRes() * 0.001;

    float dt = 1.0f / 60.0f;
    if (lastFrameSec_ > 0.0 && timestampSec > lastFrameSec_)
    {
        const double rawDt = timestampSec - lastFrameSec_;
        if (rawDt < 0.0002)
            return;
        dt = (rawDt <= 0.12) ? std::clamp(static_cast<float>(rawDt), 0.0005f, 0.05f)
                             : (1.0f / 60.0f);
    }
    lastFrameSec_ = timestampSec;

    processor_.collectRetiredPreviewBuffers();
    processor_.checkHostBpmDrift();

    const auto rev = processor_.getStateRevision();
    if (rev != lastRevision_)
        syncUiFromProcessor(false);

    if (snapshot_.syncToHostBpm)
    {
        const double effBpm = processor_.getEffectiveBpm();
        if (std::abs(bpmSlider_.getValue() - effBpm) > 0.05)
        {
            bpmSlider_.setValue(effBpm, juce::dontSendNotification);
            repaint(clockInfoRect_);
        }
    }

    // Live rendering progress inside Hero Orb, Waveform shimmer & embedded button progress
    const bool isRendering = (snapshot_.state == WorkflowState::Rendering);
    if (isRendering)
    {
        const double rawProg = processor_.getRenderProgress();
        progressAnim_ = ui::dampTowards(progressAnim_, static_cast<float>(rawProg), 14.0f, dt);
        waveformView_.setRenderingState(true, progressAnim_);
        intensityOrb_->setRenderProgress(true, progressAnim_);
        renderBtn_.setProgressFill(progressAnim_);
        const int pct = static_cast<int>(std::llround(rawProg * 100.0));
        renderBtn_.setSubtitle(juce::String(pct) + "%   -   Esc to cancel");
        repaint(dividerRect_);
        repaint(statusRect_);
    }
    else if (progressAnim_ > 0.0f && snapshot_.state != WorkflowState::Ready)
    {
        progressAnim_ = 0.0f;
        waveformView_.setRenderingState(false, 0.0);
        intensityOrb_->setRenderProgress(false, 0.0);
        renderBtn_.setProgressFill(-1.0f);
        repaint(dividerRect_);
    }

    // Live audio preview playhead + concentric stereo audio halo around Hero Orb
    const bool playing = processor_.isPreviewPlaying();
    const float pkL = playing ? processor_.getPreviewPeakLeft() : 0.0f;
    const float pkR = playing ? processor_.getPreviewPeakRight() : 0.0f;
    intensityOrb_->tickAnimation(pkL, pkR, playing, dt);

    if (playing)
    {
        const bool isRendered = (processor_.getPreviewKind() == dsp::PreviewKind::RenderedOutput);
        double clipDurSec = snapshot_.sourceMeta.durationSec;
        if (isRendered && !snapshot_.variations.empty())
        {
            const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                       static_cast<int>(snapshot_.variations.size()) - 1);
            clipDurSec = snapshot_.variations[static_cast<std::size_t>(sel)].totalDurationSec;
        }
        waveformView_.setPlayhead(processor_.getPreviewNormalizedPos(), isRendered, clipDurSec);
    }
    else if (lastPreviewPlaying_)
    {
        waveformView_.setPlayhead(-1.0, false, 0.0);
    }
    if (playing != lastPreviewPlaying_)
    {
        lastPreviewPlaying_ = playing;
        updateActionBar();
    }

    // Subtle localized breathing LED dot in status bar (tiny dirty sub-rect only!)
    if (snapshot_.state != WorkflowState::Empty)
    {
        const float rate = isRendering ? 6.2f : (snapshot_.state == WorkflowState::Stale ? 3.1f : 2.0f);
        statusPulsePhase_ = std::fmod(statusPulsePhase_ + dt * rate, 2.0f * std::numbers::pi_v<float>);
        if (!statusRect_.isEmpty())
            repaint(statusRect_.getX() + 14, statusRect_.getY() + 2, 22, statusRect_.getHeight() - 4);
    }

    // Hardware VBlank-locked animations across all widgets (zero repaints when settled!)
    presetPrevBtn_.tickAnimation(dt);
    presetPillBtn_.tickAnimation(dt);
    presetNextBtn_.tickAnimation(dt);
    settingsBtn_.tickAnimation(dt);
    clearBtn_.tickAnimation(dt);
    reRenderIconBtn_.tickAnimation(dt);
    revealBtn_.tickAnimation(dt);
    advancedToggleBtn_.tickAnimation(dt);

    waveformView_.tickAnimation(dt);
    barsBar_.tickAnimation(dt);
    modeBar_.tickAnimation(dt);
    endBar_.tickAnimation(dt);
    noiseBar_.tickAnimation(dt);
    if (advancedOpen_)
        batchBar_.tickAnimation(dt);

    // Repaint ONLY the tight constellation arc rect for each satellite knob whose hover/drag changed
    // (avoids needlessly invalidating and redrawing all 7 knobs across stageRect_ every frame!).
    const float orbInteract = std::max(intensityOrb_->getDragAmount(), intensityOrb_->getHoverAmount() * 0.45f)
                              + intensityOrb_->getAnimNorm() * 0.1f;
    const bool orbStageDirty = std::abs(orbInteract - prevOrbInteract_) > 0.0008f;
    if (orbStageDirty)
    {
        prevOrbInteract_ = orbInteract;
        if (!stageRect_.isEmpty())
            repaint(stageRect_);
    }

    for (MacroKnob* k : { pitchKnob_.get(), stutterKnob_.get(), filterKnob_.get(),
                          spaceKnob_.get(), widthKnob_.get(), levelKnob_.get() })
    {
        if (k->tickAnimation(dt) && !orbStageDirty)
            repaintConstellationLink(*k);
    }

    previewBtn_.tickAnimation(dt);
    renderBtn_.tickAnimation(dt);
    dragOutBtn_.tickAnimation(dt);
    varSingleDragBtn_.tickAnimation(dt);

    if (advancedOpen_ && advFadeAnim_ < 1.0f)
    {
        advFadeAnim_ = ui::dampTowards(advFadeAnim_, 1.0f, 18.0f, dt);
        const float a = std::clamp(advFadeAnim_, 0.0f, 1.0f);
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &sliceSecSlider_, &revToneSlider_, &revShimmerSlider_, &revDensitySlider_, &skipSilenceBtn_,
                 &curveBox_, &bendSlider_, &pitchStartSlider_, &resonanceSlider_, &batchBar_, &seedSlider_, &seedRandBtn_,
                 &hpStartSlider_, &hpEndSlider_, &lpStartSlider_, &lpEndSlider_, &stutterRateBox_, &stutterSrcBtn_,
                 &noiseAmtSlider_, &spaceBalSlider_, &reverbDecaySlider_, &delayDivBox_, &delayFbSlider_, &monoSafetyBtn_ })
        {
            c->setAlpha(a);
        }
        repaint(advancedRect_);
    }

    if (presetBrowser_.isOpenOrAnimating() || presetBrowser_.isVisible())
        presetBrowser_.tickAnimation(dt);
    if (settingsOverlay_.isOpenOrAnimating() || settingsOverlay_.isVisible())
        settingsOverlay_.tickAnimation(dt);

    // Smooth hardware VBlank fade-in for hover tooltip glass cards
    if (tooltipWindow_ != nullptr)
    {
        const bool tipVisible = tooltipWindow_->isVisible();
        if (tipVisible)
        {
            const auto curBounds = tooltipWindow_->getBounds();
            if (!wasTooltipVisible_)
            {
                tooltipFadeAnim_ = 0.0f;
                tooltipWindow_->setAlpha(0.0f);
            }
            else if (curBounds != lastTooltipBounds_)
            {
                tooltipFadeAnim_ = std::min(tooltipFadeAnim_, 0.35f);
            }
            lastTooltipBounds_ = curBounds;

            if (tooltipFadeAnim_ < 1.0f)
            {
                tooltipFadeAnim_ = ui::dampTowards(tooltipFadeAnim_, 1.0f, 22.0f, dt);
                tooltipWindow_->setAlpha(ui::easeOutCubic(tooltipFadeAnim_));
            }
        }
        else if (wasTooltipVisible_)
        {
            tooltipFadeAnim_ = 0.0f;
            tooltipWindow_->setAlpha(0.0f);
            lastTooltipBounds_ = {};
        }
        wasTooltipVisible_ = tipVisible;
    }
}

void RiseItAudioProcessorEditor::syncUiFromProcessor(bool force)
{
    const auto rev = processor_.getStateRevision();
    if (!force && rev == lastRevision_)
        return;

    const auto prevAudio = snapshot_.sourceAudio;
    const auto prevBatchVisible = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    const auto prevEnd = snapshot_.params.endBehavior;
    const auto prevHasSource = snapshot_.hasSource;
    const auto prevState = snapshot_.state;
    const double prevIntensity = snapshot_.params.intensity;

    snapshot_ = processor_.getUiSnapshot();
    lastRevision_ = rev;

    applyUserScalePercent(snapshot_.settings.uiScalePercent);
    lookAndFeel_.setAccentColor(juce::Colour(snapshot_.settings.accentColor));

    const bool animate = hasInitializedSync_;
    const bool isRendering = (snapshot_.state == WorkflowState::Rendering);
    const bool controlsEnabled = !isRendering;

    if (snapshot_.hasSource && snapshot_.sourceAudio)
    {
        if (force || prevAudio.get() != snapshot_.sourceAudio.get())
            waveformView_.setSource(snapshot_.sourceAudio, snapshot_.sourceMeta);
        waveformView_.setRegion(snapshot_.params.regionStartSec, snapshot_.params.regionEndSec);
    }
    else
    {
        waveformView_.clearSource();
    }

    waveformView_.setCurvePreview(snapshot_.params.curve,
                                  snapshot_.params.curveBend,
                                  snapshot_.params.intensity,
                                  snapshot_.params.filterAmount,
                                  snapshot_.params.pitchEndSemitones,
                                  animate);
    waveformView_.setRenderingState(isRendering, isRendering ? processor_.getRenderProgress() : 0.0);

    // Update Hero Orb True-Peak / render readout
    if (snapshot_.state == WorkflowState::Ready && !snapshot_.variations.empty())
    {
        const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                   static_cast<int>(snapshot_.variations.size()) - 1);
        intensityOrb_->setLastTruePeak(snapshot_.variations[static_cast<std::size_t>(sel)].safety.truePeakDbtp);
        intensityOrb_->setRenderProgress(false, 1.0);
        progressAnim_ = 1.0f;
    }
    else
    {
        intensityOrb_->setLastTruePeak(std::nullopt);
        intensityOrb_->setRenderProgress(isRendering, isRendering ? processor_.getRenderProgress() : 0.0);
    }

    // Header
    presetPrevBtn_.setEnabled(controlsEnabled);
    presetPillBtn_.setEnabled(controlsEnabled);
    presetNextBtn_.setEnabled(controlsEnabled);
    refreshPresetDisplay(pendingPresetSlideDir_);
    pendingPresetSlideDir_ = 0;

    bpmSyncBtn_.setToggleState(snapshot_.syncToHostBpm, juce::dontSendNotification);
    bpmSyncBtn_.setEnabled(controlsEnabled);
    bpmSyncBtn_.setColour(juce::TextButton::buttonOnColourId, ui::colours::ok.withAlpha(0.18f));
    bpmSyncBtn_.setColour(juce::ComboBox::outlineColourId,
                          snapshot_.syncToHostBpm ? ui::colours::ok.withAlpha(0.65f) : ui::colours::border.withAlpha(0.55f));
    bpmSyncBtn_.setColour(juce::TextButton::textColourOnId, ui::colours::ok);

    bpmSlider_.setEnabled(controlsEnabled && !snapshot_.syncToHostBpm);
    bpmSlider_.setValue(snapshot_.syncToHostBpm ? processor_.getEffectiveBpm() : snapshot_.manualBpm,
                        juce::dontSendNotification);

    // Show floating Replace / Clear ONLY when a sample is loaded (in Empty the whole canvas invites click/drop!)
    browseBtn_.setVisible(snapshot_.hasSource);
    browseBtn_.setEnabled(controlsEnabled && snapshot_.hasSource);
    clearBtn_.setVisible(snapshot_.hasSource);
    clearBtn_.setEnabled(controlsEnabled && snapshot_.hasSource);

    // Bars timing pill
    int barIdx = 2;
    for (int i = 0; i < static_cast<int>(kBarChoices.size()); ++i)
        if (kBarChoices[static_cast<std::size_t>(i)] == snapshot_.params.bars)
            barIdx = i;
    barsBar_.setSelectedIndex(barIdx, animate);
    barsBar_.setBarEnabled(controlsEnabled);

    // Batch pill (inside Advanced drawer; tiny quiet badge on "More" button when > 1x)
    int batchIdx = 0;
    for (int i = 0; i < static_cast<int>(kBatchChoices.size()); ++i)
        if (kBatchChoices[static_cast<std::size_t>(i)] == snapshot_.params.batchCount)
            batchIdx = i;
    batchBar_.setSelectedIndex(batchIdx, animate);
    batchBar_.setBarEnabled(controlsEnabled);
    advancedToggleBtn_.setBadgeText(snapshot_.params.batchCount > 1
                                        ? (juce::String(snapshot_.params.batchCount) + "x")
                                        : juce::String());

    // Center Hero Orb + 6 orbital satellite knobs
    if (animate && std::abs(snapshot_.params.intensity - prevIntensity) > 0.14)
        intensityOrb_->triggerResetRipple();
    intensityOrb_->setValueSilently(std::round(snapshot_.params.intensity * 100.0), animate);
    intensityOrb_->setOrbEnabled(controlsEnabled);

    pitchKnob_->setValueSilently(std::round(snapshot_.params.pitchEndSemitones), animate);
    stutterKnob_->setValueSilently(std::round(snapshot_.params.stutterAmount * 100.0), animate);
    filterKnob_->setValueSilently(std::round(snapshot_.params.filterAmount * 100.0), animate);
    spaceKnob_->setValueSilently(std::round(snapshot_.params.spaceAmount * 100.0), animate);
    widthKnob_->setValueSilently(std::round(snapshot_.params.widthAmount * 100.0), animate);
    levelKnob_->setValueSilently(std::round(snapshot_.params.level * 100.0), animate);

    pitchKnob_->setKnobEnabled(controlsEnabled);
    stutterKnob_->setKnobEnabled(controlsEnabled);
    filterKnob_->setKnobEnabled(controlsEnabled);
    spaceKnob_->setKnobEnabled(controlsEnabled);
    widthKnob_->setKnobEnabled(controlsEnabled);
    levelKnob_->setKnobEnabled(controlsEnabled);
    updatePresetReferenceTicks();

    // Whisper-quiet inline switches
    modeBar_.setSelectedIndex(snapshot_.params.mode == dsp::RiserMode::Tape ? 1 : 0, animate);
    modeBar_.setBarEnabled(controlsEnabled);

    endBar_.setSelectedIndex(snapshot_.params.endBehavior == EndBehavior::Ring ? 1 : 0, animate);
    endBar_.setBarEnabled(controlsEnabled);

    const bool isRing = (snapshot_.params.endBehavior == EndBehavior::Ring);
    tailSlider_.setVisible(isRing);
    tailSlider_.setEnabled(controlsEnabled && isRing);
    tailSlider_.setValue(snapshot_.params.tailSec, juce::dontSendNotification);

    const int nIdx = !snapshot_.params.noiseEnabled
                         ? 0
                         : (snapshot_.params.noiseType == dsp::NoiseType::Pink ? 2 : 1);
    noiseBar_.setSelectedIndex(nIdx, animate);
    noiseBar_.setBarEnabled(controlsEnabled);

    // Advanced drawer controls
    sliceSecSlider_.setValue(snapshot_.params.sliceSec, juce::dontSendNotification);
    revToneSlider_.setValue(std::round(snapshot_.params.revTone * 100.0), juce::dontSendNotification);
    revShimmerSlider_.setValue(std::round(snapshot_.params.revShimmer * 100.0), juce::dontSendNotification);
    revDensitySlider_.setValue(std::round(snapshot_.params.revDensity * 100.0), juce::dontSendNotification);
    skipSilenceBtn_.setToggleState(snapshot_.params.skipLeadingSilence, juce::dontSendNotification);
    skipSilenceBtn_.setButtonText(snapshot_.params.skipLeadingSilence ? "Skip Silence" : "From Start");
    waveformView_.setAutoSliceSettings(snapshot_.params.sliceSec, snapshot_.params.skipLeadingSilence);

    const int curveId = (snapshot_.params.curve == dsp::CurveType::Linear)
                            ? 1
                            : (snapshot_.params.curve == dsp::CurveType::SCurve ? 3 : 2);
    curveBox_.setSelectedId(curveId, juce::dontSendNotification);
    bendSlider_.setValue(snapshot_.params.curveBend, juce::dontSendNotification);
    pitchStartSlider_.setValue(snapshot_.params.pitchStartSemitones, juce::dontSendNotification);
    resonanceSlider_.setValue(std::round(snapshot_.params.resonance * 100.0), juce::dontSendNotification);
    seedSlider_.setValue(static_cast<double>(snapshot_.params.seed), juce::dontSendNotification);

    hpStartSlider_.setValue(snapshot_.params.hpStartHz, juce::dontSendNotification);
    hpEndSlider_.setValue(snapshot_.params.hpEndHz, juce::dontSendNotification);
    lpStartSlider_.setValue(snapshot_.params.lpStartHz, juce::dontSendNotification);
    lpEndSlider_.setValue(snapshot_.params.lpEndHz, juce::dontSendNotification);
    stutterRateBox_.setSelectedId(stutterRateToComboId(snapshot_.params.stutterMaxRate), juce::dontSendNotification);
    stutterSrcBtn_.setButtonText(snapshot_.params.stutterSource == dsp::StutterSource::Moving ? "Moving" : "Frozen");
    stutterSrcBtn_.setToggleState(snapshot_.params.stutterSource == dsp::StutterSource::Frozen, juce::dontSendNotification);

    noiseAmtSlider_.setValue(std::round(snapshot_.params.noiseAmount * 100.0), juce::dontSendNotification);
    spaceBalSlider_.setValue(std::round(snapshot_.params.spaceMixBalance * 100.0), juce::dontSendNotification);
    reverbDecaySlider_.setValue(std::round(snapshot_.params.reverbDecay * 100.0), juce::dontSendNotification);
    delayDivBox_.setSelectedId(delayDivToComboId(snapshot_.params.delayDivision), juce::dontSendNotification);
    delayFbSlider_.setValue(std::round(snapshot_.params.delayFeedback * 100.0), juce::dontSendNotification);
    monoSafetyBtn_.setToggleState(snapshot_.params.lowEndMonoSafety, juce::dontSendNotification);
    monoSafetyBtn_.setButtonText(snapshot_.params.lowEndMonoSafety ? "Mono <120Hz" : "Full Stereo");

    sliceSecSlider_.setEnabled(controlsEnabled);
    revToneSlider_.setEnabled(controlsEnabled);
    revShimmerSlider_.setEnabled(controlsEnabled);
    revDensitySlider_.setEnabled(controlsEnabled);
    skipSilenceBtn_.setEnabled(controlsEnabled);
    curveBox_.setEnabled(controlsEnabled);
    bendSlider_.setEnabled(controlsEnabled);
    pitchStartSlider_.setEnabled(controlsEnabled);
    resonanceSlider_.setEnabled(controlsEnabled);
    seedSlider_.setEnabled(controlsEnabled);
    seedRandBtn_.setEnabled(controlsEnabled);
    hpStartSlider_.setEnabled(controlsEnabled);
    hpEndSlider_.setEnabled(controlsEnabled);
    lpStartSlider_.setEnabled(controlsEnabled);
    lpEndSlider_.setEnabled(controlsEnabled);
    stutterRateBox_.setEnabled(controlsEnabled);
    stutterSrcBtn_.setEnabled(controlsEnabled);
    noiseAmtSlider_.setEnabled(controlsEnabled && snapshot_.params.noiseEnabled);
    spaceBalSlider_.setEnabled(controlsEnabled);
    reverbDecaySlider_.setEnabled(controlsEnabled);
    delayDivBox_.setEnabled(controlsEnabled);
    delayFbSlider_.setEnabled(controlsEnabled);
    monoSafetyBtn_.setEnabled(controlsEnabled);

    const bool nowBatchVisible = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    if (nowBatchVisible != prevBatchVisible || prevEnd != snapshot_.params.endBehavior
        || prevHasSource != snapshot_.hasSource || prevState != snapshot_.state)
    {
        resized();
    }

    // Batch variation buttons
    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        auto& btn = varSelectBtns_[i];
        const bool show = nowBatchVisible && (i < snapshot_.variations.size());
        btn.setVisible(show);
        if (show)
        {
            const bool active = (static_cast<int>(i) == snapshot_.selectedVariationIndex);
            btn.setToggleState(active, juce::dontSendNotification);
            btn.setColour(juce::TextButton::buttonOnColourId, ui::colours::accent.withAlpha(0.22f));
            btn.setColour(juce::TextButton::textColourOnId, ui::colours::accentText);
            btn.setColour(juce::ComboBox::outlineColourId, active ? ui::colours::accent : ui::colours::border);
        }
    }

    varSingleDragBtn_.setVisible(nowBatchVisible);
    if (nowBatchVisible)
    {
        const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                   static_cast<int>(snapshot_.variations.size()) - 1);
        const auto& v = snapshot_.variations[static_cast<std::size_t>(sel)];
        juce::StringArray single;
        single.add(RiseItAudioProcessor::stdPathToJuceFile(v.filePath).getFullPathName());
        varSingleDragBtn_.setDragFiles(single);
        varSingleDragBtn_.setReadyState(true, "Drag #" + juce::String(sel + 1) + " WAV", {}, false);
    }

    if (presetBrowser_.isOpenOrAnimating())
        presetBrowser_.refreshUserPresets(userPresetFiles_, juce::String(snapshot_.params.presetName));

    updateActionBar();
    repaint();
}

void RiseItAudioProcessorEditor::layoutActionBar()
{
    if (actionBarRect_.isEmpty())
        return;

    const bool ready = (snapshot_.state == WorkflowState::Ready && !snapshot_.variations.empty());
    auto ab = actionBarRect_;

    // Left: Preview (+ compact Src A/B pill ONLY when Ready!)
    previewBtn_.setBounds(ab.removeFromLeft(ready ? 142 : 148).reduced(0, 3));
    if (ready)
    {
        ab.removeFromLeft(5);
        previewSrcToggleBtn_.setBounds(ab.removeFromLeft(40).reduced(0, 6));
    }
    ab.removeFromLeft(14);

    // Right: Reveal folder (+ compact rotating Re-Render button when Ready!)
    revealBtn_.setBounds(ab.removeFromRight(44).reduced(0, 3));
    if (ready)
    {
        ab.removeFromRight(7);
        reRenderIconBtn_.setBounds(ab.removeFromRight(44).reduced(0, 3));
    }
    ab.removeFromRight(14);

    // Center HERO single primary CTA slot (Render <-> Drag WAV <-> Re-Render)
    renderBtn_.setBounds(ab);
    dragOutBtn_.setBounds(ab);
}

void RiseItAudioProcessorEditor::updateActionBar()
{
    const auto st = snapshot_.state;
    const bool playing = processor_.isPreviewPlaying();
    const bool ready = (st == WorkflowState::Ready && !snapshot_.variations.empty());
    const bool stale = (st == WorkflowState::Stale);
    const bool rendering = (st == WorkflowState::Rendering);

    // Preview button
    const bool canPreview = snapshot_.hasSource && !rendering;
    previewBtn_.setEnabled(canPreview);
    previewBtn_.setSubtitle({});
    if (playing)
    {
        previewBtn_.setButtonText(processor_.getPreviewKind() == dsp::PreviewKind::RenderedOutput
                                      ? "Stop Riser"
                                      : "Stop Source");
        previewBtn_.setVisualStyle(ui::colours::ok, false, false, ui::colours::ok);
    }
    else
    {
        const bool willPlayRiser = ready && !previewSourceOverride_;
        previewBtn_.setButtonText(snapshot_.hasSource
                                      ? (willPlayRiser ? "Preview Riser" : "Preview Source")
                                      : "Preview");
        previewBtn_.setVisualStyle(ui::colours::borderLight, false, false, ui::colours::textPrimary);
    }

    previewSrcToggleBtn_.setVisible(ready);
    previewSrcToggleBtn_.setEnabled(ready && !rendering);
    previewSrcToggleBtn_.setToggleState(previewSourceOverride_ && ready, juce::dontSendNotification);
    previewSrcToggleBtn_.setColour(juce::ComboBox::outlineColourId,
                                   (previewSourceOverride_ && ready) ? ui::colours::accent : ui::colours::border);

    // ONE dominant Morphing Primary CTA:
    //   Ready     -> ExternalDragButton takes center stage (+ compact Re-Render icon button)
    //   Otherwise -> AnimatedActionButton (Render / Progress Cancel / Amber Re-Render / Retry)
    //   Drag button is strictly disabled & hidden outside WorkflowState::Ready (AD-12!).
    dragOutBtn_.setVisible(ready);
    reRenderIconBtn_.setVisible(ready);
    reRenderIconBtn_.setEnabled(ready);
    renderBtn_.setVisible(!ready);

    const double effBpm = processor_.getEffectiveBpm();
    const int bpb = processor_.getHostTimeSigNumerator();
    const double totalSec = durationSeconds(snapshot_.params.bars, effBpm, bpb)
                            + (snapshot_.params.endBehavior == EndBehavior::Ring ? snapshot_.params.tailSec : 0.0);

    if (ready)
    {
        renderBtn_.setProgressFill(-1.0f);

        juce::StringArray files;
        for (const auto& v : snapshot_.variations)
            files.add(RiseItAudioProcessor::stdPathToJuceFile(v.filePath).getFullPathName());
        dragOutBtn_.setDragFiles(files);

        const int count = static_cast<int>(snapshot_.variations.size());
        if (isDraggingOut_)
        {
            dragOutBtn_.setReadyState(true, "Dragging to FL Studio...", "Release onto Playlist", false);
        }
        else if (count > 1)
        {
            dragOutBtn_.setReadyState(true,
                                      "Drag All " + juce::String(count) + " WAVs to Playlist",
                                      "24-bit PCM   -   or pick #1-#" + juce::String(count) + " above",
                                      false);
        }
        else
        {
            const auto& v0 = snapshot_.variations.front();
            dragOutBtn_.setReadyState(true,
                                      "Drag WAV to Playlist",
                                      formatDurationClock(v0.totalDurationSec)
                                          + "   -   " + juce::String(v0.safety.truePeakDbtp, 1) + " dBTP   -   24-bit",
                                      false);
        }
    }
    else
    {
        // Strictly clear & lock external drag whenever state != Ready (AD-12)
        dragOutBtn_.setDragFiles({});
        dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", {}, stale);

        if (rendering)
        {
            renderBtn_.setEnabled(true);
            renderBtn_.setButtonText("Cancel Render");
            const int pct = static_cast<int>(std::llround(processor_.getRenderProgress() * 100.0));
            renderBtn_.setSubtitle(juce::String(pct) + "%   -   Esc to cancel");
            renderBtn_.setProgressFill(progressAnim_);
            renderBtn_.setVisualStyle(ui::colours::accent, false, false, ui::colours::textPrimary);
        }
        else if (stale)
        {
            renderBtn_.setProgressFill(-1.0f);
            renderBtn_.setEnabled(snapshot_.hasSource);
            renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                         ? ("Re-Render " + juce::String(snapshot_.params.batchCount) + "x Riser")
                                         : "Re-Render Riser");
            renderBtn_.setSubtitle("Settings changed   -   drag locked until updated");
            renderBtn_.setVisualStyle(ui::colours::warn, true, true, ui::colours::textOnAccent);
        }
        else if (st == WorkflowState::Loaded)
        {
            renderBtn_.setProgressFill(-1.0f);
            renderBtn_.setEnabled(snapshot_.hasSource);
            renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                         ? ("Render " + juce::String(snapshot_.params.batchCount) + "x Riser")
                                         : "Render Riser");
            renderBtn_.setSubtitle(formatDurationClock(totalSec) + "   -   24-bit WAV   -   Enter");
            renderBtn_.setVisualStyle(ui::colours::accent, true, true, ui::colours::textOnAccent);
        }
        else if (st == WorkflowState::Error)
        {
            renderBtn_.setProgressFill(-1.0f);
            renderBtn_.setEnabled(true);
            renderBtn_.setButtonText(snapshot_.hasSource ? "Retry Render" : "Browse Audio...");
            renderBtn_.setSubtitle("Click to recover");
            renderBtn_.setVisualStyle(ui::colours::danger, false, false, ui::colours::textPrimary);
        }
        else
        {
            renderBtn_.setProgressFill(-1.0f);
            renderBtn_.setEnabled(false);
            renderBtn_.setButtonText("Render Riser");
            renderBtn_.setSubtitle("Drop a sample above to start");
            renderBtn_.setVisualStyle(ui::colours::border, false, false, ui::colours::textDim);
        }
    }

    revealBtn_.setEnabled(ready || !snapshot_.resolvedExportDir.empty());
    layoutActionBar();
}

void RiseItAudioProcessorEditor::resized()
{
    if (intensityOrb_ == nullptr || pitchKnob_ == nullptr || stutterKnob_ == nullptr
        || filterKnob_ == nullptr || spaceKnob_ == nullptr || widthKnob_ == nullptr
        || levelKnob_ == nullptr)
        return;

    auto area = getLocalBounds();
    if (area.getWidth() < 120 || area.getHeight() < 120)
        return;

    // 1. Airy Minimal Header (52 px - houses stacked RISEIT + BY SUSHIAN brand lockup)
    headerRect_ = area.removeFromTop(52);
    {
        auto h = headerRect_.reduced(20, 11);
        h.removeFromLeft(156); // RISEIT / BY SUSHIAN mark drawn in paint()

        settingsBtn_.setBounds(h.removeFromRight(30));
        h.removeFromRight(8);
        bpmSyncBtn_.setBounds(h.removeFromRight(48).reduced(0, 2));
        h.removeFromRight(6);
        bpmSlider_.setBounds(h.removeFromRight(82).reduced(0, 2));
        h.removeFromRight(12);

        // Centered floating Preset Browser capsule with minimal flanking arrows
        const int pillW = juce::jlimit(196, 286, h.getWidth() - 56);
        auto pGroup = h.withSizeKeepingCentre(pillW + 52, h.getHeight());
        presetPrevBtn_.setBounds(pGroup.removeFromLeft(24).reduced(0, 2));
        pGroup.removeFromLeft(2);
        presetNextBtn_.setBounds(pGroup.removeFromRight(24).reduced(0, 2));
        pGroup.removeFromRight(2);
        presetPillBtn_.setBounds(pGroup);
    }

    // 2. Calm Minimal Status Bar (24 px)
    statusRect_ = area.removeFromBottom(24);

    auto main = area.reduced(22, 8);

    // 3. Morphing Single-Flow Action Bar (48 px)
    actionBarRect_ = main.removeFromBottom(48);
    layoutActionBar();

    main.removeFromBottom(7);
    dividerRect_ = main.removeFromBottom(2);
    main.removeFromBottom(7);

    // 4. Optional Batch variation strip (28 px ONLY when Ready & variations > 1)
    const bool showBatch = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    if (showBatch)
    {
        batchRowRect_ = main.removeFromBottom(28);
        main.removeFromBottom(6);
        auto br = batchRowRect_.reduced(10, 3);
        br.removeFromLeft(56);
        for (std::size_t i = 0; i < snapshot_.variations.size() && i < varSelectBtns_.size(); ++i)
        {
            varSelectBtns_[i].setBounds(br.removeFromLeft(34));
            br.removeFromLeft(4);
        }
        varSingleDragBtn_.setBounds(br.removeFromRight(118));
    }
    else
    {
        batchRowRect_ = {};
    }

    // 5. Expandable 4-Row Advanced Drawer (203 px when open: Reverse-Reverb Base + Curve/Filter/Space)
    const bool showAdv = advancedOpen_;
    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &sliceSecSlider_, &revToneSlider_, &revShimmerSlider_, &revDensitySlider_, &skipSilenceBtn_,
             &curveBox_, &bendSlider_, &pitchStartSlider_, &resonanceSlider_, &batchBar_, &seedSlider_, &seedRandBtn_,
             &hpStartSlider_, &hpEndSlider_, &lpStartSlider_, &lpEndSlider_, &stutterRateBox_, &stutterSrcBtn_,
             &noiseAmtSlider_, &spaceBalSlider_, &reverbDecaySlider_, &delayDivBox_, &delayFbSlider_, &monoSafetyBtn_ })
    {
        c->setVisible(showAdv);
    }

    if (showAdv)
    {
        advancedRect_ = main.removeFromBottom(203);
        main.removeFromBottom(7);

        auto adv = advancedRect_.reduced(14, 9);
        const int rowH = 38;
        auto layoutRowItem = [](juce::Rectangle<int>& row, int w, int gap = 9)
        {
            auto cell = row.removeFromLeft(w);
            cell.removeFromTop(14);
            row.removeFromLeft(gap);
            return cell;
        };

        // Row 0: Reverse-Reverb Base (Slice | Rev Tone | Shimmer | Tail Density | Skip Silence)
        auto r0 = adv.removeFromTop(rowH);
        const int r0BtnW = 96;
        const int r0Flex = juce::jmax(96, (r0.getWidth() - r0BtnW - 36) / 4);
        sliceSecSlider_.setBounds(layoutRowItem(r0, r0Flex));
        revToneSlider_.setBounds(layoutRowItem(r0, r0Flex));
        revShimmerSlider_.setBounds(layoutRowItem(r0, r0Flex));
        revDensitySlider_.setBounds(layoutRowItem(r0, r0Flex));
        skipSilenceBtn_.setBounds(r0.withTrimmedTop(14));

        adv.removeFromTop(11);

        // Row 1: Curve | Bend | Pitch Start | Resonance | Batch 1x/3x/5x | Seed + Rand
        auto r1 = adv.removeFromTop(rowH);
        const int r1Fixed = 96 + 104 + 46 + (9 * 5) + 5;
        const int r1Flex = juce::jmax(82, (r1.getWidth() - r1Fixed) / 4);
        curveBox_.setBounds(layoutRowItem(r1, 96));
        bendSlider_.setBounds(layoutRowItem(r1, r1Flex));
        pitchStartSlider_.setBounds(layoutRowItem(r1, r1Flex));
        resonanceSlider_.setBounds(layoutRowItem(r1, r1Flex));
        batchBar_.setBounds(layoutRowItem(r1, 104));
        seedSlider_.setBounds(layoutRowItem(r1, juce::jmax(72, r1.getWidth() - 50), 5));
        seedRandBtn_.setBounds(r1.withTrimmedTop(14));

        adv.removeFromTop(11);

        // Row 2: HP Start | HP End | LP Start | LP End | Max Rate | Source
        auto r2 = adv.removeFromTop(rowH);
        const int r2FiltW = juce::jmax(92, (r2.getWidth() - 72 - 68 - 45) / 4);
        hpStartSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        hpEndSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        lpStartSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        lpEndSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        stutterRateBox_.setBounds(layoutRowItem(r2, 72));
        stutterSrcBtn_.setBounds(r2.withTrimmedTop(14));

        adv.removeFromTop(11);

        // Row 3: Noise Amt | Space Bal | Reverb Decay | Delay Div | Delay FB | Mono Safety
        auto r3 = adv.removeFromTop(rowH);
        const int r3SldW = juce::jmax(86, (r3.getWidth() - 64 - 92 - 45) / 4);
        noiseAmtSlider_.setBounds(layoutRowItem(r3, r3SldW));
        spaceBalSlider_.setBounds(layoutRowItem(r3, r3SldW));
        reverbDecaySlider_.setBounds(layoutRowItem(r3, r3SldW));
        delayDivBox_.setBounds(layoutRowItem(r3, 64));
        delayFbSlider_.setBounds(layoutRowItem(r3, r3SldW));
        monoSafetyBtn_.setBounds(r3.withTrimmedTop(14));
    }
    else
    {
        advancedRect_ = {};
    }

    // 6. Whisper-Quiet Inline Switch Row (28 px - ZERO knob jitter when toggling Cut/Ring!)
    switchRowRect_ = main.removeFromBottom(28);
    {
        const bool isRing = (snapshot_.params.endBehavior == EndBehavior::Ring);
        auto sw = switchRowRect_;
        const int moreW = (snapshot_.params.batchCount > 1) ? 94 : 78;
        advancedToggleBtn_.setBounds(sw.removeFromRight(moreW).reduced(0, 1));
        sw.removeFromRight(12);

        const int modeW = 122;
        const int endW = 98;
        const int tailW = isRing ? 48 : 0;
        const int tailGap = isRing ? 5 : 0;
        const int noiseW = 154;
        const int groupGap = 16;
        const int clusterW = modeW + groupGap + endW + tailGap + tailW + groupGap + noiseW;

        // Slightly shift cluster left into available width so it centers optically on the full window
        const int startX = juce::jmax(sw.getX(),
                                      switchRowRect_.getCentreX() - clusterW / 2 - (moreW / 4));
        auto row = juce::Rectangle<int>(startX, sw.getY(),
                                        juce::jmin(clusterW, sw.getRight() - startX), sw.getHeight());
        modeBar_.setBounds(row.removeFromLeft(modeW));
        row.removeFromLeft(groupGap);
        endBar_.setBounds(row.removeFromLeft(endW));
        if (isRing)
        {
            row.removeFromLeft(tailGap);
            tailSlider_.setBounds(row.removeFromLeft(tailW).reduced(0, 2));
        }
        row.removeFromLeft(groupGap);
        noiseBar_.setBounds(row.removeFromLeft(noiseW));
        row.removeFromLeft(groupGap);
        const int morphModeW = 118;
        morphModeBar_.setBounds(row.removeFromLeft(morphModeW));
    }

    // Morph slider row (directly under switch row, only visible when morph mode is Blend)
    const int morphH = morphActive_ ? 24 : 0;
    auto morphRow = main.removeFromBottom(morphH);
    if (morphActive_)
    {
        const int morphSliderW = 220;
        morphSlider_.setBounds(morphRow.withLeft(morphRow.getRight() - morphSliderW).reduced(2, 0));
    }

    main.removeFromBottom(6);

    // 7. Wide Sapphire-Glass Oscilloscope / Drop-Zone (~115 px default)
    const int waveH = juce::jlimit(94, 146, main.getHeight() * 31 / 100);
    const auto waveRect = main.removeFromTop(waveH);
    waveformView_.setBounds(waveRect);
    if (snapshot_.hasSource)
    {
        auto tr = waveRect.reduced(12, 6).removeFromTop(21);
        clearBtn_.setBounds(tr.removeFromRight(22));
        tr.removeFromRight(5);
        browseBtn_.setBounds(tr.removeFromRight(62));
    }

    main.removeFromTop(9);

    // 8. Calm Centered Timing Line: BARS (1 2 4 8 16) + Floating Mono Clock
    timingRowRect_ = main.removeFromTop(29);
    {
        const int barW = 228;
        const int lblW = 48;
        const int clkW = 82;
        const int gap = 14;
        const int totalW = lblW + barW + gap + clkW;
        auto tr = timingRowRect_.withSizeKeepingCentre(juce::jmin(totalW, timingRowRect_.getWidth()),
                                                       timingRowRect_.getHeight());
        barsLabelRect_ = tr.removeFromLeft(lblW);
        barsBar_.setBounds(tr.removeFromLeft(barW));
        tr.removeFromLeft(gap);
        clockInfoRect_ = tr;
    }

    main.removeFromTop(4);

    // 9. ICONIC SYMMETRIC ORBITAL KNOB STAGE (one seamless canvas, zero nested boxes!)
    stageRect_ = main;
    {
        const int cx = stageRect_.getCentreX();
        const int cy = stageRect_.getCentreY();
        const int stageW = stageRect_.getWidth();
        const int stageH = stageRect_.getHeight();

        // Giant centerpiece Hero INTENSITY orb
        const int orbD = juce::jlimit(136, 214, juce::jmin(stageH - 6, stageW * 27 / 100));
        intensityOrb_->setBounds(cx - orbD / 2, cy - orbD / 2, orbD, orbD);

        // Generous symmetric satellite knobs orbiting left & right
        const int knobH = juce::jlimit(68, 102, (stageH - 12) / 2);
        const int knobW = juce::jlimit(82, 104, (stageW - orbD - 84) / 4);
        const int vertOff = juce::jmax(knobH / 2 + 4, (stageH - knobH) / 2 - 2);

        const int halfWing = (stageW - orbD) / 2;
        const int innerXOff = orbD / 2 + juce::jmax(knobW / 2 + 20, halfWing * 34 / 100);
        const int outerXOff = orbD / 2 + juce::jmax(innerXOff - orbD / 2 + knobW + 10, halfWing * 76 / 100);
        const int clampedOuter = juce::jmin(outerXOff, stageW / 2 - knobW / 2 - 4);
        const int clampedInner = juce::jmin(innerXOff, clampedOuter - knobW + 14);

        auto placeKnob = [&](MacroKnob& k, int kx, int ky)
        {
            k.setBounds(kx - knobW / 2, ky - knobH / 2, knobW, knobH);
        };

        // Left orbital wing (Tone & Motion)
        placeKnob(*pitchKnob_,   cx - clampedInner, cy - vertOff);
        placeKnob(*stutterKnob_, cx - clampedOuter, cy);
        placeKnob(*filterKnob_,  cx - clampedInner, cy + vertOff);

        // Right orbital wing (Space & Output)
        placeKnob(*spaceKnob_,   cx + clampedInner, cy - vertOff);
        placeKnob(*widthKnob_,   cx + clampedOuter, cy);
        placeKnob(*levelKnob_,   cx + clampedInner, cy + vertOff);
    }

    // Full-window non-modal animated overlays
    presetBrowser_.setBounds(getLocalBounds());
    settingsOverlay_.setBounds(getLocalBounds());
}

void RiseItAudioProcessorEditor::paint(juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();

    // 1. Deep serene midnight obsidian-sapphire seamless canvas
    juce::ColourGradient chassisGrad(juce::Colour(0xff101524), full.getX(), full.getY(),
                                     juce::Colour(0xff080b13), full.getX(), full.getBottom(), false);
    chassisGrad.addColour(0.50, ui::colours::bg);
    g.setGradientFill(chassisGrad);
    g.fillRect(full);

    // Soft atmospheric radial glow behind the giant central Hero Orb
    if (!stageRect_.isEmpty())
    {
        const auto sc = stageRect_.getCentre().toFloat();
        const float glowR = std::min(full.getWidth() * 0.42f, 340.0f);
        const float energy = (intensityOrb_ != nullptr)
                                 ? (0.040f + 0.038f * intensityOrb_->getAnimNorm()
                                    + 0.045f * intensityOrb_->getDragAmount())
                                 : 0.05f;
        juce::ColourGradient stageGlow(ui::colours::accent.withAlpha(energy), sc.x, sc.y,
                                       juce::Colours::transparentBlack, sc.x + glowR, sc.y, true);
        g.setGradientFill(stageGlow);
        g.fillRect(stageRect_.expanded(80, 50));

        // Faint subtle concentric orbital guide ellipses framing the 6 satellite knobs
        const float rx = static_cast<float>(stageRect_.getWidth()) * 0.365f;
        const float ry = static_cast<float>(stageRect_.getHeight()) * 0.45f;
        g.setColour(ui::colours::border.withAlpha(0.11f));
        g.drawEllipse(sc.x - rx, sc.y - ry, rx * 2.0f, ry * 2.0f, 0.75f);

        // Delicate signal-routing constellation curves connecting the 6 knobs to INTENSITY!
        // Gently illuminate when dragging INTENSITY (visually teaching what Intensity scales!)
        if (intensityOrb_ != nullptr && pitchKnob_ != nullptr && stutterKnob_ != nullptr
            && filterKnob_ != nullptr && spaceKnob_ != nullptr && widthKnob_ != nullptr
            && levelKnob_ != nullptr)
        {
            const float orbDrag = intensityOrb_->getDragAmount();
            const float orbHover = intensityOrb_->getHoverAmount();
            const float orbR = static_cast<float>(intensityOrb_->getWidth()) * 0.47f;

            auto drawConstellationLink = [&](const MacroKnob& knob,
                                             juce::Colour tint,
                                             float laneActivity,
                                             bool scaledByIntensity)
            {
                const auto kp = knob.getDialCentreInParent();
                const float dx = kp.x - sc.x;
                const float dy = kp.y - sc.y;
                const float dist = std::hypot(dx, dy);
                if (dist <= orbR + 28.0f)
                    return;

                const float ux = dx / dist;
                const float uy = dy / dist;
                const juce::Point<float> p0(sc.x + ux * (orbR + 3.0f), sc.y + uy * (orbR + 3.0f));
                const juce::Point<float> p1(kp.x - ux * 33.0f, kp.y - uy * 33.0f);
                // Gentle graceful bend toward the horizontal midline
                const juce::Point<float> ctrl((p0.x + p1.x) * 0.5f,
                                              p0.y * 0.38f + p1.y * 0.62f);

                const float knobAct = std::max(knob.getHoverAmount() * 0.65f, knob.getDragAmount());
                const float intAct = scaledByIntensity
                                         ? (orbDrag * (0.35f + 0.65f * laneActivity) + orbHover * 0.18f)
                                         : 0.0f;
                const float alpha = std::clamp(0.055f + 0.045f * laneActivity + 0.24f * knobAct + 0.26f * intAct,
                                               0.0f, 0.52f);

                juce::Path path;
                path.startNewSubPath(p0);
                path.quadraticTo(ctrl, p1);
                juce::ColourGradient lg(tint.withAlpha(alpha), p0.x, p0.y,
                                        tint.withAlpha(alpha * 0.45f), p1.x, p1.y, false);
                g.setGradientFill(lg);
                g.strokePath(path, juce::PathStrokeType(0.95f + 0.7f * std::max(knobAct, intAct),
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
            };

            const auto& p = snapshot_.params;
            drawConstellationLink(*pitchKnob_,   ui::colours::accentText,
                                  static_cast<float>(std::min(1.0, std::abs(p.pitchEndSemitones) / 12.0)), true);
            drawConstellationLink(*stutterKnob_, ui::colours::accentText,
                                  static_cast<float>(p.stutterAmount), true);
            drawConstellationLink(*filterKnob_,  ui::colours::curveAlt,
                                  static_cast<float>(p.filterAmount), true);
            drawConstellationLink(*spaceKnob_,   ui::colours::accentText,
                                  static_cast<float>(p.spaceAmount), true);
            drawConstellationLink(*widthKnob_,   ui::colours::accentText,
                                  static_cast<float>(p.widthAmount), true);
            drawConstellationLink(*levelKnob_,   ui::colours::textLabel,
                                  static_cast<float>(std::clamp(p.level / 1.5, 0.0, 1.0)), false);
        }
    }

    // 2. Airy Minimal Header (luminous emblem + stacked RISEIT / BY SUSHIAN in Orbitron)
    {
        const auto hr = headerRect_.toFloat();
        juce::ColourGradient lineGrad(ui::colours::border.withAlpha(0.0f), hr.getX() + 20.0f, hr.getBottom(),
                                      ui::colours::border.withAlpha(0.0f), hr.getRight() - 20.0f, hr.getBottom(), false);
        lineGrad.addColour(0.5, ui::colours::borderLight.withAlpha(0.34f));
        g.setGradientFill(lineGrad);
        g.fillRect(hr.getX() + 20.0f, hr.getBottom() - 1.0f, hr.getWidth() - 40.0f, 1.0f);

        const juce::Rectangle<float> markR(20.0f, hr.getCentreY() - 15.0f, 30.0f, 30.0f);
        ui::drawBrandMark(g, markR);

        const float textX = markR.getRight() + 10.0f;
        const float textMaxW = 122.0f;
        const auto titleR = juce::Rectangle<float>(textX, hr.getY() + 6.5f, textMaxW, 21.0f);
        const auto brandFont = ui::makeBrandFont(17.8f, 0.14f, true);
        g.setFont(brandFont);
        g.setColour(ui::colours::accent.withAlpha(0.32f));
        g.drawText("RISEIT", titleR.translated(0.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour(ui::colours::textPrimary);
        g.drawText("RISEIT", titleR, juce::Justification::centredLeft, false);

        // Prominent luminous "BY SUSHIAN" developer signature locked beneath RISEIT
        const juce::String author = juce::String::fromUTF8(
            kPluginAuthor.data(), static_cast<int>(kPluginAuthor.size()));
        const float subY = hr.getY() + 28.5f;
        const float subH = 15.0f;
        const float dotCy = subY + subH * 0.5f;

        g.setColour(ui::colours::accent.withAlpha(0.34f));
        g.fillEllipse(textX - 1.4f, dotCy - 3.3f, 6.6f, 6.6f);
        g.setColour(ui::colours::accentText);
        g.fillEllipse(textX + 0.2f, dotCy - 1.7f, 3.4f, 3.4f);

        const auto byFont = ui::makeTrackedLabelFont(7.8f, false);
        const auto authFont = ui::makeBrandFont(9.8f, 0.16f, false);
        const float byW = std::ceil(juce::TextLayout::getStringWidth(byFont, "BY"));
        const float byX = textX + 7.6f;

        g.setFont(byFont);
        g.setColour(ui::colours::textLabel.withAlpha(0.90f));
        g.drawText("BY", juce::Rectangle<float>(byX, subY, byW + 2.0f, subH),
                   juce::Justification::centredLeft, false);

        const auto authR = juce::Rectangle<float>(byX + byW + 5.0f, subY,
                                                  std::max(50.0f, textMaxW - (byX - textX) - byW), subH);
        g.setFont(authFont);
        g.setColour(ui::colours::accent.withAlpha(0.38f));
        g.drawText(author, authR.translated(0.0f, 0.75f), juce::Justification::centredLeft, false);
        g.setColour(ui::colours::accentText.interpolatedWith(ui::colours::textPrimary, 0.26f));
        g.drawText(author, authR, juce::Justification::centredLeft, false);
    }

    // 3. Calm Centered Timing Line Labels & Frameless Tabular Output Clock
    {
        g.setColour(ui::colours::textDim);
        g.setFont(ui::makeOrbitronLabelFont(8.6f, 0.12f, true));
        g.drawText("BARS", barsLabelRect_, juce::Justification::centredLeft, false);

        const double effBpm = processor_.getEffectiveBpm();
        const int bpb = processor_.getHostTimeSigNumerator();
        const double totalSec = durationSeconds(snapshot_.params.bars, effBpm, bpb)
                                + (snapshot_.params.endBehavior == EndBehavior::Ring ? snapshot_.params.tailSec : 0.0);

        g.setFont(ui::makeMonoFont(12.6f, 0.02f));
        g.setColour(ui::colours::accentText.withAlpha(0.94f));
        g.drawText(formatDurationClock(totalSec), clockInfoRect_, juce::Justification::centredLeft, false);
    }

    // 4. Subtle Hairline Dots Separating the Quiet Inline Switch Groups
    if (!switchRowRect_.isEmpty())
    {
        const float cy = static_cast<float>(switchRowRect_.getCentreY());
        auto drawSepDot = [&](float x)
        {
            g.setColour(ui::colours::borderLight.withAlpha(0.38f));
            g.fillEllipse(x - 1.25f, cy - 1.25f, 2.5f, 2.5f);
        };
        drawSepDot(static_cast<float>(modeBar_.getRight()) + 8.0f);
        const int endRight = tailSlider_.isVisible() ? tailSlider_.getRight() : endBar_.getRight();
        drawSepDot(static_cast<float>(endRight) + 8.0f);
    }

    // 5. Expandable 4-Row Advanced Drawer
    if (advancedOpen_ && !advancedRect_.isEmpty())
    {
        const float a = std::clamp(advFadeAnim_, 0.15f, 1.0f);
        const auto ar = advancedRect_.toFloat();
        drawDrawerGlass(g, ar, 11.0f);

        // Subtle emerald-cyan wash highlighting Row 0 (Reverse-Reverb Base)
        g.setColour(ui::colours::ok.withAlpha(0.045f * a));
        g.fillRoundedRectangle(ar.getX() + 4.0f, ar.getY() + 4.0f, ar.getWidth() - 8.0f, 46.0f, 7.0f);

        g.setColour(ui::colours::ok.withAlpha(0.24f * a));
        g.drawHorizontalLine(advancedRect_.getY() + 52, ar.getX() + 14.0f, ar.getRight() - 14.0f);
        g.setColour(ui::colours::border.withAlpha(0.26f * a));
        g.drawHorizontalLine(advancedRect_.getY() + 101, ar.getX() + 14.0f, ar.getRight() - 14.0f);
        g.drawHorizontalLine(advancedRect_.getY() + 150, ar.getX() + 14.0f, ar.getRight() - 14.0f);

        const auto baseCol = ui::colours::ok.brighter(0.25f).withAlpha(a);
        const auto lblCol = ui::colours::textLabel.withAlpha(a);
        auto labelAbove = [&](const juce::Component& c, const juce::String& title, juce::Colour col)
        {
            const auto b = c.getBounds();
            drawCompactLabel(g, { b.getX(), b.getY() - 14, juce::jmax(56, b.getWidth()), 13 },
                             title, juce::Justification::centredLeft, col);
        };
        labelAbove(sliceSecSlider_, "REV SLICE", baseCol);
        labelAbove(revToneSlider_, "REV TONE", baseCol);
        labelAbove(revShimmerSlider_, "SHIMMER", baseCol);
        labelAbove(revDensitySlider_, "TAIL DENSITY", baseCol);
        labelAbove(skipSilenceBtn_, "ONSET", baseCol);

        labelAbove(curveBox_, "CURVE", lblCol);
        labelAbove(bendSlider_, "BEND", lblCol);
        labelAbove(pitchStartSlider_, "PITCH START", lblCol);
        labelAbove(resonanceSlider_, "RESONANCE", lblCol);
        labelAbove(batchBar_, "BATCH", lblCol);
        labelAbove(seedSlider_, "SEED", lblCol);

        labelAbove(hpStartSlider_, "HP START", lblCol);
        labelAbove(hpEndSlider_, "HP END", lblCol);
        labelAbove(lpStartSlider_, "LP START", lblCol);
        labelAbove(lpEndSlider_, "LP END", lblCol);
        labelAbove(stutterRateBox_, "MAX RATE", lblCol);
        labelAbove(stutterSrcBtn_, "SOURCE", lblCol);

        labelAbove(noiseAmtSlider_, "NOISE AMT", lblCol);
        labelAbove(spaceBalSlider_, "REV / DLY", lblCol);
        labelAbove(reverbDecaySlider_, "DECAY", lblCol);
        labelAbove(delayDivBox_, "DLY DIV", lblCol);
        labelAbove(delayFbSlider_, "FEEDBACK", lblCol);
        labelAbove(monoSafetyBtn_, "LOW-END", lblCol);
    }

    // 6. Optional Batch Variation Strip (Ready & batch > 1 only)
    if (!batchRowRect_.isEmpty())
    {
        const auto br = batchRowRect_.toFloat();
        g.setColour(ui::colours::well.brighter(0.04f));
        g.fillRoundedRectangle(br, 7.0f);
        g.setColour(ui::colours::accent.withAlpha(0.30f));
        g.drawRoundedRectangle(br, 7.0f, 0.85f);

        drawCompactLabel(g, batchRowRect_.reduced(10, 0).withWidth(54), "TAKES",
                         juce::Justification::centredLeft, ui::colours::accentText);

        if (!snapshot_.variations.empty())
        {
            const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                       static_cast<int>(snapshot_.variations.size()) - 1);
            const auto& v = snapshot_.variations[static_cast<std::size_t>(sel)];
            const juce::String info = "Seed " + juce::String(v.seed)
                                      + "   -   " + juce::String(v.safety.truePeakDbtp, 1) + " dBTP";
            g.setColour(ui::colours::textDim);
            g.setFont(ui::makeMonoFont(9.6f));
            g.drawText(info, batchRowRect_.withTrimmedLeft(258).withTrimmedRight(130),
                       juce::Justification::centredLeft, true);
        }
    }

    // 7. Razor-Thin Ambient State Divider Line above Action Bar
    if (!dividerRect_.isEmpty())
    {
        const auto dr = dividerRect_.toFloat();
        juce::Colour lineCol = ui::colours::border.withAlpha(0.36f);
        if (snapshot_.state == WorkflowState::Ready)
            lineCol = ui::colours::ok.withAlpha(0.45f);
        else if (snapshot_.state == WorkflowState::Stale)
            lineCol = ui::colours::warn.withAlpha(0.50f);
        else if (snapshot_.state == WorkflowState::Error)
            lineCol = ui::colours::danger.withAlpha(0.55f);
        else if (snapshot_.state == WorkflowState::Rendering)
            lineCol = ui::colours::accent.withAlpha(0.70f);

        juce::ColourGradient dg(juce::Colours::transparentBlack, dr.getX(), dr.getY(),
                                juce::Colours::transparentBlack, dr.getRight(), dr.getY(), false);
        dg.addColour(0.5, lineCol);
        g.setGradientFill(dg);
        g.fillRect(dr.withHeight(1.2f));
    }

    // 8. Quiet Minimal Single-Line Status Whisper with Breathing LED Dot
    {
        const auto sr = statusRect_.toFloat();
        g.setColour(juce::Colour(0xff060911));
        g.fillRect(sr);

        juce::ColourGradient topLine(ui::colours::border.withAlpha(0.0f), sr.getX(), sr.getY(),
                                     ui::colours::border.withAlpha(0.0f), sr.getRight(), sr.getY(), false);
        topLine.addColour(0.5, ui::colours::borderLight.withAlpha(0.28f));
        g.setGradientFill(topLine);
        g.fillRect(sr.getX(), sr.getY(), sr.getWidth(), 1.0f);

        juce::String stateWord = "EMPTY";
        juce::Colour dotCol = ui::colours::textDim;
        juce::String detail = "Drop an audio file or press Ctrl+O";

        if (isDraggingOut_)
        {
            stateWord = "DRAGGING";
            dotCol = ui::colours::ok;
            detail = "Release onto FL Studio Playlist";
        }
        else
        {
            switch (snapshot_.state)
            {
                case WorkflowState::Empty:
                    break;
                case WorkflowState::Loaded:
                    stateWord = "LOADED";
                    dotCol = ui::colours::accentText;
                    detail = "Tweak Intensity & macros, then click Render Riser";
                    break;
                case WorkflowState::Rendering:
                    stateWord = "RENDERING";
                    dotCol = ui::colours::accent;
                    detail = "Generating 24-bit deterministic riser...";
                    break;
                case WorkflowState::Ready:
                    stateWord = "READY";
                    dotCol = ui::colours::ok;
                    if (!snapshot_.variations.empty())
                    {
                        const int srHz = static_cast<int>(std::llround(snapshot_.lastRenderedSampleRate));
                        detail = "WAV ready to drag   -   "
                                 + juce::String(srHz / 1000.0, (srHz % 1000 == 0) ? 0 : 1) + " kHz / 24-bit   -   "
                                 + juce::String(static_cast<int>(std::llround(snapshot_.lastWallTimeMs))) + " ms";
                    }
                    break;
                case WorkflowState::Stale:
                    stateWord = "STALE";
                    dotCol = ui::colours::warn;
                    detail = snapshot_.statusDetail.empty()
                                 ? "Parameters changed   -   re-render required"
                                 : juce::String(snapshot_.statusDetail);
                    break;
                case WorkflowState::Error:
                    stateWord = "ERROR";
                    dotCol = ui::colours::danger;
                    detail = snapshot_.errorMessage.empty()
                                 ? "Could not complete operation. Check source or Export folder."
                                 : juce::String(snapshot_.errorMessage);
                    break;
            }
        }

        auto inner = statusRect_.reduced(22, 0).toFloat();
        const float pulse = (snapshot_.state == WorkflowState::Empty)
                                ? 0.50f
                                : (0.55f + 0.45f * std::sin(statusPulsePhase_));
        const float ledCx = inner.getX() + 3.0f;
        const float ledCy = inner.getCentreY();
        const float haloR = 3.8f + 2.2f * pulse;
        g.setColour(dotCol.withAlpha(0.14f + 0.22f * pulse));
        g.fillEllipse(ledCx - haloR, ledCy - haloR, haloR * 2.0f, haloR * 2.0f);
        g.setColour(dotCol.withAlpha(0.78f + 0.22f * pulse));
        g.fillEllipse(ledCx - 2.1f, ledCy - 2.1f, 4.2f, 4.2f);

        inner.removeFromLeft(13.0f);
        const auto lblFont = ui::makeTrackedLabelFont(8.0f, true);
        const float lblW = std::ceil(juce::TextLayout::getStringWidth(lblFont, stateWord)) + 10.0f;
        g.setFont(lblFont);
        g.setColour(dotCol);
        g.drawText(stateWord, inner.removeFromLeft(lblW), juce::Justification::centredLeft, false);

        g.setColour(snapshot_.state == WorkflowState::Error ? ui::colours::danger : ui::colours::textDim);
        g.setFont(ui::makeFont(9.8f, false));
        g.drawFittedText(detail, inner.toNearestInt(), juce::Justification::centredLeft, 1);
    }
}

bool RiseItAudioProcessorEditor::isTextInputFocused()
{
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    return dynamic_cast<juce::TextEditor*>(focused) != nullptr;
}

bool RiseItAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (presetBrowser_.isOpenOrAnimating())
        {
            presetBrowser_.closeAnimated();
            refreshPresetDisplay(0);
            return true;
        }
        if (settingsOverlay_.isOpenOrAnimating())
        {
            settingsOverlay_.closeAnimated();
            settingsBtn_.setToggleState(false, juce::dontSendNotification);
            return true;
        }
        if (snapshot_.state == WorkflowState::Rendering)
        {
            processor_.cancelRender();
            return true;
        }
        return false;
    }

    if (isTextInputFocused())
        return false;

    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();

    if (mods.isCommandDown() && (code == 'O' || code == 'o'))
    {
        openBrowseDialog();
        return true;
    }
    if (mods.isCommandDown() && (code == 'R' || code == 'r'))
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
            processor_.startRender();
        return true;
    }

    if (presetBrowser_.isOpenOrAnimating() || settingsOverlay_.isOpenOrAnimating())
        return false;

    if (key == juce::KeyPress::spaceKey)
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
        {
            const bool forceSrc = previewSourceOverride_ || snapshot_.state != WorkflowState::Ready;
            processor_.togglePreview(forceSrc);
            updateActionBar();
        }
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
            processor_.startRender();
        return true;
    }
    if (code == 'P' || code == 'p')
    {
        togglePresetBrowser();
        return true;
    }
    if (code == 'A' || code == 'a')
    {
        toggleAdvancedDrawer();
        return true;
    }
    if (!mods.isAnyModifierKeyDown() && code >= '1' && code <= '5' && snapshot_.state != WorkflowState::Rendering)
    {
        const int idx = code - '1';
        const int bars = kBarChoices[static_cast<std::size_t>(idx)];
        processor_.mutateParams([bars](dsp::RenderParams& p) { p.bars = bars; },
                                "Length changed. Re-render required.", false);
        return true;
    }
    return false;
}

bool RiseItAudioProcessorEditor::hasSupportedAudioExtension(const juce::File& file)
{
    const auto ext = file.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".flac" || ext == ".aif" || ext == ".aiff"
           || ext == ".ogg" || ext == ".mp3";
}

bool RiseItAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
        if (hasSupportedAudioExtension(juce::File(f)))
            return true;
    return false;
}

void RiseItAudioProcessorEditor::fileDragEnter(const juce::StringArray&, int, int)
{
    waveformView_.setFileDragHover(true);
}

void RiseItAudioProcessorEditor::fileDragExit(const juce::StringArray&)
{
    waveformView_.setFileDragHover(false);
}

void RiseItAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    waveformView_.setFileDragHover(false);
    for (const auto& f : files)
    {
        const juce::File candidate(f);
        if (hasSupportedAudioExtension(candidate) && candidate.existsAsFile())
        {
            processor_.loadSourceFile(candidate);
            break;
        }
    }
}

void RiseItAudioProcessorEditor::openBrowseDialog()
{
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load Audio Sample into RiseIt",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.flac;*.aif;*.aiff;*.ogg;*.mp3");
    const auto flags = juce::FileBrowserComponent::openMode
                       | juce::FileBrowserComponent::canSelectFiles;
    fileChooser_->launchAsync(flags, [this](const juce::FileChooser& chooser)
    {
        const auto f = chooser.getResult();
        if (f.existsAsFile())
            processor_.loadSourceFile(f);
    });
}

void RiseItAudioProcessorEditor::openSavePresetDialog()
{
    const auto dir = RiseItAudioProcessor::stdPathToJuceFile(RiseItAudioProcessor::getDefaultPresetsDirectory());
    dir.createDirectory();
    const juce::String suggested = (snapshot_.params.presetName.empty()
                                        ? juce::String("MyRiser")
                                        : juce::String(snapshot_.params.presetName))
                                       .retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_- ")
                                       .trim() + ".json";
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Save RiseIt User Preset", dir.getChildFile(suggested), "*.json");
    const auto flags = juce::FileBrowserComponent::saveMode
                       | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::warnAboutOverwriting;
    fileChooser_->launchAsync(flags, [this](const juce::FileChooser& chooser)
    {
        auto f = chooser.getResult();
        if (f == juce::File{})
            return;
        if (!f.hasFileExtension(".json"))
            f = f.withFileExtension(".json");
        std::string err;
        if (processor_.saveUserPreset(f, err))
        {
            userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
            refreshPresetDisplay(0);
            if (presetBrowser_.isOpenOrAnimating())
                presetBrowser_.refreshUserPresets(userPresetFiles_, juce::String(processor_.getUiSnapshot().params.presetName));
        }
    });
}

void RiseItAudioProcessorEditor::openLoadPresetDialog()
{
    const auto dir = RiseItAudioProcessor::stdPathToJuceFile(RiseItAudioProcessor::getDefaultPresetsDirectory());
    dir.createDirectory();
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load RiseIt User Preset", dir, "*.json");
    const auto flags = juce::FileBrowserComponent::openMode
                       | juce::FileBrowserComponent::canSelectFiles;
    fileChooser_->launchAsync(flags, [this](const juce::FileChooser& chooser)
    {
        const auto f = chooser.getResult();
        if (!f.existsAsFile())
            return;
        std::string err;
        if (processor_.loadUserPreset(f, err))
        {
            userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
            refreshPresetDisplay(0);
            if (presetBrowser_.isOpenOrAnimating())
                presetBrowser_.refreshUserPresets(userPresetFiles_, juce::String(processor_.getUiSnapshot().params.presetName));
        }
    });
}

void RiseItAudioProcessorEditor::openPresetsFolderInExplorer()
{
    const auto dir = RiseItAudioProcessor::stdPathToJuceFile(RiseItAudioProcessor::getDefaultPresetsDirectory());
    dir.createDirectory();
    dir.startAsProcess();
}

void RiseItAudioProcessorEditor::revealExportsInExplorer()
{
    if (snapshot_.state == WorkflowState::Ready && !snapshot_.variations.empty())
    {
        const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                   static_cast<int>(snapshot_.variations.size()) - 1);
        const auto f = RiseItAudioProcessor::stdPathToJuceFile(snapshot_.variations[static_cast<std::size_t>(sel)].filePath);
        if (f.existsAsFile())
        {
            f.revealToUser();
            return;
        }
    }
    const auto dir = RiseItAudioProcessor::stdPathToJuceFile(snapshot_.resolvedExportDir);
    dir.createDirectory();
    dir.startAsProcess();
}

void RiseItAudioProcessorEditor::applyMorphParams()
{
    const auto& presets = dsp::getFactoryPresets();
    const std::size_t a = static_cast<std::size_t>(std::clamp(presetAIndex_, 0, static_cast<int>(presets.size()) - 1));
    const std::size_t b = static_cast<std::size_t>(std::clamp(presetBIndex_, 0, static_cast<int>(presets.size()) - 1));

    const auto& pa = presets[a].params.sanitized();
    const auto& pb = presets[b].params.sanitized();

    const float t = morphPercent_ / 100.0f;

    if (!morphActive_ || t <= 0.0f)
    {
        processor_.applyFactoryPreset(presetAIndex_);
        return;
    }
    if (t >= 1.0f)
    {
        processor_.applyFactoryPreset(presetBIndex_);
        return;
    }

    dsp::RenderParams blended = pa;
    blended.presetName = "Morph: " + presets[a].name + " -> " + presets[b].name;

    // Interpolate key musical parameters between preset A and preset B.
    const auto lerp = [t](double a0, double b0) { return a0 + (b0 - a0) * static_cast<double>(t); };

    blended.intensity = lerp(pa.intensity, pb.intensity);
    blended.pitchStartSemitones = lerp(pa.pitchStartSemitones, pb.pitchStartSemitones);
    blended.pitchEndSemitones = lerp(pa.pitchEndSemitones, pb.pitchEndSemitones);
    blended.stutterAmount = lerp(pa.stutterAmount, pb.stutterAmount);
    blended.filterAmount = lerp(pa.filterAmount, pb.filterAmount);
    blended.spaceAmount = lerp(pa.spaceAmount, pb.spaceAmount);
    blended.widthAmount = lerp(pa.widthAmount, pb.widthAmount);
    blended.level = lerp(pa.level, pb.level);
    blended.sliceSec = lerp(pa.sliceSec, pb.sliceSec);
    blended.revTone = lerp(pa.revTone, pb.revTone);
    blended.revDensity = lerp(pa.revDensity, pb.revDensity);
    blended.curveBend = lerp(pa.curveBend, pb.curveBend);

    // Keep timing/source context from current state.
    {
        std::lock_guard<std::mutex> lock(processor_.stateMutex_);
        blended.bars = snapshot_.params.bars;
        blended.bpm = snapshot_.params.bpm;
        blended.beatsPerBar = snapshot_.params.beatsPerBar;
        blended.outputSampleRate = snapshot_.params.outputSampleRate;
        blended.regionStartSec = snapshot_.params.regionStartSec;
        blended.regionEndSec = snapshot_.params.regionEndSec;
        blended.batchCount = snapshot_.params.batchCount;
        blended.seed = snapshot_.params.seed;
    }

    processor_.mutateParams([blended](dsp::RenderParams& p) { p = blended.sanitized(); },
                            "Preset morphed. Re-render required.");
}

} // namespace riseit
