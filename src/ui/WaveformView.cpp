#include "ui/WaveformView.h"

#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace riseit::ui
{
namespace
{
constexpr float kPadX = 12.0f;
constexpr float kTopBadgeH = 24.0f;
constexpr float kPadBottom = 8.0f;
constexpr float kHandleHitPx = 9.0f;
constexpr double kMinRegionSec = 0.05;
} // namespace

WaveformView::WaveformView()
{
    setTooltip("Drop a WAV/AIFF/FLAC/MP3 sample. Drag left/right markers to trim region; double-click to reset.");
    setWantsKeyboardFocus(true);
}

void WaveformView::setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                             const dsp::SourceMetadata& meta)
{
    if (source_.get() == audio.get() && durationSec_ > 0.0 && audio != nullptr)
        return;

    source_ = std::move(audio);
    if (source_ == nullptr || source_->empty())
    {
        clearSource();
        return;
    }

    durationSec_ = source_->durationSec();
    regionStartSec_ = 0.0;
    regionEndSec_ = durationSec_;

    const int srInt = static_cast<int>(std::llround(meta.sampleRate > 0.0 ? meta.sampleRate : source_->sampleRate));
    const juce::String bitStr = (meta.originalBitDepth > 0)
        ? (juce::String(meta.originalBitDepth) + (meta.isFloatingPoint ? "-bit float" : "-bit"))
        : juce::String("audio");
    const juce::String chStr = (meta.originalChannels == 1) ? "mono" : "stereo";
    const juce::String peakStr = (meta.peakDbfs > -120.0)
        ? (" | peak " + juce::String(meta.peakDbfs, 1) + " dBFS")
        : juce::String();
    const juce::String headroomNote = (meta.gainScale > 1.001f) ? " [+headroom]" : "";

    badgeText_ = juce::String::fromUTF8(meta.filename.c_str())
                 + "  |  " + juce::String(srInt) + " Hz  |  " + chStr
                 + "  |  " + bitStr
                 + "  |  " + juce::String(durationSec_, 2) + " s"
                 + peakStr + headroomNote;

    rebuildPeaks();
    repaint();
}

void WaveformView::clearSource()
{
    source_.reset();
    badgeText_.clear();
    durationSec_ = 0.0;
    regionStartSec_ = 0.0;
    regionEndSec_ = 0.0;
    peaks_.clear();
    playheadNorm_ = -1.0;
    activeHandle_ = DragHandle::None;
    hoverHandle_ = DragHandle::None;
    setMouseCursor(juce::MouseCursor::NormalCursor);
    repaint();
}

void WaveformView::setRegion(double startSec, double endSec)
{
    if (durationSec_ <= 0.0)
        return;

    const double s = std::clamp(startSec, 0.0, durationSec_);
    const double e = (endSec < 0.0) ? durationSec_ : std::clamp(endSec, s, durationSec_);
    if (std::abs(s - regionStartSec_) < 1e-4 && std::abs(e - regionEndSec_) < 1e-4)
        return;

    regionStartSec_ = s;
    regionEndSec_ = e;
    repaint();
}

void WaveformView::setFileDragHover(bool hovering)
{
    if (fileDragHover_ == hovering)
        return;
    fileDragHover_ = hovering;
    repaint();
}

void WaveformView::setPlayhead(double normalizedPos, bool isRenderedOutput)
{
    if (std::abs(playheadNorm_ - normalizedPos) < 1e-4 && playheadIsRendered_ == isRenderedOutput)
        return;
    playheadNorm_ = normalizedPos;
    playheadIsRendered_ = isRenderedOutput;
    repaint();
}

void WaveformView::rebuildPeaks()
{
    if (source_ == nullptr || source_->empty())
    {
        peaks_.clear();
        return;
    }
    const auto w = static_cast<std::size_t>(std::max(120, static_cast<int>(getWaveRect().getWidth())));
    peaks_ = dsp::SourceManager::computeWaveformPeaks(*source_, w, 0.0, durationSec_);
}

juce::Rectangle<float> WaveformView::getWaveRect() const
{
    auto r = getLocalBounds().toFloat();
    r.removeFromTop(kTopBadgeH);
    r.removeFromBottom(kPadBottom);
    return r.reduced(kPadX, 2.0f);
}

float WaveformView::secToX(double sec) const
{
    const auto wr = getWaveRect();
    if (durationSec_ <= 0.0 || wr.getWidth() <= 1.0f)
        return wr.getX();
    const float u = static_cast<float>(std::clamp(sec / durationSec_, 0.0, 1.0));
    return wr.getX() + u * wr.getWidth();
}

double WaveformView::xToSec(float x) const
{
    const auto wr = getWaveRect();
    if (durationSec_ <= 0.0 || wr.getWidth() <= 1.0f)
        return 0.0;
    const double u = std::clamp(static_cast<double>((x - wr.getX()) / wr.getWidth()), 0.0, 1.0);
    return u * durationSec_;
}

