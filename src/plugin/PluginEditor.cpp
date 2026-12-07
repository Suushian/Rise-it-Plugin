#include "plugin/PluginEditor.h"

#include "common/DeterministicRng.h"
#include "common/Timing.h"
#include "dsp/PresetLibrary.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace riseit
{
namespace
{

void styleSegment(juce::TextButton& btn, bool active, juce::Colour activeColour = ui::colours::accent)
{
    btn.setToggleState(active, juce::dontSendNotification);
    btn.setColour(juce::TextButton::buttonColourId,
                  active ? activeColour.withAlpha(0.24f) : ui::colours::surfaceAlt);
    btn.setColour(juce::TextButton::buttonOnColourId, activeColour.withAlpha(0.28f));
    btn.setColour(juce::TextButton::textColourOffId,
                  active ? activeColour.brighter(0.22f) : ui::colours::textMuted);
    btn.setColour(juce::TextButton::textColourOnId, ui::colours::textPrimary);
    btn.setColour(juce::ComboBox::outlineColourId,
                  active ? activeColour : ui::colours::border);
    btn.repaint();
}

void configureMiniSlider(juce::Slider& s,
                         double minV,
                         double maxV,
                         double step,
                         double defV,
                         const juce::String& suffix,
                         const juce::String& tooltip,
                         int textBoxW = 48)
{
    s.setSliderStyle(juce::Slider::LinearHorizontal);
    s.setTextBoxStyle(juce::Slider::TextBoxRight, false, textBoxW, 20);
    s.setRange(minV, maxV, step);
    s.setDoubleClickReturnValue(true, defV);
    s.setTextValueSuffix(suffix);
    s.setWantsKeyboardFocus(true);
    s.setColour(juce::Slider::textBoxTextColourId, ui::colours::textPrimary);
    s.setColour(juce::Slider::textBoxBackgroundColourId, ui::colours::bg);
    s.setColour(juce::Slider::textBoxOutlineColourId, ui::colours::border);
    s.setTooltip(tooltip + " (Double-click or right-click to reset.)");
}

void setSliderPresetNorm(juce::Slider& s, std::optional<double> value)
{
    if (!value.has_value())
    {
        s.getProperties().remove(ui::kPresetNormProp);
        s.repaint();
        return;
    }
    const double prop = s.valueToProportionOfLength(std::clamp(*value, s.getMinimum(), s.getMaximum()));
    s.getProperties().set(ui::kPresetNormProp, prop);
    s.repaint();
}

juce::String formatBytesCompact(std::size_t bytes)
{
    if (bytes >= 1024U * 1024U)
        return juce::String(static_cast<double>(bytes) / (1024.0 * 1024.0), 2) + " MB";
    if (bytes >= 1024U)
        return juce::String(static_cast<double>(bytes) / 1024.0, 0) + " KB";
    return juce::String(static_cast<int>(bytes)) + " B";
}

juce::String formatDurationClock(double sec)
{
    const double clamped = std::max(0.0, sec);
    const int mins = static_cast<int>(clamped) / 60;
    const double rem = clamped - static_cast<double>(mins * 60);
    const juce::String mStr = (mins < 10 ? "0" : "") + juce::String(mins);
    const juce::String sStr = (rem < 10.0 ? "0" : "") + juce::String(rem, 2);
    return mStr + ":" + sStr;
}

int stutterRateToComboId(dsp::StutterRate r) noexcept
{
    switch (r)
    {
        case dsp::StutterRate::Quarter:      return 1;
        case dsp::StutterRate::Eighth:       return 2;
        case dsp::StutterRate::Sixteenth:    return 3;
        case dsp::StutterRate::ThirtySecond: return 4;
        case dsp::StutterRate::SixtyFourth:  return 5;
        case dsp::StutterRate::Off:
        default:                             return 5;
    }
}

dsp::StutterRate comboIdToStutterRate(int id) noexcept
{
    switch (id)
    {
        case 1: return dsp::StutterRate::Quarter;
        case 2: return dsp::StutterRate::Eighth;
        case 3: return dsp::StutterRate::Sixteenth;
        case 4: return dsp::StutterRate::ThirtySecond;
        case 5:
        default: return dsp::StutterRate::SixtyFourth;
    }
}

int delayDivToComboId(dsp::DelayDivision d) noexcept
{
    switch (d)
    {
        case dsp::DelayDivision::Quarter:      return 2;
        case dsp::DelayDivision::Eighth:       return 3;
        case dsp::DelayDivision::DottedEighth:
        default:                               return 1;
    }
}

dsp::DelayDivision comboIdToDelayDiv(int id) noexcept
{
    switch (id)
    {
        case 2: return dsp::DelayDivision::Quarter;
        case 3: return dsp::DelayDivision::Eighth;
        case 1:
        default: return dsp::DelayDivision::DottedEighth;
    }
}

} // namespace

// ==============================================================================
// VectorIconButton
// ==============================================================================
VectorIconButton::VectorIconButton(const juce::String& name, DrawFn drawFn)
    : juce::Button(name), drawFn_(std::move(drawFn))
{
    setWantsKeyboardFocus(true);
}

void VectorIconButton::paintButton(juce::Graphics& g,
                                   bool shouldDrawButtonAsHighlighted,
                                   bool shouldDrawButtonAsDown)
{
    const auto area = getLocalBounds().toFloat().reduced(0.75f);
    juce::Colour bg = ui::colours::surfaceAlt;
    if (!isEnabled())
        bg = ui::colours::surface.withAlpha(0.68f);
    else if (shouldDrawButtonAsDown)
        bg = bg.brighter(0.16f);
    else if (shouldDrawButtonAsHighlighted)
        bg = ui::colours::surfaceHover;

    g.setColour(bg);
    g.fillRoundedRectangle(area, 5.5f);
    if (isEnabled() && !shouldDrawButtonAsDown)
    {
        g.setColour(juce::Colours::white.withAlpha(0.04f));
        g.drawHorizontalLine(static_cast<int>(area.getY() + 1.0f),
                             area.getX() + 4.0f, area.getRight() - 4.0f);
    }

    g.setColour(shouldDrawButtonAsHighlighted && isEnabled()
                    ? ui::colours::borderLight
                    : ui::colours::border);
    g.drawRoundedRectangle(area, 5.5f, 1.0f);

    if (hasKeyboardFocus(true))
    {
        g.setColour(ui::colours::accent.withAlpha(0.85f));
        g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
    }

    if (drawFn_)
    {
        const auto iconCol = !isEnabled()
                                 ? ui::colours::textDim
                                 : (shouldDrawButtonAsHighlighted ? ui::colours::textPrimary
                                                                  : ui::colours::textMuted);
        drawFn_(g, area.reduced(5.0f), iconCol);
    }
}

// ==============================================================================
// ChevronToggleButton
// ==============================================================================
ChevronToggleButton::ChevronToggleButton(const juce::String& label)
    : juce::Button(label), label_(label)
{
    setWantsKeyboardFocus(true);
}

void ChevronToggleButton::setExpanded(bool expanded)
{
    if (expanded_ == expanded)
        return;
    expanded_ = expanded;
    repaint();
}

void ChevronToggleButton::paintButton(juce::Graphics& g,
                                      bool shouldDrawButtonAsHighlighted,
                                      bool shouldDrawButtonAsDown)
{
    const auto area = getLocalBounds().toFloat().reduced(0.75f);
    juce::Colour bg = expanded_ ? ui::colours::accent.withAlpha(0.18f) : ui::colours::surfaceAlt;
    if (shouldDrawButtonAsDown)
        bg = bg.brighter(0.16f);
    else if (shouldDrawButtonAsHighlighted)
        bg = bg.brighter(0.08f);

    g.setColour(bg);
    g.fillRoundedRectangle(area, 5.5f);
    g.setColour(expanded_ ? ui::colours::accent
                          : (shouldDrawButtonAsHighlighted ? ui::colours::borderLight : ui::colours::border));
    g.drawRoundedRectangle(area, 5.5f, expanded_ ? 1.25f : 1.0f);

    if (hasKeyboardFocus(true))
    {
        g.setColour(ui::colours::accent.withAlpha(0.85f));
        g.drawRoundedRectangle(area.expanded(0.6f), 6.2f, 1.25f);
    }

    auto inner = getLocalBounds().reduced(9, 0);
    const auto chevRect = inner.removeFromRight(14).toFloat();
    const auto fg = expanded_ ? ui::colours::accentText
                              : (shouldDrawButtonAsHighlighted ? ui::colours::textPrimary : ui::colours::textMuted);
    ui::drawChevronIcon(g, chevRect, expanded_, fg);

    g.setColour(fg);
    g.setFont(ui::makeFont(10.9f, true));
    g.drawText(label_, inner, juce::Justification::centredLeft, false);
}

// ==============================================================================
// MacroKnob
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
      formatter_(std::move(formatter)),
      contextMenu_(slider_, labelText, defaultVal, formatter_, std::move(presetValueGetter))
{
    slider_.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider_.setRange(minVal, maxVal, step);
    slider_.setValue(defaultVal, juce::dontSendNotification);
    slider_.setDoubleClickReturnValue(true, defaultVal);
    slider_.setVelocityBasedMode(false);
    slider_.setMouseDragSensitivity(145);
    slider_.setTooltip(tooltipText + " (Double-click or right-click to reset; Shift for fine adjust.)");
    slider_.setWantsKeyboardFocus(true);
    slider_.onValueChange = [this]
    {
        const double v = slider_.getValue();
        valueLabel_.setText(formatter_ ? formatter_(v) : juce::String(v, 1), juce::dontSendNotification);
        if (onValueChanged)
            onValueChanged(v);
    };
    addAndMakeVisible(slider_);

    valueLabel_.setFont(ui::makeFont(11.1f, true));
    valueLabel_.setColour(juce::Label::textColourId, ui::colours::textPrimary);
    valueLabel_.setJustificationType(juce::Justification::centred);
    valueLabel_.setInterceptsMouseClicks(false, false);
    valueLabel_.setText(formatter_ ? formatter_(defaultVal) : juce::String(defaultVal, 1),
                        juce::dontSendNotification);
    addAndMakeVisible(valueLabel_);
}

void MacroKnob::setValueSilently(double value)
{
    slider_.setValue(value, juce::dontSendNotification);
    valueLabel_.setText(formatter_ ? formatter_(slider_.getValue()) : juce::String(slider_.getValue(), 1),
                        juce::dontSendNotification);
}

void MacroKnob::setKnobEnabled(bool enabled)
{
    slider_.setEnabled(enabled);
    valueLabel_.setColour(juce::Label::textColourId,
                          enabled ? ui::colours::textPrimary : ui::colours::textDim);
    repaint();
}

void MacroKnob::setPresetReferenceValue(std::optional<double> presetValue)
{
    setSliderPresetNorm(slider_, presetValue);
}

void MacroKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop(18); // uppercase tracked title
    valueLabel_.setBounds(r.removeFromBottom(19));
    slider_.setBounds(r.reduced(2, 0));
}

void MacroKnob::paint(juce::Graphics& g)
{
    auto top = getLocalBounds().removeFromTop(18);
    g.setColour(slider_.isEnabled() ? ui::colours::textLabel : ui::colours::textDim);
    g.setFont(ui::makeTrackedLabelFont(9.9f));
    g.drawText(labelText_, top, juce::Justification::centred, false);

    // Subtle pill backdrop behind numeric readout for crisp legibility
    const auto pill = valueLabel_.getBounds().toFloat().withSizeKeepingCentre(
        juce::jmin(64.0f, static_cast<float>(getWidth() - 10)), 17.0f);
    g.setColour(ui::colours::bg.withAlpha(0.55f));
    g.fillRoundedRectangle(pill, 4.0f);
}

