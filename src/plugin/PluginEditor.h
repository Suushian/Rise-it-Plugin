#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <memory>

namespace riseit
{

// Reusable external file drag card for single and batch WAV drag-out spikes.
class ExternalDragCard final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    ExternalDragCard(juce::String titleText, juce::String subtitleText, bool primaryStyle);

    void setFiles(const juce::StringArray& files);
    void setReady(bool isReady, const juce::String& updatedTitle = {}, const juce::String& updatedSubtitle = {});
    bool isReady() const noexcept { return ready_; }

    std::function<void(const juce::StringArray&)> onDragStarted;
    std::function<void(bool)> onDragFinished;

    void paint(juce::Graphics& g) override;
    void mouseEnter(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    juce::String title_;
    juce::String subtitle_;
    juce::StringArray files_;
    bool primary_ = true;
    bool ready_ = false;
    bool hovered_ = false;
    bool dragging_ = false;
    bool dragDispatched_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExternalDragCard)
};

// Minimal dark English-only Phase 0 spike UI (AD-11).
class RiseItAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         public juce::FileDragAndDropTarget,
                                         private juce::Timer
{
public:
    explicit RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef);
    ~RiseItAudioProcessorEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    // FileDragAndDropTarget (Explorer drag-in spike).
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int posX, int posY) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int posX, int posY) override;

private:
    void timerCallback() override;
    void openBrowseDialog();
    void inspectInputFile(const juce::File& file, const juce::String& sourceTag);
    void generateSpikeFiles();
    void updateBarButtons();
    void markSpikeStale(const juce::String& reason);
    void appendLog(const juce::String& line);
    void copyReportToClipboard();
    static bool hasSupportedAudioExtension(const juce::File& file);

    RiseItAudioProcessor& processor_;
    juce::AudioFormatManager formatManager_;
    std::unique_ptr<juce::FileChooser> fileChooser_;

    // State
    bool fileDragHover_ = false;
    bool spikeReady_ = false;
    bool spikeStale_ = false;
    double lastRenderedBpm_ = kDefaultBpm;
    int lastRenderedBars_ = 4;
    int lastSyncedBars_ = 4;
    juce::File exportDir_;
    juce::File singleSpikeFile_;
    juce::StringArray batchSpikeFiles_;
    juce::String droppedSummary_ { "No file loaded yet. Drop a WAV/AIFF/FLAC/MP3 from Windows Explorer or click Browse." };
    juce::String statusLine_ { "Status: Ready to generate Phase 0 spike WAVs." };
    juce::StringArray eventLog_;

    // Controls
    juce::TextButton browseButton_ { "Browse..." };
    std::array<juce::TextButton, 3> barButtons_; // 1, 2, 4 bars for quick spike testing
    juce::TextButton generateButton_ { "Generate Spike WAVs" };
    juce::TextButton revealButton_ { "Reveal in Explorer" };
    juce::TextButton copyLogButton_ { "Copy Spike Log" };

    ExternalDragCard singleDragCard_ { "Drag 1 WAV to Playlist", "Generate spike files first", true };
    ExternalDragCard batchDragCard_ { "Drag 3 WAVs to Playlist (Batch)", "Tests FL Studio 26 multi-file drop", false };
    std::array<std::unique_ptr<ExternalDragCard>, 3> batchItemCards_;

    juce::TextEditor logView_;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow_;

    // Layout rects cached for paint()
    juce::Rectangle<int> dropZoneRect_;
    juce::Rectangle<int> headerRect_;
    juce::Rectangle<int> statusRect_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessorEditor)
};

} // namespace riseit
