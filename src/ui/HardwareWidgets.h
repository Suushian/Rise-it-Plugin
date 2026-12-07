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
// frosted electric-cyan illuminated LED block (inspired by image-2.png).
// Supports keyboard Left/Right navigation, focus rings, and per-item tooltips.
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

    // Advances smooth sliding glow animation; returns true while still animating.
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
    float hoverGlow_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BacklitSegmentBar)
};

// ==============================================================================
// IntensityCapsule - Tall recessed stadium-pill hardware module combining a
// glowing 7-segment LED numeral readout with a massive sculpted Big Knob
// (inspired by image-3.png + luminous cyan LED collar of image-2.png).
// ==============================================================================
class IntensityCapsule final : public juce::Component
{
public:
    using PresetValueFn = SliderContextMenu::PresetValueFn;

    explicit IntensityCapsule(PresetValueFn presetValueGetter = {});

    void setValueSilently(double percent0To100, bool animate = true);
    void setCapsuleEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> percent0To100);

    // Advances smooth motorized knob morphing & hover bloom; returns true if dirty.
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
    bool enabled_ = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(IntensityCapsule)
};

// ==============================================================================
// MiniVuMeter - Recessed glass analog-arc VU & True-Peak meter (image-3 inspired).
// Shows live animated stereo needle + L/R micro bars during Preview playback,
// live rise arc during Rendering, and last rendered True-Peak readout when Ready.
// ==============================================================================
class MiniVuMeter final : public juce::Component,
                          public juce::SettableTooltipClient
{
public:
    MiniVuMeter();

    void setLastTruePeak(std::optional<double> truePeakDbtp);
    void setRenderMode(bool rendering, double progress0To1);

    // Advances ballistic VU needle & peak hold; returns true if repaint occurred.
    bool tickMeter(float livePeakL, float livePeakR, bool isPlaying, float dtSec);

    void paint(juce::Graphics& g) override;

private:
    float meterL_ = 0.0f;
    float meterR_ = 0.0f;
    float needleNorm_ = 0.0f;
    float peakHoldNorm_ = 0.0f;
    float peakHoldTimer_ = 0.0f;
    bool playing_ = false;
    bool rendering_ = false;
    double renderProg_ = 0.0;
    std::optional<double> lastTruePeakDbtp_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MiniVuMeter)
};

} // namespace riseit::ui