// ==============================================================================
// RiseItAudioProcessorEditor
// ==============================================================================
RiseItAudioProcessorEditor::RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef)
    : AudioProcessorEditor(&processorRef),
      processor_(processorRef),
      settingsBtn_("Settings", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
                   { ui::drawGearIcon(g, r, c); }),
      revealBtn_("Reveal", [](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
                 { ui::drawFolderIcon(g, r, c); })
{
    setLookAndFeel(&lookAndFeel_);
    setWantsKeyboardFocus(true);

    // Header: Preset dropdown + BPM numeric pill + Sync toggle + Settings gear
    presetBox_.setTooltip("Load a factory or user preset, or save/load preset JSON files (Ctrl+S to save).");
    presetBox_.setWantsKeyboardFocus(true);
    presetBox_.onChange = [this] { handlePresetSelection(); };
    addAndMakeVisible(presetBox_);
    rebuildPresetMenu();

    bpmSlider_.setSliderStyle(juce::Slider::LinearBar);
    bpmSlider_.setRange(kMinBpm, kMaxBpm, 0.1);
    bpmSlider_.setValue(kDefaultBpm, juce::dontSendNotification);
    bpmSlider_.setDoubleClickReturnValue(true, kDefaultBpm);
    bpmSlider_.setNumDecimalPlacesToDisplay(1);
    bpmSlider_.setTextValueSuffix(" BPM");
    bpmSlider_.setWantsKeyboardFocus(true);
    bpmSlider_.setColour(juce::Slider::trackColourId, ui::colours::surfaceAlt);
    bpmSlider_.setColour(juce::Slider::textBoxTextColourId, ui::colours::textPrimary);
    bpmSlider_.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    bpmSlider_.setTooltip("Manual tempo used when Sync is off or host tempo is unavailable. Drag or double-click to edit.");
    bpmSlider_.onValueChange = [this] { processor_.setManualBpm(bpmSlider_.getValue()); };
    addAndMakeVisible(bpmSlider_);
    attachContextMenu(bpmSlider_, "BPM", kDefaultBpm,
                      [](double v) { return juce::String(v, 1) + " BPM"; });

    bpmSyncBtn_.setTooltip("Sync riser duration automatically to FL Studio 26 host BPM.");
    bpmSyncBtn_.onClick = [this] { processor_.setSyncToHostBpm(!snapshot_.syncToHostBpm); };
    addAndMakeVisible(bpmSyncBtn_);

    settingsBtn_.setTooltip("Global settings: Export folder, sample rate, and UI scale (100%-200%).");
    settingsBtn_.onClick = [this]
    {
        const auto snap = processor_.getUiSnapshot();
        settingsOverlay_.syncFromSettings(snap.settings,
                                          snap.resolvedExportDir,
                                          RiseItAudioProcessor::getDefaultSettingsPath());
        settingsOverlay_.setVisible(true);
        settingsOverlay_.toFront(true);
        settingsOverlay_.grabKeyboardFocus();
    };
    addAndMakeVisible(settingsBtn_);

    // Waveform & overlay file buttons
    waveformView_.onBrowseRequested = [this] { openBrowseDialog(); };
    waveformView_.onClearRequested = [this] { processor_.clearSource(); };
    waveformView_.onPreviewSourceRequested = [this]
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
        {
            processor_.togglePreview(/*forceRawSource=*/true);
            updateActionBar();
        }
    };
    waveformView_.onRegionChanged = [this](double startSec, double endSec)
    {
        processor_.setRegion(startSec, endSec);
    };
    addAndMakeVisible(waveformView_);

    browseBtn_.setTooltip("Browse for a WAV, AIFF, FLAC, or MP3 sample (Ctrl+O). Max 60 s / 50 MB.");
    browseBtn_.onClick = [this] { openBrowseDialog(); };
    addAndMakeVisible(browseBtn_);

    clearBtn_.setTooltip("Remove the currently loaded sample.");
    clearBtn_.onClick = [this] { processor_.clearSource(); };
    addAndMakeVisible(clearBtn_);

    // Structure bar: 1) Bars (1, 2, 4, 8, 16)
    for (std::size_t i = 0; i < kAllowedBars.size(); ++i)
    {
        const int bVal = kAllowedBars[i];
        auto& btn = barButtons_[i];
        btn.setButtonText(juce::String(bVal));
        btn.setTooltip("Set build length to " + juce::String(bVal)
                       + (bVal == 1 ? " bar." : " bars."));
        btn.onClick = [this, bVal]
        {
            processor_.mutateParams(
                [bVal](dsp::RenderParams& p) { p.bars = bVal; },
                "Bar length changed. Re-render required.",
                /*markPresetModified=*/false);
        };
        addAndMakeVisible(btn);
    }

    // Structure bar: 2) Mode (Stretch / Tape)
    modeStretchBtn_.setTooltip("Spectral pitch shift preserving time structure (Signalsmith Stretch).");
    modeStretchBtn_.onClick = [this]
    {
        processor_.mutateParams(
            [](dsp::RenderParams& p) { p.mode = dsp::RiserMode::Stretch; },
            "Mode changed to Stretch. Re-render required.");
    };
    addAndMakeVisible(modeStretchBtn_);

    modeTapeBtn_.setTooltip("Coupled tape speed + pitch sweep with equal-power loop crossfade.");
    modeTapeBtn_.onClick = [this]
    {
        processor_.mutateParams(
            [](dsp::RenderParams& p) { p.mode = dsp::RiserMode::Tape; },
            "Mode changed to Tape. Re-render required.");
    };
    addAndMakeVisible(modeTapeBtn_);

    // Structure bar: 3) End (Cut / Ring + Tail)
    endCutBtn_.setTooltip("Hard cut dry + Space cleanly on the bar line with micro-fade.");
    endCutBtn_.onClick = [this]
    {
        processor_.mutateParams(
            [](dsp::RenderParams& p) { p.endBehavior = EndBehavior::Cut; },
            "End behavior changed to Cut. Re-render required.");
    };
    addAndMakeVisible(endCutBtn_);

    endRingBtn_.setTooltip("Gate dry audio at the bar line and let Space reverb/delay ring out naturally.");
    endRingBtn_.onClick = [this]
    {
        processor_.mutateParams(
            [](dsp::RenderParams& p) { p.endBehavior = EndBehavior::Ring; },
            "End behavior changed to Ring. Re-render required.");
    };
    addAndMakeVisible(endRingBtn_);

    configureMiniSlider(tailSlider_, 0.5, 4.0, 0.1, 1.5, " s",
                        "Tail duration after the bar line when End is set to Ring.", 40);
    tailSlider_.onValueChange = [this]
    {
        const double v = tailSlider_.getValue();
        processor_.mutateParams(
            [v](dsp::RenderParams& p) { p.tailSec = v; },
            "Tail length changed. Re-render required.");
    };
    addAndMakeVisible(tailSlider_);
    attachContextMenu(tailSlider_, "Ring Tail", 1.5,
                      [](double v) { return juce::String(v, 1) + " s"; },
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->tailSec;
                          return std::nullopt;
                      });

    // Structure bar: 4) Noise (Off / On)
    noiseToggleBtn_.setTooltip("Toggle deterministic filtered noise wash (type & level in Advanced).");
    noiseToggleBtn_.onClick = [this]
    {
        processor_.mutateParams(
            [](dsp::RenderParams& p) { p.noiseEnabled = !p.noiseEnabled; },
            "Noise layer toggled. Re-render required.");
    };
    addAndMakeVisible(noiseToggleBtn_);

    // Primary Macro #1: Intensity horizontal bar
    intensitySlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    intensitySlider_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    intensitySlider_.setRange(0.0, 100.0, 1.0);
    intensitySlider_.setValue(80.0, juce::dontSendNotification);
    intensitySlider_.setDoubleClickReturnValue(true, 80.0);
    intensitySlider_.setWantsKeyboardFocus(true);
    intensitySlider_.setTooltip("Scales the overall sweep depth of all riser lanes simultaneously. (Double-click or right-click to reset.)");
    intensitySlider_.onValueChange = [this]
    {
        const double pct = intensitySlider_.getValue();
        intensityValLabel_.setText(juce::String(static_cast<int>(std::llround(pct))) + "%",
                                   juce::dontSendNotification);
        processor_.mutateParams([pct](dsp::RenderParams& p) { p.intensity = pct * 0.01; });
    };
    addAndMakeVisible(intensitySlider_);
    attachContextMenu(intensitySlider_, "Intensity", 80.0,
                      [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->intensity * 100.0;
                          return std::nullopt;
                      });

    intensityValLabel_.setFont(ui::makeFont(12.4f, true));
    intensityValLabel_.setColour(juce::Label::textColourId, ui::colours::accentText);
    intensityValLabel_.setJustificationType(juce::Justification::centredRight);
    intensityValLabel_.setText("80%", juce::dontSendNotification);
    addAndMakeVisible(intensityValLabel_);

    // Primary Macros #2..#7: Pitch, Stutter, Filter, Space, Width, Level
    pitchKnob_ = std::make_unique<MacroKnob>(
        "PITCH", -24.0, 24.0, 0.5, 12.0,
        [](double v)
        {
            const juce::String sign = (v > 0.05) ? "+" : "";
            return sign + juce::String(v, std::abs(v - std::round(v)) < 0.05 ? 0 : 1) + " st";
        },
        "Target pitch offset at the drop (-24 to +24 semitones).",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->pitchEndSemitones;
            return std::nullopt;
        });
    pitchKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.pitchEndSemitones = v; });
    };
    addAndMakeVisible(*pitchKnob_);

    stutterKnob_ = std::make_unique<MacroKnob>(
        "STUTTER", 0.0, 100.0, 1.0, 0.0,
        [](double v)
        {
            if (v <= 1.0) return juce::String("Off");
            return juce::String(static_cast<int>(std::llround(v))) + "%";
        },
        "Quantized stepped grid acceleration (1/4 up to max rate in Advanced).",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->stutterAmount * 100.0;
            return std::nullopt;
        });
    stutterKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.stutterAmount = v * 0.01; });
    };
    addAndMakeVisible(*stutterKnob_);

    filterKnob_ = std::make_unique<MacroKnob>(
        "FILTER", 0.0, 100.0, 1.0, 56.0,
        [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
        "Series HP + LP ZDF filter sweep depth (frequencies & resonance in Advanced).",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->filterAmount * 100.0;
            return std::nullopt;
        });
    filterKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.filterAmount = v * 0.01; });
    };
    addAndMakeVisible(*filterKnob_);

    spaceKnob_ = std::make_unique<MacroKnob>(
        "SPACE", 0.0, 100.0, 1.0, 62.0,
        [](double v)
        {
            if (v <= 0.5) return juce::String("Off");
            return juce::String(static_cast<int>(std::llround(v))) + "%";
        },
        "Increasing Hadamard FDN Reverb + tempo-synced ping-pong Delay send.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->spaceAmount * 100.0;
            return std::nullopt;
        });
    spaceKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.spaceAmount = v * 0.01; });
    };
    addAndMakeVisible(*spaceKnob_);

    widthKnob_ = std::make_unique<MacroKnob>(
        "WIDTH", 0.0, 100.0, 1.0, 68.0,
        [](double v)
        {
            if (v <= 0.5) return juce::String("Neutral");
            return juce::String(static_cast<int>(std::llround(v))) + "%";
        },
        "Mid/Side stereo width bloom with 120 Hz low-end mono safety.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->widthAmount * 100.0;
            return std::nullopt;
        });
    widthKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.widthAmount = v * 0.01; });
    };
    addAndMakeVisible(*widthKnob_);

    levelKnob_ = std::make_unique<MacroKnob>(
        "LEVEL", 0.0, 200.0, 1.0, 96.0,
        [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
        "Pre-limiter gain into the downward-only -1.0 dBTP safety ceiling.",
        [this]() -> std::optional<double>
        {
            if (auto pp = getActiveFactoryPresetParams()) return pp->level * 100.0;
            return std::nullopt;
        });
    levelKnob_->onValueChanged = [this](double v)
    {
        processor_.mutateParams([v](dsp::RenderParams& p) { p.level = v * 0.01; });
    };
    addAndMakeVisible(*levelKnob_);

    // Info strip: Advanced toggle + Batch count (1x / 3x / 5x)
    advancedToggleBtn_.setTooltip("Show or hide curve, filter, stutter, noise, space, and mono-safety controls (shortcut: A).");
    advancedToggleBtn_.onClick = [this] { toggleAdvancedDrawer(); };
    addAndMakeVisible(advancedToggleBtn_);

    for (std::size_t i = 0; i < kAllowedBatchCounts.size(); ++i)
    {
        const int cVal = kAllowedBatchCounts[i];
        auto& btn = batchButtons_[i];
        btn.setButtonText(juce::String(cVal) + "x");
        btn.setTooltip(cVal == 1 ? "Render a single 24-bit WAV file."
                                 : "Render " + juce::String(cVal) + " deterministic variations in one batch.");
        btn.onClick = [this, cVal]
        {
            processor_.mutateParams(
                [cVal](dsp::RenderParams& p) { p.batchCount = cVal; },
                "Batch count changed. Re-render required.",
                /*markPresetModified=*/false);
        };
        addAndMakeVisible(btn);
    }

    // ---- Advanced Drawer Row 1: Curve, Bend, Pitch Start, Resonance, Seed + Rand ----
    curveBox_.addItem("Exponential", 1);
    curveBox_.addItem("Linear", 2);
    curveBox_.addItem("S-Curve", 3);
    curveBox_.setSelectedId(1, juce::dontSendNotification);
    curveBox_.setWantsKeyboardFocus(true);
    curveBox_.setTooltip("Automation shape for Pitch, Filter, Space, Width, Noise, and Amp sweeps.");
    curveBox_.onChange = [this]
    {
        const int id = curveBox_.getSelectedId();
        const auto ct = (id == 2) ? dsp::CurveType::Linear
                      : (id == 3) ? dsp::CurveType::SCurve
                                  : dsp::CurveType::Exponential;
        processor_.mutateParams([ct](dsp::RenderParams& p) { p.curve = ct; });
    };
    addChildComponent(curveBox_);

    configureMiniSlider(bendSlider_, -1.0, 1.0, 0.02, 0.0, "", "Automation curve bend (-1 earlier to +1 later).", 42);
    bendSlider_.onValueChange = [this]
    {
        const double v = bendSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.curveBend = v; });
    };
    addChildComponent(bendSlider_);
    attachContextMenu(bendSlider_, "Curve Bend", 0.0,
                      [](double v) { return juce::String(v, 2); },
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->curveBend;
                          return std::nullopt;
                      });

    configureMiniSlider(pitchStartSlider_, -24.0, 24.0, 0.5, 0.0, " st", "Starting pitch offset in semitones.", 46);
    pitchStartSlider_.onValueChange = [this]
    {
        const double v = pitchStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.pitchStartSemitones = v; });
    };
    addChildComponent(pitchStartSlider_);
    attachContextMenu(pitchStartSlider_, "Pitch Start", 0.0,
                      [](double v) { return juce::String(v, 1) + " st"; },
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->pitchStartSemitones;
                          return std::nullopt;
                      });

    configureMiniSlider(resonanceSlider_, 0.0, 88.0, 1.0, 18.0, "%", "Gain-compensated filter resonance (max 88%).", 40);
    resonanceSlider_.setNumDecimalPlacesToDisplay(0);
    resonanceSlider_.onValueChange = [this]
    {
        const double v = resonanceSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.resonance = v * 0.01; });
    };
    addChildComponent(resonanceSlider_);
    attachContextMenu(resonanceSlider_, "Resonance", 18.0,
                      [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; },
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->resonance * 100.0;
                          return std::nullopt;
                      });

    configureMiniSlider(seedSlider_, 1.0, 999.0, 1.0, 1.0, "", "Deterministic PRNG seed for noise and batch variations.", 38);
    seedSlider_.setNumDecimalPlacesToDisplay(0);
    seedSlider_.onValueChange = [this]
    {
        const auto s = static_cast<std::uint32_t>(std::llround(seedSlider_.getValue()));
        processor_.mutateParams(
            [s](dsp::RenderParams& p) { p.seed = s; },
            "Seed changed. Re-render required.",
            /*markPresetModified=*/false);
    };
    addChildComponent(seedSlider_);
    attachContextMenu(seedSlider_, "Batch / Noise Seed", 1.0,
                      [](double v) { return juce::String(static_cast<int>(std::llround(v))); });

    seedRandBtn_.setTooltip("Pick a new deterministic seed (1-999).");
    seedRandBtn_.onClick = [this]
    {
        const auto now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count());
        SplitMix64 rng(now ^ static_cast<std::uint64_t>(0x9e3779b97f4a7c15ULL));
        const auto nextSeed = static_cast<std::uint32_t>((rng.nextU64() % 999ULL) + 1ULL);
        processor_.mutateParams(
            [nextSeed](dsp::RenderParams& p) { p.seed = nextSeed; },
            "Seed randomized. Re-render required.",
            /*markPresetModified=*/false);
    };
    addChildComponent(seedRandBtn_);

    // ---- Advanced Drawer Row 2: HP Start/End, LP Start/End, Stutter Rate, Stutter Src ----
    const auto hzFmt = [](double v) { return juce::String(static_cast<int>(std::llround(v))) + " Hz"; };

    configureMiniSlider(hpStartSlider_, 20.0, 2000.0, 1.0, 85.0, " Hz", "High-pass start frequency.", 50);
    hpStartSlider_.setSkewFactorFromMidPoint(200.0);
    hpStartSlider_.onValueChange = [this]
    {
        const double v = hpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpStartHz = v; });
    };
    addChildComponent(hpStartSlider_);
    attachContextMenu(hpStartSlider_, "HP Start", 85.0, hzFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->hpStartHz;
                          return std::nullopt;
                      });

    configureMiniSlider(hpEndSlider_, 20.0, 2000.0, 1.0, 760.0, " Hz", "High-pass end frequency.", 50);
    hpEndSlider_.setSkewFactorFromMidPoint(300.0);
    hpEndSlider_.onValueChange = [this]
    {
        const double v = hpEndSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.hpEndHz = v; });
    };
    addChildComponent(hpEndSlider_);
    attachContextMenu(hpEndSlider_, "HP End", 760.0, hzFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->hpEndHz;
                          return std::nullopt;
                      });

    configureMiniSlider(lpStartSlider_, 200.0, 20000.0, 10.0, 1800.0, " Hz", "Low-pass start frequency.", 54);
    lpStartSlider_.setSkewFactorFromMidPoint(2000.0);
    lpStartSlider_.onValueChange = [this]
    {
        const double v = lpStartSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.lpStartHz = v; });
    };
    addChildComponent(lpStartSlider_);
    attachContextMenu(lpStartSlider_, "LP Start", 1800.0, hzFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->lpStartHz;
                          return std::nullopt;
                      });

    configureMiniSlider(lpEndSlider_, 200.0, 20000.0, 10.0, 19000.0, " Hz", "Low-pass end frequency.", 54);
    lpEndSlider_.setSkewFactorFromMidPoint(4000.0);
    lpEndSlider_.onValueChange = [this]
    {
        const double v = lpEndSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.lpEndHz = v; });
    };
    addChildComponent(lpEndSlider_);
    attachContextMenu(lpEndSlider_, "LP End", 19000.0, hzFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->lpEndHz;
                          return std::nullopt;
                      });

    stutterRateBox_.addItem("1/4", 1);
    stutterRateBox_.addItem("1/8", 2);
    stutterRateBox_.addItem("1/16", 3);
    stutterRateBox_.addItem("1/32", 4);
    stutterRateBox_.addItem("1/64", 5);
    stutterRateBox_.setSelectedId(5, juce::dontSendNotification);
    stutterRateBox_.setWantsKeyboardFocus(true);
    stutterRateBox_.setTooltip("Maximum quantized stutter division reached before the drop.");
    stutterRateBox_.onChange = [this]
    {
        const auto rate = comboIdToStutterRate(stutterRateBox_.getSelectedId());
        processor_.mutateParams([rate](dsp::RenderParams& p) { p.stutterMaxRate = rate; });
    };
    addChildComponent(stutterRateBox_);

    stutterSrcBtn_.setTooltip("Toggle Stutter slice source: Moving playhead (with transient guard) vs Frozen slice.");
    stutterSrcBtn_.onClick = [this]
    {
        processor_.mutateParams([](dsp::RenderParams& p)
        {
            p.stutterSource = (p.stutterSource == dsp::StutterSource::Frozen)
                                  ? dsp::StutterSource::Moving
                                  : dsp::StutterSource::Frozen;
        });
    };
    addChildComponent(stutterSrcBtn_);

    // ---- Advanced Drawer Row 3: Noise Type/Amt, Space Bal, Decay, Delay Div/FB, Mono <120Hz ----
    const auto pctFmt = [](double v) { return juce::String(static_cast<int>(std::llround(v))) + "%"; };

    noiseTypeBtn_.setTooltip("Switch noise generator between White and Paul-Kellet Pink noise.");
    noiseTypeBtn_.onClick = [this]
    {
        processor_.mutateParams([](dsp::RenderParams& p)
        {
            p.noiseType = (p.noiseType == dsp::NoiseType::Pink)
                              ? dsp::NoiseType::White
                              : dsp::NoiseType::Pink;
        });
    };
    addChildComponent(noiseTypeBtn_);

    configureMiniSlider(noiseAmtSlider_, 0.0, 100.0, 1.0, 20.0, "%", "Dedicated filtered noise layer level.", 38);
    noiseAmtSlider_.setNumDecimalPlacesToDisplay(0);
    noiseAmtSlider_.onValueChange = [this]
    {
        const double v = noiseAmtSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.noiseAmount = v * 0.01; });
    };
    addChildComponent(noiseAmtSlider_);
    attachContextMenu(noiseAmtSlider_, "Noise Amount", 20.0, pctFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->noiseAmount * 100.0;
                          return std::nullopt;
                      });

    configureMiniSlider(spaceBalSlider_, 0.0, 100.0, 1.0, 45.0, "%", "Space mix balance: 0% Reverb only, 100% Delay only.", 38);
    spaceBalSlider_.setNumDecimalPlacesToDisplay(0);
    spaceBalSlider_.onValueChange = [this]
    {
        const double v = spaceBalSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.spaceMixBalance = v * 0.01; });
    };
    addChildComponent(spaceBalSlider_);
    attachContextMenu(spaceBalSlider_, "Reverb / Delay Balance", 45.0, pctFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->spaceMixBalance * 100.0;
                          return std::nullopt;
                      });

    configureMiniSlider(reverbDecaySlider_, 10.0, 100.0, 1.0, 65.0, "%", "FDN Reverb decay (RT60 ~1.2 s to 5.2 s).", 38);
    reverbDecaySlider_.setNumDecimalPlacesToDisplay(0);
    reverbDecaySlider_.onValueChange = [this]
    {
        const double v = reverbDecaySlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.reverbDecay = v * 0.01; });
    };
    addChildComponent(reverbDecaySlider_);
    attachContextMenu(reverbDecaySlider_, "Reverb Decay", 65.0, pctFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->reverbDecay * 100.0;
                          return std::nullopt;
                      });

    delayDivBox_.addItem("1/8d", 1);
    delayDivBox_.addItem("1/4", 2);
    delayDivBox_.addItem("1/8", 3);
    delayDivBox_.setSelectedId(1, juce::dontSendNotification);
    delayDivBox_.setWantsKeyboardFocus(true);
    delayDivBox_.setTooltip("Tempo-synced delay note division.");
    delayDivBox_.onChange = [this]
    {
        const auto d = comboIdToDelayDiv(delayDivBox_.getSelectedId());
        processor_.mutateParams([d](dsp::RenderParams& p) { p.delayDivision = d; });
    };
    addChildComponent(delayDivBox_);

    configureMiniSlider(delayFbSlider_, 0.0, 78.0, 1.0, 42.0, "%", "Delay feedback (capped at 78% for stability).", 38);
    delayFbSlider_.setNumDecimalPlacesToDisplay(0);
    delayFbSlider_.onValueChange = [this]
    {
        const double v = delayFbSlider_.getValue();
        processor_.mutateParams([v](dsp::RenderParams& p) { p.delayFeedback = v * 0.01; });
    };
    addChildComponent(delayFbSlider_);
    attachContextMenu(delayFbSlider_, "Delay Feedback", 42.0, pctFmt,
                      [this]() -> std::optional<double>
                      {
                          if (auto pp = getActiveFactoryPresetParams()) return pp->delayFeedback * 100.0;
                          return std::nullopt;
                      });

    monoSafetyBtn_.setTooltip("24 dB/oct Side HPF at 120 Hz + adaptive mono-compatibility guard.");
    monoSafetyBtn_.onClick = [this]
    {
        processor_.mutateParams([](dsp::RenderParams& p) { p.lowEndMonoSafety = !p.lowEndMonoSafety; });
    };
    addChildComponent(monoSafetyBtn_);

    // Batch variation selector strip (hidden unless Ready && variations > 1)
    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        const int idx = static_cast<int>(i);
        auto& btn = varSelectBtns_[i];
        btn.setButtonText("#" + juce::String(idx + 1));
        btn.setTooltip("Select batch variation #" + juce::String(idx + 1)
                       + " for preview or single drag (shortcut: key " + juce::String(idx + 1) + ").");
        btn.onClick = [this, idx] { processor_.setSelectedVariation(idx); };
        addChildComponent(btn);
    }

    varSingleDragBtn_.setTooltip("Drag only the selected batch variation WAV to the Playlist (right-click to reveal/copy path).");
    varSingleDragBtn_.onDragStarted = [this]
    {
        isDraggingOut_ = true;
        repaint(statusRect_);
    };
    varSingleDragBtn_.onDragFinished = [this](bool)
    {
        isDraggingOut_ = false;
        repaint(statusRect_);
    };
    varSingleDragBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addChildComponent(varSingleDragBtn_);

    // Workflow Action Bar
    previewBtn_.setTooltip("Audition raw trimmed region (Loaded/Stale) or rendered riser (Ready). Space to toggle; Shift for raw source.");
    previewBtn_.onClick = [this]
    {
        const bool shiftHeld = juce::ModifierKeys::getCurrentModifiers().isShiftDown();
        processor_.togglePreview(previewSourceOverride_ || shiftHeld);
        updateActionBar();
    };
    addAndMakeVisible(previewBtn_);

    previewSrcToggleBtn_.setTooltip("Switch Preview between rendered riser and raw source region while Ready.");
    previewSrcToggleBtn_.onClick = [this]
    {
        previewSourceOverride_ = !previewSourceOverride_;
        processor_.stopPreview();
        updateActionBar();
    };
    addAndMakeVisible(previewSrcToggleBtn_);

    renderBtn_.setTooltip("Render offline to a persistent 24-bit WAV (shortcut: Enter; never overwrites vNN files).");
    renderBtn_.onClick = [this]
    {
        if (snapshot_.state == WorkflowState::Rendering)
            processor_.cancelRender();
        else
            processor_.startRender();
    };
    addAndMakeVisible(renderBtn_);

    dragOutBtn_.setTooltip("Drag rendered 24-bit WAV file(s) straight onto the FL Studio 26 Playlist. Right-click to reveal or copy path.");
    dragOutBtn_.onDragStarted = [this]
    {
        isDraggingOut_ = true;
        repaint(statusRect_);
    };
    dragOutBtn_.onDragFinished = [this](bool)
    {
        isDraggingOut_ = false;
        repaint(statusRect_);
    };
    dragOutBtn_.onRevealRequested = [this] { revealExportsInExplorer(); };
    addAndMakeVisible(dragOutBtn_);

    revealBtn_.setTooltip("Reveal exported WAV file (or Export folder) in Windows Explorer.");
    revealBtn_.onClick = [this] { revealExportsInExplorer(); };
    addAndMakeVisible(revealBtn_);

    // Inline error recovery button inside status bar (visible ONLY in WorkflowState::Error)
    errorActionBtn_.setTooltip("Recover from the error by retrying render or picking another sample.");
    errorActionBtn_.onClick = [this]
    {
        if (snapshot_.hasSource)
            processor_.startRender();
        else
            openBrowseDialog();
    };
    addChildComponent(errorActionBtn_);

    // Non-modal Settings overlay
    settingsOverlay_.onApply = [this](const GlobalSettings& updated)
    {
        std::string err;
        processor_.updateGlobalSettings(updated, err);
        const auto snap = processor_.getUiSnapshot();
        applyUserScalePercent(snap.settings.uiScalePercent);
        settingsOverlay_.syncFromSettings(snap.settings,
                                          snap.resolvedExportDir,
                                          RiseItAudioProcessor::getDefaultSettingsPath());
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
        settingsOverlay_.setVisible(false);
        grabKeyboardFocus();
    };
    addChildComponent(settingsOverlay_);

    // TooltipWindow MUST be created after all child controls.
    tooltipWindow_ = std::make_unique<juce::TooltipWindow>(this, 380);

    // Sync snapshot before sizing.
    syncUiFromProcessor(/*force=*/true);

    // Call setSize() ONLY AFTER all child components are allocated (Phase 0 guard 9549d47).
    setResizeLimits(kMinWidth, kMinCollapsedHeight, 1440, 980);
    setResizable(true, true);
    setSize(kDefaultWidth, kCollapsedHeight);

    // Apply saved manual DPI multiplier if user previously selected 125/150/200%.
    if (snapshot_.settings.uiScalePercent != 100)
        applyUserScalePercent(snapshot_.settings.uiScalePercent);

    startTimerHz(20);
}

