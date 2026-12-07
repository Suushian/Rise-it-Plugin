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
    return juce::String(v, 1) + " s";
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
                      juce::Colour col = ui::colours::textLabel)
{
    g.setColour(col);
    g.setFont(ui::makeTrackedLabelFont(8.5f, true));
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
    s.setColour(juce::Slider::textBoxOutlineColourId, ui::colours::border.withAlpha(0.55f));
}

void drawGlassCard(juce::Graphics& g, juce::Rectangle<float> rect, float radius = 12.0f)
{
    if (rect.getWidth() < 4.0f || rect.getHeight() < 4.0f)
        return;

    // Soft elevated ambient shadow
    g.setColour(juce::Colours::black.withAlpha(0.32f));
    g.fillRoundedRectangle(rect.translated(0.0f, 3.0f).expanded(0.5f), radius + 0.5f);

    // Subtle smoked sapphire glass gradient
    juce::ColourGradient grad(ui::colours::surface.brighter(0.025f), rect.getX(), rect.getY(),
                              ui::colours::bg.brighter(0.015f), rect.getX(), rect.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(rect, radius);

    // Crisp tapered specular catchlight along top edge
    ui::drawSpecularTopEdge(g, rect, radius + 6.0f, 0.095f);

    // Whisper-thin refined hairline border
    g.setColour(ui::colours::border.withAlpha(0.62f));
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
    const bool enabled = isEnabled();
    const bool toggled = getToggleState();

    if (enabled && (toggled || hoverAnim_ > 0.02f))
        ui::drawSoftGlowRect(g, area, 6.5f, ui::colours::accent,
                             toggled ? 0.44f : (0.20f * hoverAnim_), 4.2f);

    juce::Colour bg = toggled
                          ? ui::colours::accent.withAlpha(0.20f + 0.06f * hoverAnim_)
                          : ui::colours::surfaceAlt.darker(0.16f).interpolatedWith(
                                ui::colours::surfaceHover, hoverAnim_ * 0.85f);
    if (!enabled)
        bg = ui::colours::well.withAlpha(0.65f);

    g.setColour(bg);
    g.fillRoundedRectangle(area, 6.5f);

    if (enabled && (toggled || hoverAnim_ > 0.05f))
        ui::drawSpecularTopEdge(g, area, 5.0f, toggled ? 0.22f : (0.12f * hoverAnim_));

    const auto borderCol = !enabled
                               ? ui::colours::border.withAlpha(0.38f)
                               : (toggled
                                      ? ui::colours::accent.withAlpha(0.85f)
                                      : ui::colours::border.withAlpha(0.68f).interpolatedWith(
                                            ui::colours::borderLight, hoverAnim_));
    g.setColour(borderCol);
    g.drawRoundedRectangle(area, 6.5f, toggled ? 1.05f : 0.85f);

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, 6.5f, ui::colours::accent, 0.50f, 3.5f);

    if (drawFn_)
    {
        const auto iconCol = !enabled
                                 ? ui::colours::textDim
                                 : (toggled
                                        ? ui::colours::accentText
                                        : ui::colours::textMuted.interpolatedWith(
                                              ui::colours::textPrimary, hoverAnim_));
        drawFn_(g, area.reduced(area.getWidth() * 0.21f, area.getHeight() * 0.21f), iconCol, angleAnim_);
    }
}

// ==============================================================================
// PresetPillButton (with smooth directional slide-fade on preset changes!)
// ==============================================================================
PresetPillButton::PresetPillButton()
    : juce::Button("PresetBrowser")
{
    setWantsKeyboardFocus(true);
    setMouseClickGrabsKeyboardFocus(false);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
    setTooltip("Open 3-column Preset Browser with search & favorites (Shortcut: P).");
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
        if (slideAnim_ >= 0.995f)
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
    const bool enabled = isEnabled();

    if (enabled && (browserOpen_ || hoverAnim_ > 0.02f))
        ui::drawSoftGlowRect(g, area, 7.0f, ui::colours::accent,
                             browserOpen_ ? 0.50f : (0.24f * hoverAnim_), 4.8f);

    juce::ColourGradient grad(
        shouldDrawButtonAsDown
            ? ui::colours::well
            : ui::colours::well.brighter(0.05f + 0.09f * hoverAnim_),
        area.getX(), area.getY(),
        ui::colours::well.darker(0.12f),
        area.getX(), area.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(area, 7.0f);

    if (enabled)
        ui::drawSpecularTopEdge(g, area, 8.0f, 0.08f + 0.09f * hoverAnim_);

    const auto borderCol = !enabled
                               ? ui::colours::border.withAlpha(0.38f)
                               : (browserOpen_
                                      ? ui::colours::accent.withAlpha(0.90f)
                                      : ui::colours::borderLight.withAlpha(0.52f).interpolatedWith(
                                            ui::colours::accent.withAlpha(0.68f), hoverAnim_));
    g.setColour(borderCol);
    g.drawRoundedRectangle(area, 7.0f, browserOpen_ ? 1.15f : 0.85f);

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, 7.0f, ui::colours::accent, 0.52f, 3.8f);

    auto inner = area.reduced(10.0f, 0.0f);
    ui::drawGridDotsIcon(g, inner.removeFromLeft(15.0f),
                         browserOpen_ ? ui::colours::accentText
                                      : ui::colours::accent.withAlpha(0.68f + 0.28f * hoverAnim_));
    inner.removeFromLeft(7.0f);

    ui::drawChevronIcon(g, inner.removeFromRight(13.0f), browserOpen_,
                        enabled ? ui::colours::textMuted : ui::colours::textDim);

    // Crisp minimalist category pill chip on the right
    if (category_.isNotEmpty() && inner.getWidth() > 136.0f)
    {
        const auto catText = category_.toUpperCase();
        const auto chipFont = ui::makeTrackedLabelFont(8.1f, true);
        const float chipW = std::clamp(std::ceil(juce::TextLayout::getStringWidth(chipFont, catText)) + 13.0f,
                                       38.0f, 70.0f);
        const auto slot = inner.removeFromRight(chipW + 6.0f);
        ui::drawTagChip(g, slot.getX(), slot.getCentreY(), catText, ui::colours::textLabel, false);
    }

    // Smoothly clipping directional slide-fade transition for preset title
    const float ease = 1.0f - (1.0f - slideAnim_) * (1.0f - slideAnim_);
    const float travel = (slideDir_ != 0) ? (18.0f * static_cast<float>(slideDir_)) : 0.0f;
    const auto textColour = enabled
                                ? (modified_ ? ui::colours::accentText : ui::colours::textPrimary)
                                : ui::colours::textDim;
    const auto titleFont = ui::makeFont(12.2f, true);
    g.setFont(titleFont);

    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(inner.toNearestInt());

        if (prevName_.isNotEmpty() && slideAnim_ < 0.99f)
        {
            const auto outR = inner.translated(-travel * ease, 0.0f);
            g.setColour(ui::colours::textMuted.withAlpha((1.0f - ease) * 0.72f));
            g.drawFittedText(prevName_, outR.toNearestInt(), juce::Justification::centredLeft, 1);
        }

        const auto inR = inner.translated(travel * (1.0f - ease), 0.0f);
        g.setColour(textColour.withAlpha(0.25f + 0.75f * ease));
        g.drawFittedText(name_, inR.withTrimmedRight(modified_ ? 12.0f : 0.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        // Minimal glowing cyan dot indicating unsaved tweak (instead of crude '*' asterisk)
        if (modified_ && enabled)
        {
            const float nameW = std::min(inner.getWidth() - 12.0f,
                                         juce::TextLayout::getStringWidth(titleFont, name_));
            const float dx = inR.getX() + nameW + 6.0f;
            const float dy = inner.getCentreY();
            g.setColour(ui::colours::accent.withAlpha(0.32f * ease));
            g.fillEllipse(dx - 3.6f, dy - 3.6f, 7.2f, 7.2f);
            g.setColour(ui::colours::accentText.withAlpha(ease));
            g.fillEllipse(dx - 1.8f, dy - 1.8f, 3.6f, 3.6f);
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
    const float rad = area.getHeight() * 0.45f;

    if (enabled && expanded_)
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.28f, 3.8f);

    juce::Colour bg = expanded_
                          ? ui::colours::accent.withAlpha(0.16f + 0.05f * hoverAnim_)
                          : (shouldDrawButtonAsDown
                                 ? ui::colours::surfaceAlt
                                 : ui::colours::surfaceAlt.darker(0.22f).interpolatedWith(
                                       ui::colours::surfaceHover, hoverAnim_ * 0.85f));
    if (!enabled)
        bg = ui::colours::well;

    g.setColour(bg);
    g.fillRoundedRectangle(area, rad);
    g.setColour(!enabled
                    ? ui::colours::border.withAlpha(0.35f)
                    : (expanded_
                           ? ui::colours::accent.withAlpha(0.75f)
                           : ui::colours::border.withAlpha(0.58f).interpolatedWith(
                                 ui::colours::borderLight, hoverAnim_)));
    g.drawRoundedRectangle(area, rad, 0.85f);

    if (hasKeyboardFocus(true))
        ui::drawSoftGlowRect(g, area, rad, ui::colours::accent, 0.45f, 3.2f);

    const auto textCol = !enabled
                             ? ui::colours::textDim
                             : (expanded_
                                    ? ui::colours::accentText
                                    : ui::colours::textMuted.interpolatedWith(
                                          ui::colours::textPrimary, hoverAnim_));
    auto inner = area.reduced(11.0f, 0.0f);
    const auto chevArea = inner.removeFromRight(11.0f);

    // Smoothly flipping vector chevron (morphs seamlessly down <-> up!)
    const auto cc = chevArea.getCentre();
    const float hw = 3.6f;
    const float tipOff = (1.0f - 2.0f * expandAnim_) * 2.1f;
    juce::Path cp;
    cp.startNewSubPath(cc.x - hw, cc.y - tipOff);
    cp.lineTo(cc.x, cc.y + tipOff);
    cp.lineTo(cc.x + hw, cc.y - tipOff);
    g.setColour(textCol);
    g.strokePath(cp, juce::PathStrokeType(1.45f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));

    g.setColour(textCol);
    g.setFont(ui::makeTrackedLabelFont(8.8f, true));
    g.drawText(label_.toUpperCase(), inner, juce::Justification::centredLeft, false);
}

// ==============================================================================
// MacroKnob (29-dot LED ring, zero mouse-click focus ring, drag value pill, ripple)
// ==============================================================================
MacroKnob::MacroKnob(const juce::String& labelText,
                     double minVal,
                     double maxVal,
                     double step,
                     double defaultVal,
                     FormatFn formatter,
                     const juce::String& tooltipText,
                     PresetValueFn presetValueGetter)
    : labelText_(labelText),
      defaultVal_(defaultVal),
      formatter_(std::move(formatter)),
      contextMenu_(slider_, labelText, defaultVal, formatter_, std::move(presetValueGetter))
{
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider_.setRange(minVal, maxVal, step);
    slider_.setValue(defaultVal, juce::dontSendNotification);
    slider_.setDoubleClickReturnValue(true, defaultVal);
    slider_.setVelocityBasedMode(false);
    slider_.setMouseDragSensitivity(155);
    slider_.setTooltip(tooltipText + " (Double-click or right-click to reset; hold Shift for fine adjust.)");
    slider_.setWantsKeyboardFocus(true);
    // CRITICAL: prevents JUCE grabbing focus on mouse click/drag (zero blue circle around dragged knobs!)
    slider_.setMouseClickGrabsKeyboardFocus(false);

    const float initNorm = static_cast<float>(std::clamp(slider_.valueToProportionOfLength(defaultVal), 0.0, 1.0));
    animNorm_ = initNorm;
    targetNorm_ = initNorm;
    slider_.getProperties().set(ui::kKnobStyleProp, 0); // 29-dot luminous LED ring
    slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
    slider_.getProperties().set(ui::kHoverAnimProp, 0.0);
    slider_.getProperties().set(ui::kDragAnimProp, 0.0);
    slider_.getProperties().set(ui::kRippleAnimProp, 0.0);

    slider_.onValueChange = [this]
    {
        const double v = slider_.getValue();
        const float nextNorm = static_cast<float>(std::clamp(slider_.valueToProportionOfLength(v), 0.0, 1.0));
        const float jump = std::abs(nextNorm - targetNorm_);
        targetNorm_ = nextNorm;
        if (slider_.isMouseButtonDown())
        {
            animNorm_ = targetNorm_;
            slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
        }
        else if (jump > 0.04f && std::abs(v - defaultVal_) < 1e-4)
        {
            triggerResetRipple();
        }
        valueLabel_.setText(formatter_(v), juce::dontSendNotification);
        if (onValueChanged)
            onValueChanged(v);
    };
    addAndMakeVisible(slider_);

    valueLabel_.setJustificationType(juce::Justification::centred);
    valueLabel_.setFont(ui::makeFont(10.5f, true));
    valueLabel_.setColour(juce::Label::textColourId, ui::colours::textPrimary);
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
                          enabled ? ui::colours::textPrimary : ui::colours::textDim);
    repaint();
}

void MacroKnob::setPresetReferenceValue(std::optional<double> presetValue)
{
    if (!presetValue.has_value())
    {
        slider_.getProperties().remove(ui::kPresetNormProp);
    }
    else
    {
        const double prop = std::clamp(slider_.valueToProportionOfLength(*presetValue), 0.0, 1.0);
        slider_.getProperties().set(ui::kPresetNormProp, prop);
    }
    slider_.repaint();
}

void MacroKnob::triggerResetRipple()
{
    rippleActive_ = true;
    rippleAnim_ = 0.01f;
}

bool MacroKnob::tickAnimation(float dtSec)
{
    const float nextNorm = ui::dampTowards(animNorm_, targetNorm_, 18.0f, dtSec);
    const bool dragging = enabled_ && slider_.isMouseButtonDown();
    const float tgtHover = (enabled_ && slider_.isMouseOverOrDragging()) ? 1.0f : 0.0f;
    const float tgtDrag = dragging ? 1.0f : 0.0f;
    const float nextHover = ui::dampTowards(hoverAnim_, tgtHover, 14.0f, dtSec);
    const float nextDrag = ui::dampTowards(dragAnim_, tgtDrag, 22.0f, dtSec);

    bool rippleDirty = false;
    if (rippleActive_)
    {
        rippleAnim_ += dtSec * 2.7f;
        if (rippleAnim_ >= 1.0f)
        {
            rippleAnim_ = 0.0f;
            rippleActive_ = false;
        }
        slider_.getProperties().set(ui::kRippleAnimProp, static_cast<double>(rippleAnim_));
        rippleDirty = true;
    }

    const bool changed = (nextNorm != animNorm_) || (nextHover != hoverAnim_)
                         || (nextDrag != dragAnim_) || rippleDirty;
    if (changed)
    {
        animNorm_ = nextNorm;
        hoverAnim_ = nextHover;
        dragAnim_ = nextDrag;
        slider_.getProperties().set(ui::kAnimNormProp, static_cast<double>(animNorm_));
        slider_.getProperties().set(ui::kHoverAnimProp, static_cast<double>(hoverAnim_));
        slider_.getProperties().set(ui::kDragAnimProp, static_cast<double>(dragAnim_));

        if (enabled_)
        {
            valueLabel_.setColour(juce::Label::textColourId,
                                  ui::colours::textPrimary.interpolatedWith(ui::colours::accentText, dragAnim_ * 0.90f));
        }

        slider_.repaint();
        repaint();
    }
    return changed;
}

void MacroKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom(14); // uppercase label row
    valueLabel_.setBounds(r.removeFromBottom(16));
    const int d = juce::jmin(r.getWidth(), r.getHeight());
    slider_.setBounds(r.withSizeKeepingCentre(d, d));
}

