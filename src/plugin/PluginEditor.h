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
// and optional rotation animation (used for prev/next chevrons, rotating Settings gear, folder).
class VectorIconButton final : public juce::Button
{
public:
    using DrawFn = std::function<void(juce::Graphics&, juce::Rectangle<float>, juce::Colour, float)>;

    VectorIconButton(const juce::String& name, DrawFn drawFn);

    // Optional rotation range (radians) on hover / toggle state (e.g. Settings gear).
    void setRotationAngles(float hoverRad, float toggledRad) noexcept;
    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    DrawFn drawFn_;
    float hoverAnim_ = 0.0f;
    float pressAnim_ = 0.0f;
    float angleAnim_ = 0.0f;
    float hoverAngleRad_ = 0.0f;
    float toggledAngleRad_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VectorIconButton)
};

// Header clickable Preset selector pill opening the 3-column PresetBrowserOverlay,
// featuring smooth directional text slide-fade transitions when stepping presets.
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
    bool isExpanded() const noexcept { return expanded_; }
    bool tickAnimation(float dtSec);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::String label_;
    bool expanded_ = false;
    float hoverAnim_ = 0.0f;
    float expandAnim_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChevronToggleButton)
};

// Sculpted 3D hardware rotary knob with 29-dot luminous LED ring, concave brushed top dish,
// soft cast shadow, elevated value readout pill while dragging (zero blue focus stroke!),
// reset/preset ripple halo, smooth 60 FPS motorized morphing, and right-click context menu.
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
              PresetValueFn presetValueGetter = {});

    void setValueSilently(double value, bool animate = true);
    void setKnobEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> presetValue);
    void triggerResetRipple();
    bool tickAnimation(float dtSec);

    std::function<void(double)> onValueChanged;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::String labelText_;
    double defaultVal_ = 0.0;
    FormatFn formatter_;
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