RiseItAudioProcessorEditor::~RiseItAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RiseItAudioProcessorEditor::setScaleFactor(float newScale)
{
    if (applyingScale_)
    {
        AudioProcessorEditor::setScaleFactor(newScale);
        return;
    }

    hostScale_ = std::clamp(newScale, 0.5f, 4.0f);
    applyingScale_ = true;
    AudioProcessorEditor::setScaleFactor(std::clamp(hostScale_ * userScale_, 0.5f, 4.0f));
    applyingScale_ = false;
}

void RiseItAudioProcessorEditor::applyUserScalePercent(int scalePercent)
{
    const int safePct = (scalePercent == 125 || scalePercent == 150 || scalePercent == 200)
                            ? scalePercent
                            : 100;
    const float nextUserScale = static_cast<float>(safePct) * 0.01f;
    if (std::abs(nextUserScale - userScale_) < 1e-4f)
        return;

    userScale_ = nextUserScale;
    applyingScale_ = true;
    AudioProcessorEditor::setScaleFactor(std::clamp(hostScale_ * userScale_, 0.5f, 4.0f));
    applyingScale_ = false;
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
        if (settingsOverlay_.isVisible())
        {
            settingsOverlay_.setVisible(false);
            return true;
        }
        if (snapshot_.state == WorkflowState::Rendering)
        {
            processor_.cancelRender();
            return true;
        }
        if (processor_.isPreviewPlaying())
        {
            processor_.stopPreview();
            updateActionBar();
            return true;
        }
        return false;
    }

    if (settingsOverlay_.isVisible() || isTextInputFocused())
        return false;

    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();

    if (mods.isCommandDown() && (code == 'O' || code == 'o'))
    {
        openBrowseDialog();
        return true;
    }
    if (mods.isCommandDown() && (code == 'S' || code == 's'))
    {
        openSavePresetDialog();
        return true;
    }

    if (key == juce::KeyPress::spaceKey || (code == juce::KeyPress::spaceKey && mods.isShiftDown()))
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
        {
            processor_.togglePreview(previewSourceOverride_ || mods.isShiftDown());
            updateActionBar();
            return true;
        }
        return false;
    }

    if (code == juce::KeyPress::returnKey && !mods.isAltDown())
    {
        if (snapshot_.hasSource && snapshot_.state != WorkflowState::Rendering)
        {
            processor_.startRender();
            return true;
        }
        return false;
    }

    if (!mods.isAnyModifierKeyDown())
    {
        const auto ch = key.getTextCharacter();
        if (ch == 'a' || ch == 'A')
        {
            toggleAdvancedDrawer();
            return true;
        }
        if (ch >= '1' && ch <= '5'
            && snapshot_.state == WorkflowState::Ready
            && snapshot_.variations.size() > 1U)
        {
            const int idx = static_cast<int>(ch - '1');
            if (idx < static_cast<int>(snapshot_.variations.size()))
            {
                processor_.setSelectedVariation(idx);
                return true;
            }
        }
    }

    return false;
}