void MacroKnob::paint(juce::Graphics& g)
{
    auto r = getLocalBounds();
    const auto lblArea = r.removeFromBottom(14);

    // Floating elevated frosted value pill (subtly tinted on hover, crisp electric glow while dragging)
    if (enabled_ && (hoverAnim_ > 0.02f || dragAnim_ > 0.02f))
    {
        const float w = 52.0f + dragAnim_ * 8.0f;
        const auto vb = valueLabel_.getBounds().toFloat().withSizeKeepingCentre(w, 15.0f);
        if (dragAnim_ > 0.04f)
            ui::drawSoftGlowRect(g, vb, 7.5f, ui::colours::accent, 0.32f * dragAnim_, 3.5f);
        g.setColour(ui::colours::accent.withAlpha(0.11f * hoverAnim_ + 0.14f * dragAnim_));
        g.fillRoundedRectangle(vb, 7.5f);
        if (dragAnim_ > 0.04f)
        {
            g.setColour(ui::colours::accent.withAlpha(0.55f * dragAnim_));
            g.drawRoundedRectangle(vb, 7.5f, 0.8f);
        }
    }

    const float labelBoost = std::max(hoverAnim_ * 0.65f, dragAnim_);
    g.setColour(enabled_
                    ? ui::colours::textLabel.interpolatedWith(ui::colours::accentText, labelBoost)
                    : ui::colours::textDim);
    g.setFont(ui::makeTrackedLabelFont(8.7f, true));
    g.drawText(labelText_, lblArea, juce::Justification::centred, false);
}

