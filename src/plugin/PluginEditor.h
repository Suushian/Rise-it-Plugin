#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/ExternalDragButton.h"
#include "ui/HardwareWidgets.h"
#include "ui/PresetBrowserOverlay.h"
#include "ui/SettingsOverlay.h"
#include "ui/Theme.h"
#include "ui/WaveformView.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace riseit
{

// Minimal pure-vector icon button with smooth 60 FPS hover bloom, press depth,
// and optional rotation animation (prev/next chevrons, rotating Settings gear,
// re-render refresh arrow, reveal folder, clear close).
class VectorIconButton final : public juce::Button
{
public:
    using DrawFn = std::function<void(juce::Graphics&, juce::Rectangle<float>, juce::Colour, float)>;

    VectorIconButton(const juce::String& name, DrawFn drawFn);

    void setRotationAngles(float hoverRad, float toggledRad) noexcept;
    void setSubtleFrameless(bool frameless) noexcept { frameless_ = frameless; repaint(); }
    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    DrawFn drawFn_;
    bool frameless_ = false;
    float hoverAnim_ = 0.0f;
    float pressAnim_ = 0.0f;
    float angleAnim_ = 0.0f;
    float hoverAngleRad_ = 0.0f;
    float toggledAngleRad_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VectorIconButton)
};

// Header floating Preset selector pill opening the 3-column PresetBrowserOverlay,
// featuring smooth directional text slide-fade transitions on [<] / [>].
class PresetPillButton final : public juce::Button
{
public:
    PresetPillButton();

    void setPresetDisplay(const juce::String& name,
                          const juce::String& category,
                          bool modified,
                          bool browserOpen,
                          int slideDirection = 0);

    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::String name_ { "Vocal Lift" };
    juce::String prevName_;
    juce::String category_ { "Vocal" };
    bool modified_ = false;
    bool browserOpen_ = false;

    float hoverAnim_ = 0.0f;
    float slideAnim_ = 1.0f;
    int slideDir_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetPillButton)
};

// Minimal toggle pill button with smoothly morphing pure-vector expand/collapse chevron.
class ChevronToggleButton final : public juce::Button
{
public:
    explicit ChevronToggleButton(const juce::String& label);

    void setExpanded(bool expanded);
    void setBadgeText(const juce::String& badge);
    bool isExpanded() const noexcept { return expanded_; }
    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::String label_;
    juce::String badge_;
    bool expanded_ = false;
    float hoverAnim_ = 0.0f;
    float expandAnim_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChevronToggleButton)
};

// Sculpted minimalist orbital rotary knob with smooth luminous value arc,
// concave matte-obsidian cap, elevated tabular value pill while hovering/dragging
// (zero blue focus stroke!), reset ripple halo, motorized 60 Hz morphing, and context menu.
class MacroKnob final : public juce::Component
{
public:
    using FormatFn = std::function<juce::String(double)>;
    using PresetValueFn = ui::SliderContextMenu::PresetValueFn;

    MacroKnob(const juce::String& labelText,
              double minVal,
              double maxVal,
              double step,
              double defaultVal,
              FormatFn formatter,
              const juce::String& tooltipText,
              PresetValueFn presetValueGetter = {},
              std::optional<juce::Colour> accentOverride = std::nullopt);

    void setValueSilently(double value, bool animate = true);
    void setKnobEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> presetValue);
    void triggerResetRipple();
    bool tickAnimation(float dtSec);

    float getAnimNorm() const noexcept { return animNorm_; }
    float getHoverAmount() const noexcept { return hoverAnim_; }
    float getDragAmount() const noexcept { return dragAnim_; }
    juce::Point<float> getDialCentreInParent() const noexcept;

    std::function<void(double)> onValueChanged;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::String labelText_;
    double defaultVal_ = 0.0;
    FormatFn formatter_;
    juce::Colour accentCol_ { ui::colours::accent };
    juce::Slider slider_;
    juce::Label valueLabel_;
    // Declared AFTER slider_ so destructor detaches MouseListener safely first.
    ui::SliderContextMenu contextMenu_;

    float animNorm_ = 0.0f;
    float targetNorm_ = 0.0f;
    float hoverAnim_ = 0.0f;
    float dragAnim_ = 0.0f;
    float rippleAnim_ = 0.0f;
    bool rippleActive_ = false;
    bool enabled_ = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroKnob)
};