void RiseItAudioProcessorEditor::toggleAdvancedDrawer()
{
    advancedOpen_ = !advancedOpen_;
    advancedToggleBtn_.setExpanded(advancedOpen_);

    const int minH = advancedOpen_ ? kMinExpandedHeight : kMinCollapsedHeight;
    setResizeLimits(kMinWidth, minH, 1440, 1040);

    const int delta = kExpandedHeight - kCollapsedHeight;
    const int targetH = advancedOpen_
                            ? std::max(kExpandedHeight, getHeight() + delta)
                            : std::max(kCollapsedHeight, getHeight() - delta);
    setSize(getWidth(), targetH);
    resized();
    repaint();
}

std::optional<dsp::RenderParams> RiseItAudioProcessorEditor::getActiveFactoryPresetParams() const
{
    const int idx = dsp::findFactoryPresetIndex(snapshot_.params.presetName);
    if (idx < 0)
        return std::nullopt;
    const auto& factories = dsp::getFactoryPresets();
    if (static_cast<std::size_t>(idx) >= factories.size())
        return std::nullopt;
    return factories[static_cast<std::size_t>(idx)].params;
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

void RiseItAudioProcessorEditor::updatePresetReferenceTicks()
{
    const auto pp = getActiveFactoryPresetParams();
    if (!pp.has_value())
    {
        setSliderPresetNorm(intensitySlider_, std::nullopt);
        if (pitchKnob_ != nullptr)   pitchKnob_->setPresetReferenceValue(std::nullopt);
        if (stutterKnob_ != nullptr) stutterKnob_->setPresetReferenceValue(std::nullopt);
        if (filterKnob_ != nullptr)  filterKnob_->setPresetReferenceValue(std::nullopt);
        if (spaceKnob_ != nullptr)   spaceKnob_->setPresetReferenceValue(std::nullopt);
        if (widthKnob_ != nullptr)   widthKnob_->setPresetReferenceValue(std::nullopt);
        if (levelKnob_ != nullptr)   levelKnob_->setPresetReferenceValue(std::nullopt);
        return;
    }

    setSliderPresetNorm(intensitySlider_, pp->intensity * 100.0);
    if (pitchKnob_ != nullptr)   pitchKnob_->setPresetReferenceValue(pp->pitchEndSemitones);
    if (stutterKnob_ != nullptr) stutterKnob_->setPresetReferenceValue(pp->stutterAmount * 100.0);
    if (filterKnob_ != nullptr)  filterKnob_->setPresetReferenceValue(pp->filterAmount * 100.0);
    if (spaceKnob_ != nullptr)   spaceKnob_->setPresetReferenceValue(pp->spaceAmount * 100.0);
    if (widthKnob_ != nullptr)   widthKnob_->setPresetReferenceValue(pp->widthAmount * 100.0);
    if (levelKnob_ != nullptr)   levelKnob_->setPresetReferenceValue(pp->level * 100.0);
}

void RiseItAudioProcessorEditor::rebuildPresetMenu()
{
    updatingPresetBox_ = true;
    presetBox_.clear(juce::dontSendNotification);

    presetBox_.addSectionHeading("Factory Presets");
    const auto& factories = dsp::getFactoryPresets();
    for (std::size_t i = 0; i < factories.size(); ++i)
    {
        const juce::String label = juce::String::fromUTF8(factories[i].name.c_str())
                                   + "  [" + juce::String::fromUTF8(factories[i].category.c_str()) + "]";
        presetBox_.addItem(label, kPresetFactoryBaseId + static_cast<int>(i));
    }

    userPresetFiles_ = RiseItAudioProcessor::listUserPresetFiles();
    if (!userPresetFiles_.empty())
    {
        presetBox_.addSeparator();
        presetBox_.addSectionHeading("User Presets");
        for (std::size_t i = 0; i < userPresetFiles_.size(); ++i)
        {
            presetBox_.addItem(userPresetFiles_[i].getFileNameWithoutExtension(),
                               kPresetUserBaseId + static_cast<int>(i));
        }
    }

    presetBox_.addSeparator();
    presetBox_.addItem("Save User Preset...", kPresetSaveActionId);
    presetBox_.addItem("Load Preset File...", kPresetLoadActionId);
    updatingPresetBox_ = false;
}

void RiseItAudioProcessorEditor::handlePresetSelection()
{
    if (updatingPresetBox_)
        return;

    const int id = presetBox_.getSelectedId();
    if (id == kPresetSaveActionId)
    {
        openSavePresetDialog();
        syncUiFromProcessor(/*force=*/true);
        return;
    }
    if (id == kPresetLoadActionId)
    {
        openLoadPresetDialog();
        syncUiFromProcessor(/*force=*/true);
        return;
    }

    const auto& factories = dsp::getFactoryPresets();
    if (id >= kPresetFactoryBaseId && id < kPresetFactoryBaseId + static_cast<int>(factories.size()))
    {
        processor_.applyFactoryPreset(id - kPresetFactoryBaseId);
        return;
    }

    if (id >= kPresetUserBaseId && id < kPresetUserBaseId + static_cast<int>(userPresetFiles_.size()))
    {
        std::string err;
        processor_.loadUserPreset(userPresetFiles_[static_cast<std::size_t>(id - kPresetUserBaseId)], err);
    }
}

void RiseItAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::colours::bg);

    // 1. Header bar
    g.setColour(ui::colours::surface);
    g.fillRect(headerRect_);
    g.setColour(ui::colours::border);
    g.drawHorizontalLine(headerRect_.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));

    auto hLeft = headerRect_.reduced(16, 0);
    const auto brandBox = hLeft.removeFromLeft(24).withSizeKeepingCentre(24, 24).toFloat();
    ui::drawBrandMark(g, brandBox);
    hLeft.removeFromLeft(9);

    g.setColour(ui::colours::textPrimary);
    g.setFont(ui::makeFont(18.0f, true));
    g.drawText("RiseIt", hLeft.removeFromLeft(60), juce::Justification::centredLeft, false);

    const auto verPill = juce::Rectangle<int>(hLeft.getX(), headerRect_.getCentreY() - 9, 44, 18);
    g.setColour(ui::colours::surfaceAlt);
    g.fillRoundedRectangle(verPill.toFloat(), 4.0f);
    g.setColour(ui::colours::border);
    g.drawRoundedRectangle(verPill.toFloat(), 4.0f, 0.9f);
    g.setColour(ui::colours::textLabel);
    g.setFont(ui::makeFont(9.6f, true));
    g.drawText("v" + juce::String(std::string(kPluginVersion)), verPill, juce::Justification::centred, false);

    g.setColour(ui::colours::textLabel);
    g.setFont(ui::makeTrackedLabelFont(9.2f));
    g.drawText("PRESET", presetBox_.getX() - 56, headerRect_.getY(), 50, headerRect_.getHeight(),
               juce::Justification::centredRight, false);

    // Subtle host time signature + active export sample rate readout
    const int srInt = static_cast<int>(std::llround(processor_.getEffectiveExportSampleRate()));
    const juce::String hostMeta = juce::String(processor_.getHostTimeSigNumerator())
                                  + "/" + juce::String(processor_.getHostTimeSigDenominator())
                                  + "  |  " + juce::String(srInt / 1000.0, (srInt % 1000 == 0) ? 0 : 1) + " kHz";
    const int metaRight = bpmSlider_.getX() - 10;
    const int metaLeft = presetBox_.getRight() + 8;
    if (metaRight - metaLeft > 72)
    {
        g.setColour(ui::colours::textMuted);
        g.setFont(ui::makeFont(10.6f));
        g.drawText(hostMeta, metaLeft, headerRect_.getY(), metaRight - metaLeft, headerRect_.getHeight(),
                   juce::Justification::centredRight, true);
    }

    // 2. Structure section labels (4 compact switches: BARS, MODE, END, NOISE)
    g.setColour(ui::colours::textLabel);
    g.setFont(ui::makeTrackedLabelFont(9.3f));
    g.drawText("BARS", structureRect_.getX(), structureRect_.getY() - 15, 160, 12, juce::Justification::centredLeft, false);
    g.drawText("MODE", modeStretchBtn_.getX(), structureRect_.getY() - 15, 120, 12, juce::Justification::centredLeft, false);
    g.drawText("END", endCutBtn_.getX(), structureRect_.getY() - 15, 120, 12, juce::Justification::centredLeft, false);
    if (tailSlider_.isVisible())
        g.drawText("TAIL", tailSlider_.getX(), structureRect_.getY() - 15, 64, 12, juce::Justification::centredLeft, false);
    g.drawText("NOISE", noiseToggleBtn_.getX(), structureRect_.getY() - 15, 72, 12, juce::Justification::centredLeft, false);

    // 3. Macro surface card
    g.setColour(ui::colours::surface);
    g.fillRoundedRectangle(macroCardRect_.toFloat(), 8.0f);
    g.setColour(ui::colours::border);
    g.drawRoundedRectangle(macroCardRect_.toFloat(), 8.0f, 1.0f);

    g.setColour(ui::colours::textLabel);
    g.setFont(ui::makeTrackedLabelFont(10.0f));
    g.drawText("INTENSITY",
               macroCardRect_.getX() + 14, macroCardRect_.getY() + 11, 86, 22,
               juce::Justification::centredLeft, false);

    g.setColour(ui::colours::border.withAlpha(0.6f));
    g.drawHorizontalLine(macroCardRect_.getY() + 44,
                         static_cast<float>(macroCardRect_.getX() + 14),
                         static_cast<float>(macroCardRect_.getRight() - 14));

    // 4. Info strip (Advanced chevron + Batch label + Target readout)
    {
        g.setColour(ui::colours::textLabel);
        g.setFont(ui::makeTrackedLabelFont(9.2f));
        g.drawText("BATCH", batchButtons_[0].getX() - 50, infoStripRect_.getY(), 44, infoStripRect_.getHeight(),
                   juce::Justification::centredRight, false);

        auto infoArea = infoStripRect_.withLeft(batchButtons_.back().getRight() + 12);
        const double effBpm = processor_.getEffectiveBpm();
        const int beats = processor_.getHostTimeSigNumerator();
        const double buildSec = durationSeconds(snapshot_.params.bars, effBpm, beats);
        const double tailSec = (snapshot_.params.endBehavior == EndBehavior::Ring) ? snapshot_.params.tailSec : 0.0;

        juce::String summary;
        if (snapshot_.hasSource)
        {
            const double rs = snapshot_.params.regionStartSec;
            const double re = (snapshot_.params.regionEndSec < 0.0)
                                  ? snapshot_.sourceMeta.durationSec
                                  : snapshot_.params.regionEndSec;
            summary += "Region " + juce::String(rs, 2) + "-" + juce::String(re, 2)
                       + "s (" + juce::String(std::max(0.0, re - rs), 2) + "s)  |  ";
        }
        summary += "Out " + formatDurationClock(buildSec);
        if (tailSec > 0.0)
            summary += " +" + juce::String(tailSec, 1) + "s tail";
        summary += "  (" + juce::String(snapshot_.params.bars)
                   + (snapshot_.params.bars == 1 ? " bar @ " : " bars @ ")
                   + juce::String(effBpm, 1) + " BPM)";

        g.setColour(ui::colours::textMuted);
        g.setFont(ui::makeFont(10.6f));
        g.drawText(summary, infoArea, juce::Justification::centredRight, true);
    }

    // 5. Optional Advanced Drawer card, row dividers & mini labels (3 organized rows)
    if (advancedOpen_ && !advancedRect_.isEmpty())
    {
        g.setColour(ui::colours::surface);
        g.fillRoundedRectangle(advancedRect_.toFloat(), 8.0f);
        g.setColour(ui::colours::border);
        g.drawRoundedRectangle(advancedRect_.toFloat(), 8.0f, 1.0f);

        // Soft horizontal separators between the 3 rows
        const float lx = static_cast<float>(advancedRect_.getX() + 12);
        const float rx = static_cast<float>(advancedRect_.getRight() - 12);
        g.setColour(ui::colours::border.withAlpha(0.40f));
        g.drawHorizontalLine(hpStartSlider_.getY() - 17, lx, rx);
        g.drawHorizontalLine(noiseTypeBtn_.getY() - 17, lx, rx);

        // Subtle vertical group dividers
        auto drawVDiv = [&](int xPos, int topY, int botY)
        {
            g.setColour(ui::colours::border.withAlpha(0.55f));
            g.drawVerticalLine(xPos, static_cast<float>(topY), static_cast<float>(botY));
        };
        drawVDiv((resonanceSlider_.getRight() + seedSlider_.getX()) / 2,
                 seedSlider_.getY() - 11, seedSlider_.getBottom());
        drawVDiv((lpEndSlider_.getRight() + stutterRateBox_.getX()) / 2,
                 stutterRateBox_.getY() - 11, stutterRateBox_.getBottom());
        drawVDiv((noiseAmtSlider_.getRight() + spaceBalSlider_.getX()) / 2,
                 spaceBalSlider_.getY() - 11, spaceBalSlider_.getBottom());
        drawVDiv((delayFbSlider_.getRight() + monoSafetyBtn_.getX()) / 2,
                 monoSafetyBtn_.getY() - 11, monoSafetyBtn_.getBottom());

        auto drawLabel = [&](const juce::String& text, const juce::Component& comp)
        {
            g.setColour(ui::colours::textLabel);
            g.setFont(ui::makeTrackedLabelFont(8.9f));
            g.drawText(text, comp.getX(), comp.getY() - 12, std::max(60, comp.getWidth()), 11,
                       juce::Justification::centredLeft, false);
        };
        // Row 1
        drawLabel("CURVE", curveBox_);
        drawLabel("BEND", bendSlider_);
        drawLabel("PITCH START", pitchStartSlider_);
        drawLabel("RESONANCE", resonanceSlider_);
        drawLabel("SEED", seedSlider_);
        // Row 2
        drawLabel("HP START", hpStartSlider_);
        drawLabel("HP END", hpEndSlider_);
        drawLabel("LP START", lpStartSlider_);
        drawLabel("LP END", lpEndSlider_);
        drawLabel("STUT MAX", stutterRateBox_);
        drawLabel("STUT SRC", stutterSrcBtn_);
        // Row 3
        drawLabel("NOISE TYPE", noiseTypeBtn_);
        drawLabel("NOISE AMT", noiseAmtSlider_);
        drawLabel("REV / DLY", spaceBalSlider_);
        drawLabel("REV DECAY", reverbDecaySlider_);
        drawLabel("DLY DIV", delayDivBox_);
        drawLabel("DLY FB", delayFbSlider_);
        drawLabel("SIDE HPF", monoSafetyBtn_);
    }

    // 6. Optional Batch variation strip background + active variation metrics
    if (!batchRowRect_.isEmpty() && snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U)
    {
        g.setColour(ui::colours::surface);
        g.fillRoundedRectangle(batchRowRect_.toFloat(), 6.0f);
        g.setColour(ui::colours::border);
        g.drawRoundedRectangle(batchRowRect_.toFloat(), 6.0f, 1.0f);

        g.setColour(ui::colours::textLabel);
        g.setFont(ui::makeTrackedLabelFont(9.4f));
        g.drawText("VARIATIONS",
                   batchRowRect_.getX() + 10, batchRowRect_.getY(), 86, batchRowRect_.getHeight(),
                   juce::Justification::centredLeft, false);

        const auto selIdx = static_cast<std::size_t>(
            std::clamp(snapshot_.selectedVariationIndex, 0,
                       static_cast<int>(snapshot_.variations.size()) - 1));
        const auto& v = snapshot_.variations[selIdx];
        const int lastBtnRight = varSelectBtns_[std::min(varSelectBtns_.size(), snapshot_.variations.size()) - 1U].getRight();
        const int metaLeftX = lastBtnRight + 12;
        const int metaRightX = varSingleDragBtn_.getX() - 10;
        if (metaRightX - metaLeftX > 90)
        {
            const juce::String vMeta = "Seed " + juce::String(v.seed)
                                       + "  |  TP " + juce::String(v.safety.truePeakDbtp, 1) + " dBTP"
                                       + "  |  " + formatDurationClock(v.totalDurationSec);
            g.setColour(ui::colours::textMuted);
            g.setFont(ui::makeFont(10.3f));
            g.drawText(vMeta, metaLeftX, batchRowRect_.getY(), metaRightX - metaLeftX,
                       batchRowRect_.getHeight(), juce::Justification::centredLeft, true);
        }
    }

    // 7. Rendering progress bar
    if (snapshot_.state == WorkflowState::Rendering && !progressBarRect_.isEmpty())
    {
        const auto pb = progressBarRect_.toFloat();
        g.setColour(ui::colours::surfaceAlt);
        g.fillRoundedRectangle(pb, 2.5f);
        const float prog = static_cast<float>(std::clamp(processor_.getRenderProgress(), 0.0, 1.0));
        g.setColour(ui::colours::accent);
        g.fillRoundedRectangle(pb.withWidth(juce::jmax(6.0f, pb.getWidth() * prog)), 2.5f);
    }

    // 8. Status bar
    g.setColour(ui::colours::surface);
    g.fillRect(statusRect_);
    g.setColour(ui::colours::border);
    g.drawHorizontalLine(statusRect_.getY(), 0.0f, static_cast<float>(getWidth()));

    juce::String badgeLabel = "EMPTY";
    juce::Colour badgeCol = ui::colours::textDim;
    juce::String statusText = juce::String::fromUTF8(snapshot_.statusDetail.c_str());

    if (isDraggingOut_)
    {
        badgeLabel = "DRAGGING";
        badgeCol = ui::colours::ok;
        statusText = "Release over the FL Studio 26 Playlist to drop WAV clip(s).";
    }
    else
    {
        switch (snapshot_.state)
        {
            case WorkflowState::Empty:
                badgeLabel = "EMPTY";
                badgeCol = ui::colours::textDim;
                if (statusText.isEmpty())
                    statusText = "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.";
                break;
            case WorkflowState::Loaded:
                badgeLabel = "LOADED";
                badgeCol = ui::colours::accent;
                if (snapshot_.embeddedBytes > 0U)
                    statusText += "  |  State: " + juce::String(snapshot_.embeddedEncoding).toUpperCase()
                                  + " " + formatBytesCompact(snapshot_.embeddedBytes);
                break;
            case WorkflowState::Rendering:
            {
                const int pct = static_cast<int>(std::llround(processor_.getRenderProgress() * 100.0));
                badgeLabel = "RENDERING";
                badgeCol = ui::colours::accent;
                statusText = "Rendering offline (" + juce::String(pct) + "%)... Press Esc or click Cancel to abort.";
                break;
            }
            case WorkflowState::Ready:
            {
                badgeLabel = "READY";
                badgeCol = ui::colours::ok;
                if (!snapshot_.variations.empty())
                {
                    const auto idx = static_cast<std::size_t>(
                        std::clamp(snapshot_.selectedVariationIndex, 0,
                                   static_cast<int>(snapshot_.variations.size()) - 1));
                    const auto& v = snapshot_.variations[idx];
                    const int sr = static_cast<int>(std::llround(snapshot_.lastRenderedSampleRate));
                    statusText = juce::String::fromUTF8(snapshot_.params.presetName.c_str())
                                 + "  |  " + juce::String(snapshot_.lastRenderedBars)
                                 + (snapshot_.lastRenderedBars == 1 ? " bar" : " bars")
                                 + "  |  " + juce::String(sr / 1000.0, (sr % 1000 == 0) ? 0 : 1) + " kHz/24-bit"
                                 + "  |  " + formatDurationClock(v.totalDurationSec)
                                 + "  |  TP " + juce::String(v.safety.truePeakDbtp, 1) + " dBTP"
                                 + "  |  " + juce::String(static_cast<int>(std::llround(snapshot_.lastWallTimeMs))) + " ms";
                    if (snapshot_.variations.size() > 1U)
                        statusText += "  |  " + juce::String(static_cast<int>(snapshot_.variations.size())) + " WAVs";
                }
                break;
            }
            case WorkflowState::Stale:
                badgeLabel = "STALE";
                badgeCol = ui::colours::warn;
                if (statusText.isEmpty())
                    statusText = "Parameters changed. Re-render required.";
                break;
            case WorkflowState::Error:
                badgeLabel = "ERROR";
                badgeCol = ui::colours::danger;
                statusText = juce::String::fromUTF8(snapshot_.errorMessage.c_str());
                break;
        }
    }

    auto stArea = statusRect_.reduced(14, 0);
    const auto pill = stArea.removeFromLeft(80).withSizeKeepingCentre(76, 18);
    g.setColour(badgeCol.withAlpha(0.18f));
    g.fillRoundedRectangle(pill.toFloat(), 4.0f);
    g.setColour(badgeCol);
    g.drawRoundedRectangle(pill.toFloat(), 4.0f, 0.9f);
    g.setFont(ui::makeTrackedLabelFont(8.8f));
    g.drawText(badgeLabel, pill, juce::Justification::centred, false);

    if (errorActionBtn_.isVisible())
        stArea.removeFromRight(errorActionBtn_.getWidth() + 8);

    stArea.removeFromLeft(9);
    g.setColour(snapshot_.state == WorkflowState::Error
                    ? ui::colours::danger
                    : (snapshot_.state == WorkflowState::Stale ? ui::colours::warn
                                                               : ui::colours::textMuted));
    g.setFont(ui::makeFont(10.9f));
    g.drawText(statusText, stArea, juce::Justification::centredLeft, true);
}

void RiseItAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    headerRect_ = area.removeFromTop(50);
    statusRect_ = area.removeFromBottom(29);

    // Inline error recovery button inside status bar
    const bool showErrBtn = (snapshot_.state == WorkflowState::Error);
    errorActionBtn_.setVisible(showErrBtn);
    if (showErrBtn)
    {
        errorActionBtn_.setBounds(statusRect_.getRight() - 88, statusRect_.getY() + 4, 74, 21);
    }

    // Header right controls: [BPM] [Sync] [Gear]
    auto hRight = headerRect_.reduced(14, 11);
    settingsBtn_.setBounds(hRight.removeFromRight(28));
    hRight.removeFromRight(7);
    bpmSyncBtn_.setBounds(hRight.removeFromRight(52));
    hRight.removeFromRight(6);
    bpmSlider_.setBounds(hRight.removeFromRight(98));

    // Header preset dropdown placed after RiseIt mark + wordmark + version pill
    const int presetX = 224;
    const int presetW = std::clamp(bpmSlider_.getX() - presetX - 114, 168, 280);
    presetBox_.setBounds(presetX, headerRect_.getY() + 11, presetW, 28);

    auto content = area.reduced(16, 12);

    // Reserve bottom action row + sleek progress strip
    auto actionRow = content.removeFromBottom(48);
    content.removeFromBottom(5);
    progressBarRect_ = content.removeFromBottom(5);
    content.removeFromBottom(6);

    // Reserve optional batch strip if Ready with > 1 variation
    const bool showBatch = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    if (showBatch)
    {
        batchRowRect_ = content.removeFromBottom(33);
        content.removeFromBottom(8);

        auto br = batchRowRect_.reduced(6, 4);
        br.removeFromLeft(90);
        varSingleDragBtn_.setVisible(true);
        varSingleDragBtn_.setBounds(br.removeFromRight(136));
        br.removeFromRight(8);

        const std::size_t count = std::min(varSelectBtns_.size(), snapshot_.variations.size());
        for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
        {
            if (i < count)
            {
                varSelectBtns_[i].setVisible(true);
                varSelectBtns_[i].setBounds(br.removeFromLeft(42));
                br.removeFromLeft(5);
            }
            else
            {
                varSelectBtns_[i].setVisible(false);
            }
        }
    }
    else
    {
        batchRowRect_ = {};
        varSingleDragBtn_.setVisible(false);
        for (auto& b : varSelectBtns_)
            b.setVisible(false);
    }

    // Action row: [Preview] [Src]   [Render / Cancel]   [Drag WAV to Playlist] [Reveal]
    revealBtn_.setBounds(actionRow.removeFromRight(46));
    actionRow.removeFromRight(8);
    const int dragW = std::max(236, actionRow.getWidth() * 44 / 100);
    dragOutBtn_.setBounds(actionRow.removeFromRight(dragW));
    actionRow.removeFromRight(10);

    const bool showSrcToggle = (snapshot_.state == WorkflowState::Ready);
    previewBtn_.setBounds(actionRow.removeFromLeft(showSrcToggle ? 118 : 142));
    if (showSrcToggle)
    {
        actionRow.removeFromLeft(4);
        previewSrcToggleBtn_.setVisible(true);
        previewSrcToggleBtn_.setBounds(actionRow.removeFromLeft(38));
    }
    else
    {
        previewSrcToggleBtn_.setVisible(false);
    }
    actionRow.removeFromLeft(10);
    renderBtn_.setBounds(actionRow);

    // Optional Advanced drawer (3 clean visually grouped rows, height 152 px)
    if (advancedOpen_)
    {
        advancedRect_ = content.removeFromBottom(152);
        content.removeFromBottom(8);

        auto adv = advancedRect_.reduced(12, 8);
        const int gap = 10;
        const int groupGap = 16;

        // Row 1: Curve | Bend | Pitch Start | Resonance || Seed + Rand
        auto r1 = adv.removeFromTop(38);
        r1.removeFromTop(13);
        const int r1CurveW = 108;
        const int r1SeedRandW = 46;
        const int r1Rem = r1.getWidth() - r1CurveW - r1SeedRandW - gap * 3 - groupGap - 4;
        const int r1Col = r1Rem / 4;
        curveBox_.setBounds(r1.removeFromLeft(r1CurveW));
        r1.removeFromLeft(gap);
        bendSlider_.setBounds(r1.removeFromLeft(r1Col));
        r1.removeFromLeft(gap);
        pitchStartSlider_.setBounds(r1.removeFromLeft(r1Col));
        r1.removeFromLeft(gap);
        resonanceSlider_.setBounds(r1.removeFromLeft(r1Col));
        r1.removeFromLeft(groupGap);
        seedRandBtn_.setBounds(r1.removeFromRight(r1SeedRandW));
        r1.removeFromRight(4);
        seedSlider_.setBounds(r1);

        adv.removeFromTop(11);

        // Row 2: HP Start | HP End | LP Start | LP End || Stut Max | Stut Src
        auto r2 = adv.removeFromTop(38);
        r2.removeFromTop(13);
        const int r2RateW = 64;
        const int r2SrcW = 66;
        const int r2FilterW = (r2.getWidth() - r2RateW - r2SrcW - gap * 4 - groupGap) / 4;
        hpStartSlider_.setBounds(r2.removeFromLeft(r2FilterW));
        r2.removeFromLeft(gap);
        hpEndSlider_.setBounds(r2.removeFromLeft(r2FilterW));
        r2.removeFromLeft(gap);
        lpStartSlider_.setBounds(r2.removeFromLeft(r2FilterW));
        r2.removeFromLeft(gap);
        lpEndSlider_.setBounds(r2.removeFromLeft(r2FilterW));
        r2.removeFromLeft(groupGap);
        stutterRateBox_.setBounds(r2.removeFromLeft(r2RateW));
        r2.removeFromLeft(gap);
        stutterSrcBtn_.setBounds(r2);

        adv.removeFromTop(11);

        // Row 3: Noise Type | Noise Amt || Rev/Dly Bal | Rev Decay | Delay Div | Delay FB || Mono <120Hz
        auto r3 = adv.removeFromTop(38);
        r3.removeFromTop(13);
        const int r3NTypeW = 56;
        const int r3DivW = 58;
        const int r3MonoW = 92;
        const int r3SlW = (r3.getWidth() - r3NTypeW - r3DivW - r3MonoW - gap * 4 - groupGap * 2) / 4;
        noiseTypeBtn_.setBounds(r3.removeFromLeft(r3NTypeW));
        r3.removeFromLeft(gap);
        noiseAmtSlider_.setBounds(r3.removeFromLeft(r3SlW));
        r3.removeFromLeft(groupGap);
        spaceBalSlider_.setBounds(r3.removeFromLeft(r3SlW));
        r3.removeFromLeft(gap);
        reverbDecaySlider_.setBounds(r3.removeFromLeft(r3SlW));
        r3.removeFromLeft(gap);
        delayDivBox_.setBounds(r3.removeFromLeft(r3DivW));
        r3.removeFromLeft(gap);
        delayFbSlider_.setBounds(r3.removeFromLeft(r3SlW));
        r3.removeFromLeft(groupGap);
        monoSafetyBtn_.setBounds(r3);
    }
    else
    {
        advancedRect_ = {};
    }

    curveBox_.setVisible(advancedOpen_);
    bendSlider_.setVisible(advancedOpen_);
    pitchStartSlider_.setVisible(advancedOpen_);
    resonanceSlider_.setVisible(advancedOpen_);
    seedSlider_.setVisible(advancedOpen_);
    seedRandBtn_.setVisible(advancedOpen_);
    hpStartSlider_.setVisible(advancedOpen_);
    hpEndSlider_.setVisible(advancedOpen_);
    lpStartSlider_.setVisible(advancedOpen_);
    lpEndSlider_.setVisible(advancedOpen_);
    stutterRateBox_.setVisible(advancedOpen_);
    stutterSrcBtn_.setVisible(advancedOpen_);
    noiseTypeBtn_.setVisible(advancedOpen_);
    noiseAmtSlider_.setVisible(advancedOpen_);
    spaceBalSlider_.setVisible(advancedOpen_);
    reverbDecaySlider_.setVisible(advancedOpen_);
    delayDivBox_.setVisible(advancedOpen_);
    delayFbSlider_.setVisible(advancedOpen_);
    monoSafetyBtn_.setVisible(advancedOpen_);

    // Info strip: [Advanced v]   BATCH [1x][3x][5x]   Region/Out summary
    infoStripRect_ = content.removeFromBottom(25);
    auto isr = infoStripRect_;
    advancedToggleBtn_.setBounds(isr.removeFromLeft(102));
    isr.removeFromLeft(62); // headroom for tracked "BATCH" label
    for (std::size_t i = 0; i < batchButtons_.size(); ++i)
    {
        batchButtons_[i].setBounds(isr.removeFromLeft(34));
        if (i + 1U < batchButtons_.size())
            isr.removeFromLeft(3);
    }
    content.removeFromBottom(8);

    // Top waveform box
    const int waveH = std::clamp(content.getHeight() * 44 / 100, 114, 226);
    auto waveArea = content.removeFromTop(waveH);
    waveformView_.setBounds(waveArea);

    clearBtn_.setBounds(waveArea.getRight() - 62, waveArea.getY() + 3, 52, 20);
    browseBtn_.setBounds(snapshot_.hasSource ? (clearBtn_.getX() - 72) : (waveArea.getRight() - 76),
                         waveArea.getY() + 3, 66, 20);
    clearBtn_.setVisible(snapshot_.hasSource);

    content.removeFromTop(23); // space for uppercase tracked labels (BARS / MODE / END / NOISE)

    // Structure bar (4 compact switches: BARS, MODE, END [+Tail], NOISE)
    structureRect_ = content.removeFromTop(28);
    auto sr = structureRect_;
    for (std::size_t i = 0; i < barButtons_.size(); ++i)
    {
        barButtons_[i].setBounds(sr.removeFromLeft(36));
        sr.removeFromLeft(3);
    }
    sr.removeFromLeft(16);
    modeStretchBtn_.setBounds(sr.removeFromLeft(68));
    sr.removeFromLeft(3);
    modeTapeBtn_.setBounds(sr.removeFromLeft(56));
    sr.removeFromLeft(16);
    endCutBtn_.setBounds(sr.removeFromLeft(46));
    sr.removeFromLeft(3);
    endRingBtn_.setBounds(sr.removeFromLeft(48));

    // Noise switch pinned neatly on the right edge
    noiseToggleBtn_.setBounds(sr.removeFromRight(88));

    // Tail slider sits cleanly beside Ring when End == Ring
    const bool showTail = (snapshot_.params.endBehavior == EndBehavior::Ring);
    tailSlider_.setVisible(showTail);
    if (showTail)
    {
        sr.removeFromLeft(10);
        sr.removeFromRight(14);
        tailSlider_.setBounds(sr.withWidth(std::min(156, std::max(0, sr.getWidth()))));
    }

    content.removeFromTop(10);

    // Macro card: Intensity horizontal bar + 6 rotary knobs (Pitch, Stutter, Filter, Space, Width, Level)
    macroCardRect_ = content;
    auto mc = macroCardRect_.reduced(14, 10);
    auto intRow = mc.removeFromTop(24);
    intRow.removeFromLeft(88);
    intensityValLabel_.setBounds(intRow.removeFromRight(46));
    intRow.removeFromRight(6);
    intensitySlider_.setBounds(intRow);

    mc.removeFromTop(18); // divider + breathing room
    const int knobW = mc.getWidth() / 6;
    if (pitchKnob_ != nullptr)   pitchKnob_->setBounds(mc.removeFromLeft(knobW).reduced(4, 0));
    if (stutterKnob_ != nullptr) stutterKnob_->setBounds(mc.removeFromLeft(knobW).reduced(4, 0));
    if (filterKnob_ != nullptr)  filterKnob_->setBounds(mc.removeFromLeft(knobW).reduced(4, 0));
    if (spaceKnob_ != nullptr)   spaceKnob_->setBounds(mc.removeFromLeft(knobW).reduced(4, 0));
    if (widthKnob_ != nullptr)   widthKnob_->setBounds(mc.removeFromLeft(knobW).reduced(4, 0));
    if (levelKnob_ != nullptr)   levelKnob_->setBounds(mc.reduced(4, 0));

    // Settings overlay covers entire editor when open
    settingsOverlay_.setBounds(getLocalBounds());
}