// ==============================================================================
// RiseItAudioProcessorEditor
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
      barsBar_({ "1", "2", "4", "8", "16" }, ui::colours::accent),
      batchBar_({ "1x", "3x", "5x" }, ui::colours::accent),
      modeBar_({ "Stretch", "Tape" }, ui::colours::accent),
      endBar_({ "Cut", "Ring" }, ui::colours::accent),
      noiseBar_({ "Off", "White", "Pink" }, ui::colours::accent),
      revealBtn_("RevealFolder", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float)
                 { ui::drawFolderIcon(g, r, c); })
{
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);
    lastTickMs_ = juce::Time::getMillisecondCounterHiRes() > 0.0
                      ? static_cast<std::int64_t>(juce::Time::getMillisecondCounterHiRes())
                      : 0;

    // ---- Header: Prev/Next + Animated Preset Browser Pill, BPM Pill, Sync, Rotating Settings Gear ----
    presetPrevBtn_.setTooltip("Load previous factory preset.");
    presetPrevBtn_.onClick = [this] { stepFactoryPreset(-1); };
    addAndMakeVisible(presetPrevBtn_);

    presetPillBtn_.onClick = [this] { togglePresetBrowser(); };
    addAndMakeVisible(presetPillBtn_);

    presetNextBtn_.setTooltip("Load next factory preset.");
    presetNextBtn_.onClick = [this] { stepFactoryPreset(1); };
    addAndMakeVisible(presetNextBtn_);

    bpmSlider_.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider_.setRange(kMinBpm, kMaxBpm, 0.1);
    bpmSlider_.setValue(kDefaultBpm, juce::dontSendNotification);
    bpmSlider_.setDoubleClickReturnValue(true, kDefaultBpm);
    bpmSlider_.setTextValueSuffix(" BPM");
    bpmSlider_.setNumDecimalPlacesToDisplay(1);
    bpmSlider_.setTooltip("Project tempo (40..240 BPM). Disable SYNC to drag or double-click a manual value.");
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
    bpmSyncBtn_.setTooltip("Sync riser length to FL Studio host BPM. Turn off for manual tempo.");
    bpmSyncBtn_.onClick = [this]
    {
        processor_.setSyncToHostBpm(bpmSyncBtn_.getToggleState());
    };
    addAndMakeVisible(bpmSyncBtn_);

    // Gentle 18 deg tilt on hover, smooth 45 deg spin when Settings overlay opens!
    settingsBtn_.setRotationAngles(0.32f, std::numbers::pi_v<float> * 0.25f);
    settingsBtn_.setTooltip("Open Settings: Export Folder, Sample Rate, UI Scale & Shortcuts (Esc to close).");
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

    // ---- Top Glass Oscilloscope Waveform + floating Browse/Clear pills ----
    waveformView_.onRegionChanged = [this](double startSec, double endSec)
    {
        processor_.setRegion(startSec, endSec);
    };
    waveformView_.onBrowseRequested = [this] { openBrowseDialog(); };
    waveformView_.onClearRequested = [this] { processor_.clearSource(); };
    waveformView_.onPreviewSourceRequested = [this] { processor_.togglePreview(true); };
    addAndMakeVisible(waveformView_);

    browseBtn_.setMouseClickGrabsKeyboardFocus(false);
    browseBtn_.setTooltip("Load an audio file (WAV, FLAC, AIFF, OGG, MP3). Shortcut: Ctrl+O.");
    browseBtn_.setColour(juce::TextButton::buttonColourId, ui::colours::surfaceAlt);
    browseBtn_.onClick = [this] { openBrowseDialog(); };
    addAndMakeVisible(browseBtn_);

    clearBtn_.setMouseClickGrabsKeyboardFocus(false);
    clearBtn_.setTooltip("Unload current source sample and return to empty state.");
    clearBtn_.setColour(juce::TextButton::buttonColourId, ui::colours::surfaceAlt);
    clearBtn_.onClick = [this] { processor_.clearSource(); };
    addAndMakeVisible(clearBtn_);

    // ---- Backlit Gliding BARS & BATCH Strips ----
    barsBar_.setTooltip("Build duration in musical bars synced to active BPM (shortcuts: keys 1-5).");
    barsBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kBarChoices.size()))
            return;
        const int bars = kBarChoices[static_cast<std::size_t>(idx)];
        processor_.mutateParams([bars](dsp::RenderParams& p) { p.bars = bars; },
                                "Length changed. Re-render required.", false);
    };
    addAndMakeVisible(barsBar_);

    batchBar_.setTooltip("Number of deterministic seeded variations generated per render (1x, 3x, or 5x).");
    batchBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kBatchChoices.size()))
            return;
        const int cnt = kBatchChoices[static_cast<std::size_t>(idx)];
        processor_.mutateParams([cnt](dsp::RenderParams& p) { p.batchCount = cnt; },
                                "Batch count changed. Re-render required.", false);
    };
    addAndMakeVisible(batchBar_);

    // ---- Left Hero Column: INTENSITY Stadium Pill Capsule ----
    intensityCapsule_ = std::make_unique<ui::IntensityCapsule>(
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->intensity * 100.0);
            return std::nullopt;
        });
    intensityCapsule_->onValueChanged = [this](double pct)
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
    addAndMakeVisible(*intensityCapsule_);

    // ---- Center 2x3 Sculpted Hardware Knobs ----
    pitchKnob_ = std::make_unique<MacroKnob>(
        "PITCH", -24.0, 24.0, 1.0, 12.0, formatSemitones,
        "End pitch offset in semitones (-24..+24 st). Drives spectral climb or tape speed-up.",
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

    filterKnob_ = std::make_unique<MacroKnob>(
        "FILTER", 0.0, 100.0, 1.0, 50.0, formatPercent,
        "Combined high-pass + low-pass tension sweep depth with resonance compensation.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams())
                return std::round(pp->filterAmount * 100.0);
            return std::nullopt;
        });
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
        "Reverb + tempo-synced delay wash growing toward the drop. 0% = dry bypass.",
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
        "M/S stereo width bloom from tight start to wide climax (with <120 Hz mono safety).",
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

    // ---- Right Column: Backlit MODE, END (+TAIL), NOISE Strips + Live VU Meter ----
    modeBar_.setTooltip("Stretch = spectral pitch climb preserving timing; Tape = classic coupled speed+pitch rise.");
    modeBar_.onSelectionChanged = [this](int idx)
    {
        const auto m = (idx == 1) ? dsp::RiserMode::Tape : dsp::RiserMode::Stretch;
        processor_.mutateParams([m](dsp::RenderParams& p) { p.mode = m; },
                                "Mode changed. Re-render required.");
    };
    addAndMakeVisible(modeBar_);

    endBar_.setTooltip("Cut = exact zero-click stop on downbeat (for hard drops); Ring = natural reverb/delay tail.");
    endBar_.onSelectionChanged = [this](int idx)
    {
        const auto eb = (idx == 1) ? EndBehavior::Ring : EndBehavior::Cut;
        processor_.mutateParams([eb](dsp::RenderParams& p) { p.endBehavior = eb; },
                                "End behavior changed. Re-render required.");
    };
    addAndMakeVisible(endBar_);

    setupMiniSlider(tailSlider_, 0.5, 4.0, 0.1, 1.5, "s",
                    "Ring tail decay duration after the downbeat (0.5..4.0 s).", 38);
    tailSlider_.setNumDecimalPlacesToDisplay(1);
    tailSlider_.onValueChange = [this]
    {
        const double t = tailSlider_.getValue();
        processor_.mutateParams([t](dsp::RenderParams& p) { p.tailSec = t; },
                                "Tail length changed. Re-render required.");
    };
    addAndMakeVisible(tailSlider_);
    attachContextMenu(tailSlider_, "Ring Tail", 1.5, formatTailSec,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams())
                              return pp->tailSec;
                          return std::nullopt;
                      });

    noiseBar_.setTooltip("Filtered synthetic noise layer rising toward the drop (Off / White / Pink).");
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

    addAndMakeVisible(vuMeter_);

    // ---- Advanced Drawer Toggle ----
    advancedToggleBtn_.setTooltip("Show or hide fine-grained curve, filter, stutter, space, width, and seed controls (Shortcut: A).");
    advancedToggleBtn_.onClick = [this] { toggleAdvancedDrawer(); };
    addAndMakeVisible(advancedToggleBtn_);

    // ---- Advanced Drawer (3 Organized Rows) ----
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
                    "Curve bend concavity (-1.0 late rush .. +1.0 early lift).", 40);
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
                    "Starting pitch offset in semitones (-24..+24 st).", 40);
    pitchStartSlider_.onValueChange = [this]
    {
        const double st = pitchStartSlider_.getValue();
        processor_.mutateParams([st](dsp::RenderParams& p) { p.pitchStartSemitones = st; },
                                "Pitch start changed. Re-render required.");
    };
    addChildComponent(pitchStartSlider_);
    attachContextMenu(pitchStartSlider_, "Pitch Start", 0.0, formatSemitones);

    setupMiniSlider(resonanceSlider_, 0.0, 88.0, 1.0, 15.0, "%",
                    "Filter resonance (0..88%, gain-compensated, never self-oscillates).", 40);
    resonanceSlider_.onValueChange = [this]
    {
        const double r = resonanceSlider_.getValue() * 0.01;
        processor_.mutateParams([r](dsp::RenderParams& p) { p.resonance = r; },
                                "Resonance changed. Re-render required.");
    };
    addChildComponent(resonanceSlider_);
    attachContextMenu(resonanceSlider_, "Resonance", 15.0, formatPercent);

    setupMiniSlider(seedSlider_, 1.0, 9999.0, 1.0, 1.0, "",
                    "Deterministic RNG seed (identical seed = bit-exact output).", 44);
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
    setupMiniSlider(hpStartSlider_, 20.0, 2000.0, 5.0, 40.0, "Hz", "High-pass start frequency (20..2000 Hz).", 46);
    hpStartSlider_.setSkewFactorFromMidPoint(240.0);
    hpStartSlider_.onValueChange = [this]
    {
        const double v = hpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpStartHz = v; }, "HP start changed. Re-render required.");
    };
    addChildComponent(hpStartSlider_);
    attachContextMenu(hpStartSlider_, "HP Start", 40.0, formatHz);

    setupMiniSlider(hpEndSlider_, 20.0, 2000.0, 5.0, 600.0, "Hz", "High-pass climax frequency (20..2000 Hz).", 46);
    hpEndSlider_.setSkewFactorFromMidPoint(400.0);
    hpEndSlider_.onValueChange = [this]
    {
        const double v = hpEndSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpEndHz = v; }, "HP end changed. Re-render required.");
    };
    addChildComponent(hpEndSlider_);
    attachContextMenu(hpEndSlider_, "HP End", 600.0, formatHz);

    setupMiniSlider(lpStartSlider_, 200.0, 20000.0, 10.0, 1200.0, "Hz", "Low-pass start frequency (200..20000 Hz).", 48);
    lpStartSlider_.setSkewFactorFromMidPoint(2400.0);
    lpStartSlider_.onValueChange = [this]
    {
        const double v = lpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.lpStartHz = v; }, "LP start changed. Re-render required.");
    };
    addChildComponent(lpStartSlider_);
    attachContextMenu(lpStartSlider_, "LP Start", 1200.0, formatHz);

    setupMiniSlider(lpEndSlider_, 200.0, 20000.0, 10.0, 19000.0, "Hz", "Low-pass climax frequency (200..20000 Hz).", 48);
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
                    "Noise layer level when NOISE is White or Pink.", 40);
    noiseAmtSlider_.onValueChange = [this]
    {
        const double v = noiseAmtSlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.noiseAmount = v; },
                                "Noise amount changed. Re-render required.");
    };
    addChildComponent(noiseAmtSlider_);
    attachContextMenu(noiseAmtSlider_, "Noise Amount", 25.0, formatPercent);

    setupMiniSlider(spaceBalSlider_, 0.0, 100.0, 1.0, 45.0, "%",
                    "Space blend: 0% Reverb only .. 50% balanced .. 100% Delay only.", 40);
    spaceBalSlider_.onValueChange = [this]
    {
        const double v = spaceBalSlider_.getValue() * 0.01;
        processor_.mutateParams([v](dsp::RenderParams& p) { p.spaceMixBalance = v; },
                                "Space balance changed. Re-render required.");
    };
    addChildComponent(spaceBalSlider_);
    attachContextMenu(spaceBalSlider_, "Space Balance", 45.0, formatPercent);

    setupMiniSlider(reverbDecaySlider_, 10.0, 100.0, 1.0, 65.0, "%",
                    "Reverb decay RT60 scaling (~1.2 s .. 5.5 s).", 40);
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
                    "Delay feedback (strictly capped <= 78% for stability).", 40);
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
    monoSafetyBtn_.setTooltip("Keep sub/low-end below 120 Hz mono (24 dB/oct Butterworth HPF on Side channel).");
    monoSafetyBtn_.onClick = [this]
    {
        const bool on = monoSafetyBtn_.getToggleState();
        processor_.mutateParams([on](dsp::RenderParams& p) { p.lowEndMonoSafety = on; },
                                "Low-end mono safety changed. Re-render required.");
    };
    addChildComponent(monoSafetyBtn_);

    // ---- Batch Variation Selector Row (visible when Ready & variations > 1) ----
    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        auto& btn = varSelectBtns_[i];
        btn.setMouseClickGrabsKeyboardFocus(false);
        btn.setButtonText("#" + juce::String(static_cast<int>(i) + 1));
        btn.setTooltip("Select variation #" + juce::String(static_cast<int>(i) + 1) + " for preview and single drag.");
        btn.onClick = [this, idx = static_cast<int>(i)]
        {
            processor_.setSelectedVariation(idx);
        };
        addChildComponent(btn);
    }

    varSingleDragBtn_.setTooltip("Drag only the currently selected variation WAV into FL Studio's Playlist.");
    varSingleDragBtn_.onDragStarted = [this] { isDraggingOut_ = true; updateActionBar(); repaint(); };
    varSingleDragBtn_.onDragFinished = [this](bool) { isDraggingOut_ = false; updateActionBar(); repaint(); };
    varSingleDragBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addChildComponent(varSingleDragBtn_);

    // ---- Action Bar (AnimatedActionButton with pure-vector icons & periodic sheen) ----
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
    previewSrcToggleBtn_.setTooltip("A/B toggle: force Preview to play raw source instead of rendered riser.");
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
    addAndMakeVisible(previewSrcToggleBtn_);

    renderBtn_.setTooltip("Render deterministic 24-bit PCM WAV riser (Shortcut: Enter or Ctrl+R; Esc cancels).");
    renderBtn_.setIcon([this](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        if (snapshot_.state == WorkflowState::Rendering)
            ui::drawCloseIcon(g, r, c);
        else
            ui::drawRenderSparkIcon(g, r, c);
    });
    renderBtn_.onClick = [this]
    {
        if (snapshot_.state == WorkflowState::Rendering)
            processor_.cancelRender();
        else
            processor_.startRender();
    };
    addAndMakeVisible(renderBtn_);

    dragOutBtn_.setTooltip("Drag rendered WAV file directly onto FL Studio's Playlist (active only when Ready). Right-click for options.");
    dragOutBtn_.onDragStarted = [this] { isDraggingOut_ = true; updateActionBar(); repaint(); };
    dragOutBtn_.onDragFinished = [this](bool) { isDraggingOut_ = false; updateActionBar(); repaint(); };
    dragOutBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addAndMakeVisible(dragOutBtn_);

    revealBtn_.setTooltip("Reveal exported WAV folder in Windows Explorer.");
    revealBtn_.onClick = [this] { revealExportsInExplorer(); };
    addAndMakeVisible(revealBtn_);

    // Inline error recovery button in Status Bar
    errorActionBtn_.setMouseClickGrabsKeyboardFocus(false);
    errorActionBtn_.setColour(juce::TextButton::buttonColourId, ui::colours::danger.withAlpha(0.22f));
    errorActionBtn_.setColour(juce::ComboBox::outlineColourId, ui::colours::danger.withAlpha(0.85f));
    errorActionBtn_.setColour(juce::TextButton::textColourOffId, ui::colours::textPrimary);
    errorActionBtn_.onClick = [this]
    {
        if (snapshot_.hasSource)
            processor_.startRender();
        else
            openBrowseDialog();
    };
    addChildComponent(errorActionBtn_);

    // ---- Non-modal animated 3-Column Preset Browser Overlay ----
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

    // ---- Non-modal animated Settings Overlay ----
    settingsOverlay_.onApply = [this](const GlobalSettings& updated)
    {
        std::string err;
        processor_.updateGlobalSettings(updated, err);
        applyUserScalePercent(updated.uiScalePercent);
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

    tooltipWindow_ = std::make_unique<juce::TooltipWindow>(this, 420);

    userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
    syncUiFromProcessor(true);
    hasInitializedSync_ = true;

    // 60 Hz frame-paced animation + state poll (only repaints dirty animating widgets!)
    startTimerHz(60);

    // CRITICAL: setResizable / setResizeLimits / setSize MUST remain strictly last in ctor
    // (after all child unique_ptrs exist, because setResizeLimits invokes resized()!).
    setResizable(true, true);
    setResizeLimits(kMinWidth, kMinCollapsedHeight, 1360, 1020);
    setSize(kDefaultWidth, kCollapsedHeight);
}

