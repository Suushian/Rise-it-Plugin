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
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void BacklitSegmentBar::setSelectedIndex(int index, bool animate)
{
    if (labels_.empty())
        return;
    const int clamped = std::clamp(index, 0, static_cast<int>(labels_.size()) - 1);
    selectedIndex_ = clamped;
    if (!animate)
        animIndex_ = static_cast<float>(clamped);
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
    const float targetHover = (enabled_ && hoverIndex_ >= 0) ? 1.0f : 0.0f;

    const float nextIdx = dampTowards(animIndex_, targetIdx, 20.0f, dtSec);
    const float nextHover = dampTowards(hoverGlow_, targetHover, 14.0f, dtSec);

    const bool changed = (nextIdx != animIndex_) || (nextHover != hoverGlow_);
    animIndex_ = nextIdx;
    hoverGlow_ = nextHover;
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

    // Leave gentle outer margin inside bounds so cyan LED bloom glows cleanly without clipping!
    const auto trough = getLocalBounds().toFloat().reduced(3.0f, 3.0f);
    const int count = static_cast<int>(labels_.size());
    const float segW = (trough.getWidth() - 4.0f) / static_cast<float>(count);
    const float segH = trough.getHeight() - 4.0f;
    const float baseX = trough.getX() + 2.0f;
    const float baseY = trough.getY() + 2.0f;

    // Deep cast shadow behind hardware trough
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRoundedRectangle(trough.translated(0.0f, 1.5f), 6.5f);

    // Recessed obsidian glass trough
    juce::ColourGradient wellGrad(colours::well.darker(0.2f), trough.getX(), trough.getY(),
                                  colours::surfaceAlt.darker(0.35f), trough.getX(), trough.getBottom(), false);
    g.setGradientFill(wellGrad);
    g.fillRoundedRectangle(trough, 6.0f);

    // Subtle interior hover highlight under hovered inactive segment
    if (enabled_ && hoverIndex_ >= 0 && hoverIndex_ != selectedIndex_)
    {
        const juce::Rectangle<float> hr(baseX + static_cast<float>(hoverIndex_) * segW, baseY, segW, segH);
        g.setColour(colours::surfaceHover.withAlpha(0.55f));
        g.fillRoundedRectangle(hr.reduced(0.5f), 4.2f);
    }

    // Internal hairline separators
    g.setColour(colours::border.withAlpha(0.55f));
    for (int i = 1; i < count; ++i)
    {
        const float sx = baseX + static_cast<float>(i) * segW;
        g.drawVerticalLine(static_cast<int>(std::round(sx)), baseY + 3.0f, baseY + segH - 3.0f);
    }

    // Gliding frosted illuminated LED active block (signature image-2.png style!)
    const juce::Rectangle<float> litRect(baseX + animIndex_ * segW, baseY, segW, segH);
    if (enabled_)
    {
        drawSoftGlowRect(g, litRect, 4.5f, activeColour_, 0.90f + 0.35f * hoverGlow_, 6.0f);

        juce::ColourGradient litGrad(activeColour_.interpolatedWith(juce::Colours::white, 0.24f),
                                     litRect.getX(), litRect.getY(),
                                     activeColour_.darker(0.18f),
                                     litRect.getX(), litRect.getBottom(), false);
        g.setGradientFill(litGrad);
        g.fillRoundedRectangle(litRect.reduced(0.25f), 4.5f);

        // Crisp frosted glass top edge highlight
        g.setColour(juce::Colours::white.withAlpha(0.45f));
        g.drawHorizontalLine(static_cast<int>(std::round(litRect.getY() + 1.0f)),
                             litRect.getX() + 4.0f, litRect.getRight() - 4.0f);
    }
    else
    {
        g.setColour(colours::surfaceAlt);
        g.fillRoundedRectangle(litRect.reduced(0.25f), 4.5f);
    }

    // Outer recessed trough hairline rim
    g.setColour(colours::borderLight.withAlpha(enabled_ ? 0.72f : 0.40f));
    g.drawRoundedRectangle(trough, 6.0f, 0.95f);

    if (hasKeyboardFocus(true))
    {
        g.setColour(colours::accent.withAlpha(0.92f));
        g.drawRoundedRectangle(trough.expanded(1.0f), 7.0f, 1.25f);
    }

    // Segment labels (dark crisp ink #05111d on lit LED block = ~9.8:1 AAA contrast!)
    const float fontSize = juce::jlimit(10.0f, 11.8f, segH * 0.49f);
    for (int i = 0; i < count; ++i)
    {
        const juce::Rectangle<float> sr(baseX + static_cast<float>(i) * segW, baseY, segW, segH);
        const float dist = std::abs(animIndex_ - static_cast<float>(i));
        const float litBlend = enabled_ ? std::clamp(1.0f - dist * 1.4f, 0.0f, 1.0f) : 0.0f;
        const bool hovered = (enabled_ && i == hoverIndex_);

        const juce::Colour idleCol = !enabled_
                                         ? colours::textDim
                                         : (hovered ? colours::textPrimary : colours::textMuted);
        g.setColour(idleCol.interpolatedWith(colours::textOnAccent, litBlend));
        g.setFont(makeFont(fontSize, litBlend > 0.45f || i == selectedIndex_));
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
    slider_.getProperties().set(kKnobStyleProp, 2); // Hero Big Knob
    slider_.getProperties().set(kAnimNormProp, 0.8);
    slider_.getProperties().set(kHoverAnimProp, 0.0);
    slider_.setTooltip("Master Intensity: scales the sweep depth of all riser lanes simultaneously. "
                       "(Double-click or right-click to reset; Shift for fine adjust.)");
    slider_.onValueChange = [this]
    {
        const double pct = slider_.getValue();
        targetNorm_ = static_cast<float>(pct * 0.01);
        // Immediate tactile response when user is actively dragging
        if (slider_.isMouseButtonDown())
        {
            animNorm_ = targetNorm_;
            slider_.getProperties().set(kAnimNormProp, static_cast<double>(animNorm_));
        }
        repaint();
        if (onValueChanged)
            onValueChanged(pct);
    };
    addAndMakeVisible(slider_);
}

void IntensityCapsule::setValueSilently(double percent0To100, bool animate)
{
    const double clamped = std::clamp(percent0To100, 0.0, 100.0);
    slider_.setValue(clamped, juce::dontSendNotification);
    targetNorm_ = static_cast<float>(clamped * 0.01);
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
    const float nextNorm = dampTowards(animNorm_, targetNorm_, 18.0f, dtSec);
    const float targetHover = (enabled_ && slider_.isMouseOverOrDragging()) ? 1.0f : 0.0f;
    const float nextHover = dampTowards(hoverAnim_, targetHover, 12.0f, dtSec);

    const bool changed = (nextNorm != animNorm_) || (nextHover != hoverAnim_);
    if (changed)
    {
        animNorm_ = nextNorm;
        hoverAnim_ = nextHover;
        slider_.getProperties().set(kAnimNormProp, static_cast<double>(animNorm_));
        slider_.getProperties().set(kHoverAnimProp, static_cast<double>(hoverAnim_));
        slider_.repaint();
        repaint();
    }
    return changed;
}

void IntensityCapsule::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom(20); // "INTENSITY" footer label beneath stadium pill
    const auto pill = r.reduced(10, 4);
    const int knobSize = juce::jmax(16, juce::jmin(pill.getWidth() - 10, static_cast<int>(pill.getHeight() * 0.60f)));
    const int knobY = pill.getBottom() - knobSize - 8;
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

    // Subtle soft cyan outer aura around the recessed stadium pill
    if (enabled_ && hoverAnim_ > 0.01f)
        drawSoftGlowRect(g, pill, pillRad, colours::accent, 0.35f * hoverAnim_, 7.0f);

    // Deep dark recessed stadium housing (signature image-3.png silhouette!)
    juce::ColourGradient pillGrad(colours::well.darker(0.35f), pill.getX(), pill.getY(),
                                  juce::Colour(0xff0d111b), pill.getX(), pill.getBottom(), false);
    g.setGradientFill(pillGrad);
    g.fillRoundedRectangle(pill, pillRad);

    // Subtle top ambient specular ring & recessed rim bevel
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.drawRoundedRectangle(pill.expanded(1.0f), pillRad + 1.0f, 1.5f);

    juce::ColourGradient bevel(colours::borderLight.withAlpha(0.65f + 0.25f * hoverAnim_),
                               pill.getX(), pill.getY(),
                               colours::accent.withAlpha(enabled_ ? (0.30f + 0.28f * hoverAnim_) : 0.10f),
                               pill.getX(), pill.getBottom(), false);
    g.setGradientFill(bevel);
    g.drawRoundedRectangle(pill, pillRad, 1.15f);

    // Top 7-segment glowing cyan LED readout centered cleanly inside stadium arch
    const float readoutTop = pill.getY() + 16.0f;
    const float availH = juce::jmax(22.0f, static_cast<float>(slider_.getY()) - readoutTop - 16.0f);
    const float ledH = juce::jlimit(20.0f, 32.0f, availH);
    const juce::Rectangle<float> ledArea(pill.getX() + 18.0f,
                                         readoutTop + (availH - ledH) * 0.45f,
                                         pill.getWidth() - 36.0f,
                                         ledH);

    const int displayVal = static_cast<int>(std::llround(animNorm_ * 100.0f));
    drawLedPercentReadout(g, ledArea, displayVal,
                          enabled_ ? colours::accentText : colours::textDim,
                          enabled_ ? (0.75f + 0.40f * hoverAnim_) : 0.0f);

    // Micro caption under LED digits (with clear breathing room above Big Knob collar)
    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(8.2f, true));
    g.drawText("SWEEP %",
               juce::Rectangle<float>(pill.getX() + 10.0f, ledArea.getBottom() + 2.5f, pill.getWidth() - 20.0f, 11.0f),
               juce::Justification::centred, false);

    // Clean tracked label underneath capsule
    g.setColour(enabled_ ? colours::accentText : colours::textDim);
    g.setFont(makeTrackedLabelFont(9.8f, true));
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
    if (rendering_ == rendering && std::abs(renderProg_ - progress0To1) < 0.005)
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
        // Map -36 dB .. 0 dB -> 0 .. 1
        return std::clamp((db + 36.0f) / 36.0f, 0.0f, 1.0f);
    };

    const float tgtL = isPlaying ? linToNorm(livePeakL) : 0.0f;
    const float tgtR = isPlaying ? linToNorm(livePeakR) : 0.0f;

    const float spdL = (tgtL > meterL_) ? 32.0f : 7.5f;
    const float spdR = (tgtR > meterR_) ? 32.0f : 7.5f;
    const float nextL = dampTowards(meterL_, tgtL, spdL, dtSec);
    const float nextR = dampTowards(meterR_, tgtR, spdR, dtSec);

    float tgtNeedle = std::max(nextL, nextR);
    if (rendering_)
        tgtNeedle = static_cast<float>(renderProg_);
    else if (!isPlaying && lastTruePeakDbtp_.has_value())
        tgtNeedle = std::clamp((static_cast<float>(*lastTruePeakDbtp_) + 36.0f) / 36.0f, 0.0f, 1.0f);

    const float nextNeedle = dampTowards(needleNorm_, tgtNeedle, isPlaying ? 22.0f : 9.0f, dtSec);

    float nextHold = peakHoldNorm_;
    if (isPlaying && tgtNeedle >= nextHold)
    {
        nextHold = tgtNeedle;
        peakHoldTimer_ = 0.75f;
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
                         || (nextNeedle != needleNorm_) || (nextHold != peakHoldNorm_)
                         || (playing_ != isPlaying);
    meterL_ = nextL;
    meterR_ = nextR;
    needleNorm_ = nextNeedle;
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
    const auto outer = getLocalBounds().toFloat().reduced(0.5f);
    // Dark chrome bezel
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(outer.translated(0.0f, 1.5f), 7.5f);
    g.setColour(colours::well);
    g.fillRoundedRectangle(outer, 7.0f);

    // Inner recessed glass screen glow
    const auto screen = outer.reduced(2.5f);
    juce::ColourGradient glass(colours::surfaceAlt.withAlpha(0.32f), screen.getX(), screen.getY(),
                               colours::well, screen.getX(), screen.getBottom(), false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(screen, 5.2f);

    // Subtle cyan phosphor backlight behind scale
    juce::ColourGradient backlight(
        (playing_ ? colours::ok : colours::accent).withAlpha(playing_ ? 0.14f : 0.08f),
        screen.getCentreX(), screen.getBottom() - 6.0f,
        juce::Colours::transparentBlack,
        screen.getCentreX(), screen.getY(), true);
    g.setGradientFill(backlight);
    g.fillRoundedRectangle(screen, 5.2f);

    // Stereo vertical micro LED meters flanking left & right edges
    const float sideW = 3.2f;
    const float sidePad = 6.0f;
    const float barTop = screen.getY() + 8.0f;
    const float barH = screen.getHeight() - 22.0f;
    auto drawSideBar = [&](float bx, float val)
    {
        g.setColour(colours::border.withAlpha(0.42f));
        g.fillRoundedRectangle(bx, barTop, sideW, barH, 1.5f);
        if (val > 0.01f)
        {
            const float fh = barH * val;
            g.setColour(val > 0.94f ? colours::danger : (playing_ ? colours::ok : colours::accent));
            g.fillRoundedRectangle(bx, barTop + (barH - fh), sideW, fh, 1.5f);
        }
    };
    drawSideBar(screen.getX() + sidePad, meterL_);
    drawSideBar(screen.getRight() - sidePad - sideW, meterR_);

    // Curved analog VU arc scale (inspired by image-3.png VU box!)
    const float pivotX = screen.getCentreX();
    const float pivotY = screen.getBottom() - 4.0f;
    const float arcR = juce::jmin(screen.getWidth() * 0.42f, screen.getHeight() * 0.72f);
    constexpr float aStart = -0.92f; // radians from straight up
    constexpr float aEnd   =  0.92f;
    constexpr float aSpan  = aEnd - aStart;

    juce::Path safeArc;
    safeArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, aStart, aStart + aSpan * 0.80f, true);
    g.setColour(colours::textMuted.withAlpha(0.45f));
    g.strokePath(safeArc, juce::PathStrokeType(1.3f));

    juce::Path hotArc;
    hotArc.addCentredArc(pivotX, pivotY, arcR, arcR, 0.0f, aStart + aSpan * 0.80f, aEnd, true);
    g.setColour(colours::accent.withAlpha(0.85f));
    g.strokePath(hotArc, juce::PathStrokeType(2.0f));

    // Radial tick marks along the scale
    constexpr int kTicks = 13;
    for (int i = 0; i < kTicks; ++i)
    {
        const float u = static_cast<float>(i) / static_cast<float>(kTicks - 1);
        const float a = aStart + u * aSpan;
        const bool major = (i % 3 == 0);
        const float r0 = arcR - (major ? 4.2f : 2.3f);
        const float r1 = arcR + (major ? 1.8f : 0.8f);
        g.setColour(u >= 0.80f ? (u > 0.94f ? colours::danger : colours::accentText) : colours::textLabel);
        g.drawLine(pivotX + std::sin(a) * r0, pivotY - std::cos(a) * r0,
                   pivotX + std::sin(a) * r1, pivotY - std::cos(a) * r1,
                   major ? 1.15f : 0.8f);
    }

    // Peak-hold dot on arc during Preview
    if (playing_ && peakHoldNorm_ > 0.02f)
    {
        const float ha = aStart + peakHoldNorm_ * aSpan;
        const float hx = pivotX + std::sin(ha) * (arcR + 3.8f);
        const float hy = pivotY - std::cos(ha) * (arcR + 3.8f);
        g.setColour(colours::ok);
        g.fillEllipse(hx - 1.8f, hy - 1.8f, 3.6f, 3.6f);
    }

    // Center glowing VU label / True-Peak numeric readout
    juce::String readout = "VU";
    juce::Colour readCol = colours::textLabel;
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
    g.setFont(makeFont(9.2f, true));
    g.drawText(readout,
               juce::Rectangle<float>(screen.getX() + 14.0f, screen.getCentreY() + 2.0f,
                                      screen.getWidth() - 28.0f, 14.0f),
               juce::Justification::centred, false);

    // Smooth glowing needle
    const float nAng = aStart + std::clamp(needleNorm_, 0.0f, 1.0f) * aSpan;
    const float nx = pivotX + std::sin(nAng) * (arcR + 1.5f);
    const float ny = pivotY - std::cos(nAng) * (arcR + 1.5f);
    const auto needleCol = rendering_ ? colours::accentText
                                      : (playing_ ? colours::ok : colours::accent);

    g.setColour(needleCol.withAlpha(0.28f));
    g.drawLine(pivotX, pivotY, nx, ny, 4.0f);
    g.setColour(needleCol);
    g.drawLine(pivotX, pivotY, nx, ny, 1.55f);

    // Bottom semicircular pivot cap
    g.setColour(needleCol.withAlpha(0.88f));
    g.fillEllipse(pivotX - 7.5f, pivotY - 5.5f, 15.0f, 11.0f);
    g.setColour(colours::well);
    g.fillEllipse(pivotX - 3.0f, pivotY - 2.5f, 6.0f, 5.0f);

    // Subtle glass reflection highlight across top edge & bezel border
    g.setColour(juce::Colours::white.withAlpha(0.06f));
    g.drawHorizontalLine(static_cast<int>(screen.getY() + 1.0f), screen.getX() + 6.0f, screen.getRight() - 6.0f);
    g.setColour(colours::borderLight.withAlpha(0.75f));
    g.drawRoundedRectangle(outer, 7.0f, 1.0f);
}

} // namespace riseit::ui