bool RiseItAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& pathStr : files)
    {
        if (hasSupportedAudioExtension(juce::File(pathStr)))
            return true;
    }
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
    if (files.isEmpty())
        return;

    const juce::File dropped(files[0]);
    if (!hasSupportedAudioExtension(dropped))
        return;

    processor_.loadSourceFile(dropped);
    syncUiFromProcessor();
}

void RiseItAudioProcessorEditor::timerCallback()
{
    processor_.collectRetiredPreviewBuffers();
    processor_.checkHostBpmDrift();

    const auto rev = processor_.getStateRevision();
    if (rev != lastRevision_)
        syncUiFromProcessor();

    // Keep synced BPM readout live when FL Studio tempo changes.
    if (snapshot_.syncToHostBpm && processor_.hasHostBpm())
    {
        const double hostBpm = processor_.getHostBpm();
        if (std::abs(bpmSlider_.getValue() - hostBpm) >= 0.05)
        {
            bpmSlider_.setValue(hostBpm, juce::dontSendNotification);
            repaint(infoStripRect_);
        }
    }

    // Live preview playhead update.
    const bool playing = processor_.isPreviewPlaying();
    if (playing)
    {
        const bool isOut = (processor_.getPreviewKind() == dsp::PreviewKind::RenderedOutput);
        waveformView_.setPlayhead(processor_.getPreviewNormalizedPos(), isOut);
    }
    else
    {
        waveformView_.setPlayhead(-1.0, false);
    }

    if (playing != lastPreviewPlaying_)
    {
        lastPreviewPlaying_ = playing;
        updateActionBar();
    }

    if (snapshot_.state == WorkflowState::Rendering)
    {
        repaint(progressBarRect_);
        repaint(statusRect_);
    }
}