RiseItAudioProcessorEditor::~RiseItAudioProcessorEditor()
{
    stopTimer();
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
        intensityCapsule_->setPresetReferenceValue(std::nullopt);
        pitchKnob_->setPresetReferenceValue(std::nullopt);
        stutterKnob_->setPresetReferenceValue(std::nullopt);
        filterKnob_->setPresetReferenceValue(std::nullopt);
        spaceKnob_->setPresetReferenceValue(std::nullopt);
        widthKnob_->setPresetReferenceValue(std::nullopt);
        levelKnob_->setPresetReferenceValue(std::nullopt);
        return;
    }
    intensityCapsule_->setPresetReferenceValue(std::round(presetParams->intensity * 100.0));
    pitchKnob_->setPresetReferenceValue(std::round(presetParams->pitchEndSemitones));
    stutterKnob_->setPresetReferenceValue(std::round(presetParams->stutterAmount * 100.0));
    filterKnob_->setPresetReferenceValue(std::round(presetParams->filterAmount * 100.0));
    spaceKnob_->setPresetReferenceValue(std::round(presetParams->spaceAmount * 100.0));
    widthKnob_->setPresetReferenceValue(std::round(presetParams->widthAmount * 100.0));
    levelKnob_->setPresetReferenceValue(std::round(presetParams->level * 100.0));
}

void RiseItAudioProcessorEditor::refreshPresetDisplay(int slideDirection)
{
    juce::String name = snapshot_.params.presetName.empty()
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

    const int minH = advancedOpen_ ? kMinExpandedHeight : kMinCollapsedHeight;
    setResizeLimits(kMinWidth, minH, 1360, 1080);

    const int delta = kExpandedHeight - kCollapsedHeight;
    const int targetH = advancedOpen_
                            ? juce::jmax(kExpandedHeight, getHeight() + delta)
                            : juce::jmax(kCollapsedHeight, getHeight() - delta);
    setSize(getWidth(), targetH);
    resized();
    repaint();
}

