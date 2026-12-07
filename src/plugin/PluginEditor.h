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

// Labeled rotary macro knob with numeric readout and double-click reset.
class MacroKnob final : public juce::Component
{
public:
    using FormatFn = std::function<juce::String(double)>;

    MacroKnob(const juce::String& labelText,
              double minVal,
              double maxVal,
              double step,
              double defaultVal,
              FormatFn formatter,
              const juce::String& tooltipText);

    void setValueSilently(double value);
    void setKnobEnabled(bool enabled);

    std::function<void(double)> onValueChanged;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::String labelText_;
    FormatFn formatter_;
    juce::Slider slider_;
    juce::Label valueLabel_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MacroKnob)
};

// Phase 2 minimal dark English-only VST3 Editor (AD-11, AD-12, 04-ux-spec.md).
class RiseItAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         public juce::FileDragAndDropTarget,
                                         private juce::Timer
{
public:
    explicit RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef);
    ~RiseItAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int posX, int posY) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int posX, int posY) override;

private:
    void timerCallback() override;
    void syncUiFromProcessor(bool force = false);
    void openBrowseDialog();
    void revealExportsInExplorer();
    void updateSegmentedStyles();
    void updateActionBar();
    static bool hasSupportedAudioExtension(const juce::File& file);

    RiseItAudioProcessor& processor_;
    ui::RiseItLookAndFeel lookAndFeel_;

    UiStateSnapshot snapshot_;
    std::uint64_t lastRevision_ = 0;
    bool advancedOpen_ = false;
    bool previewSourceOverride_ = false;
    bool lastPreviewPlaying_ = false;
    bool isDraggingOut_ = false;

    std::unique_ptr<juce::FileChooser> fileChooser_;

    // Header controls
    juce::Slider bpmSlider_;
    juce::TextButton bpmSyncBtn_ { "Sync" };
    VectorIconButton settingsBtn_;

    // Waveform + file actions
    ui::WaveformView waveformView_;
    juce::TextButton browseBtn_ { "Browse" };
    juce::TextButton clearBtn_ { "Clear" };

    // Structure bar
    std::array<juce::TextButton, 5> barButtons_;   // 1, 2, 4, 8, 16
    juce::TextButton modeStretchBtn_ { "Stretch" };
    juce::TextButton modeTapeBtn_ { "Tape" };
    juce::TextButton endCutBtn_ { "Cut" };
    juce::TextButton endRingBtn_ { "Ring" };
    juce::Slider tailSlider_;
    std::array<juce::TextButton, 3> batchButtons_; // 1, 3, 5

    // Primary sound macros (Phase 2 active DSP controls)
    juce::Slider intensitySlider_;
    juce::Label intensityValLabel_;
    std::unique_ptr<MacroKnob> pitchKnob_;
    std::unique_ptr<MacroKnob> filterKnob_;
    std::unique_ptr<MacroKnob> resonanceKnob_;
    std::unique_ptr<MacroKnob> levelKnob_;

    // Expandable Advanced drawer
    juce::TextButton advancedToggleBtn_ { "Advanced [+]" };
    juce::ComboBox curveBox_;
    juce::Slider bendSlider_;
    juce::Slider hpStartSlider_;
    juce::Slider hpEndSlider_;
    juce::Slider lpStartSlider_;
    juce::Slider lpEndSlider_;
    juce::Slider seedSlider_;
    juce::TextButton seedRandBtn_ { "Rand" };

    // Batch variation selector strip (visible when Ready & batchCount > 1)
    std::array<juce::TextButton, 5> varSelectBtns_;
    ui::ExternalDragButton varSingleDragBtn_ { "Drag Selected", "", true };

    // Workflow action bar
    juce::TextButton previewBtn_ { "Preview Source" };
    juce::TextButton previewSrcToggleBtn_ { "Src" };
    juce::TextButton renderBtn_ { "Render" };
    ui::ExternalDragButton dragOutBtn_ { "Drag WAV to Playlist", "Load a sample first", false };
    VectorIconButton revealBtn_;

    // Settings overlay (non-modal)
    ui::SettingsOverlay settingsOverlay_;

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