void RiseItAudioProcessorEditor::syncUiFromProcessor(bool force)
{
    const auto rev = processor_.getStateRevision();
    if (!force && rev == lastRevision_)
        return;

    const bool prevBatchVisible = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    const bool prevTailVisible = (snapshot_.params.endBehavior == EndBehavior::Ring);
    const bool prevReady = (snapshot_.state == WorkflowState::Ready);
    const bool prevError = (snapshot_.state == WorkflowState::Error);
    const bool prevHasSrc = snapshot_.hasSource;

    snapshot_ = processor_.getUiSnapshot();
    lastRevision_ = rev;

    if (snapshot_.state != WorkflowState::Ready)
        previewSourceOverride_ = false;

    // Header Preset display
    {
        updatingPresetBox_ = true;
        const int fIdx = dsp::findFactoryPresetIndex(snapshot_.params.presetName);
        int matchedUserIdx = -1;
        if (!snapshot_.presetModified && fIdx < 0)
        {
            const juce::String targetName = juce::String::fromUTF8(snapshot_.params.presetName.c_str());
            for (std::size_t i = 0; i < userPresetFiles_.size(); ++i)
            {
                if (userPresetFiles_[i].getFileNameWithoutExtension().equalsIgnoreCase(targetName))
                {
                    matchedUserIdx = static_cast<int>(i);
                    break;
                }
            }
        }

        if (!snapshot_.presetModified && fIdx >= 0)
        {
            presetBox_.setTextWhenNothingSelected({});
            presetBox_.setSelectedId(kPresetFactoryBaseId + fIdx, juce::dontSendNotification);
        }
        else if (!snapshot_.presetModified && matchedUserIdx >= 0)
        {
            presetBox_.setTextWhenNothingSelected({});
            presetBox_.setSelectedId(kPresetUserBaseId + matchedUserIdx, juce::dontSendNotification);
        }
        else
        {
            const juce::String pTitle = juce::String::fromUTF8(snapshot_.params.presetName.c_str())
                                        + (snapshot_.presetModified ? " *" : "");
            presetBox_.setSelectedId(0, juce::dontSendNotification);
            presetBox_.setTextWhenNothingSelected(pTitle);
        }
        presetBox_.setEnabled(snapshot_.state != WorkflowState::Rendering);
        updatingPresetBox_ = false;
    }

    // Header BPM + Sync
    const bool usingHost = snapshot_.syncToHostBpm && processor_.hasHostBpm();
    bpmSlider_.setEnabled(!usingHost);
    bpmSlider_.setValue(usingHost ? processor_.getHostBpm() : snapshot_.manualBpm,
                        juce::dontSendNotification);
    styleSegment(bpmSyncBtn_, snapshot_.syncToHostBpm,
                 processor_.hasHostBpm() ? ui::colours::ok : ui::colours::accent);

    // Waveform source, region, and live curve overlay preview
    if (snapshot_.hasSource && snapshot_.sourceAudio != nullptr)
    {
        waveformView_.setSource(snapshot_.sourceAudio, snapshot_.sourceMeta);
        waveformView_.setRegion(snapshot_.params.regionStartSec, snapshot_.params.regionEndSec);
    }
    else
    {
        waveformView_.clearSource();
    }
    waveformView_.setCurvePreview(snapshot_.params.curve,
                                  snapshot_.params.curveBend,
                                  snapshot_.params.intensity);
    clearBtn_.setVisible(snapshot_.hasSource);

    // Primary 7 sound macros
    const bool controlsActive = (snapshot_.state != WorkflowState::Rendering);

    const double intPct = snapshot_.params.intensity * 100.0;
    intensitySlider_.setValue(intPct, juce::dontSendNotification);
    intensityValLabel_.setText(juce::String(static_cast<int>(std::llround(intPct))) + "%",
                               juce::dontSendNotification);
    intensitySlider_.setEnabled(controlsActive);

    if (pitchKnob_ != nullptr)
    {
        pitchKnob_->setValueSilently(snapshot_.params.pitchEndSemitones);
        pitchKnob_->setKnobEnabled(controlsActive);
    }
    if (stutterKnob_ != nullptr)
    {
        stutterKnob_->setValueSilently(snapshot_.params.stutterAmount * 100.0);
        stutterKnob_->setKnobEnabled(controlsActive);
    }
    if (filterKnob_ != nullptr)
    {
        filterKnob_->setValueSilently(snapshot_.params.filterAmount * 100.0);
        filterKnob_->setKnobEnabled(controlsActive);
    }
    if (spaceKnob_ != nullptr)
    {
        spaceKnob_->setValueSilently(snapshot_.params.spaceAmount * 100.0);
        spaceKnob_->setKnobEnabled(controlsActive);
    }
    if (widthKnob_ != nullptr)
    {
        widthKnob_->setValueSilently(snapshot_.params.widthAmount * 100.0);
        widthKnob_->setKnobEnabled(controlsActive);
    }
    if (levelKnob_ != nullptr)
    {
        levelKnob_->setValueSilently(snapshot_.params.level * 100.0);
        levelKnob_->setKnobEnabled(controlsActive);
    }

    updatePresetReferenceTicks();

    // Advanced drawer controls
    const int curveId = (snapshot_.params.curve == dsp::CurveType::Linear) ? 2
                      : (snapshot_.params.curve == dsp::CurveType::SCurve) ? 3
                                                                           : 1;
    curveBox_.setSelectedId(curveId, juce::dontSendNotification);
    bendSlider_.setValue(snapshot_.params.curveBend, juce::dontSendNotification);
    pitchStartSlider_.setValue(snapshot_.params.pitchStartSemitones, juce::dontSendNotification);
    resonanceSlider_.setValue(snapshot_.params.resonance * 100.0, juce::dontSendNotification);
    seedSlider_.setValue(static_cast<double>(snapshot_.params.seed), juce::dontSendNotification);

    hpStartSlider_.setValue(snapshot_.params.hpStartHz, juce::dontSendNotification);
    hpEndSlider_.setValue(snapshot_.params.hpEndHz, juce::dontSendNotification);
    lpStartSlider_.setValue(snapshot_.params.lpStartHz, juce::dontSendNotification);
    lpEndSlider_.setValue(snapshot_.params.lpEndHz, juce::dontSendNotification);
    stutterRateBox_.setSelectedId(stutterRateToComboId(snapshot_.params.stutterMaxRate), juce::dontSendNotification);

    noiseAmtSlider_.setValue(snapshot_.params.noiseAmount * 100.0, juce::dontSendNotification);
    spaceBalSlider_.setValue(snapshot_.params.spaceMixBalance * 100.0, juce::dontSendNotification);
    reverbDecaySlider_.setValue(snapshot_.params.reverbDecay * 100.0, juce::dontSendNotification);
    delayDivBox_.setSelectedId(delayDivToComboId(snapshot_.params.delayDivision), juce::dontSendNotification);
    delayFbSlider_.setValue(snapshot_.params.delayFeedback * 100.0, juce::dontSendNotification);
    tailSlider_.setValue(snapshot_.params.tailSec, juce::dontSendNotification);

    curveBox_.setEnabled(controlsActive);
    bendSlider_.setEnabled(controlsActive);
    pitchStartSlider_.setEnabled(controlsActive);
    resonanceSlider_.setEnabled(controlsActive);
    seedSlider_.setEnabled(controlsActive);
    seedRandBtn_.setEnabled(controlsActive);
    hpStartSlider_.setEnabled(controlsActive);
    hpEndSlider_.setEnabled(controlsActive);
    lpStartSlider_.setEnabled(controlsActive);
    lpEndSlider_.setEnabled(controlsActive);
    stutterRateBox_.setEnabled(controlsActive);
    stutterSrcBtn_.setEnabled(controlsActive);
    noiseTypeBtn_.setEnabled(controlsActive);
    noiseAmtSlider_.setEnabled(controlsActive && snapshot_.params.noiseEnabled);
    spaceBalSlider_.setEnabled(controlsActive);
    reverbDecaySlider_.setEnabled(controlsActive);
    delayDivBox_.setEnabled(controlsActive);
    delayFbSlider_.setEnabled(controlsActive);
    monoSafetyBtn_.setEnabled(controlsActive);
    tailSlider_.setEnabled(controlsActive);

    updateSegmentedStyles();
    updateActionBar();

    const bool nowBatchVisible = (snapshot_.state == WorkflowState::Ready && snapshot_.variations.size() > 1U);
    const bool nowTailVisible = (snapshot_.params.endBehavior == EndBehavior::Ring);
    const bool nowReady = (snapshot_.state == WorkflowState::Ready);
    const bool nowError = (snapshot_.state == WorkflowState::Error);
    if (getWidth() > 0 && (prevBatchVisible != nowBatchVisible
                           || prevTailVisible != nowTailVisible
                           || prevReady != nowReady
                           || prevError != nowError
                           || prevHasSrc != snapshot_.hasSource))
    {
        resized();
    }

    repaint();
}