void RiseItAudioProcessorEditor::timerCallback()
{
    const auto nowMs = static_cast<std::int64_t>(juce::Time::getMillisecondCounterHiRes());
    const float dt = (lastTickMs_ > 0 && nowMs >= lastTickMs_)
                         ? std::clamp(static_cast<float>(nowMs - lastTickMs_) * 0.001f, 0.004f, 0.05f)
                         : (1.0f / 60.0f);
    lastTickMs_ = nowMs;

    processor_.collectRetiredPreviewBuffers();
    processor_.checkHostBpmDrift();

    const auto rev = processor_.getStateRevision();
    if (rev != lastRevision_)
        syncUiFromProcessor(false);

    // Sync live host BPM readout without spamming repaints
    if (snapshot_.syncToHostBpm)
    {
        const double effBpm = processor_.getEffectiveBpm();
        if (std::abs(bpmSlider_.getValue() - effBpm) > 0.05)
        {
            bpmSlider_.setValue(effBpm, juce::dontSendNotification);
            repaint(clockInfoRect_);
        }
    }

    // Live rendering progress shimmer
    const bool isRendering = (snapshot_.state == WorkflowState::Rendering);
    if (isRendering)
    {
        const double rawProg = processor_.getRenderProgress();
        progressAnim_ = ui::dampTowards(progressAnim_, static_cast<float>(rawProg), 14.0f, dt);
        progressShimmer_ = std::fmod(progressShimmer_ + dt * 1.45f, 1.0f);
        waveformView_.setRenderingState(true, progressAnim_);
        vuMeter_.setRenderMode(true, progressAnim_);
        repaint(progressBarRect_);
        repaint(statusRect_);
    }
    else if (progressAnim_ > 0.0f && snapshot_.state != WorkflowState::Ready)
    {
        progressAnim_ = 0.0f;
        waveformView_.setRenderingState(false, 0.0);
        vuMeter_.setRenderMode(false, 0.0);
        repaint(progressBarRect_);
    }

    // Live audio preview playhead + analog stereo VU meter ballistics
    const bool playing = processor_.isPreviewPlaying();
    const float pkL = playing ? processor_.getPreviewPeakLeft() : 0.0f;
    const float pkR = playing ? processor_.getPreviewPeakRight() : 0.0f;
    vuMeter_.tickMeter(pkL, pkR, playing, dt);

    if (playing)
    {
        const bool isRendered = (processor_.getPreviewKind() == dsp::PreviewKind::RenderedOutput);
        waveformView_.setPlayhead(processor_.getPreviewNormalizedPos(), isRendered);
    }
    else if (lastPreviewPlaying_)
    {
        waveformView_.setPlayhead(-1.0, false);
    }
    if (playing != lastPreviewPlaying_)
    {
        lastPreviewPlaying_ = playing;
        updateActionBar();
    }

    // Subtle localized breathing LED dot in status bar (tiny 24x24 dirty sub-rect only!)
    if (snapshot_.state != WorkflowState::Empty)
    {
        const float rate = isRendering ? 6.5f : (snapshot_.state == WorkflowState::Stale ? 3.2f : 2.1f);
        statusPulsePhase_ = std::fmod(statusPulsePhase_ + dt * rate, 2.0f * std::numbers::pi_v<float>);
        if (!statusRect_.isEmpty())
            repaint(statusRect_.getX() + 12, statusRect_.getY() + 2, 24, statusRect_.getHeight() - 4);
    }

    // Tick smooth 60 FPS hardware widget animations (zero repaint when settled!)
    presetPrevBtn_.tickAnimation(dt);
    presetPillBtn_.tickAnimation(dt);
    presetNextBtn_.tickAnimation(dt);
    settingsBtn_.tickAnimation(dt);
    revealBtn_.tickAnimation(dt);
    advancedToggleBtn_.tickAnimation(dt);

    waveformView_.tickAnimation(dt);
    barsBar_.tickAnimation(dt);
    batchBar_.tickAnimation(dt);
    modeBar_.tickAnimation(dt);
    endBar_.tickAnimation(dt);
    noiseBar_.tickAnimation(dt);
    intensityCapsule_->tickAnimation(dt);
    pitchKnob_->tickAnimation(dt);
    stutterKnob_->tickAnimation(dt);
    filterKnob_->tickAnimation(dt);
    spaceKnob_->tickAnimation(dt);
    widthKnob_->tickAnimation(dt);
    levelKnob_->tickAnimation(dt);

    previewBtn_.tickAnimation(dt);
    renderBtn_.tickAnimation(dt);
    dragOutBtn_.tickAnimation(dt);
    varSingleDragBtn_.tickAnimation(dt);

    if (advancedOpen_ && advFadeAnim_ < 1.0f)
    {
        advFadeAnim_ = ui::dampTowards(advFadeAnim_, 1.0f, 18.0f, dt);
        const float a = std::clamp(advFadeAnim_, 0.0f, 1.0f);
        for (juce::Component* c : std::initializer_list<juce::Component*>{
                 &curveBox_, &bendSlider_, &pitchStartSlider_, &resonanceSlider_, &seedSlider_, &seedRandBtn_,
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
}

void RiseItAudioProcessorEditor::syncUiFromProcessor(bool force)
{
    const auto rev = processor_.getStateRevision();
    if (!force && rev == lastRevision_)
        return;

    const auto prevAudio = snapshot_.sourceAudio;
    const auto prevBatchVisible = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    const auto prevEnd = snapshot_.params.endBehavior;
    const double prevIntensity = snapshot_.params.intensity;

    snapshot_ = processor_.getUiSnapshot();
    lastRevision_ = rev;

    applyUserScalePercent(snapshot_.settings.uiScalePercent);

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

    // Update VU meter True-Peak reference
    if (snapshot_.state == WorkflowState::Ready && !snapshot_.variations.empty())
    {
        const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                   static_cast<int>(snapshot_.variations.size()) - 1);
        vuMeter_.setLastTruePeak(snapshot_.variations[static_cast<std::size_t>(sel)].safety.truePeakDbtp);
        vuMeter_.setRenderMode(false, 1.0);
        progressAnim_ = 1.0f;
    }
    else
    {
        vuMeter_.setLastTruePeak(std::nullopt);
        vuMeter_.setRenderMode(isRendering, isRendering ? processor_.getRenderProgress() : 0.0);
    }

    // Header controls
    presetPrevBtn_.setEnabled(controlsEnabled);
    presetPillBtn_.setEnabled(controlsEnabled);
    presetNextBtn_.setEnabled(controlsEnabled);
    refreshPresetDisplay(pendingPresetSlideDir_);
    pendingPresetSlideDir_ = 0;

    bpmSyncBtn_.setToggleState(snapshot_.syncToHostBpm, juce::dontSendNotification);
    bpmSyncBtn_.setEnabled(controlsEnabled);
    bpmSyncBtn_.setColour(juce::TextButton::buttonOnColourId, ui::colours::ok.withAlpha(0.20f));
    bpmSyncBtn_.setColour(juce::ComboBox::outlineColourId,
                          snapshot_.syncToHostBpm ? ui::colours::ok.withAlpha(0.68f) : ui::colours::border.withAlpha(0.65f));
    bpmSyncBtn_.setColour(juce::TextButton::textColourOnId, ui::colours::ok);

    bpmSlider_.setEnabled(controlsEnabled && !snapshot_.syncToHostBpm);
    bpmSlider_.setValue(snapshot_.syncToHostBpm ? processor_.getEffectiveBpm() : snapshot_.manualBpm,
                        juce::dontSendNotification);

    browseBtn_.setEnabled(controlsEnabled);
    clearBtn_.setEnabled(controlsEnabled && snapshot_.hasSource);
    clearBtn_.setVisible(snapshot_.hasSource);

    // Backlit bars & batch troughs
    int barIdx = 2;
    for (int i = 0; i < static_cast<int>(kBarChoices.size()); ++i)
        if (kBarChoices[static_cast<std::size_t>(i)] == snapshot_.params.bars)
            barIdx = i;
    barsBar_.setSelectedIndex(barIdx, animate);
    barsBar_.setBarEnabled(controlsEnabled);

    int batchIdx = 0;
    for (int i = 0; i < static_cast<int>(kBatchChoices.size()); ++i)
        if (kBatchChoices[static_cast<std::size_t>(i)] == snapshot_.params.batchCount)
            batchIdx = i;
    batchBar_.setSelectedIndex(batchIdx, animate);
    batchBar_.setBarEnabled(controlsEnabled);

    // Hero INTENSITY capsule + 2x3 sculpted hardware knobs (smoothly glide + ripple on preset jump!)
    if (animate && std::abs(snapshot_.params.intensity - prevIntensity) > 0.14)
        intensityCapsule_->triggerResetRipple();
    intensityCapsule_->setValueSilently(std::round(snapshot_.params.intensity * 100.0), animate);
    intensityCapsule_->setCapsuleEnabled(controlsEnabled);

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

    // Right switch column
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
    if (nowBatchVisible != prevBatchVisible || prevEnd != snapshot_.params.endBehavior)
        resized();

    // Update variation buttons
    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        auto& btn = varSelectBtns_[i];
        const bool show = nowBatchVisible && (i < snapshot_.variations.size());
        btn.setVisible(show);
        if (show)
        {
            const bool active = (static_cast<int>(i) == snapshot_.selectedVariationIndex);
            btn.setToggleState(active, juce::dontSendNotification);
            btn.setColour(juce::TextButton::buttonOnColourId, ui::colours::accent.withAlpha(0.24f));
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

    const bool showErrorBtn = (snapshot_.state == WorkflowState::Error);
    errorActionBtn_.setVisible(showErrorBtn);
    errorActionBtn_.setButtonText(snapshot_.hasSource ? "Retry" : "Browse...");

    if (presetBrowser_.isOpenOrAnimating())
        presetBrowser_.refreshUserPresets(userPresetFiles_, juce::String(snapshot_.params.presetName));

    updateActionBar();
    repaint();
}

void RiseItAudioProcessorEditor::updateActionBar()
{
    const auto st = snapshot_.state;
    const bool playing = processor_.isPreviewPlaying();
    const bool ready = (st == WorkflowState::Ready && !snapshot_.variations.empty());
    const bool stale = (st == WorkflowState::Stale);
    const bool rendering = (st == WorkflowState::Rendering);

    // Animated Preview button with Play triangle / Stop square vector icon
    const bool canPreview = snapshot_.hasSource && !rendering;
    previewBtn_.setEnabled(canPreview);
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
        previewBtn_.setButtonText(willPlayRiser ? "Preview Riser" : "Preview Source");
        previewBtn_.setVisualStyle(ui::colours::borderLight, false, false, ui::colours::textPrimary);
    }

    previewSrcToggleBtn_.setEnabled(ready && !rendering);
    previewSrcToggleBtn_.setToggleState(previewSourceOverride_ && ready, juce::dontSendNotification);
    previewSrcToggleBtn_.setColour(juce::ComboBox::outlineColourId,
                                   (previewSourceOverride_ && ready) ? ui::colours::accent : ui::colours::border);

    // Animated Render CTA button (hero illuminated sheen in Loaded / Stale to guide the workflow!)
    if (rendering)
    {
        renderBtn_.setEnabled(true);
        renderBtn_.setButtonText("Cancel");
        renderBtn_.setVisualStyle(ui::colours::danger, false, false, ui::colours::textPrimary);
    }
    else if (stale)
    {
        renderBtn_.setEnabled(snapshot_.hasSource);
        renderBtn_.setButtonText("Re-Render");
        renderBtn_.setVisualStyle(ui::colours::warn, true, true, ui::colours::textOnAccent);
    }
    else if (st == WorkflowState::Loaded || st == WorkflowState::Error)
    {
        renderBtn_.setEnabled(snapshot_.hasSource);
        renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                     ? ("Render " + juce::String(snapshot_.params.batchCount) + "x")
                                     : "Render Riser");
        renderBtn_.setVisualStyle(ui::colours::accent, snapshot_.hasSource, snapshot_.hasSource,
                                  snapshot_.hasSource ? ui::colours::textOnAccent : ui::colours::textDim);
    }
    else if (ready)
    {
        renderBtn_.setEnabled(true);
        renderBtn_.setButtonText("Re-Render");
        renderBtn_.setVisualStyle(ui::colours::borderLight, false, false, ui::colours::textPrimary);
    }
    else
    {
        renderBtn_.setEnabled(false);
        renderBtn_.setButtonText("Render Riser");
        renderBtn_.setVisualStyle(ui::colours::border, false, false, ui::colours::textDim);
    }

    // External OS Drag button - STRICTLY active ONLY in WorkflowState::Ready (AD-12!)
    if (ready)
    {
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
                                      "Drag All " + juce::String(count) + " WAVs",
                                      "24-bit PCM  |  or select #1-#" + juce::String(count),
                                      false);
        }
        else
        {
            const auto& v0 = snapshot_.variations.front();
            dragOutBtn_.setReadyState(true,
                                      "Drag WAV to Playlist",
                                      formatDurationClock(v0.totalDurationSec)
                                          + "  |  " + juce::String(v0.safety.truePeakDbtp, 1) + " dBTP",
                                      false);
        }
    }
    else if (stale)
    {
        dragOutBtn_.setDragFiles({});
        dragOutBtn_.setReadyState(false, "Drag Locked (Stale)", "Click Re-Render to unlock", true);
    }
    else if (rendering)
    {
        dragOutBtn_.setDragFiles({});
        dragOutBtn_.setReadyState(false, "Rendering...", "Please wait", false);
    }
    else if (st == WorkflowState::Loaded)
    {
        dragOutBtn_.setDragFiles({});
        dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Press Render first (Enter)", false);
    }
    else
    {
        dragOutBtn_.setDragFiles({});
        dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Drop or load audio first", false);
    }

    revealBtn_.setEnabled(ready || !snapshot_.resolvedExportDir.empty());
}

