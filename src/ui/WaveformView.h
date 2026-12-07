#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/SourceManager.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace riseit::ui
{

// Interactive dark waveform viewer with draggable Start/End region handles,
// drop-zone empty state, double-click region reset, and live preview playhead.
class WaveformView final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    WaveformView();

    void setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                   const dsp::SourceMetadata& meta);
    void clearSource();
    void setRegion(double startSec, double endSec);
    void setFileDragHover(bool hovering);
    // normalizedPos in [0..1], or < 0 when stopped.
    void setPlayhead(double normalizedPos, bool isRenderedOutput);

    std::function<void(double startSec, double endSec)> onRegionChanged;
    std::function<void()> onBrowseRequested;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;

private:
    enum class DragHandle
    {
        None,
        Start,
        End,
        Body
    };

    void rebuildPeaks();
    juce::Rectangle<float> getWaveRect() const;
    float secToX(double sec) const;
    double xToSec(float x) const;
    DragHandle hitTestHandle(juce::Point<float> pos) const;

    std::shared_ptr<const dsp::StereoAudioBuffer> source_;
    juce::String badgeText_;
    double durationSec_ = 0.0;
    double regionStartSec_ = 0.0;
    double regionEndSec_ = 0.0;
    std::vector<dsp::WaveformBucket> peaks_;

    bool fileDragHover_ = false;
    double playheadNorm_ = -1.0;
    bool playheadIsRendered_ = false;

    DragHandle activeHandle_ = DragHandle::None;
    DragHandle hoverHandle_ = DragHandle::None;
    double bodyDragOffsetStart_ = 0.0;
    double bodyDragSpan_ = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformView)
};

} // namespace riseit::ui