void RiseItAudioProcessorEditor::updateSegmentedStyles()
{
    const bool enabled = (snapshot_.state != WorkflowState::Rendering);

    for (std::size_t i = 0; i < kAllowedBars.size(); ++i)
    {
        barButtons_[i].setEnabled(enabled);
        styleSegment(barButtons_[i], snapshot_.params.bars == kAllowedBars[i]);
    }

    modeStretchBtn_.setEnabled(enabled);
    modeTapeBtn_.setEnabled(enabled);
    styleSegment(modeStretchBtn_, snapshot_.params.mode == dsp::RiserMode::Stretch);
    styleSegment(modeTapeBtn_, snapshot_.params.mode == dsp::RiserMode::Tape);

    endCutBtn_.setEnabled(enabled);
    endRingBtn_.setEnabled(enabled);
    styleSegment(endCutBtn_, snapshot_.params.endBehavior == EndBehavior::Cut);
    styleSegment(endRingBtn_, snapshot_.params.endBehavior == EndBehavior::Ring);

    noiseToggleBtn_.setEnabled(enabled);
    if (snapshot_.params.noiseEnabled)
    {
        const juce::String nLbl = (snapshot_.params.noiseType == dsp::NoiseType::Pink) ? "On (Pink)" : "On (White)";
        noiseToggleBtn_.setButtonText(nLbl);
        styleSegment(noiseToggleBtn_, true, ui::colours::accent);
    }
    else
    {
        noiseToggleBtn_.setButtonText("Off");
        styleSegment(noiseToggleBtn_, false);
    }

    const bool isFrozen = (snapshot_.params.stutterSource == dsp::StutterSource::Frozen);
    stutterSrcBtn_.setButtonText(isFrozen ? "Frozen" : "Moving");
    styleSegment(stutterSrcBtn_, isFrozen, ui::colours::accent);

    const bool isPink = (snapshot_.params.noiseType == dsp::NoiseType::Pink);
    noiseTypeBtn_.setButtonText(isPink ? "Pink" : "White");
    styleSegment(noiseTypeBtn_, snapshot_.params.noiseEnabled, ui::colours::accent);

    monoSafetyBtn_.setButtonText(snapshot_.params.lowEndMonoSafety ? "Mono <120Hz" : "Stereo Full");
    styleSegment(monoSafetyBtn_, snapshot_.params.lowEndMonoSafety, ui::colours::ok);

    for (std::size_t i = 0; i < kAllowedBatchCounts.size(); ++i)
    {
        batchButtons_[i].setEnabled(enabled);
        styleSegment(batchButtons_[i], snapshot_.params.batchCount == kAllowedBatchCounts[i]);
    }

    for (std::size_t i = 0; i < varSelectBtns_.size(); ++i)
    {
        if (i < snapshot_.variations.size())
        {
            const bool sel = (static_cast<int>(i) == snapshot_.selectedVariationIndex);
            varSelectBtns_[i].setButtonText("#" + juce::String(static_cast<int>(i + 1)));
            styleSegment(varSelectBtns_[i], sel, ui::colours::ok);
        }
    }
}

void RiseItAudioProcessorEditor::updateActionBar()
{
    const bool isPlaying = processor_.isPreviewPlaying();
    const auto st = snapshot_.state;

    // Preview button (FR-23)
    const bool canPreview = snapshot_.hasSource && (st != WorkflowState::Rendering);
    previewBtn_.setEnabled(canPreview);
    if (isPlaying)
    {
        previewBtn_.setButtonText("Stop Preview");
        styleSegment(previewBtn_, true, ui::colours::ok);
    }
    else if (st == WorkflowState::Ready && !previewSourceOverride_)
    {
        previewBtn_.setButtonText("Preview Riser");
        styleSegment(previewBtn_, false);
    }
    else
    {
        previewBtn_.setButtonText("Preview Source");
        styleSegment(previewBtn_, false);
    }

    styleSegment(previewSrcToggleBtn_, previewSourceOverride_, ui::colours::accent);

    // Inline error recovery button inside status bar
    if (st == WorkflowState::Error)
    {
        errorActionBtn_.setButtonText(snapshot_.hasSource ? "Retry" : "Browse...");
        styleSegment(errorActionBtn_, true, ui::colours::danger);
    }

    // Render / Cancel button - clear single-primary visual hierarchy per state:
    //   Loaded -> cyan hero | Stale -> amber hero | Rendering -> crimson Cancel | Ready -> calm secondary
    if (st == WorkflowState::Rendering)
    {
        renderBtn_.setEnabled(true);
        renderBtn_.setButtonText("Cancel");
        styleSegment(renderBtn_, true, ui::colours::danger);
    }
    else if (st == WorkflowState::Stale)
    {
        renderBtn_.setEnabled(snapshot_.hasSource);
        renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                     ? ("Re-Render " + juce::String(snapshot_.params.batchCount))
                                     : "Re-Render");
        styleSegment(renderBtn_, true, ui::colours::warn);
    }
    else if (st == WorkflowState::Ready)
    {
        renderBtn_.setEnabled(snapshot_.hasSource);
        renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                     ? ("Re-Render " + juce::String(snapshot_.params.batchCount))
                                     : "Re-Render");
        styleSegment(renderBtn_, false);
        renderBtn_.setColour(juce::TextButton::textColourOffId, ui::colours::textPrimary);
    }
    else
    {
        renderBtn_.setEnabled(snapshot_.hasSource);
        renderBtn_.setButtonText(snapshot_.params.batchCount > 1
                                     ? ("Render " + juce::String(snapshot_.params.batchCount) + " WAVs")
                                     : "Render");
        styleSegment(renderBtn_, snapshot_.hasSource, ui::colours::accent);
    }

    // Drag button - STRICTLY active ONLY in Ready state (AD-12)!
    if (st == WorkflowState::Ready && !snapshot_.variations.empty())
    {
        juce::StringArray allPaths;
        for (const auto& v : snapshot_.variations)
            allPaths.add(RiseItAudioProcessor::stdPathToJuceFile(v.filePath).getFullPathName());

        dragOutBtn_.setDragFiles(allPaths);
        if (allPaths.size() == 1)
        {
            const juce::String fname = juce::File(allPaths[0]).getFileName();
            dragOutBtn_.setReadyState(true, "Drag WAV to Playlist", fname);
        }
        else
        {
            dragOutBtn_.setReadyState(true,
                                      "Drag " + juce::String(allPaths.size()) + " WAVs to Playlist",
                                      "Batch drop  |  or drag #" + juce::String(snapshot_.selectedVariationIndex + 1) + " above");

            const int sel = std::clamp(snapshot_.selectedVariationIndex, 0, allPaths.size() - 1);
            varSingleDragBtn_.setDragFiles({ allPaths[sel] });
            varSingleDragBtn_.setReadyState(true, "Drag #" + juce::String(sel + 1) + " WAV");
        }
    }
    else
    {
        dragOutBtn_.setDragFiles({});
        varSingleDragBtn_.setDragFiles({});
        varSingleDragBtn_.setReadyState(false, "Drag Selected");

        if (st == WorkflowState::Stale)
            dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Re-render required", /*isStaleLocked=*/true);
        else if (st == WorkflowState::Rendering)
            dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Rendering...");
        else if (st == WorkflowState::Loaded)
            dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Click Render first");
        else if (st == WorkflowState::Error)
            dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Unavailable (Error)");
        else
            dragOutBtn_.setReadyState(false, "Drag WAV to Playlist", "Load a sample first");
    }
}

void RiseItAudioProcessorEditor::openBrowseDialog()
{
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Select an audio sample",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3");

    const int flags = juce::FileBrowserComponent::openMode
                      | juce::FileBrowserComponent::canSelectFiles;

    juce::Component::SafePointer<RiseItAudioProcessorEditor> safeThis(this);
    fileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;
        const juce::File chosen = chooser.getResult();
        if (chosen.existsAsFile())
        {
            safeThis->processor_.loadSourceFile(chosen);
            safeThis->syncUiFromProcessor();
        }
    });
}

void RiseItAudioProcessorEditor::openSavePresetDialog()
{
    const juce::File presetsDir = RiseItAudioProcessor::stdPathToJuceFile(
        RiseItAudioProcessor::getDefaultPresetsDirectory());
    if (!presetsDir.exists())
        presetsDir.createDirectory();

    const juce::String suggested = juce::File::createLegalFileName(
        juce::String::fromUTF8(snapshot_.params.presetName.c_str())) + ".json";
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Save RiseIt User Preset",
        presetsDir.getChildFile(suggested),
        "*.json");

    const int flags = juce::FileBrowserComponent::saveMode
                      | juce::FileBrowserComponent::canSelectFiles
                      | juce::FileBrowserComponent::warnAboutOverwriting;

    juce::Component::SafePointer<RiseItAudioProcessorEditor> safeThis(this);
    fileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;
        const juce::File chosen = chooser.getResult();
        if (chosen != juce::File())
        {
            std::string err;
            safeThis->processor_.saveUserPreset(chosen, err);
            safeThis->rebuildPresetMenu();
            safeThis->syncUiFromProcessor(/*force=*/true);
        }
    });
}

void RiseItAudioProcessorEditor::openLoadPresetDialog()
{
    const juce::File presetsDir = RiseItAudioProcessor::stdPathToJuceFile(
        RiseItAudioProcessor::getDefaultPresetsDirectory());
    if (!presetsDir.exists())
        presetsDir.createDirectory();

    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Load RiseIt Preset File",
        presetsDir,
        "*.json");

    const int flags = juce::FileBrowserComponent::openMode
                      | juce::FileBrowserComponent::canSelectFiles;

    juce::Component::SafePointer<RiseItAudioProcessorEditor> safeThis(this);
    fileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;
        const juce::File chosen = chooser.getResult();
        if (chosen.existsAsFile())
        {
            std::string err;
            safeThis->processor_.loadUserPreset(chosen, err);
            safeThis->rebuildPresetMenu();
            safeThis->syncUiFromProcessor(/*force=*/true);
        }
    });
}

void RiseItAudioProcessorEditor::revealExportsInExplorer()
{
    if (!snapshot_.variations.empty())
    {
        const auto idx = static_cast<std::size_t>(
            std::clamp(snapshot_.selectedVariationIndex, 0,
                       static_cast<int>(snapshot_.variations.size()) - 1));
        const juce::File f = RiseItAudioProcessor::stdPathToJuceFile(snapshot_.variations[idx].filePath);
        if (f.existsAsFile())
        {
            f.revealToUser();
            return;
        }
    }

    const juce::File dir = RiseItAudioProcessor::stdPathToJuceFile(snapshot_.resolvedExportDir);
    if (!dir.exists())
        dir.createDirectory();
    dir.revealToUser();
}

bool RiseItAudioProcessorEditor::hasSupportedAudioExtension(const juce::File& file)
{
    const juce::String ext = file.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3";
}

} // namespace riseit
