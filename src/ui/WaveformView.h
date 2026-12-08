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

// Ultra-minimal dark obsidian oscilloscope waveform viewer (v3):
// - Delicate synth coordinate grid inside a recessed sapphire-glass bezel
// - Smooth entrance bloom when a new audio sample is loaded
// - Gentle breathing animated equalizer wave in Empty state + marching-ants drag border
// - Dual-layer glowing Peak + electric RMS core bars with playhead-local reactive glow
// - Smoothly morphed dual glowing curves: Pitch (cyan) + Filter (coral)
// - Minimalist color-dot legend + floating Start/End timestamp pills
// - Laser trim handles with animated hover bloom + rendering scanline shimmer
class WaveformView final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    WaveformView();

    void setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                   const dsp::SourceMetadata& meta);
    void clearSource();
    void setRegion(double startSec, double endSec);
    void setAutoSliceSettings(double sliceSec, bool skipLeadingSilence);
    void setCurvePreview(dsp::CurveType curve,
                         double bend,
                         double intensity,
                         double filterAmount = 0.5,
                         double pitchEndSemitones = 12.0,
                         bool animate = true);
    void setRenderingState(bool rendering, double progress0To1);
    void setFileDragHover(bool hovering);
    // normalizedPos in [0..1], or < 0 when stopped.
    // clipDurationSec enables smooth VBlank playhead interpolation between audio buffers.
    void setPlayhead(double normalizedPos, bool isRenderedOutput, double clipDurationSec = 0.0);

    // Advances curve morphing, source reveal bloom, idle drop-zone wave, handle glow & shimmer.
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
    void recomputeAutoSlice();
    void showContextMenu(juce::Point<int> screenPos);
    void resetRegionAndNotify();
    juce::Rectangle<float> getWaveRect() const;
    float secToX(double sec) const;
    double xToSec(float x) const;
    DragHandle hitTestHandle(juce::Point<float> pos) const;

    std::shared_ptr<const dsp::StereoAudioBuffer> source_;
    juce::String badgeTitle_;
    juce::String badgeSpecs_;
    double durationSec_ = 0.0;
    double regionStartSec_ = 0.0;
    double regionEndSec_ = 0.0;
    double sliceSec_ = 0.75;
    bool skipLeadingSilence_ = true;
    double autoSliceStartSec_ = 0.0;
    double autoSliceEndSec_ = 0.0;
    bool autoSliceSkippedSilence_ = false;
    std::vector<dsp::WaveformBucket> peaks_;

    dsp::CurveType curveType_ = dsp::CurveType::Exponential;
    float targetBend_ = 0.0f;
    float targetIntensity_ = 0.8f;
    float targetFilterAmt_ = 0.5f;
    float targetPitchSt_ = 12.0f;

    float animBend_ = 0.0f;
    float animIntensity_ = 0.8f;
    float animFilterAmt_ = 0.5f;
    float animPitchSt_ = 12.0f;

    bool rendering_ = false;
    double renderProg_ = 0.0;
    float shimmerPhase_ = 0.0f;
    float idleWavePhase_ = 0.0f;
    float dashPhase_ = 0.0f;
    float sourceRevealAnim_ = 1.0f;
    float startHoverAnim_ = 0.0f;
    float endHoverAnim_ = 0.0f;
    float dropHoverAnim_ = 0.0f;
    float regionPillAnim_ = 0.0f;
    bool mouseInside_ = false;

    bool fileDragHover_ = false;
    double playheadNorm_ = -1.0;
    double rawPlayheadNorm_ = -1.0;
    double playheadClipDurSec_ = 0.0;
    bool playheadIsRendered_ = false;

    DragHandle activeHandle_ = DragHandle::None;
    DragHandle hoverHandle_ = DragHandle::None;
    double bodyDragOffsetStart_ = 0.0;
    double bodyDragSpan_ = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformView)
};

} // namespace riseit::ui
