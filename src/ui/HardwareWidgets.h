#pragma once

#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace riseit::ui
{

// ==============================================================================
// BacklitSegmentBar - Recessed dark glass pill trough with a smoothly gliding
// indicator thumb, velocity-stretch physics, and cursor-tracking hover spotlight.
// Supports SolidCyan (primary timing/bars) and SubtleGlass (calm inline switches).
// ==============================================================================
class BacklitSegmentBar final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    enum class Style
    {
        SolidAccent, // Luminous frosted electric-cyan pill (dark AAA ink)
        SubtleGlass  // Whisper-quiet tinted glass pill (cyan/white ink) for secondary switches
    };

    BacklitSegmentBar(std::vector<juce::String> labels,
                      juce::Colour activeColour = colours::accent,
                      Style style = Style::SolidAccent,
                      bool useMonoLabels = false);

    void setSelectedIndex(int index, bool animate = true);
    int getSelectedIndex() const noexcept { return selectedIndex_; }
    void setActiveColour(juce::Colour c);
    void setSegmentLabel(int index, const juce::String& label);
    void setBarEnabled(bool enabled);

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
    Style style_ = Style::SolidAccent;
    bool useMonoLabels_ = false;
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
// AnimatedActionButton - Modern hardware CTA button with smooth 60 FPS hover
// bloom, tactile press depth, optional pure-vector icon, optional periodic
// diagonal glass sheen, and optional live inline rendering progress bar fill.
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
    void setSubtitle(const juce::String& subtitle);
    void setIcon(IconDrawFn drawFn);
    // progress01 in [0..1] shows live rendering fill inside button; < 0 disables it.
    void setProgressFill(float progress01);

    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accentColour_ { colours::borderLight };
    juce::Colour textColour_ { colours::textPrimary };
    juce::String subtitle_;
    bool heroFilled_ = false;
    bool showSheen_ = false;
    float progressFill_ = -1.0f;
    IconDrawFn iconFn_;

    float hoverAnim_ = 0.0f;
    float pressAnim_ = 0.0f;
    float sheenCycle_ = 0.0f;
    float progShimmer_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnimatedActionButton)
};

// ==============================================================================
// HeroIntensityOrb - Iconic circular centerpiece control combining:
//   - Outer concentric live stereo audio halo meter (driven by PreviewPlayer)
//   - 41-tick precision radial crown + glowing electric-cyan 270-deg power arc
//   - Sculpted concave obsidian-glass center dial with glowing tabular readout
//   - Double-click reset + concentric ripple halo + right-click context menu
//   - ZERO mouse-click blue stroked focus circle!
// ==============================================================================
class HeroIntensityOrb final : public juce::Component
{
public:
    using PresetValueFn = SliderContextMenu::PresetValueFn;

    explicit HeroIntensityOrb(PresetValueFn presetValueGetter = {});

    void setValueSilently(double percent0To100, bool animate = true);
    void setOrbEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> percent0To100);
    void setLastTruePeak(std::optional<double> truePeakDbtp);
    void setRenderProgress(bool rendering, double progress0To1);
    void triggerResetRipple();

    float getAnimNorm() const noexcept { return animNorm_; }
    float getDragAmount() const noexcept { return dragAnim_; }
    float getHoverAmount() const noexcept { return hoverAnim_; }

    // Advances motorized sweep, live stereo audio halo ballistics, hover/drag & ripple.
    bool tickAnimation(float livePeakL, float livePeakR, bool isPlaying, float dtSec);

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

    std::optional<float> presetNorm_;
    std::optional<double> lastTruePeakDbtp_;

    // Integrated live stereo audio halo ballistics
    float haloL_ = 0.0f;
    float haloR_ = 0.0f;
    float haloPeak_ = 0.0f;
    float haloHoldTimer_ = 0.0f;
    bool playing_ = false;
    bool rendering_ = false;
    float renderProg_ = 0.0f;
    float renderPulse_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeroIntensityOrb)
};

} // namespace riseit::ui
