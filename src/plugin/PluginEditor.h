#pragma once

#include "plugin/PluginProcessor.h"
#include "ui/ExternalDragButton.h"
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

// Minimal vector-icon button (gear / folder) avoiding non-ASCII emoji glyphs.
class VectorIconButton final : public juce::Button
{
public:
    using DrawFn = std::function<void(juce::Graphics&, juce::Rectangle<float>, juce::Colour)>;

    VectorIconButton(const juce::String& name, DrawFn drawFn);

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    DrawFn drawFn_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VectorIconButton)
};

// Minimal toggle button with pure-vector expand/collapse chevron (for Advanced drawer).
class ChevronToggleButton final : public juce::Button
{
public:
    explicit ChevronToggleButton(const juce::String& label);

    void setExpanded(bool expanded);
    bool isExpanded() const noexcept { return expanded_; }

    void paintButton(juce::Graphics& g,
                     bool shouldDrawButtonAsHighlighted,
                     bool shouldDrawButtonAsDown) override;

private:
    juce::String label_;
    bool expanded_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChevronToggleButton)
};

// Labeled rotary macro knob with numeric readout, double-click reset,
// optional preset reference tick, and right-click Reset / Copy context menu.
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

    void setValueSilently(double value);
    void setKnobEnabled(bool enabled);
    void setPresetReferenceValue(std::optional<double> presetValue);

    std::function<void(double)> onValueChanged;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::String labelText_;
    FormatFn formatter_;
    juce::Slider slider_;
    juce::Label valueLabel_;
    // Declared AFTER slider_ so destructor detaches MouseListener safely first.
    ui::SliderContextMenu contextMenu_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroKnob)
};

// Minimal dark English-only VST3 Editor (AD-11, AD-12, 04-ux-spec.md).
// Top-level controls strictly match 04-ux-spec.md:
//   - 7 sound macros (Intensity bar + Pitch, Stutter, Filter, Space, Width, Level)
//   - 4 compact structure switches (Bars, Mode, End, Noise)
//   - Header Preset menu (12 factory presets + User preset Save/Load)
//   - Full keyboard shortcuts, WCAG AA contrast, right-click Reset/Copy menus,
//     and DPI scale multiplier support (100% / 125% / 150% / 200%).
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
    void rebuildPresetMenu();
    void handlePresetSelection();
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
    void revealExportsInExplorer();
    void updateSegmentedStyles();
    void updateActionBar();
    static bool hasSupportedAudioExtension(const juce::File& file);
    static bool isTextInputFocused();

    static constexpr int kPresetFactoryBaseId = 100;
    static constexpr int kPresetUserBaseId = 1000;
    static constexpr int kPresetSaveActionId = 9001;
    static constexpr int kPresetLoadActionId = 9002;
    static constexpr int kDefaultWidth = 836;
    static constexpr int kMinWidth = 768;
    static constexpr int kCollapsedHeight = 556;
    static constexpr int kExpandedHeight = 716;
    static constexpr int kMinCollapsedHeight = 516;
    static constexpr int kMinExpandedHeight = 676;

    RiseItAudioProcessor& processor_;
    ui::RiseItLookAndFeel lookAndFeel_;

    UiStateSnapshot snapshot_;
    std::uint64_t lastRevision_ = 0;
    bool advancedOpen_ = false;
    bool previewSourceOverride_ = false;
    bool lastPreviewPlaying_ = false;
    bool isDraggingOut_ = false;
    bool updatingPresetBox_ = false;

    float hostScale_ = 1.0f;
    float userScale_ = 1.0f;
    bool applyingScale_ = false;

    std::vector<juce::File> userPresetFiles_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    // Header controls
    juce::ComboBox presetBox_;
    juce::Slider bpmSlider_;
    juce::TextButton bpmSyncBtn_ { "Sync" };
    VectorIconButton settingsBtn_;

    // Waveform + file actions
    ui::WaveformView waveformView_;
    juce::TextButton browseBtn_ { "Browse" };
    juce::TextButton clearBtn_ { "Clear" };

    // Structure bar (4 compact switches: Bars, Mode, End [+Tail], Noise)
    std::array<juce::TextButton, 5> barButtons_; // 1, 2, 4, 8, 16
    juce::TextButton modeStretchBtn_ { "Stretch" };
    juce::TextButton modeTapeBtn_ { "Tape" };
    juce::TextButton endCutBtn_ { "Cut" };
    juce::TextButton endRingBtn_ { "Ring" };
    juce::Slider tailSlider_;
    juce::TextButton noiseToggleBtn_ { "Off" };

    // Primary sound macros (7 controls total per 04-ux-spec.md)
    juce::Slider intensitySlider_;
    juce::Label intensityValLabel_;
    std::unique_ptr<MacroKnob> pitchKnob_;
    std::unique_ptr<MacroKnob> stutterKnob_;
    std::unique_ptr<MacroKnob> filterKnob_;
    std::unique_ptr<MacroKnob> spaceKnob_;
    std::unique_ptr<MacroKnob> widthKnob_;
    std::unique_ptr<MacroKnob> levelKnob_;

    // Strip controls (Advanced chevron toggle + compact Batch 1x/3x/5x)
    ChevronToggleButton advancedToggleBtn_ { "Advanced" };
    std::array<juce::TextButton, 3> batchButtons_; // 1, 3, 5

    // Expandable Advanced drawer (3 organized rows with visual group dividers)
    // Row 1: Curve, Bend, Pitch Start, Resonance, Seed + Rand
    juce::ComboBox curveBox_;
    juce::Slider bendSlider_;
    juce::Slider pitchStartSlider_;
    juce::Slider resonanceSlider_;
    juce::Slider seedSlider_;
    juce::TextButton seedRandBtn_ { "Rand" };

    // Row 2: HP Start/End, LP Start/End, Stutter Max Rate, Stutter Source
    juce::Slider hpStartSlider_;
    juce::Slider hpEndSlider_;
    juce::Slider lpStartSlider_;
    juce::Slider lpEndSlider_;
    juce::ComboBox stutterRateBox_;
    juce::TextButton stutterSrcBtn_ { "Moving" };

    // Row 3: Noise Type/Amount, Space Balance, Reverb Decay, Delay Div, Delay FB, Low-End Mono
    juce::TextButton noiseTypeBtn_ { "White" };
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
    juce::TextButton previewBtn_ { "Preview Source" };
    juce::TextButton previewSrcToggleBtn_ { "Src" };
    juce::TextButton renderBtn_ { "Render" };
    ui::ExternalDragButton dragOutBtn_ { "Drag WAV to Playlist", "Load a sample first", false };
    VectorIconButton revealBtn_;

    // Inline status-bar recovery button visible in Error state (04-ux-spec.md)
    juce::TextButton errorActionBtn_ { "Retry" };

    // Settings overlay (non-modal)
    ui::SettingsOverlay settingsOverlay_;

    // Declared AFTER all sliders so MouseListeners detach before sliders destruct.
    std::vector<std::unique_ptr<ui::SliderContextMenu>> sliderMenus_;

    // Tooltip window kept last in z-order
    std::unique_ptr<juce::TooltipWindow> tooltipWindow_;

    // Cached layout rectangles for paint()
    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> structureRect_;
    juce::Rectangle<int> macroCardRect_;
    juce::Rectangle<int> advancedRect_;
    juce::Rectangle<int> batchRowRect_;
    juce::Rectangle<int> progressBarRect_;
    juce::Rectangle<int> statusRect_;
    juce::Rectangle<int> infoStripRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessorEditor)
};

} // namespace riseit
