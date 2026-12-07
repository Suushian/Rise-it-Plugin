#include "ui/WaveformView.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace riseit::ui
{

namespace
{
constexpr double kMinRegionSec = 0.05;
constexpr float kHandleHitPx = 11.0f;

juce::String formatSec(double s)
{
    return juce::String(std::max(0.0, s), 2) + "s";
}
} // namespace

WaveformView::WaveformView()
{
    setWantsKeyboardFocus(true);
    setTooltip("Drag edges to trim source region (or drag middle to slide). "
               "Cyan curve = Pitch sweep, Coral curve = Filter sweep. "
               "Double-click or press R to reset. Right-click for options.");
}

void WaveformView::setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                             const dsp::SourceMetadata& meta)
{
    source_ = std::move(audio);
    durationSec_ = meta.durationSec;
    const juce::String ch = (meta.originalChannels == 1) ? "mono" : "stereo";
    const juce::String bits = meta.isFloatingPoint
                                  ? (juce::String(meta.originalBitDepth > 0 ? meta.originalBitDepth : 32) + "-bit float")
                                  : (meta.originalBitDepth > 0
                                         ? (juce::String(meta.originalBitDepth) + "-bit")
                                         : "PCM");
    badgeText_ = juce::String::fromUTF8(meta.filename.c_str())
                 + "   |   " + juce::String(static_cast<int>(std::llround(meta.sampleRate))) + " Hz"
                 + "   |   " + ch
                 + "   |   " + bits
                 + "   |   " + juce::String(meta.durationSec, 2) + " s";
    if (regionEndSec_ <= regionStartSec_ || regionEndSec_ > durationSec_)
    {
        regionStartSec_ = 0.0;
        regionEndSec_ = durationSec_;
    }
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
    {
        regionStartSec_ = 0.0;
        regionEndSec_ = 0.0;
        return;
    }
    const double clampedStart = std::clamp(startSec, 0.0, std::max(0.0, durationSec_ - kMinRegionSec));
    const double rawEnd = (endSec <= 0.0) ? durationSec_ : endSec;
    const double clampedEnd = std::clamp(rawEnd,
                                         std::min(durationSec_, clampedStart + kMinRegionSec),
                                         durationSec_);
    if (std::abs(clampedStart - regionStartSec_) > 1e-4 || std::abs(clampedEnd - regionEndSec_) > 1e-4)
    {
        regionStartSec_ = clampedStart;
        regionEndSec_ = clampedEnd;
        repaint();
    }
}

void WaveformView::setCurvePreview(dsp::CurveType curve,
                                   double bend,
                                   double intensity,
                                   double filterAmount,
                                   double pitchEndSemitones)
{
    if (curveType_ == curve
        && std::abs(curveBend_ - bend) < 1e-3
        && std::abs(curveIntensity_ - intensity) < 1e-3
        && std::abs(filterAmount_ - filterAmount) < 1e-3
        && std::abs(pitchEndSemitones_ - pitchEndSemitones) < 1e-2)
    {
        return;
    }
    curveType_ = curve;
    curveBend_ = bend;
    curveIntensity_ = std::clamp(intensity, 0.0, 1.0);
    filterAmount_ = std::clamp(filterAmount, 0.0, 1.0);
    pitchEndSemitones_ = std::clamp(pitchEndSemitones, -24.0, 24.0);
    repaint();
}

void WaveformView::setRenderingState(bool rendering, double progress0To1)
{
    if (rendering_ == rendering && std::abs(renderProg_ - progress0To1) < 0.004)
        return;
    rendering_ = rendering;
    renderProg_ = std::clamp(progress0To1, 0.0, 1.0);
    repaint();
}

void WaveformView::setFileDragHover(bool hovering)
{
    if (fileDragHover_ != hovering)
    {
        fileDragHover_ = hovering;
        repaint();
    }
}

void WaveformView::setPlayhead(double normalizedPos, bool isRenderedOutput)
{
    if (std::abs(playheadNorm_ - normalizedPos) > 1e-4 || playheadIsRendered_ != isRenderedOutput)
    {
        playheadNorm_ = normalizedPos;
        playheadIsRendered_ = isRenderedOutput;
        repaint();
    }
}

