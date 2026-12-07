#include "ui/WaveformView.h"

#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace riseit::ui
{
namespace
{
constexpr float kPadX = 12.0f;
constexpr float kTopBadgeH = 26.0f;
constexpr float kPadBottom = 8.0f;
constexpr float kHandleHitPx = 10.0f;
constexpr double kMinRegionSec = 0.05;
} // namespace

WaveformView::WaveformView()
{
    setTooltip("Drop a WAV/AIFF/FLAC/MP3 sample. Drag markers to trim; double-click or press R to reset; right-click for menu.");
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
        ? ("  |  " + juce::String(meta.peakDbfs, 1) + " dBFS")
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

void WaveformView::setCurvePreview(dsp::CurveType curve, double bend, double intensity)
{
    const double clampedBend = std::clamp(bend, -1.0, 1.0);
    const double clampedInt = std::clamp(intensity, 0.0, 1.0);
    if (curveType_ == curve
        && std::abs(curveBend_ - clampedBend) < 1e-3
        && std::abs(curveIntensity_ - clampedInt) < 1e-3)
    {
        return;
    }
    curveType_ = curve;
    curveBend_ = clampedBend;
    curveIntensity_ = clampedInt;
    if (source_ != nullptr)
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
    const auto w = static_cast<std::size_t>(std::max(140, static_cast<int>(getWaveRect().getWidth())));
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
    if (pos.y < wr.getY() - 8.0f || pos.y > wr.getBottom() + 4.0f)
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

void WaveformView::resetRegionAndNotify()
{
    if (source_ == nullptr || durationSec_ <= 0.0)
        return;
    regionStartSec_ = 0.0;
    regionEndSec_ = durationSec_;
    repaint();
    if (onRegionChanged)
        onRegionChanged(0.0, durationSec_);
}

void WaveformView::resized()
{
    if (source_ != nullptr && !source_->empty())
        rebuildPeaks();
}

void WaveformView::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);

    g.setColour(fileDragHover_ ? colours::accent.withAlpha(0.11f) : colours::surface);
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(fileDragHover_ ? colours::accent : colours::border);
    g.drawRoundedRectangle(bounds, 8.0f, fileDragHover_ ? 1.8f : 1.0f);

    if (hasKeyboardFocus(true))
    {
        g.setColour(colours::accent.withAlpha(0.80f));
        g.drawRoundedRectangle(bounds.expanded(0.4f), 8.4f, 1.25f);
    }

    if (source_ == nullptr || peaks_.empty())
    {
        const auto inner = bounds.reduced(16.0f, 12.0f);
        g.setColour(fileDragHover_ ? colours::accent : colours::borderLight.withAlpha(0.65f));
        const float dashLens[] { 5.0f, 4.0f };
        juce::Path rectPath;
        rectPath.addRoundedRectangle(inner, 6.5f);
        juce::Path dashed;
        const juce::PathStrokeType dashStroke(1.1f);
        dashStroke.createDashedStroke(dashed, rectPath, dashLens, 2);
        g.strokePath(dashed, dashStroke);

        const float cy = inner.getCentreY();
        const juce::Rectangle<float> iconRect(inner.getCentreX() - 20.0f, cy - 31.0f, 40.0f, 22.0f);
        drawUploadWaveIcon(g, iconRect,
                           fileDragHover_ ? colours::accentText : colours::accent.withAlpha(0.80f));

        g.setColour(fileDragHover_ ? colours::accentText : colours::textPrimary);
        g.setFont(makeFont(13.4f, true));
        g.drawText(fileDragHover_ ? "Release to load audio sample"
                                  : "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.",
                   juce::Rectangle<float>(inner.getX(), cy - 6.0f, inner.getWidth(), 21.0f),
                   juce::Justification::centred, true);

        g.setColour(colours::textMuted);
        g.setFont(makeFont(10.8f));
        g.drawText("Max 60 s / 50 MB  |  16/24-bit PCM & 32-bit float (+headroom)  |  Ctrl+O to browse",
                   juce::Rectangle<float>(inner.getX(), cy + 16.0f, inner.getWidth(), 18.0f),
                   juce::Justification::centred, true);
        return;
    }

    // Subtle header strip separator inside waveform box
    g.setColour(colours::border.withAlpha(0.45f));
    g.drawHorizontalLine(static_cast<int>(kTopBadgeH - 1.0f), bounds.getX() + 1.0f, bounds.getRight() - 1.0f);

    // Top metadata readout line (leaving space on the right for Browse / Clear buttons placed by Editor).
    auto badgeArea = getLocalBounds().removeFromTop(static_cast<int>(kTopBadgeH)).reduced(12, 0);
    badgeArea.removeFromRight(146);
    g.setColour(colours::textMuted);
    g.setFont(makeFont(10.9f));
    g.drawText(badgeText_, badgeArea, juce::Justification::centredLeft, true);

    const auto wr = getWaveRect();
    const float midY = wr.getCentreY();
    const float halfH = wr.getHeight() * 0.45f;
    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);
    const bool isTrimmed = (regionStartSec_ > 1e-3 || regionEndSec_ < durationSec_ - 1e-3);

    // Quiet quarter-division grid lines + centre zero line
    g.setColour(colours::border.withAlpha(0.28f));
    for (int q = 1; q <= 3; ++q)
    {
        const float gx = wr.getX() + wr.getWidth() * (static_cast<float>(q) * 0.25f);
        g.drawVerticalLine(static_cast<int>(std::round(gx)), wr.getY(), wr.getBottom());
    }
    g.setColour(colours::border.withAlpha(0.55f));
    g.drawHorizontalLine(static_cast<int>(std::round(midY)), wr.getX(), wr.getRight());

    // Highlighted backdrop inside active region
    const float selW = juce::jmax(1.0f, ex - sx);
    g.setColour(colours::accent.withAlpha(0.065f));
    g.fillRect(juce::Rectangle<float>(sx, wr.getY(), selW, wr.getHeight()));

    // Normalize display amplitude gently so quiet signals remain legible.
    float maxPeak = 0.001f;
    for (const auto& b : peaks_)
        maxPeak = std::max(maxPeak, b.peakAbs);
    const float displayScale = (maxPeak > 0.05f) ? (1.0f / std::max(1.0f, maxPeak))
                                                 : (1.0f / std::max(0.05f, maxPeak));

    // Dual-layer waveform bars: outer Peak + inner bright RMS core
    const std::size_t n = peaks_.size();
    const float barW = wr.getWidth() / static_cast<float>(n);
    const float drawW = juce::jmax(1.0f, barW - 0.25f);
    for (std::size_t i = 0; i < n; ++i)
    {
        const float x = wr.getX() + static_cast<float>(i) * barW;
        const bool inRegion = (x + barW >= sx && x <= ex);
        const float p = std::clamp(peaks_[i].peakAbs * displayScale, 0.0f, 1.0f);
        const float r = std::clamp(peaks_[i].rms * displayScale, 0.0f, p);
        const float ph = juce::jmax(1.2f, p * halfH);
        const float rh = juce::jmax(0.8f, r * halfH);

        g.setColour(inRegion ? colours::wavePeak.withAlpha(0.68f) : colours::waveDim);
        g.fillRect(x, midY - ph, drawW, ph * 2.0f);

        if (rh > 0.9f)
        {
            g.setColour(inRegion ? colours::waveRms.withAlpha(0.92f) : colours::waveDimRms);
            g.fillRect(x, midY - rh, drawW, rh * 2.0f);
        }
    }

    // Subtle riser envelope curve preview overlay across the selected region
    if (selW >= 18.0f && curveIntensity_ > 0.01)
    {
        constexpr int kSteps = 48;
        juce::Path curvePath;
        const float topY = wr.getY() + 4.0f;
        const float botY = wr.getBottom() - 3.0f;
        const float spanY = (botY - topY) * static_cast<float>(0.18 + 0.82 * curveIntensity_);

        for (int i = 0; i <= kSteps; ++i)
        {
            const double u = static_cast<double>(i) / static_cast<double>(kSteps);
            const double yNorm = dsp::evaluateCurve(u, curveType_, curveBend_);
            const float px = sx + static_cast<float>(u) * selW;
            const float py = botY - static_cast<float>(yNorm) * spanY;
            if (i == 0) curvePath.startNewSubPath(px, py);
            else        curvePath.lineTo(px, py);
        }

        const float curveDash[] { 4.0f, 3.0f };
        juce::Path dashedCurve;
        const juce::PathStrokeType stroke(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        stroke.createDashedStroke(dashedCurve, curvePath, curveDash, 2);
        g.setColour(colours::accentText.withAlpha(0.46f));
        g.strokePath(dashedCurve, stroke);
    }

    // Dim excluded outer areas softly
    g.setColour(colours::bg.withAlpha(0.52f));
    if (sx > wr.getX())
        g.fillRect(wr.getX(), wr.getY(), sx - wr.getX(), wr.getHeight());
    if (ex < wr.getRight())
        g.fillRect(ex, wr.getY(), wr.getRight() - ex, wr.getHeight());

    // Tactile Start & End markers with rounded grip pills
    auto drawMarker = [&](float mx, bool isStart, bool active, double timeSec, bool showPill)
    {
        const auto col = active ? colours::accentText : colours::accent;
        g.setColour(col);
        g.fillRect(mx - (active ? 1.1f : 0.75f), wr.getY(), active ? 2.2f : 1.5f, wr.getHeight());

        // Rounded top grip handle
        const float gw = 10.0f;
        const float gh = 13.0f;
        const float gx = isStart ? mx : (mx - gw);
        const juce::Rectangle<float> grip(gx, wr.getY(), gw, gh);
        g.setColour(col);
        g.fillRoundedRectangle(grip, 2.5f);
        g.setColour(colours::bg);
        g.fillRect(grip.getCentreX() - 0.6f, grip.getY() + 3.0f, 1.2f, gh - 6.0f);

        // Floating timestamp pill when actively hovering/dragging or trimmed
        if (showPill)
        {
            const juce::String txt = juce::String(timeSec, 2) + "s";
            const float pw = 38.0f;
            const float ph = 15.0f;
            float px = isStart ? (mx + 4.0f) : (mx - pw - 4.0f);
            px = juce::jlimit(wr.getX() + 2.0f, wr.getRight() - pw - 2.0f, px);
            const juce::Rectangle<float> pill(px, wr.getBottom() - ph - 2.0f, pw, ph);
            g.setColour(colours::bg.withAlpha(0.86f));
            g.fillRoundedRectangle(pill, 3.5f);
            g.setColour(col.withAlpha(0.75f));
            g.drawRoundedRectangle(pill, 3.5f, 0.8f);
            g.setColour(colours::textPrimary);
            g.setFont(makeFont(9.4f, true));
            g.drawText(txt, pill, juce::Justification::centred, false);
        }
    };

    const bool startActive = (activeHandle_ == DragHandle::Start || hoverHandle_ == DragHandle::Start);
    const bool endActive = (activeHandle_ == DragHandle::End || hoverHandle_ == DragHandle::End);
    const bool bodyActive = (activeHandle_ == DragHandle::Body);
    const bool wideEnoughForBoth = (ex - sx) > 86.0f;

    drawMarker(sx, true, startActive, regionStartSec_,
               startActive || bodyActive || (isTrimmed && wideEnoughForBoth));
    drawMarker(ex, false, endActive, regionEndSec_,
               endActive || bodyActive || (isTrimmed && wideEnoughForBoth));

    // Live playhead cursor during Preview
    if (playheadNorm_ >= 0.0 && playheadNorm_ <= 1.0)
    {
        const float px = wr.getX() + static_cast<float>(playheadNorm_) * wr.getWidth();
        const auto pCol = playheadIsRendered_ ? colours::ok : colours::textPrimary;
        g.setColour(pCol.withAlpha(0.28f));
        g.fillRect(px - 2.5f, wr.getY(), 5.0f, wr.getHeight());
        g.setColour(pCol);
        g.fillRect(px - 0.9f, wr.getY(), 1.8f, wr.getHeight());
    }

    // Drop hover overlay even when a file is already loaded
    if (fileDragHover_)
    {
        g.setColour(colours::bg.withAlpha(0.76f));
        g.fillRoundedRectangle(bounds.reduced(1.0f), 7.5f);
        g.setColour(colours::accentText);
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
    if (event.mods.isPopupMenu())
    {
        showContextMenu(event.getScreenPosition());
        return;
    }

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
    if (activeHandle_ == DragHandle::None || durationSec_ <= 0.0 || event.mods.isPopupMenu())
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
    resetRegionAndNotify();
}

bool WaveformView::keyPressed(const juce::KeyPress& key)
{
    if (source_ == nullptr || durationSec_ <= 0.0)
    {
        if (key == juce::KeyPress::returnKey && onBrowseRequested)
        {
            onBrowseRequested();
            return true;
        }
        return false;
    }

    const int code = key.getKeyCode();
    if (code == juce::KeyPress::homeKey || key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        resetRegionAndNotify();
        return true;
    }

    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const double baseStep = std::max(0.01, durationSec_ * 0.01);
        const double step = key.getModifiers().isShiftDown() ? (baseStep * 5.0) : baseStep;
        const double delta = (code == juce::KeyPress::rightKey) ? step : -step;
        const double minSpan = std::min(kMinRegionSec, durationSec_);

        if (key.getModifiers().isAltDown())
        {
            regionEndSec_ = std::clamp(regionEndSec_ + delta, regionStartSec_ + minSpan, durationSec_);
        }
        else
        {
            regionStartSec_ = std::clamp(regionStartSec_ + delta, 0.0, std::max(0.0, regionEndSec_ - minSpan));
        }
        repaint();
        if (onRegionChanged)
            onRegionChanged(regionStartSec_, regionEndSec_);
        return true;
    }

    return false;
}

void WaveformView::showContextMenu(juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Sample Region");

    if (source_ == nullptr || durationSec_ <= 0.0)
    {
        menu.addItem(3, "Browse for Audio Sample...");
    }
    else
    {
        const bool isTrimmed = (regionStartSec_ > 1e-3 || regionEndSec_ < durationSec_ - 1e-3);
        menu.addItem(1, "Reset Region (Full Sample)", isTrimmed);
        menu.addItem(2, "Preview Source Region");
        menu.addSeparator();
        menu.addItem(3, "Load Different Sample...");
        menu.addItem(4, "Clear Sample");
    }

    juce::Component::SafePointer<WaveformView> safeThis(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(this)
            .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1)),
        [safeThis](int choice)
        {
            if (safeThis == nullptr)
                return;
            if (choice == 1)
                safeThis->resetRegionAndNotify();
            else if (choice == 2 && safeThis->onPreviewSourceRequested)
                safeThis->onPreviewSourceRequested();
            else if (choice == 3 && safeThis->onBrowseRequested)
                safeThis->onBrowseRequested();
            else if (choice == 4 && safeThis->onClearRequested)
                safeThis->onClearRequested();
        });
}

} // namespace riseit::ui