WaveformView::DragHandle WaveformView::hitTestHandle(juce::Point<float> pos) const
{
    if (source_ == nullptr || durationSec_ <= 0.0)
        return DragHandle::None;

    const auto wr = getWaveRect();
    if (pos.y < wr.getY() - 6.0f || pos.y > wr.getBottom() + 4.0f)
        return DragHandle::None;

    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);
    const float dStart = std::abs(pos.x - sx);
    const float dEnd = std::abs(pos.x - ex);

    if (dStart <= kHandleHitPx && dStart <= dEnd)
        return DragHandle::Start;
    if (dEnd <= kHandleHitPx)
        return DragHandle::End;
    if (pos.x > sx + kHandleHitPx && pos.x < ex - kHandleHitPx
        && (regionStartSec_ > 1e-3 || regionEndSec_ < durationSec_ - 1e-3))
        return DragHandle::Body;
    return DragHandle::None;
}

void WaveformView::resized()
{
    if (source_ != nullptr && !source_->empty())
        rebuildPeaks();
}

void WaveformView::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);

    g.setColour(fileDragHover_ ? colours::accent.withAlpha(0.12f) : colours::surface);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(fileDragHover_ ? colours::accent : colours::border);
    g.drawRoundedRectangle(bounds, 8.0f, fileDragHover_ ? 2.0f : 1.0f);

    if (source_ == nullptr || peaks_.empty())
    {
        auto inner = bounds.reduced(18.0f, 12.0f);
        g.setColour(fileDragHover_ ? colours::accent : colours::borderLight.withAlpha(0.6f));
        const float dashLens[] { 5.0f, 4.0f };
        juce::Path rectPath;
        rectPath.addRoundedRectangle(inner, 6.0f);
        juce::Path dashed;
        const juce::PathStrokeType dashStroke(1.1f);
        dashStroke.createDashedStroke(dashed, rectPath, dashLens, 2);
        g.strokePath(dashed, dashStroke);

        g.setColour(fileDragHover_ ? colours::accent.brighter(0.25f) : colours::textPrimary);
        g.setFont(makeFont(13.5f, true));
        g.drawText(fileDragHover_ ? "Release to load audio sample"
                                  : "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.",
                   inner.withTrimmedBottom(18.0f), juce::Justification::centred, true);

        g.setColour(colours::textMuted);
        g.setFont(makeFont(11.2f));
        g.drawText("Max 60 s / 50 MB  |  16/24-bit PCM & 32-bit float (+headroom supported)",
                   inner.withTrimmedTop(24.0f), juce::Justification::centred, true);
        return;
    }

    // Top metadata readout line (leaving space on the right for Browse / Clear buttons placed by Editor).
    auto badgeArea = getLocalBounds().removeFromTop(static_cast<int>(kTopBadgeH)).reduced(12, 0);
    badgeArea.removeFromRight(146);
    g.setColour(colours::textMuted);
    g.setFont(makeFont(11.0f));
    g.drawText(badgeText_, badgeArea, juce::Justification::centredLeft, true);

    const auto wr = getWaveRect();
    const float midY = wr.getCentreY();
    const float halfH = wr.getHeight() * 0.46f;
    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);

    // Baseline grid
    g.setColour(colours::border.withAlpha(0.55f));
    g.drawHorizontalLine(static_cast<int>(midY), wr.getX(), wr.getRight());

    // Subtle highlighted backdrop inside selected region
    g.setColour(colours::accent.withAlpha(0.08f));
    g.fillRect(juce::Rectangle<float>(sx, wr.getY(), juce::jmax(1.0f, ex - sx), wr.getHeight()));

    // Normalize display amplitude carefully so quiet signals stay visible without exaggerating noise.
    float maxPeak = 0.001f;
    for (const auto& b : peaks_)
        maxPeak = std::max(maxPeak, b.peakAbs);
    const float displayScale = (maxPeak > 0.05f) ? (1.0f / std::max(1.0f, maxPeak)) : (1.0f / std::max(0.05f, maxPeak));

    // Draw vertical peak bars
    const std::size_t n = peaks_.size();
    const float barW = wr.getWidth() / static_cast<float>(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float x = wr.getX() + static_cast<float>(i) * barW;
        const bool inRegion = (x + barW >= sx && x <= ex);
        const float p = std::clamp(peaks_[i].peakAbs * displayScale, 0.0f, 1.0f);
        const float h = juce::jmax(1.2f, p * halfH);
        g.setColour(inRegion ? colours::waveActive : colours::waveDim);
        g.fillRect(x, midY - h, juce::jmax(1.0f, barW - 0.25f), h * 2.0f);
    }

    // Dim excluded outer areas softly
    g.setColour(colours::bg.withAlpha(0.45f));
    if (sx > wr.getX())
        g.fillRect(wr.getX(), wr.getY(), sx - wr.getX(), wr.getHeight());
    if (ex < wr.getRight())
        g.fillRect(ex, wr.getY(), wr.getRight() - ex, wr.getHeight());

    // Draw draggable Start & End region handles
    auto drawMarker = [&](float mx, bool isStart, bool active)
    {
        const auto col = active ? colours::accent.brighter(0.3f) : colours::accent;
        g.setColour(col);
        g.drawVerticalLine(static_cast<int>(std::round(mx)), wr.getY(), wr.getBottom());

        juce::Path flag;
        const float fw = 8.0f;
        const float fh = 10.0f;
        if (isStart)
        {
            flag.addTriangle(mx, wr.getY(), mx + fw, wr.getY(), mx, wr.getY() + fh);
        }
        else
        {
            flag.addTriangle(mx, wr.getY(), mx - fw, wr.getY(), mx, wr.getY() + fh);
        }
        g.fillPath(flag);
    };

    drawMarker(sx, true, activeHandle_ == DragHandle::Start || hoverHandle_ == DragHandle::Start);
    drawMarker(ex, false, activeHandle_ == DragHandle::End || hoverHandle_ == DragHandle::End);

    // Live playhead cursor during Preview
    if (playheadNorm_ >= 0.0 && playheadNorm_ <= 1.0)
    {
        const float px = wr.getX() + static_cast<float>(playheadNorm_) * wr.getWidth();
        g.setColour(playheadIsRendered_ ? colours::ok : colours::textPrimary);
        g.fillRect(px - 1.0f, wr.getY(), 2.0f, wr.getHeight());
    }

    // Drop hover overlay even when a file is already loaded
    if (fileDragHover_)
    {
        g.setColour(colours::bg.withAlpha(0.72f));
        g.fillRoundedRectangle(bounds.reduced(1.0f), 7.5f);
        g.setColour(colours::accent.brighter(0.25f));
        g.setFont(makeFont(14.0f, true));
        g.drawText("Release to replace current sample", bounds, juce::Justification::centred, false);
    }
}