bool WaveformView::tickAnimation(float dtSec)
{
    const float tgtStart = (activeHandle_ == DragHandle::Start || hoverHandle_ == DragHandle::Start) ? 1.0f : 0.0f;
    const float tgtEnd   = (activeHandle_ == DragHandle::End   || hoverHandle_ == DragHandle::End)   ? 1.0f : 0.0f;
    const float tgtDrop  = fileDragHover_ ? 1.0f : 0.0f;

    const float ns = dampTowards(startHoverAnim_, tgtStart, 16.0f, dtSec);
    const float ne = dampTowards(endHoverAnim_, tgtEnd, 16.0f, dtSec);
    const float nd = dampTowards(dropHoverAnim_, tgtDrop, 16.0f, dtSec);

    bool dirty = (ns != startHoverAnim_) || (ne != endHoverAnim_) || (nd != dropHoverAnim_);
    startHoverAnim_ = ns;
    endHoverAnim_ = ne;
    dropHoverAnim_ = nd;

    if (rendering_)
    {
        shimmerPhase_ = std::fmod(shimmerPhase_ + dtSec * 1.15f, 1.0f);
        dirty = true;
    }
    if (dirty)
        repaint();
    return dirty;
}

void WaveformView::resized()
{
    rebuildPeaks();
}

void WaveformView::rebuildPeaks()
{
    if (!source_ || source_->numFrames() == 0U)
    {
        peaks_.clear();
        return;
    }
    const auto wr = getWaveRect();
    const int desired = std::clamp(static_cast<int>(wr.getWidth() * 0.52f), 96, 560);
    peaks_ = dsp::SourceManager::computeWaveformPeaks(*source_, static_cast<std::size_t>(desired), 0.0, -1.0);
}

juce::Rectangle<float> WaveformView::getWaveRect() const
{
    auto r = getLocalBounds().toFloat().reduced(12.0f, 8.0f);
    r.removeFromTop(23.0f);    // top metadata header strip
    r.removeFromBottom(16.0f); // bottom handle time pills + legend
    return r;
}

float WaveformView::secToX(double sec) const
{
    const auto wr = getWaveRect();
    if (durationSec_ <= 0.0)
        return wr.getX();
    const double u = std::clamp(sec / durationSec_, 0.0, 1.0);
    return wr.getX() + static_cast<float>(u) * wr.getWidth();
}

double WaveformView::xToSec(float x) const
{
    const auto wr = getWaveRect();
    if (durationSec_ <= 0.0 || wr.getWidth() <= 1.0f)
        return 0.0;
    const double u = std::clamp(static_cast<double>(x - wr.getX()) / static_cast<double>(wr.getWidth()),
                                0.0, 1.0);
    return u * durationSec_;
}

WaveformView::DragHandle WaveformView::hitTestHandle(juce::Point<float> pos) const
{
    if (!source_ || durationSec_ <= 0.0)
        return DragHandle::None;

    const auto wr = getWaveRect().expanded(kHandleHitPx, 10.0f);
    if (!wr.contains(pos))
        return DragHandle::None;

    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);
    const float ds = std::abs(pos.x - sx);
    const float de = std::abs(pos.x - ex);
    if (ds <= kHandleHitPx && ds <= de)
        return DragHandle::Start;
    if (de <= kHandleHitPx)
        return DragHandle::End;
    if (pos.x > sx && pos.x < ex && pos.y >= getWaveRect().getY() && pos.y <= getWaveRect().getBottom())
        return DragHandle::Body;
    return DragHandle::None;
}

