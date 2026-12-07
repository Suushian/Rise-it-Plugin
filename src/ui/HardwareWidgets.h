#pragma once

#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace riseit::ui
{

// ==============================================================================
// BacklitSegmentBar - Recessed dark glass trough with a smoothly gliding
// frosted electric-cyan illuminated LED block featuring subtle velocity-stretch
// physics and smooth cursor-tracking hover spotlight.
// ==============================================================================
class BacklitSegmentBar final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    BacklitSegmentBar(std::vector<juce::String> labels,
                      juce::Colour activeColour = colours::accent);

    void setSelectedIndex(int index, bool animate = true);
    int getSelectedIndex() const noexcept { return selectedIndex_; }
    void setActiveColour(juce::Colour c);
    void setSegmentLabel(int index, const juce::String& label);
    void setBarEnabled(bool enabled);

    // Advances smooth sliding pill, velocity stretch, and hover spotlight.
    bool tickAnimation(float dtSec);

    std::function<void(int index)> onSelectionChanged;

    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    int indexAtX(float x) const noexcept;

    std::vector<juce::String> labels_;
    juce::Colour activeColour_;
    int selectedIndex_ = 0;
    int hoverIndex_ = -1;
    bool enabled_ = true;

    float animIndex_ = 0.0f;
    float animVelStretch_ = 0.0f;
    float hoverGlow_ = 0.0f;
    float hoverSpotIdx_ = 0.0f;
    float hoverSpotAlpha_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BacklitSegmentBar)
};

// ==============================================================================
// AnimatedActionButton - Sleek modern hardware action button with smooth 60 FPS
// hover bloom, tactile press depth, optional pure-vector leading icon, and
// optional periodic sweeping diagonal light sheen for primary hero CTAs.
// ==============================================================================
class AnimatedActionButton final : public juce::Button
{
public:
    using IconDrawFn = std::function<void(juce::Graphics&, juce::Rectangle<float>, juce::Colour)>;

    explicit AnimatedActionButton(const juce::String& text = {});

    void setVisualStyle(juce::Colour accentColour,
                        bool heroFilled,
                        bool showSheen,
                        juce::Colour textColour = colours::textPrimary);
    void setIcon(IconDrawFn drawFn);

    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accentColour_ { colours::borderLight };
    juce::Colour textColour_ { colours::textPrimary };
    bool heroFilled_ = false;
    bool showSheen_ = false;
    IconDrawFn iconFn_;

    float hoverAnim_ = 0.0f;
    float pressAnim_ = 0.0f;
    float sheenCycle_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnimatedActionButton)
};

// ==============================================================================
// IntensityCapsule - Tall recessed stadium-pill hardware module combining a
// dynamic-backlight glowing 7-segment LED readout with a massive sculpted
// conical-brushed Big Knob (zero mouse-click focus ring!).
// ==============================================================================
class IntensityCapsule final : public juce::Component
{
public:
    using PresetValueFn = SliderContextMenu::PresetValueFn;

    explicit IntensityCapsule(PresetValueFn presetValueGetter = {});

    void setValueSilently(double percent0To100, bool animate = true);
    void setCapsuleEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> percent0To100);
    void triggerResetRipple();

    // Advances smooth motorized knob morphing, hover/drag bloom & ripple.
    bool tickAnimation(float dtSec);

    std::function<void(double percent0To100)> onValueChanged;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    juce::Slider slider_;
    // Declared AFTER slider_ so destructor detaches MouseListener safely first.
    SliderContextMenu contextMenu_;

    float animNorm_ = 0.8f;
    float targetNorm_ = 0.8f;
    float hoverAnim_ = 0.0f;
    float dragAnim_ = 0.0f;
    float rippleAnim_ = 0.0f;
    bool rippleActive_ = false;
    bool enabled_ = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IntensityCapsule)
};

// ==============================================================================
// MiniVuMeter - Recessed sapphire-glass analog-arc VU & True-Peak meter with
// phosphor needle trail, segmented stereo L/R micro-LED ladders, and live dBTP.
// ==============================================================================
class MiniVuMeter final : public juce::Component,
                          public juce::SettableTooltipClient
{
public:
    MiniVuMeter();

    void setLastTruePeak(std::optional<double> truePeakDbtp);
    void setRenderMode(bool rendering, double progress0To1);

    // Advances ballistic VU needle, phosphor trail & peak hold.
    bool tickMeter(float livePeakL, float livePeakR, bool isPlaying, float dtSec);

    void paint(juce::Graphics& g) override;

private:
    float meterL_ = 0.0f;
    float meterR_ = 0.0f;
    float needleNorm_ = 0.0f;
    float needleTrailNorm_ = 0.0f;
    float peakHoldNorm_ = 0.0f;
    float peakHoldTimer_ = 0.0f;
    bool playing_ = false;
    bool rendering_ = false;
    double renderProg_ = 0.0;
    std::optional<double> lastTruePeakDbtp_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MiniVuMeter)
};

} // namespace riseit::ui