void WaveformView::mouseMove(const juce::MouseEvent& event)
{
    const auto h = hitTestHandle(event.position);
    if (h != hoverHandle_)
    {
        hoverHandle_ = h;
        if (h == DragHandle::Start || h == DragHandle::End)
            setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        else if (h == DragHandle::Body)
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        else
            setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void WaveformView::mouseExit(const juce::MouseEvent&)
{
    if (activeHandle_ == DragHandle::None && hoverHandle_ != DragHandle::None)
    {
        hoverHandle_ = DragHandle::None;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void WaveformView::mouseDown(const juce::MouseEvent& event)
{
    if (source_ == nullptr || durationSec_ <= 0.0)
    {
        if (event.mods.isLeftButtonDown() && onBrowseRequested)
            onBrowseRequested();
        return;
    }

    activeHandle_ = hitTestHandle(event.position);
    if (activeHandle_ == DragHandle::Body)
    {
        bodyDragOffsetStart_ = xToSec(event.position.x) - regionStartSec_;
        bodyDragSpan_ = regionEndSec_ - regionStartSec_;
    }
    repaint();
}

void WaveformView::mouseDrag(const juce::MouseEvent& event)
{
    if (activeHandle_ == DragHandle::None || durationSec_ <= 0.0)
        return;

    const double sec = xToSec(event.position.x);
    double nextStart = regionStartSec_;
    double nextEnd = regionEndSec_;

    if (activeHandle_ == DragHandle::Start)
    {
        const double maxStart = std::max(0.0, regionEndSec_ - std::min(kMinRegionSec, durationSec_));
        nextStart = std::clamp(sec, 0.0, maxStart);
    }
    else if (activeHandle_ == DragHandle::End)
    {
        const double minEnd = std::min(durationSec_, regionStartSec_ + std::min(kMinRegionSec, durationSec_));
        nextEnd = std::clamp(sec, minEnd, durationSec_);
    }
    else if (activeHandle_ == DragHandle::Body)
    {
        nextStart = std::clamp(sec - bodyDragOffsetStart_, 0.0, std::max(0.0, durationSec_ - bodyDragSpan_));
        nextEnd = std::min(durationSec_, nextStart + bodyDragSpan_);
    }

    regionStartSec_ = nextStart;
    regionEndSec_ = nextEnd;
    repaint();

    if (onRegionChanged)
        onRegionChanged(regionStartSec_, regionEndSec_);
}

void WaveformView::mouseUp(const juce::MouseEvent&)
{
    if (activeHandle_ != DragHandle::None)
    {
        activeHandle_ = DragHandle::None;
        repaint();
    }
}

void WaveformView::mouseDoubleClick(const juce::MouseEvent&)
{
    if (source_ == nullptr || durationSec_ <= 0.0)
        return;

    regionStartSec_ = 0.0;
    regionEndSec_ = durationSec_;
    repaint();
    if (onRegionChanged)
        onRegionChanged(0.0, durationSec_);
}

} // namespace riseit::ui