// Flagship ultra-minimal obsidian-navy English-only VST3 Editor (v3; AD-11, AD-12, 04-ux-spec.md).
// Layout:
//   - Header: brand mark, prev/next + animated Preset pill, BPM pill, Sync, rotating Settings gear
//   - Top glass oscilloscope WaveformView (Peak+RMS + smoothly morphed dual Pitch/Filter curves)
//   - Backlit gliding BARS (1|2|4|8|16) & BATCH (1x|3x|5x) LED strips + frameless floating clock
//   - Asymmetric 3-column Control Deck (clean negative space, zero interior crosshair clutter):
//       * Left: Hero INTENSITY stadium-pill capsule (dynamic 7-seg LED + sculpted Big Knob)
//       * Center: 2x3 sculpted hardware rotary knobs (PITCH, STUTTER, FILTER / SPACE, WIDTH, LEVEL)
//       * Right: Backlit MODE, END (+TAIL), NOISE strips + recessed live analog VU Meter
//   - Minimal utility strip (Advanced toggle + live Preset DNA tag chips)
//   - Smoothly revealed 3-row Advanced drawer + optional Batch variation strip (#1..#5)
//   - Action Bar (AnimatedActionButton Preview/Render with icons & sheen, Drag WAV card, Reveal)
//   - Frosted bottom Status Bar with breathing LED dot, state pill, inline Error recovery button
//   - Non-modal animated 3-column PresetBrowserOverlay & SettingsOverlay (with keycap shortcuts)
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
    static bool hasSupportedAudioExtension(const juce::File& file);
    static bool isTextInputFocused();
    static std::filesystem::path getFavoritesFilePath();

    static constexpr int kDefaultWidth = 940;
    static constexpr int kMinWidth = 840;
    static constexpr int kCollapsedHeight = 624;
    static constexpr int kExpandedHeight = 788;
    static constexpr int kMinCollapsedHeight = 568;
    static constexpr int kMinExpandedHeight = 732;

    RiseItAudioProcessor& processor_;
    ui::RiseItLookAndFeel lookAndFeel_;

    UiStateSnapshot snapshot_;
    std::uint64_t lastRevision_ = 0;
    bool hasInitializedSync_ = false;
    bool advancedOpen_ = false;
    float advFadeAnim_ = 0.0f;
    float progressAnim_ = 0.0f;
    float progressShimmer_ = 0.0f;
    float statusPulsePhase_ = 0.0f;
    int pendingPresetSlideDir_ = 0;
    std::int64_t lastTickMs_ = 0;

    bool previewSourceOverride_ = false;
    bool lastPreviewPlaying_ = false;
    bool isDraggingOut_ = false;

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

    // Waveform oscilloscope + floating file buttons
    ui::WaveformView waveformView_;
    juce::TextButton browseBtn_ { "Browse" };
    juce::TextButton clearBtn_ { "Clear" };

    // Top backlit structure bars
    ui::BacklitSegmentBar barsBar_;
    ui::BacklitSegmentBar batchBar_;

    // Left hero column: INTENSITY stadium-pill capsule (7-seg LED + Big Knob)
    std::unique_ptr<ui::IntensityCapsule> intensityCapsule_;

    // Center 2x3 sculpted hardware rotary knobs
    std::unique_ptr<MacroKnob> pitchKnob_;
    std::unique_ptr<MacroKnob> stutterKnob_;
    std::unique_ptr<MacroKnob> filterKnob_;
    std::unique_ptr<MacroKnob> spaceKnob_;
    std::unique_ptr<MacroKnob> widthKnob_;
    std::unique_ptr<MacroKnob> levelKnob_;

    // Right hardware switch & live VU meter column
    ui::BacklitSegmentBar modeBar_;
    ui::BacklitSegmentBar endBar_;
    juce::Slider tailSlider_;
    ui::BacklitSegmentBar noiseBar_;
    ui::MiniVuMeter vuMeter_;

    // Drawer toggle strip
    ChevronToggleButton advancedToggleBtn_ { "Advanced" };

    // Expandable Advanced drawer (3 organized rows with visual group dividers)
    juce::ComboBox curveBox_;
    juce::Slider bendSlider_;
    juce::Slider pitchStartSlider_;
    juce::Slider resonanceSlider_;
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

    // Batch variation selector strip (visible when Ready & batchCount > 1)
    std::array<juce::TextButton, 5> varSelectBtns_;
    ui::ExternalDragButton varSingleDragBtn_ { "Drag Selected", "", true };

    // Workflow action bar
    ui::AnimatedActionButton previewBtn_ { "Preview Source" };
    juce::TextButton previewSrcToggleBtn_ { "Src" };
    ui::AnimatedActionButton renderBtn_ { "Render Riser" };
    ui::ExternalDragButton dragOutBtn_ { "Drag WAV to Playlist", "Load a sample first", false };
    VectorIconButton revealBtn_;

    // Inline status-bar recovery button visible in Error state (04-ux-spec.md)
    juce::TextButton errorActionBtn_ { "Retry" };

    // Non-modal animated overlays
    ui::PresetBrowserOverlay presetBrowser_;
    ui::SettingsOverlay settingsOverlay_;

    // Declared AFTER all sliders so MouseListeners detach safely before sliders destruct.
    std::vector<std::unique_ptr<ui::SliderContextMenu>> sliderMenus_;

    // Tooltip window kept last in z-order
    std::unique_ptr<juce::TooltipWindow> tooltipWindow_;

    // Cached layout rectangles for paint()
    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> stripBarRect_;
    juce::Rectangle<int> deckLeftRect_;
    juce::Rectangle<int> deckCenterRect_;
    juce::Rectangle<int> deckRightRect_;
    juce::Rectangle<int> modeLabelRect_;
    juce::Rectangle<int> endLabelRect_;
    juce::Rectangle<int> tailLabelRect_;
    juce::Rectangle<int> noiseLabelRect_;
    juce::Rectangle<int> utilityStripRect_;
    juce::Rectangle<int> advancedRect_;
    juce::Rectangle<int> batchRowRect_;
    juce::Rectangle<int> progressBarRect_;
    juce::Rectangle<int> actionBarRect_;
    juce::Rectangle<int> statusRect_;
    juce::Rectangle<int> clockInfoRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessorEditor)
};

} // namespace riseit