void RiseItAudioProcessorEditor::resized()
{
    if (intensityCapsule_ == nullptr || pitchKnob_ == nullptr || stutterKnob_ == nullptr
        || filterKnob_ == nullptr || spaceKnob_ == nullptr || widthKnob_ == nullptr
        || levelKnob_ == nullptr)
        return;

    auto area = getLocalBounds();
    if (area.getWidth() < 120 || area.getHeight() < 120)
        return;

    // Header (52 px)
    headerRect_ = area.removeFromTop(52);
    {
        auto h = headerRect_.reduced(16, 10);
        h.removeFromLeft(138); // Brand mark + "RiseIt" + version drawn in paint()

        settingsBtn_.setBounds(h.removeFromRight(32));
        h.removeFromRight(7);
        bpmSyncBtn_.setBounds(h.removeFromRight(52));
        h.removeFromRight(6);
        bpmSlider_.setBounds(h.removeFromRight(92));
        h.removeFromRight(78); // Time signature / sample rate micro readout in paint()

        // Centered Preset Browser capsule with flanking prev/next chevrons
        const int pillMaxW = juce::jlimit(210, 326, h.getWidth() - 62);
        const int groupW = pillMaxW + 60;
        auto pGroup = h.withSizeKeepingCentre(groupW, h.getHeight());
        presetPrevBtn_.setBounds(pGroup.removeFromLeft(27));
        pGroup.removeFromLeft(3);
        presetNextBtn_.setBounds(pGroup.removeFromRight(27));
        pGroup.removeFromRight(3);
        presetPillBtn_.setBounds(pGroup);
    }

    // Bottom Status Bar (30 px)
    statusRect_ = area.removeFromBottom(30);
    {
        auto sr = statusRect_.reduced(14, 4);
        errorActionBtn_.setBounds(sr.removeFromRight(78));
    }

    auto main = area.reduced(16, 10);

    // Action Bar anchored above status bar (48 px)
    actionBarRect_ = main.removeFromBottom(48);
    {
        auto ab = actionBarRect_;
        previewBtn_.setBounds(ab.removeFromLeft(146).reduced(0, 3));
        ab.removeFromLeft(5);
        previewSrcToggleBtn_.setBounds(ab.removeFromLeft(42).reduced(0, 5));
        ab.removeFromLeft(11);

        renderBtn_.setBounds(ab.removeFromLeft(156).reduced(0, 3));
        ab.removeFromLeft(11);

        revealBtn_.setBounds(ab.removeFromRight(42).reduced(0, 4));
        ab.removeFromRight(8);
        dragOutBtn_.setBounds(ab);
    }

    main.removeFromBottom(6);
    progressBarRect_ = main.removeFromBottom(3);
    main.removeFromBottom(7);

    // Optional Batch variation selector strip (30 px when Ready & batch > 1)
    const bool showBatch = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    if (showBatch)
    {
        batchRowRect_ = main.removeFromBottom(30);
        main.removeFromBottom(6);
        auto br = batchRowRect_.reduced(10, 4);
        br.removeFromLeft(66);
        for (std::size_t i = 0; i < snapshot_.variations.size() && i < varSelectBtns_.size(); ++i)
        {
            varSelectBtns_[i].setBounds(br.removeFromLeft(34));
            br.removeFromLeft(4);
        }
        varSingleDragBtn_.setBounds(br.removeFromRight(122));
    }
    else
    {
        batchRowRect_ = {};
    }

    // Expandable Advanced 3-row hardware drawer (156 px when expanded)
    const bool showAdv = advancedOpen_;
    for (juce::Component* c : std::initializer_list<juce::Component*>{
             &curveBox_, &bendSlider_, &pitchStartSlider_, &resonanceSlider_, &seedSlider_, &seedRandBtn_,
             &hpStartSlider_, &hpEndSlider_, &lpStartSlider_, &lpEndSlider_, &stutterRateBox_, &stutterSrcBtn_,
             &noiseAmtSlider_, &spaceBalSlider_, &reverbDecaySlider_, &delayDivBox_, &delayFbSlider_, &monoSafetyBtn_ })
    {
        c->setVisible(showAdv);
    }

    if (showAdv)
    {
        advancedRect_ = main.removeFromBottom(156);
        main.removeFromBottom(6);

        auto adv = advancedRect_.reduced(14, 10);
        const int rowH = 38;
        auto layoutRowItem = [](juce::Rectangle<int>& row, int w, int gap = 10)
        {
            auto cell = row.removeFromLeft(w);
            cell.removeFromTop(14);
            row.removeFromLeft(gap);
            return cell;
        };

        auto r1 = adv.removeFromTop(rowH);
        const int r1Flex = juce::jmax(100, (r1.getWidth() - 108 - 54 - 40) / 4);
        curveBox_.setBounds(layoutRowItem(r1, 108));
        bendSlider_.setBounds(layoutRowItem(r1, r1Flex));
        pitchStartSlider_.setBounds(layoutRowItem(r1, r1Flex));
        resonanceSlider_.setBounds(layoutRowItem(r1, r1Flex));
        auto seedCell = layoutRowItem(r1, juce::jmax(90, r1.getWidth() - 54), 6);
        seedSlider_.setBounds(seedCell);
        seedRandBtn_.setBounds(r1.withTrimmedTop(14));

        adv.removeFromTop(11);

        auto r2 = adv.removeFromTop(rowH);
        const int r2FiltW = juce::jmax(105, (r2.getWidth() - 78 - 72 - 50) / 4);
        hpStartSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        hpEndSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        lpStartSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        lpEndSlider_.setBounds(layoutRowItem(r2, r2FiltW));
        stutterRateBox_.setBounds(layoutRowItem(r2, 78));
        stutterSrcBtn_.setBounds(r2.withTrimmedTop(14));

        adv.removeFromTop(11);

        auto r3 = adv.removeFromTop(rowH);
        const int r3SldW = juce::jmax(95, (r3.getWidth() - 68 - 96 - 50) / 4);
        noiseAmtSlider_.setBounds(layoutRowItem(r3, r3SldW));
        spaceBalSlider_.setBounds(layoutRowItem(r3, r3SldW));
        reverbDecaySlider_.setBounds(layoutRowItem(r3, r3SldW));
        delayDivBox_.setBounds(layoutRowItem(r3, 68));
        delayFbSlider_.setBounds(layoutRowItem(r3, r3SldW));
        monoSafetyBtn_.setBounds(r3.withTrimmedTop(14));
    }
    else
    {
        advancedRect_ = {};
    }

    // Minimal Utility Strip (Advanced toggle pill + live Preset DNA tag chips)
    utilityStripRect_ = main.removeFromBottom(25);
    advancedToggleBtn_.setBounds(utilityStripRect_.withWidth(106));
    main.removeFromBottom(8);

    // Top glass oscilloscope WaveformView (142 px)
    const auto waveRect = main.removeFromTop(142);
    waveformView_.setBounds(waveRect);
    {
        auto topRight = waveRect.reduced(12, 6).removeFromTop(21);
        if (snapshot_.hasSource)
        {
            clearBtn_.setBounds(topRight.removeFromRight(54));
            topRight.removeFromRight(5);
        }
        browseBtn_.setBounds(topRight.removeFromRight(66));
    }

    main.removeFromTop(9);

    // Backlit gliding BARS & BATCH strip (34 px)
    stripBarRect_ = main.removeFromTop(34);
    {
        auto sb = stripBarRect_;
        sb.removeFromLeft(44);
        barsBar_.setBounds(sb.removeFromLeft(224));
        sb.removeFromLeft(18);
        sb.removeFromLeft(50);
        batchBar_.setBounds(sb.removeFromLeft(138));
        sb.removeFromLeft(14);
        clockInfoRect_ = sb;
    }

    main.removeFromTop(10);

    // Flagship Asymmetric 3-Column Control Deck
    auto deck = main;
    const int leftW = 160;
    const int rightW = 204;
    deckLeftRect_ = deck.removeFromLeft(leftW);
    deck.removeFromLeft(12);
    deckRightRect_ = deck.removeFromRight(rightW);
    deck.removeFromRight(12);
    deckCenterRect_ = deck;

    // Left hero INTENSITY stadium capsule
    intensityCapsule_->setBounds(deckLeftRect_.reduced(4, 4));

    // Center 2x3 sculpted hardware rotary knobs floating cleanly in generous glass space
    {
        auto c = deckCenterRect_.reduced(16, 10);
        const int colW = c.getWidth() / 3;
        const int rowH = c.getHeight() / 2;
        auto topRow = c.removeFromTop(rowH);
        auto botRow = c;

        pitchKnob_->setBounds(topRow.removeFromLeft(colW).reduced(4, 1));
        stutterKnob_->setBounds(topRow.removeFromLeft(colW).reduced(4, 1));
        filterKnob_->setBounds(topRow.reduced(4, 1));

        spaceKnob_->setBounds(botRow.removeFromLeft(colW).reduced(4, 1));
        widthKnob_->setBounds(botRow.removeFromLeft(colW).reduced(4, 1));
        levelKnob_->setBounds(botRow.reduced(4, 1));
    }

    // Right hardware switch & live glass VU meter stack
    {
        auto rc = deckRightRect_.reduced(11, 8);
        const bool isRing = (snapshot_.params.endBehavior == EndBehavior::Ring);

        modeLabelRect_ = rc.removeFromTop(12);
        modeBar_.setBounds(rc.removeFromTop(29));
        rc.removeFromTop(5);

        endLabelRect_ = rc.removeFromTop(12);
        endBar_.setBounds(rc.removeFromTop(29));
        if (isRing)
        {
            rc.removeFromTop(2);
            auto tRow = rc.removeFromTop(19);
            tailLabelRect_ = tRow.removeFromLeft(34);
            tailSlider_.setBounds(tRow);
        }
        else
        {
            tailLabelRect_ = {};
        }
        rc.removeFromTop(5);

        noiseLabelRect_ = rc.removeFromTop(12);
        noiseBar_.setBounds(rc.removeFromTop(29));
        rc.removeFromTop(8);

        vuMeter_.setBounds(rc.withHeight(juce::jmax(44, rc.getHeight())));
    }

    // Full-window non-modal animated overlays
    presetBrowser_.setBounds(getLocalBounds());
    settingsOverlay_.setBounds(getLocalBounds());
}