// ==============================================================================
// RiseItAudioProcessorEditor (v4 - Iconic Orbital Center-Stage Single-Flow UI)
// ==============================================================================
// Ultra-clean, distraction-free boutique layout (AD-11, AD-12, 04-ux-spec.md):
//   - Embedded Orbitron + Oxanium + JetBrains Mono typography (SIL OFL 1.1)
//   - Airy Header: RISEIT mark | < Preset v > | BPM + SYNC + rotating Settings gear
//   - Wide obsidian-glass drop-zone / oscilloscope WaveformView (Replace / x on load)
//   - Single calm timing line: BARS (1 2 4 8 16) + frameless mono clock (00:07.50)
//   - Seamless Orbital Centerpiece Stage (zero nested boxes, zero crosshairs):
//       * Giant central HeroIntensityOrb (with concentric live stereo audio halo)
//       * Left wing:  PITCH (top), STUTTER (outer-mid), FILTER (bottom)
//       * Right wing: SPACE (top), WIDTH (outer-mid), LEVEL (bottom)
//       * Delicate signal-routing constellation arcs reactive to INTENSITY & hover
//   - Whisper-quiet inline switches: Stretch|Tape | Cut|Ring (+tail) | Off|White|Pink | More v
//   - Expandable 3-row Advanced drawer (incl. Batch 1x|3x|5x, Seed, Curves, HP/LP, Space)
//   - Morphing Single-Flow Action Bar: ONE dominant hero CTA (Render -> Drag WAV -> Re-Render)
//   - Quiet minimal single-line Status Bar with breathing LED dot
// ==============================================================================
class RiseItAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         public juce::FileDragAndDropTarget,
                                         private juce::Timer
{
public:
    explicit RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef);
    ~RiseItAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void setScaleFactor(float newScale) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int posX, int posY) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int posX, int posY) override;