void WaveformView::paint(juce::Graphics& g)
{
    if (getWidth() < 32 || getHeight() < 32)
        return;
    const auto outer = getLocalBounds().toFloat().reduced(1.0f);

    // Subtle soft ambient drop shadow & drag-hover bloom
    if (dropHoverAnim_ > 0.01f)
        drawSoftGlowRect(g, outer, 10.0f, colours::accent, 0.85f * dropHoverAnim_, 10.0f);

    // Deep obsidian oscilloscope glass viewport
    juce::ColourGradient bgGrad(juce::Colour(0xff070a11), outer.getX(), outer.getY(),
                                juce::Colour(0xff0d1220), outer.getX(), outer.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(outer, 9.5f);

    // Subtle inner top phosphor reflection glow (resembling dark studio display glass)
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(outer.reduced(1.0f), 8.5f);
        g.reduceClipRegion(clip);

        juce::ColourGradient topBloom(colours::accent.withAlpha(source_ ? 0.08f : 0.055f),
                                      outer.getCentreX(), outer.getY(),
                                      juce::Colours::transparentBlack,
                                      outer.getCentreX(), outer.getBottom() * 0.72f, true);
        g.setGradientFill(topBloom);
        g.fillRect(outer);

        // Synth oscilloscope coordinate grid (echoing top-right curve view in image-2.png!)
        const auto wr = getWaveRect();
        g.setColour(colours::border.withAlpha(0.24f));
        constexpr int kCols = 16;
        for (int c = 1; c < kCols; ++c)
        {
            const float gx = wr.getX() + wr.getWidth() * (static_cast<float>(c) / static_cast<float>(kCols));
            const bool major = (c % 4 == 0);
            g.setColour(colours::border.withAlpha(major ? 0.34f : 0.16f));
            g.drawVerticalLine(static_cast<int>(std::round(gx)), wr.getY(), wr.getBottom());
        }
        constexpr int kRows = 4;
        for (int r = 0; r <= kRows; ++r)
        {
            const float gy = wr.getY() + wr.getHeight() * (static_cast<float>(r) / static_cast<float>(kRows));
            g.setColour(colours::border.withAlpha(r == 2 ? 0.42f : 0.17f));
            g.drawHorizontalLine(static_cast<int>(std::round(gy)), wr.getX(), wr.getRight());
        }
    }

    // Crisp outer glass bezel
    const auto borderCol = fileDragHover_
                               ? colours::accent
                               : (hasKeyboardFocus(true) ? colours::accent.withAlpha(0.82f)
                                                         : colours::borderLight.withAlpha(0.68f));
    g.setColour(borderCol);
    g.drawRoundedRectangle(outer, 9.5f, (fileDragHover_ || hasKeyboardFocus(true)) ? 1.55f : 1.0f);

    if (!source_ || durationSec_ <= 0.0)
    {
        // Clean luminous drop-zone empty state
        const auto inner = outer.reduced(22.0f, 16.0f);
        float dashLens[] = { 6.0f, 5.0f };
        juce::Path dashRect;
        dashRect.addRoundedRectangle(inner, 7.0f);
        juce::PathStrokeType stroke(1.1f);
        juce::Path dashed;
        stroke.createDashedStroke(dashed, dashRect, dashLens, 2);
        g.setColour(fileDragHover_ ? colours::accent : colours::borderLight.withAlpha(0.55f));
        g.fillPath(dashed);

        const float cy = inner.getCentreY();
        drawUploadWaveIcon(g, juce::Rectangle<float>(inner.getCentreX() - 28.0f, cy - 36.0f, 56.0f, 30.0f),
                           fileDragHover_ ? colours::accentText : colours::accent);

        g.setColour(fileDragHover_ ? colours::accentText : colours::textPrimary);
        g.setFont(makeFont(13.8f, true));
        g.drawText(fileDragHover_ ? "Release to load audio into RiseIt"
                                  : "Drop WAV / FLAC / AIFF / OGG / MP3 here",
                   inner.withY(cy - 4.0f).withHeight(20.0f),
                   juce::Justification::centred, false);

        g.setColour(colours::textMuted);
        g.setFont(makeFont(11.1f));
        g.drawText("or click Browse (Ctrl+O) to load any one-shot, vocal chop, snare, or synth stem",
                   inner.withY(cy + 16.0f).withHeight(17.0f),
                   juce::Justification::centred, false);
        return;
    }

    // Top metadata header bar (left side; right side holds Browse / Clear buttons placed by Editor)
    auto header = getLocalBounds().toFloat().reduced(14.0f, 7.0f).removeFromTop(20.0f);
    // Tiny live cyan status LED dot before filename
    g.setColour(colours::accent.withAlpha(0.32f));
    g.fillEllipse(header.getX() - 1.5f, header.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour(colours::accentText);
    g.fillEllipse(header.getX() + 1.0f, header.getCentreY() - 2.5f, 5.0f, 5.0f);
    header.removeFromLeft(12.0f);

    g.setColour(colours::textMuted);
    g.setFont(makeFont(10.8f));
    g.drawFittedText(badgeText_,
                     header.withTrimmedRight(144.0f).toNearestInt(),
                     juce::Justification::centredLeft, 1);

    const auto wr = getWaveRect();
    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);
    const float midY = wr.getCentreY();
    const float halfH = wr.getHeight() * 0.46f;

    // Subtle darkened dim masks outside active trimmed region
    if (sx > wr.getX())
    {
        g.setColour(juce::Colour(0x7005070d));
        g.fillRect(wr.getX(), wr.getY(), sx - wr.getX(), wr.getHeight());
    }
    if (ex < wr.getRight())
    {
        g.setColour(juce::Colour(0x7005070d));
        g.fillRect(ex, wr.getY(), wr.getRight() - ex, wr.getHeight());
    }

    // Soft electric-cyan ambient bed under selected region
    if (ex > sx)
    {
        juce::ColourGradient selBed(colours::accent.withAlpha(0.085f), sx, wr.getY(),
                                    colours::accentDeep.withAlpha(0.045f), sx, wr.getBottom(), false);
        g.setGradientFill(selBed);
        g.fillRect(sx, wr.getY(), ex - sx, wr.getHeight());
    }

    // Dual-layer luminous Peak + bright electric-white RMS waveform bars
    const auto n = peaks_.size();
    if (n > 0U)
    {
        const float step = wr.getWidth() / static_cast<float>(n);
        const float barW = std::max(1.25f, step - 0.55f);
        for (std::size_t i = 0; i < n; ++i)
        {
            const float bx = wr.getX() + static_cast<float>(i) * step;
            const float center = bx + barW * 0.5f;
            const bool inside = (center >= sx && center <= ex);
            const auto& b = peaks_[i];

            const float yTop = midY - std::clamp(b.maxVal, 0.0f, 1.0f) * halfH;
            const float yBot = midY - std::clamp(b.minVal, -1.0f, 0.0f) * halfH;
            const float barH = std::max(1.4f, yBot - yTop);

            if (inside && barH > 4.0f)
            {
                g.setColour(colours::accent.withAlpha(0.11f));
                g.fillRect(bx - 0.6f, yTop - 1.5f, barW + 1.2f, barH + 3.0f);
            }

            g.setColour(inside ? colours::wavePeak.withAlpha(0.86f) : colours::waveDim);
            g.fillRect(bx, yTop, barW, barH);

            const float rmsHalf = std::clamp(b.rms, 0.0f, 1.0f) * halfH;
            if (rmsHalf > 0.7f)
            {
                g.setColour(inside ? colours::waveRms.withAlpha(0.72f) : colours::waveDimRms);
                g.fillRect(bx, midY - rmsHalf, barW, rmsHalf * 2.0f);
            }
        }
    }

    // Dual glowing synth curve overlays inside the active region (image-2.png style!)
    //   1) Warm coral Filter sweep curve (#ff8c66)
    //   2) Electric cyan Pitch / Intensity sweep curve (#22c8ff)
    if (ex - sx > 22.0f)
    {
        constexpr int kSegs = 56;
        const float botY = wr.getBottom() - 4.0f;
        const float topY = wr.getY() + 6.0f;
        const float spanY = botY - topY;

        // Filter sweep curve (coral)
        if (filterAmount_ > 0.02 && curveIntensity_ > 0.02)
        {
            const float depth = static_cast<float>(filterAmount_ * curveIntensity_);
            juce::Path fPath;
            for (int i = 0; i <= kSegs; ++i)
            {
                const double t = static_cast<double>(i) / static_cast<double>(kSegs);
                const double e = dsp::evaluateCurve(t, curveType_, curveBend_ * 0.85);
                // Smooth filter opening with slight gentle offset below pitch curve
                const float px = sx + static_cast<float>(t) * (ex - sx);
                const float py = botY - static_cast<float>(std::pow(e, 0.78)) * spanY * depth * 0.82f;
                if (i == 0) fPath.startNewSubPath(px, py);
                else        fPath.lineTo(px, py);
            }
            g.setColour(colours::curveAlt.withAlpha(0.18f));
            g.strokePath(fPath, juce::PathStrokeType(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(colours::curveAlt.withAlpha(0.82f));
            g.strokePath(fPath, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const auto endPt = fPath.getCurrentPosition();
            g.setColour(colours::curveAlt);
            g.fillEllipse(endPt.x - 2.4f, endPt.y - 2.4f, 4.8f, 4.8f);
        }

        // Pitch / master sweep curve (electric cyan with soft under-fill bloom)
        const double pitchDir = (pitchEndSemitones_ < -0.5) ? -1.0 : 1.0;
        const float pDepth = static_cast<float>(std::clamp(curveIntensity_ * (0.28 + 0.72 * std::abs(pitchEndSemitones_) / 24.0),
                                                           0.08, 1.0));
        juce::Path pPath;
        juce::Path pFill;
        for (int i = 0; i <= kSegs; ++i)
        {
            const double t = static_cast<double>(i) / static_cast<double>(kSegs);
            const double e = dsp::evaluateCurve(t, curveType_, curveBend_);
            const double hNorm = (pitchDir > 0.0) ? (e * pDepth) : ((1.0 - e) * pDepth);
            const float px = sx + static_cast<float>(t) * (ex - sx);
            const float py = botY - static_cast<float>(hNorm) * spanY * 0.94f;
            if (i == 0)
            {
                pPath.startNewSubPath(px, py);
                pFill.startNewSubPath(px, botY);
                pFill.lineTo(px, py);
            }
            else
            {
                pPath.lineTo(px, py);
                pFill.lineTo(px, py);
            }
        }
        pFill.lineTo(ex, botY);
        pFill.closeSubPath();

        juce::ColourGradient fillGrad(colours::accent.withAlpha(0.11f), sx, topY,
                                      juce::Colours::transparentBlack, sx, botY, false);
        g.setGradientFill(fillGrad);
        g.fillPath(pFill);

        g.setColour(colours::accent.withAlpha(0.22f));
        g.strokePath(pPath, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(colours::accentText.withAlpha(0.92f));
        g.strokePath(pPath, juce::PathStrokeType(1.65f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto endPt = pPath.getCurrentPosition();
        g.setColour(colours::textPrimary);
        g.fillEllipse(endPt.x - 2.6f, endPt.y - 2.6f, 5.2f, 5.2f);
    }

    // Active rendering scanline shimmer sweep across selected region
    if (rendering_)
    {
        const float progX = wr.getX() + static_cast<float>(renderProg_) * wr.getWidth();
        const float sweepX = wr.getX() + shimmerPhase_ * wr.getWidth();
        juce::ColourGradient shGrad(juce::Colours::transparentBlack, sweepX - 55.0f, wr.getY(),
                                    juce::Colours::transparentBlack, sweepX + 55.0f, wr.getY(), false);
        shGrad.addColour(0.5, colours::accent.withAlpha(0.24f));
        g.setGradientFill(shGrad);
        g.fillRect(wr.withRight(std::max(wr.getX(), progX)));

        g.setColour(colours::accentText.withAlpha(0.85f));
        g.drawLine(progX, wr.getY(), progX, wr.getBottom(), 1.8f);
    }

    // Live luminous playhead laser beam with trailing gradient sweep
    if (playheadNorm_ >= 0.0 && playheadNorm_ <= 1.0)
    {
        const float px = playheadIsRendered_
                             ? (sx + static_cast<float>(playheadNorm_) * (ex - sx))
                             : (wr.getX() + static_cast<float>(playheadNorm_) * wr.getWidth());
        const auto headCol = playheadIsRendered_ ? colours::ok : colours::textPrimary;

        const float trailW = 28.0f;
        juce::ColourGradient trail(juce::Colours::transparentBlack, px - trailW, wr.getY(),
                                   headCol.withAlpha(0.24f), px, wr.getY(), false);
        g.setGradientFill(trail);
        g.fillRect(std::max(wr.getX(), px - trailW), wr.getY(),
                   std::min(trailW, px - wr.getX()), wr.getHeight());

        g.setColour(headCol.withAlpha(0.32f));
        g.drawLine(px, wr.getY(), px, wr.getBottom(), 5.0f);
        g.setColour(headCol);
        g.drawLine(px, wr.getY(), px, wr.getBottom(), 1.75f);

        juce::Path cap;
        cap.addTriangle(px - 4.0f, wr.getY() - 1.0f, px + 4.0f, wr.getY() - 1.0f, px, wr.getY() + 5.0f);
        g.fillPath(cap);
    }

    // Glowing laser Start / End trim handles with animated hover glow
    auto drawHandle = [&](float hx, float hoverAmt, bool isStart)
    {
        const auto col = colours::accent.interpolatedWith(colours::textPrimary, hoverAmt * 0.45f);
        g.setColour(colours::accent.withAlpha(0.18f + 0.30f * hoverAmt));
        g.drawLine(hx, wr.getY(), hx, wr.getBottom(), 5.5f + hoverAmt * 2.5f);

        g.setColour(col);
        g.drawLine(hx, wr.getY(), hx, wr.getBottom(), 1.8f + hoverAmt * 0.5f);

        // Compact machined tab grip at top of handle line
        const float tw = 8.0f;
        const float th = 14.0f;
        const float tx = isStart ? hx : (hx - tw);
        const juce::Rectangle<float> tab(tx, wr.getY(), tw, th);
        g.setColour(col);
        g.fillRoundedRectangle(tab, 2.0f);
        g.setColour(colours::textOnAccent);
        g.drawLine(tab.getCentreX(), tab.getY() + 3.2f, tab.getCentreX(), tab.getBottom() - 3.2f, 1.15f);
    };
    drawHandle(sx, startHoverAnim_, true);
    drawHandle(ex, endHoverAnim_, false);

    // Bottom footer: Start / End time pills + center selected duration + tiny curve legend
    const float lblY = wr.getBottom() + 2.0f;
    g.setFont(makeFont(9.5f, true));

    const auto sTxt = formatSec(regionStartSec_);
    const auto eTxt = formatSec(regionEndSec_);
    const float pillW = 39.0f;
    const float sxPill = std::clamp(sx - pillW * 0.5f, wr.getX(), wr.getRight() - pillW);
    const float exPill = std::clamp(ex - pillW * 0.5f, wr.getX(), wr.getRight() - pillW);

    g.setColour(colours::accentText);
    g.drawText(sTxt, juce::Rectangle<float>(sxPill, lblY, pillW, 13.0f), juce::Justification::centredLeft, false);
    if (std::abs(exPill - sxPill) > pillW + 4.0f)
        g.drawText(eTxt, juce::Rectangle<float>(exPill, lblY, pillW, 13.0f), juce::Justification::centredRight, false);

    const double spanSec = std::max(0.0, regionEndSec_ - regionStartSec_);
    g.setFont(makeFont(9.4f, false));
    g.setColour(colours::textLabel);
    g.drawText("Region " + formatSec(spanSec) + "   |   Cyan: Pitch   |   Coral: Filter",
               juce::Rectangle<float>(wr.getX() + 44.0f, lblY, wr.getWidth() - 88.0f, 13.0f),
               juce::Justification::centred, false);
}

void WaveformView::resetRegionAndNotify()
{
    if (!source_ || durationSec_ <= 0.0)
        return;
    regionStartSec_ = 0.0;
    regionEndSec_ = durationSec_;
    repaint();
    if (onRegionChanged)
        onRegionChanged(regionStartSec_, regionEndSec_);
}

void WaveformView::showContextMenu(juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addSectionHeader("Source Waveform");
    if (source_ && durationSec_ > 0.0)
    {
        const bool isTrimmed = (regionStartSec_ > 1e-3 || regionEndSec_ < durationSec_ - 1e-3);
        menu.addItem(1, "Reset Region to Full Source (R)", isTrimmed);
        menu.addItem(2, "Preview Raw Source", static_cast<bool>(onPreviewSourceRequested));
        menu.addSeparator();
    }
    menu.addItem(3, "Browse Audio File... (Ctrl+O)", static_cast<bool>(onBrowseRequested));
    if (source_)
        menu.addItem(4, "Clear Source", static_cast<bool>(onClearRequested));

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

void WaveformView::mouseMove(const juce::MouseEvent& event)
{
    const auto h = hitTestHandle(event.position);
    if (h != hoverHandle_)
    {
        hoverHandle_ = h;
        repaint();
    }
    if (h == DragHandle::Start || h == DragHandle::End)
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    else if (h == DragHandle::Body)
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor(source_ ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void WaveformView::mouseExit(const juce::MouseEvent&)
{
    if (hoverHandle_ != DragHandle::None)
    {
        hoverHandle_ = DragHandle::None;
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

    if (!source_ || durationSec_ <= 0.0)
    {
        if (event.mods.isLeftButtonDown() && onBrowseRequested)
            onBrowseRequested();
        return;
    }

    grabKeyboardFocus();
    activeHandle_ = hitTestHandle(event.position);
    if (activeHandle_ == DragHandle::Body)
    {
        bodyDragOffsetStart_ = xToSec(event.position.x) - regionStartSec_;
        bodyDragSpan_ = regionEndSec_ - regionStartSec_;
    }
    else if (activeHandle_ == DragHandle::None && getWaveRect().contains(event.position))
    {
        const double sec = xToSec(event.position.x);
        if (std::abs(sec - regionStartSec_) <= std::abs(sec - regionEndSec_))
        {
            activeHandle_ = DragHandle::Start;
            regionStartSec_ = std::clamp(sec, 0.0, std::max(0.0, regionEndSec_ - kMinRegionSec));
        }
        else
        {
            activeHandle_ = DragHandle::End;
            regionEndSec_ = std::clamp(sec, std::min(durationSec_, regionStartSec_ + kMinRegionSec), durationSec_);
        }
        repaint();
    }
}

void WaveformView::mouseDrag(const juce::MouseEvent& event)
{
    if (!source_ || durationSec_ <= 0.0 || activeHandle_ == DragHandle::None)
        return;

    const double sec = xToSec(event.position.x);
    if (activeHandle_ == DragHandle::Start)
    {
        regionStartSec_ = std::clamp(sec, 0.0, std::max(0.0, regionEndSec_ - kMinRegionSec));
    }
    else if (activeHandle_ == DragHandle::End)
    {
        regionEndSec_ = std::clamp(sec, std::min(durationSec_, regionStartSec_ + kMinRegionSec), durationSec_);
    }
    else if (activeHandle_ == DragHandle::Body)
    {
        const double newStart = std::clamp(sec - bodyDragOffsetStart_,
                                           0.0, std::max(0.0, durationSec_ - bodyDragSpan_));
        regionStartSec_ = newStart;
        regionEndSec_ = std::min(durationSec_, newStart + bodyDragSpan_);
    }
    repaint();
}

void WaveformView::mouseUp(const juce::MouseEvent&)
{
    if (activeHandle_ != DragHandle::None)
    {
        activeHandle_ = DragHandle::None;
        repaint();
        if (onRegionChanged)
            onRegionChanged(regionStartSec_, regionEndSec_);
    }
}

void WaveformView::mouseDoubleClick(const juce::MouseEvent&)
{
    resetRegionAndNotify();
}

bool WaveformView::keyPressed(const juce::KeyPress& key)
{
    if (!source_ || durationSec_ <= 0.0)
        return false;

    if (key.getKeyCode() == 'R' || key.getKeyCode() == 'r' || key == juce::KeyPress::homeKey)
    {
        resetRegionAndNotify();
        return true;
    }

    const bool left = (key.getKeyCode() == juce::KeyPress::leftKey);
    const bool right = (key.getKeyCode() == juce::KeyPress::rightKey);
    if (!left && !right)
        return false;

    const double step = key.getModifiers().isShiftDown() ? (durationSec_ * 0.05) : (durationSec_ * 0.01);
    const double delta = right ? std::max(0.01, step) : -std::max(0.01, step);
    if (key.getModifiers().isAltDown())
        regionEndSec_ = std::clamp(regionEndSec_ + delta,
                                   std::min(durationSec_, regionStartSec_ + kMinRegionSec),
                                   durationSec_);
    else
        regionStartSec_ = std::clamp(regionStartSec_ + delta,
                                     0.0, std::max(0.0, regionEndSec_ - kMinRegionSec));

    repaint();
    if (onRegionChanged)
        onRegionChanged(regionStartSec_, regionEndSec_);
    return true;
}

} // namespace riseit::ui