void RiseItAudioProcessorEditor::paint(juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();

    // Deep midnight obsidian-navy brushed synth chassis gradient
    juce::ColourGradient chassisGrad(juce::Colour(0xff111625), full.getX(), full.getY(),
                                     juce::Colour(0xff090c14), full.getX(), full.getBottom(), false);
    chassisGrad.addColour(0.48, ui::colours::bg);
    g.setGradientFill(chassisGrad);
    g.fillRect(full);

    // Soft electric-cyan ambient top horizon bloom
    juce::ColourGradient ambientGlow(ui::colours::accent.withAlpha(0.055f),
                                     full.getCentreX(), 40.0f,
                                     juce::Colours::transparentBlack,
                                     full.getCentreX(), 300.0f, true);
    g.setGradientFill(ambientGlow);
    g.fillRect(full.withHeight(320.0f));

    // Whisper-soft bottom-left indigo aura anchoring the hero Intensity capsule
    juce::ColourGradient leftAura(ui::colours::indigoGlow.withAlpha(0.045f),
                                  105.0f, full.getHeight() * 0.62f,
                                  juce::Colours::transparentBlack,
                                  290.0f, full.getHeight() * 0.62f, true);
    g.setGradientFill(leftAura);
    g.fillRect(full.withWidth(320.0f));

    // ---- Header Bar ----
    {
        const auto hr = headerRect_.toFloat();
        juce::ColourGradient hGrad(juce::Colour(0xff141928), hr.getX(), hr.getY(),
                                   juce::Colour(0xff0d111b), hr.getX(), hr.getBottom(), false);
        g.setGradientFill(hGrad);
        g.fillRect(hr);

        // Luminous tapered cyan-centered hairline separator beneath header
        juce::ColourGradient lineGrad(ui::colours::border.withAlpha(0.28f), hr.getX(), hr.getBottom(),
                                      ui::colours::border.withAlpha(0.28f), hr.getRight(), hr.getBottom(), false);
        lineGrad.addColour(0.5, ui::colours::accent.withAlpha(0.46f));
        g.setGradientFill(lineGrad);
        g.fillRect(hr.getX(), hr.getBottom() - 1.0f, hr.getWidth(), 1.0f);

        // Brand mark + clean typography
        const juce::Rectangle<float> markR(16.0f, hr.getCentreY() - 13.0f, 26.0f, 26.0f);
        ui::drawBrandMark(g, markR);

        g.setColour(ui::colours::textPrimary);
        g.setFont(ui::makeFont(16.2f, true));
        g.drawText("RiseIt", 50, headerRect_.getY(), 58, headerRect_.getHeight(),
                   juce::Justification::centredLeft);

        g.setColour(ui::colours::textDim);
        g.setFont(ui::makeFont(9.4f, false));
        g.drawText("v" + juce::String::fromUTF8(kPluginVersion.data(), static_cast<int>(kPluginVersion.size())),
                   102, headerRect_.getY() + 2, 42, headerRect_.getHeight(),
                   juce::Justification::centredLeft);

        // Minimal time signature & sample rate micro readout beside BPM
        const int num = processor_.getHostTimeSigNumerator();
        const int den = processor_.getHostTimeSigDenominator();
        const double srKhz = processor_.getEffectiveExportSampleRate() * 0.001;
        const juce::String sigTxt = juce::String(num) + "/" + juce::String(den)
                                    + "  " + juce::String(srKhz, (std::abs(srKhz - std::round(srKhz)) < 0.05) ? 0 : 1) + "k";
        const auto sigArea = juce::Rectangle<int>(bpmSlider_.getX() - 74, headerRect_.getY(), 68, headerRect_.getHeight());
        g.setColour(ui::colours::textDim);
        g.setFont(ui::makeFont(10.1f, false));
        g.drawText(sigTxt, sigArea, juce::Justification::centredRight, false);
    }

    // ---- Top Backlit BARS / BATCH Labels & Frameless Floating Output Clock ----
    {
        auto sb = stripBarRect_;
        drawCompactLabel(g, sb.removeFromLeft(44), "BARS");
        sb.removeFromLeft(224 + 18);
        drawCompactLabel(g, sb.removeFromLeft(50), "BATCH");

        const double effBpm = processor_.getEffectiveBpm();
        const int bpb = processor_.getHostTimeSigNumerator();
        const double buildSec = durationSeconds(snapshot_.params.bars, effBpm, bpb);
        const double totalSec = buildSec + (snapshot_.params.endBehavior == EndBehavior::Ring ? snapshot_.params.tailSec : 0.0);

        const juce::String timeStr = formatDurationClock(totalSec);
        juce::String subStr = juce::String(snapshot_.params.bars)
                              + (snapshot_.params.bars == 1 ? " bar" : " bars");
        if (snapshot_.params.endBehavior == EndBehavior::Ring)
            subStr += " + " + juce::String(snapshot_.params.tailSec, 1) + "s";
        subStr += "  @  " + juce::String(effBpm, 1);

        auto cr = clockInfoRect_.toFloat().reduced(2.0f, 0.0f);
        const auto timeFont = ui::makeFont(13.2f, true);
        const float timeW = std::ceil(juce::TextLayout::getStringWidth(timeFont, timeStr)) + 4.0f;
        const auto timeSlot = cr.removeFromRight(timeW);
        g.setFont(timeFont);
        g.setColour(ui::colours::accentText);
        g.drawText(timeStr, timeSlot, juce::Justification::centredRight, false);

        if (cr.getWidth() > 56.0f)
        {
            g.setFont(ui::makeFont(10.0f, false));
            g.setColour(ui::colours::textDim);
            g.drawFittedText(subStr + "   ", cr.toNearestInt(), juce::Justification::centredRight, 1);
        }
    }

    // ---- Flagship 3-Column Control Deck Glass Modules (zero interior crosshair clutter!) ----
    drawGlassCard(g, deckLeftRect_.toFloat(), 13.0f);
    drawGlassCard(g, deckCenterRect_.toFloat(), 13.0f);
    drawGlassCard(g, deckRightRect_.toFloat(), 13.0f);

    // Right column tracked uppercase switch labels
    drawCompactLabel(g, modeLabelRect_.withTrimmedLeft(3), "MODE");
    drawCompactLabel(g, endLabelRect_.withTrimmedLeft(3), "END");
    if (!tailLabelRect_.isEmpty())
        drawCompactLabel(g, tailLabelRect_.withTrimmedLeft(3), "TAIL");
    drawCompactLabel(g, noiseLabelRect_.withTrimmedLeft(3), "NOISE");

    // ---- Minimal Utility Strip: live right-aligned Preset DNA tag chips ----
    {
        const auto& p = snapshot_.params;
        struct ChipSpec
        {
            juce::String text;
            juce::Colour tint;
            bool hi;
        };
        std::vector<ChipSpec> chips;
        chips.push_back({ p.mode == dsp::RiserMode::Tape ? "TAPE" : "STRETCH", ui::colours::accentText, true });
        const int st = static_cast<int>(std::llround(p.pitchEndSemitones));
        chips.push_back({ (st > 0 ? "+" : "") + juce::String(st) + " ST",
                          st != 0 ? ui::colours::accentText : ui::colours::textLabel,
                          st != 0 });
        if (p.filterAmount > 0.02)
        {
            chips.push_back({ "FILT " + juce::String(static_cast<int>(std::llround(p.filterAmount * 100.0))) + "%",
                              ui::colours::curveAlt, false });
        }
        if (p.stutterAmount > 0.02)
        {
            chips.push_back({ "STUT " + juce::String(dsp::stutterRateLabel(p.stutterMaxRate)).toUpperCase(),
                              ui::colours::accentText, false });
        }
        if (p.spaceAmount > 0.05)
        {
            chips.push_back({ "SPACE " + juce::String(static_cast<int>(std::llround(p.spaceAmount * 100.0))) + "%",
                              ui::colours::accentText, false });
        }
        if (p.noiseEnabled)
        {
            chips.push_back({ p.noiseType == dsp::NoiseType::Pink ? "PINK" : "WHITE",
                              ui::colours::textLabel, false });
        }
        chips.push_back({ p.endBehavior == EndBehavior::Ring
                              ? ("RING " + juce::String(p.tailSec, 1) + "S")
                              : "CUT",
                          ui::colours::textLabel, false });

        const auto chipFont = ui::makeTrackedLabelFont(8.1f, true);
        const float minLeft = static_cast<float>(utilityStripRect_.getX()) + 122.0f;
        float totalW = 0.0f;
        std::vector<float> widths;
        widths.reserve(chips.size());
        for (const auto& c : chips)
        {
            const float w = std::ceil(juce::TextLayout::getStringWidth(chipFont, c.text)) + 13.0f;
            widths.push_back(w);
            totalW += w + 5.0f;
        }
        if (totalW > 0.0f)
            totalW -= 5.0f;

        float cx = static_cast<float>(utilityStripRect_.getRight()) - totalW;
        const float cy = static_cast<float>(utilityStripRect_.getCentreY());
        for (std::size_t i = 0; i < chips.size(); ++i)
        {
            if (cx >= minLeft)
                ui::drawTagChip(g, cx, cy, chips[i].text, chips[i].tint, chips[i].hi);
            cx += widths[i] + 5.0f;
        }
    }

    // ---- Advanced 3-Row Drawer ----
    if (advancedOpen_ && !advancedRect_.isEmpty())
    {
        const float a = std::clamp(advFadeAnim_, 0.15f, 1.0f);
        const auto ar = advancedRect_.toFloat();
        drawGlassCard(g, ar, 11.0f);

        g.setColour(ui::colours::border.withAlpha(0.28f * a));
        g.drawHorizontalLine(advancedRect_.getY() + 53, ar.getX() + 16.0f, ar.getRight() - 16.0f);
        g.drawHorizontalLine(advancedRect_.getY() + 103, ar.getX() + 16.0f, ar.getRight() - 16.0f);

        const auto lblCol = ui::colours::textLabel.withAlpha(a);
        auto labelAbove = [&](const juce::Component& c, const juce::String& title)
        {
            const auto b = c.getBounds();
            drawCompactLabel(g, { b.getX(), b.getY() - 14, juce::jmax(60, b.getWidth()), 13 },
                             title, juce::Justification::centredLeft, lblCol);
        };
        labelAbove(curveBox_, "CURVE");
        labelAbove(bendSlider_, "BEND");
        labelAbove(pitchStartSlider_, "PITCH START");
        labelAbove(resonanceSlider_, "RESONANCE");
        labelAbove(seedSlider_, "SEED");

        labelAbove(hpStartSlider_, "HP START");
        labelAbove(hpEndSlider_, "HP END");
        labelAbove(lpStartSlider_, "LP START");
        labelAbove(lpEndSlider_, "LP END");
        labelAbove(stutterRateBox_, "MAX RATE");
        labelAbove(stutterSrcBtn_, "SOURCE");

        labelAbove(noiseAmtSlider_, "NOISE AMT");
        labelAbove(spaceBalSlider_, "REV / DLY");
        labelAbove(reverbDecaySlider_, "DECAY");
        labelAbove(delayDivBox_, "DLY DIV");
        labelAbove(delayFbSlider_, "FEEDBACK");
        labelAbove(monoSafetyBtn_, "LOW-END");
    }

    // ---- Batch Variation Strip ----
    if (!batchRowRect_.isEmpty())
    {
        const auto br = batchRowRect_.toFloat();
        g.setColour(ui::colours::well.brighter(0.04f));
        g.fillRoundedRectangle(br, 7.0f);
        g.setColour(ui::colours::accent.withAlpha(0.32f));
        g.drawRoundedRectangle(br, 7.0f, 0.85f);

        drawCompactLabel(g, batchRowRect_.reduced(10, 0).withWidth(64), "BATCH",
                         juce::Justification::centredLeft, ui::colours::accentText);

        if (!snapshot_.variations.empty())
        {
            const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                       static_cast<int>(snapshot_.variations.size()) - 1);
            const auto& v = snapshot_.variations[static_cast<std::size_t>(sel)];
            const juce::String info = "Seed " + juce::String(v.seed)
                                      + "   |   " + formatDurationClock(v.totalDurationSec)
                                      + "   |   " + juce::String(v.safety.truePeakDbtp, 1) + " dBTP";
            g.setColour(ui::colours::textMuted);
            g.setFont(ui::makeFont(10.3f));
            g.drawText(info, batchRowRect_.withTrimmedLeft(270).withTrimmedRight(138),
                       juce::Justification::centredLeft, true);
        }
    }

    // ---- Razor-thin Luminous Rendering Progress Shimmer Track ----
    {
        const auto pb = progressBarRect_.toFloat();
        const float r = pb.getHeight() * 0.5f;
        g.setColour(ui::colours::well);
        g.fillRoundedRectangle(pb, r);

        if (snapshot_.state == WorkflowState::Rendering)
        {
            const float fw = std::max(8.0f, pb.getWidth() * std::clamp(progressAnim_, 0.0f, 1.0f));
            const auto fillR = pb.withWidth(fw);
            ui::drawSoftGlowRect(g, fillR, r, ui::colours::accent, 0.90f, 4.0f);
            juce::ColourGradient grad(ui::colours::accentDeep, pb.getX(), pb.getY(),
                                      ui::colours::accentText, fillR.getRight(), pb.getY(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(fillR, r);

            const float sx = pb.getX() + progressShimmer_ * fw;
            g.setColour(juce::Colours::white.withAlpha(0.80f));
            g.fillRoundedRectangle(std::max(pb.getX(), sx - 18.0f), pb.getY(),
                                   std::min(36.0f, fw), pb.getHeight(), r);
        }
        else if (snapshot_.state == WorkflowState::Ready)
        {
            g.setColour(ui::colours::ok.withAlpha(0.45f));
            g.fillRoundedRectangle(pb, r);
        }
        else if (snapshot_.state == WorkflowState::Stale)
        {
            g.setColour(ui::colours::warn.withAlpha(0.48f));
            g.fillRoundedRectangle(pb, r);
        }
        else if (snapshot_.state == WorkflowState::Error)
        {
            g.setColour(ui::colours::danger.withAlpha(0.62f));
            g.fillRoundedRectangle(pb, r);
        }
    }

    // ---- Frosted Bottom Status Bar with Breathing LED Dot ----
    {
        const auto sr = statusRect_.toFloat();
        g.setColour(juce::Colour(0xff070a11));
        g.fillRect(sr);
        g.setColour(ui::colours::border.withAlpha(0.55f));
        g.drawHorizontalLine(statusRect_.getY(), sr.getX(), sr.getRight());

        juce::String pillText = "EMPTY";
        juce::Colour pillCol = ui::colours::textDim;
        juce::String detail = "Drop an audio sample or press Ctrl+O to begin.";

        if (isDraggingOut_)
        {
            pillText = "DRAGGING";
            pillCol = ui::colours::ok;
            detail = "Drop onto FL Studio Playlist to place your 24-bit WAV riser.";
        }
        else
        {
            switch (snapshot_.state)
            {
                case WorkflowState::Empty:
                    pillText = "EMPTY";
                    pillCol = ui::colours::textLabel;
                    break;
                case WorkflowState::Loaded:
                    pillText = "LOADED";
                    pillCol = ui::colours::accentText;
                    detail = snapshot_.statusDetail.empty()
                                 ? "Source ready. Tweak macros and press Render (Enter)."
                                 : juce::String(snapshot_.statusDetail);
                    break;
                case WorkflowState::Rendering:
                {
                    pillText = "RENDERING";
                    pillCol = ui::colours::accent;
                    const int pct = static_cast<int>(std::llround(processor_.getRenderProgress() * 100.0));
                    detail = "Rendering 24-bit deterministic riser... " + juce::String(pct) + "%   (Esc to cancel)";
                    break;
                }
                case WorkflowState::Ready:
                {
                    pillText = "READY";
                    pillCol = ui::colours::ok;
                    if (!snapshot_.variations.empty())
                    {
                        const int sel = std::clamp(snapshot_.selectedVariationIndex, 0,
                                                   static_cast<int>(snapshot_.variations.size()) - 1);
                        const auto& v = snapshot_.variations[static_cast<std::size_t>(sel)];
                        const int srHz = static_cast<int>(std::llround(snapshot_.lastRenderedSampleRate));
                        detail = juce::String(snapshot_.params.presetName.empty() ? "Custom" : snapshot_.params.presetName)
                                 + "   |   " + juce::String(snapshot_.lastRenderedBars) + " bars"
                                 + "   |   " + juce::String(srHz) + " Hz / 24-bit"
                                 + "   |   " + formatDurationClock(v.totalDurationSec)
                                 + "   |   " + juce::String(v.safety.truePeakDbtp, 1) + " dBTP"
                                 + "   |   " + juce::String(static_cast<int>(std::llround(snapshot_.lastWallTimeMs))) + " ms";
                    }
                    break;
                }
                case WorkflowState::Stale:
                    pillText = "STALE";
                    pillCol = ui::colours::warn;
                    detail = snapshot_.statusDetail.empty()
                                 ? "Parameters changed. Re-render to unlock drag."
                                 : juce::String(snapshot_.statusDetail);
                    break;
                case WorkflowState::Error:
                    pillText = "ERROR";
                    pillCol = ui::colours::danger;
                    detail = snapshot_.errorMessage.empty()
                                 ? "An error occurred. Check source file or export folder."
                                 : juce::String(snapshot_.errorMessage);
                    break;
            }
        }

        auto inner = statusRect_.reduced(16, 5).toFloat();
        const float pulse = (snapshot_.state == WorkflowState::Empty)
                                ? 0.55f
                                : (0.55f + 0.45f * std::sin(statusPulsePhase_));
        const float ledCx = inner.getX() + 5.0f;
        const float ledCy = inner.getCentreY();
        const float haloR = 4.2f + 2.4f * pulse;
        g.setColour(pillCol.withAlpha(0.16f + 0.24f * pulse));
        g.fillEllipse(ledCx - haloR, ledCy - haloR, haloR * 2.0f, haloR * 2.0f);
        g.setColour(pillCol.withAlpha(0.75f + 0.25f * pulse));
        g.fillEllipse(ledCx - 2.4f, ledCy - 2.4f, 4.8f, 4.8f);

        inner.removeFromLeft(16.0f);
        const auto lblFont = ui::makeTrackedLabelFont(8.4f, true);
        const float lblW = std::ceil(juce::TextLayout::getStringWidth(lblFont, pillText)) + 10.0f;
        g.setFont(lblFont);
        g.setColour(pillCol);
        g.drawText(pillText, inner.removeFromLeft(lblW), juce::Justification::centredLeft, false);

        g.setColour(ui::colours::border.withAlpha(0.55f));
        g.drawVerticalLine(static_cast<int>(std::round(inner.getX() + 2.0f)),
                           sr.getY() + 8.0f, sr.getBottom() - 8.0f);
        inner.removeFromLeft(12.0f);

        if (snapshot_.state == WorkflowState::Error)
            inner.removeFromRight(86.0f);

        g.setColour(snapshot_.state == WorkflowState::Error ? ui::colours::danger : ui::colours::textMuted);
        g.setFont(ui::makeFont(10.3f));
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

} // namespace riseit