private:
    void timerCallback() override;
    void advanceAnimationFrame(double timestampSec, bool fromVBlank);
    void repaintConstellationLink(const MacroKnob& knob);
    void syncUiFromProcessor(bool force = false);
    void refreshPresetDisplay(int slideDirection = 0);
    void stepFactoryPreset(int delta);
    void togglePresetBrowser();
    void toggleAdvancedDrawer();
    void applyUserScalePercent(int scalePercent);
    void updatePresetReferenceTicks();
    std::optional<dsp::RenderParams> getActiveFactoryPresetParams() const;
    void attachContextMenu(juce::Slider& slider,
                           const juce::String& label,
                           double defaultVal,
                           ui::SliderContextMenu::FormatFn formatter = {},
                           ui::SliderContextMenu::PresetValueFn presetGetter = {});
    void openBrowseDialog();
    void openSavePresetDialog();
    void openLoadPresetDialog();
    void openPresetsFolderInExplorer();
    void revealExportsInExplorer();
    void updateActionBar();
    void layoutActionBar();
    void applyMorphParams();
    static bool hasSupportedAudioExtension(const juce::File& file);
    static bool isTextInputFocused();
    static std::filesystem::path getFavoritesFilePath();

    static constexpr int kDefaultWidth = 860;
    static constexpr int kMinWidth = 780;
    static constexpr int kCollapsedHeight = 560;
    static constexpr int kExpandedHeight = 773;
    static constexpr int kMinCollapsedHeight = 516;
    static constexpr int kMinExpandedHeight = 729;

    RiseItAudioProcessor& processor_;
    ui::RiseItLookAndFeel lookAndFeel_;

    UiStateSnapshot snapshot_;
    std::uint64_t lastRevision_ = 0;
    bool hasInitializedSync_ = false;
    bool advancedOpen_ = false;
    float advFadeAnim_ = 0.0f;
    float progressAnim_ = 0.0f;
    float statusPulsePhase_ = 0.0f;
    float prevOrbInteract_ = 0.0f;
    int pendingPresetSlideDir_ = 0;
    double lastFrameSec_ = -1.0;
    double lastVBlankWallSec_ = -1.0;

    bool previewSourceOverride_ = false;
    bool lastPreviewPlaying_ = false;
    bool isDraggingOut_ = false;

    // Preset Morphing (FR-44): interpolate between two factory presets.
    float morphPercent_ = 0.0f;          // 0..100, 0 = preset A, 100 = preset B
    int presetAIndex_ = 0;               // factory preset index for morph source A
    int presetBIndex_ = 1;               // factory preset index for morph target B
    bool morphActive_ = false;           // true when morphPercent > 0
    juce::Slider morphSlider_;
    ui::BacklitSegmentBar morphModeBar_ { { "Off", "A", "Blend", "B" }, ui::colours::accent,
                                          ui::BacklitSegmentBar::Style::SubtleGlass, false };

    float hostScale_ = 1.0f;
    float userScale_ = 1.0f;
    bool applyingScale_ = false;

    std::vector<juce::File> userPresetFiles_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    // Header controls
    VectorIconButton presetPrevBtn_;
    PresetPillButton presetPillBtn_;
    VectorIconButton presetNextBtn_;
    juce::Slider bpmSlider_;
    juce::TextButton bpmSyncBtn_ { "SYNC" };
    VectorIconButton settingsBtn_;

    // Wide oscilloscope drop-zone + floating Replace / Clear (only visible when Loaded)
    ui::WaveformView waveformView_;
    juce::TextButton browseBtn_ { "Replace" };
    VectorIconButton clearBtn_;

    // Single calm timing line: BARS (1|2|4|8|16)
    ui::BacklitSegmentBar barsBar_;

    // Centerpiece Hero INTENSITY orb (with integrated live stereo audio halo meter)
    std::unique_ptr<ui::HeroIntensityOrb> intensityOrb_;

    // 6 Orbital satellite knobs (Left wing: PITCH, STUTTER, FILTER | Right wing: SPACE, WIDTH, LEVEL)
    std::unique_ptr<MacroKnob> pitchKnob_;
    std::unique_ptr<MacroKnob> stutterKnob_;
    std::unique_ptr<MacroKnob> filterKnob_;
    std::unique_ptr<MacroKnob> spaceKnob_;
    std::unique_ptr<MacroKnob> widthKnob_;
    std::unique_ptr<MacroKnob> levelKnob_;

    // Whisper-quiet inline switch strip
    ui::BacklitSegmentBar modeBar_;
    ui::BacklitSegmentBar endBar_;
    juce::Slider tailSlider_;
    ui::BacklitSegmentBar noiseBar_;
    ChevronToggleButton advancedToggleBtn_ { "More" };

    // Expandable Advanced drawer (4 organized rows: Reverse-Reverb Base + Curve/Filter/Space)
    juce::Slider sliceSecSlider_;
    juce::Slider revToneSlider_;
    juce::Slider revShimmerSlider_;
    juce::Slider revDensitySlider_;
    juce::TextButton skipSilenceBtn_ { "Skip Silence" };

    juce::ComboBox curveBox_;
    juce::Slider bendSlider_;
    juce::Slider pitchStartSlider_;
    juce::Slider resonanceSlider_;
    ui::BacklitSegmentBar batchBar_;
    juce::Slider seedSlider_;
    juce::TextButton seedRandBtn_ { "Rand" };

    juce::Slider hpStartSlider_;
    juce::Slider hpEndSlider_;
    juce::Slider lpStartSlider_;
    juce::Slider lpEndSlider_;
    juce::ComboBox stutterRateBox_;
    juce::TextButton stutterSrcBtn_ { "Moving" };

    juce::Slider noiseAmtSlider_;
    juce::Slider spaceBalSlider_;
    juce::Slider reverbDecaySlider_;
    juce::ComboBox delayDivBox_;
    juce::Slider delayFbSlider_;
    juce::TextButton monoSafetyBtn_ { "Mono <120Hz" };

    // Batch variation selector strip (visible ONLY when Ready & batchCount > 1)
    std::array<juce::TextButton, 5> varSelectBtns_;
    ui::ExternalDragButton varSingleDragBtn_ { "Drag Selected", "", true };

    // Morphing Single-Flow Action Bar
    ui::AnimatedActionButton previewBtn_ { "Preview" };
    juce::TextButton previewSrcToggleBtn_ { "Src" };
    ui::AnimatedActionButton renderBtn_ { "Render Riser" };
    ui::ExternalDragButton dragOutBtn_ { "Drag WAV to Playlist", "", false };
    VectorIconButton reRenderIconBtn_;
    VectorIconButton revealBtn_;

    // Non-modal animated overlays
    ui::PresetBrowserOverlay presetBrowser_;
    ui::SettingsOverlay settingsOverlay_;

    // Declared AFTER all sliders so MouseListeners detach safely before sliders destruct.
    std::vector<std::unique_ptr<ui::SliderContextMenu>> sliderMenus_;

    // Hardware display VBlank sync (DXGI WaitForVBlank -> native 60/120/144/240 Hz,
    // phase-locked directly before Direct2D presentation). Reset first in dtor.
    std::unique_ptr<juce::VBlankAttachment> vblankAttachment_;

    // Tooltip window kept last in z-order (transparent rounded obsidian glass + VBlank fade-in)
    std::unique_ptr<juce::TooltipWindow> tooltipWindow_;
    bool wasTooltipVisible_ = false;
    float tooltipFadeAnim_ = 0.0f;
    juce::Rectangle<int> lastTooltipBounds_;

    // Cached layout rectangles for paint()
    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> timingRowRect_;
    juce::Rectangle<int> barsLabelRect_;
    juce::Rectangle<int> clockInfoRect_;
    juce::Rectangle<int> stageRect_;
    juce::Rectangle<int> switchRowRect_;
    juce::Rectangle<int> advancedRect_;
    juce::Rectangle<int> batchRowRect_;
    juce::Rectangle<int> dividerRect_;
    juce::Rectangle<int> actionBarRect_;
    juce::Rectangle<int> statusRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessorEditor)
};

} // namespace riseit
