#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/Curves.h"
#include "dsp/SourceManager.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace riseit::ui
{

// Luminous dark obsidian oscilloscope waveform viewer featuring:
// - Subtle coordinate synth grid inside a recessed glass viewport
// - Dual-layer glowing Peak + bright RMS core bars with soft cyan under-bloom
// - Dual glowing curve overlays: Pitch trajectory (cyan) + Filter sweep (coral)
// - Laser Start / End / Body trim region handles with animated hover glow & time pills
// - Animated rendering scanline shimmer + live playhead beam with trailing sweep
// - Keyboard region editing (Left/Right, Alt+Left/Right, Shift step, R/Home reset)
// - Right-click context menu (Reset / Preview Source / Browse / Clear)
class WaveformView final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    WaveformView();

    void setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                   const dsp::SourceMetadata& meta);
    void clearSource();
    void setRegion(double startSec, double endSec);
    void setCurvePreview(dsp::CurveType curve,
                         double bend,
                         double intensity,
                         double filterAmount = 0.5,
                         double pitchEndSemitones = 12.0);
    void setRenderingState(bool rendering, double progress0To1);
    void setFileDragHover(bool hovering);
    // normalizedPos in [0..1], or < 0 when stopped.
    void setPlayhead(double normalizedPos, bool isRenderedOutput);

    // Advances smooth handle hover glow & rendering scanline shimmer; returns true if dirty.
    bool tickAnimation(float dtSec);

    std::function<void(double startSec, double endSec)> onRegionChanged;
    std::function<void()> onBrowseRequested;
    std::function<void()> onClearRequested;
    std::function<void()> onPreviewSourceRequested;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    enum class DragHandle
    {
        None,
        Start,
        End,
        Body
    };

    void rebuildPeaks();
    void showContextMenu(juce::Point<int> screenPos);
    void resetRegionAndNotify();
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

    dsp::CurveType curveType_ = dsp::CurveType::Exponential;
    double curveBend_ = 0.0;
    double curveIntensity_ = 0.8;
    double filterAmount_ = 0.5;
    double pitchEndSemitones_ = 12.0;

    bool rendering_ = false;
    double renderProg_ = 0.0;
    float shimmerPhase_ = 0.0f;
    float startHoverAnim_ = 0.0f;
    float endHoverAnim_ = 0.0f;
    float dropHoverAnim_ = 0.0f;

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
