#include "ui/WaveformView.h"
#include "dsp/ReverseReverbBase.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <numbers>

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
    setMouseClickGrabsKeyboardFocus(false);
    setTooltip("Drag edges to trim source region (or drag middle to slide). "
               "Cyan = Pitch curve, Coral = Filter sweep. "
               "Double-click or press R to reset. Right-click for options.");
}

void WaveformView::setSource(std::shared_ptr<const dsp::StereoAudioBuffer> audio,
                             const dsp::SourceMetadata& meta)
{
    const bool isNewBuffer = (source_.get() != audio.get());
    source_ = std::move(audio);
    durationSec_ = meta.durationSec;

    const juce::String ch = (meta.originalChannels == 1) ? "Mono" : "Stereo";
    const juce::String bits = meta.isFloatingPoint
                                  ? (juce::String(meta.originalBitDepth > 0 ? meta.originalBitDepth : 32) + "-bit float")
                                  : (meta.originalBitDepth > 0
                                         ? (juce::String(meta.originalBitDepth) + "-bit")
                                         : "PCM");
    badgeTitle_ = juce::String::fromUTF8(meta.filename.c_str());
    badgeSpecs_ = juce::String(meta.durationSec, 2) + "s";

    const juce::String fullSpecs = juce::String(static_cast<int>(std::llround(meta.sampleRate))) + " Hz  |  "
                                   + ch + "  |  " + bits + "  |  "
                                   + juce::String(meta.durationSec, 2) + " s";
    setTooltip(badgeTitle_ + " (" + fullSpecs + "). "
               "Drag edges to trim region (or drag middle to slide). "
               "Cyan = Pitch, Coral = Filter. Double-click or R to reset; right-click for options.");

    if (regionEndSec_ <= regionStartSec_ || regionEndSec_ > durationSec_)
    {
        regionStartSec_ = 0.0;
        regionEndSec_ = durationSec_;
    }
    if (isNewBuffer)
        sourceRevealAnim_ = 0.02f;
    recomputeAutoSlice();
    rebuildPeaks();
    repaint();
}

void WaveformView::clearSource()
{
    source_.reset();
    badgeTitle_.clear();
    badgeSpecs_.clear();
    durationSec_ = 0.0;
    regionStartSec_ = 0.0;
    regionEndSec_ = 0.0;
    autoSliceStartSec_ = 0.0;
    autoSliceEndSec_ = 0.0;
    autoSliceSkippedSilence_ = false;
    peaks_.clear();
    playheadNorm_ = -1.0;
    rawPlayheadNorm_ = -1.0;
    playheadClipDurSec_ = 0.0;
    activeHandle_ = DragHandle::None;
    hoverHandle_ = DragHandle::None;
    sourceRevealAnim_ = 1.0f;
    setTooltip("Drop a WAV, FLAC, AIFF, OGG, or MP3 audio sample here, or click to browse (Ctrl+O).");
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
        recomputeAutoSlice();
        repaint();
    }
}

void WaveformView::setAutoSliceSettings(double sliceSec, bool skipLeadingSilence)
{
    const double clamped = std::clamp(std::isfinite(sliceSec) ? sliceSec : 0.75, 0.20, 2.00);
    if (std::abs(clamped - sliceSec_) > 1e-4 || skipLeadingSilence != skipLeadingSilence_)
    {
        sliceSec_ = clamped;
        skipLeadingSilence_ = skipLeadingSilence;
        recomputeAutoSlice();
        repaint();
    }
}

void WaveformView::recomputeAutoSlice()
{
    if (!source_ || durationSec_ <= 0.0)
    {
        autoSliceStartSec_ = 0.0;
        autoSliceEndSec_ = 0.0;
        autoSliceSkippedSilence_ = false;
        return;
    }
    const auto win = dsp::detectAutoSliceWindow(*source_, sliceSec_, skipLeadingSilence_,
                                                regionStartSec_, regionEndSec_);
    autoSliceStartSec_ = win.startSec;
    autoSliceEndSec_ = win.endSec;
    autoSliceSkippedSilence_ = win.skippedSilence;
}

void WaveformView::setCurvePreview(dsp::CurveType curve,
                                   double bend,
                                   double intensity,
                                   double filterAmount,
                                   double pitchEndSemitones,
                                   bool animate)
{
    const float nb = static_cast<float>(std::clamp(bend, -1.0, 1.0));
    const float ni = static_cast<float>(std::clamp(intensity, 0.0, 1.0));
    const float nf = static_cast<float>(std::clamp(filterAmount, 0.0, 1.0));
    const float np = static_cast<float>(std::clamp(pitchEndSemitones, -24.0, 24.0));

    const bool typeChanged = (curveType_ != curve);
    curveType_ = curve;
    targetBend_ = nb;
    targetIntensity_ = ni;
    targetFilterAmt_ = nf;
    targetPitchSt_ = np;

    if (!animate)
    {
        animBend_ = nb;
        animIntensity_ = ni;
        animFilterAmt_ = nf;
        animPitchSt_ = np;
    }
    if (typeChanged || !animate)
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

void WaveformView::setPlayhead(double normalizedPos, bool isRenderedOutput, double clipDurationSec)
{
    if (normalizedPos < 0.0 || normalizedPos > 1.0)
    {
        if (playheadNorm_ >= 0.0 || rawPlayheadNorm_ >= 0.0)
        {
            playheadNorm_ = -1.0;
            rawPlayheadNorm_ = -1.0;
            playheadClipDurSec_ = 0.0;
            playheadIsRendered_ = false;
            repaint();
        }
        return;
    }

    playheadClipDurSec_ = (clipDurationSec > 0.01) ? clipDurationSec : durationSec_;
    const bool modeChanged = (playheadIsRendered_ != isRenderedOutput);
    const bool firstStart = (playheadNorm_ < 0.0) || modeChanged;
    const bool jumped = std::abs(normalizedPos - playheadNorm_) > 0.08;
    playheadIsRendered_ = isRenderedOutput;
    rawPlayheadNorm_ = normalizedPos;

    if (firstStart || jumped)
    {
        playheadNorm_ = normalizedPos;
        repaint();
    }
}

bool WaveformView::tickAnimation(float dtSec)
{
    const float tgtStart = (activeHandle_ == DragHandle::Start || hoverHandle_ == DragHandle::Start) ? 1.0f : 0.0f;
    const float tgtEnd   = (activeHandle_ == DragHandle::End   || hoverHandle_ == DragHandle::End)   ? 1.0f : 0.0f;
    const float tgtDrop  = fileDragHover_ ? 1.0f : 0.0f;
    const bool isTrimmed = (durationSec_ > 0.0 && (regionStartSec_ > 0.01 || regionEndSec_ < durationSec_ - 0.01));
    const float tgtPill  = (mouseInside_ || activeHandle_ != DragHandle::None || isTrimmed) ? 1.0f : 0.0f;

    const float ns = dampTowards(startHoverAnim_, tgtStart, 16.0f, dtSec);
    const float ne = dampTowards(endHoverAnim_, tgtEnd, 16.0f, dtSec);
    const float nd = dampTowards(dropHoverAnim_, tgtDrop, 16.0f, dtSec);
    const float np = dampTowards(regionPillAnim_, tgtPill, 12.0f, dtSec);
    const float nRev = dampTowards(sourceRevealAnim_, 1.0f, 11.5f, dtSec);

    // Smoothly morph dual oscilloscope curves alongside motorized knobs!
    const float ab = dampTowards(animBend_, targetBend_, 18.0f, dtSec);
    const float ai = dampTowards(animIntensity_, targetIntensity_, 18.0f, dtSec);
    const float af = dampTowards(animFilterAmt_, targetFilterAmt_, 18.0f, dtSec);
    const float ap = dampTowards(animPitchSt_, targetPitchSt_, 18.0f, dtSec);

    bool fullDirty = (ns != startHoverAnim_) || (ne != endHoverAnim_)
                     || (nd != dropHoverAnim_) || (np != regionPillAnim_)
                     || (nRev != sourceRevealAnim_)
                     || (ab != animBend_) || (ai != animIntensity_)
                     || (af != animFilterAmt_) || (ap != animPitchSt_);

    startHoverAnim_ = ns;
    endHoverAnim_ = ne;
    dropHoverAnim_ = nd;
    regionPillAnim_ = np;
    sourceRevealAnim_ = nRev;
    animBend_ = ab;
    animIntensity_ = ai;
    animFilterAmt_ = af;
    animPitchSt_ = ap;

    if (rendering_)
    {
        shimmerPhase_ = std::fmod(shimmerPhase_ + dtSec * 1.25f, 1.0f);
        fullDirty = true;
    }

    if (fileDragHover_)
    {
        dashPhase_ = std::fmod(dashPhase_ + dtSec * 22.0f, 12.0f);
        fullDirty = true;
    }

    // Smooth VBlank playhead progression across large ASIO audio buffers (512..2048 samples)
    if (rawPlayheadNorm_ >= 0.0 && playheadNorm_ >= 0.0)
    {
        const double prevHead = playheadNorm_;
        if (playheadClipDurSec_ > 0.01)
        {
            const double rate = 1.0 / playheadClipDurSec_;
            const double maxLead = std::min(0.06, 0.075 * rate);
            double pred = playheadNorm_ + static_cast<double>(dtSec) * rate;
            // Gently pull toward the audio-thread anchor so drift stays near zero without stepping
            const double err = rawPlayheadNorm_ - pred;
            if (err > 0.0)
                pred += err * (1.0 - std::exp(-24.0 * static_cast<double>(dtSec)));
            else if (err < -maxLead)
                pred = rawPlayheadNorm_ + maxLead;
            playheadNorm_ = std::clamp(pred, 0.0, 1.0);
        }
        else
        {
            playheadNorm_ = static_cast<double>(dampTowards(
                static_cast<float>(playheadNorm_), static_cast<float>(rawPlayheadNorm_), 28.0f, dtSec));
        }

        if (std::abs(playheadNorm_ - prevHead) > 1e-5)
            fullDirty = true;
    }

    if (fullDirty)
    {
        repaint();
        return true;
    }

    // Subtle localized equalizer wave motion ONLY inside small icon rect when Empty (~0.05% CPU)
    if (!source_ || durationSec_ <= 0.0)
    {
        idleWavePhase_ = std::fmod(idleWavePhase_ + dtSec * 2.5f, 2.0f * std::numbers::pi_v<float>);
        const auto cx = getWidth() / 2;
        const auto cy = getHeight() / 2;
        repaint(cx - 42, cy - 42, 84, 42);
        return true;
    }

    return false;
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
    const int desired = std::clamp(static_cast<int>(wr.getWidth() * 0.56f), 96, 620);
    peaks_ = dsp::SourceManager::computeWaveformPeaks(*source_, static_cast<std::size_t>(desired), 0.0, -1.0);
}

juce::Rectangle<float> WaveformView::getWaveRect() const
{
    auto r = getLocalBounds().toFloat().reduced(14.0f, 8.0f);
    r.removeFromTop(23.0f);    // clean top metadata row
    r.removeFromBottom(17.0f); // sleek bottom timestamp pills + dot legend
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

    const auto outer = getLocalBounds().toFloat().reduced(1.5f);
    const float rad = 11.0f;

    if (dropHoverAnim_ > 0.01f)
        drawSoftGlowRect(g, outer, rad, colours::accent, 0.90f * dropHoverAnim_, 11.0f);

    // Subtle elevation drop shadow
    g.setColour(juce::Colours::black.withAlpha(0.42f));
    g.fillRoundedRectangle(outer.translated(0.0f, 2.0f), rad);

    // Deep obsidian sapphire-glass viewport
    juce::ColourGradient bgGrad(juce::Colour(0xff060910), outer.getX(), outer.getY(),
                                juce::Colour(0xff0b101d), outer.getX(), outer.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(outer, rad);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(outer.reduced(1.0f), rad - 1.0f);
        g.reduceClipRegion(clip);

        // Soft ambient top-center cyan display bloom
        juce::ColourGradient topBloom(colours::accent.withAlpha(source_ ? 0.075f : (0.05f + 0.08f * dropHoverAnim_)),
                                      outer.getCentreX(), outer.getY(),
                                      juce::Colours::transparentBlack,
                                      outer.getCentreX(), outer.getBottom() * 0.78f, true);
        g.setGradientFill(topBloom);
        g.fillRect(outer);

        // Ultra-delicate synth coordinate grid (subtle dots at intersections + whisper hairlines)
        const auto wr = getWaveRect();
        constexpr int kCols = 16;
        for (int c = 1; c < kCols; ++c)
        {
            const float gx = wr.getX() + wr.getWidth() * (static_cast<float>(c) / static_cast<float>(kCols));
            const bool major = (c % 4 == 0);
            g.setColour(colours::border.withAlpha(major ? 0.22f : 0.09f));
            g.drawVerticalLine(static_cast<int>(std::round(gx)), wr.getY(), wr.getBottom());
        }
        g.setColour(colours::border.withAlpha(0.28f));
        g.drawHorizontalLine(static_cast<int>(std::round(wr.getCentreY())), wr.getX(), wr.getRight());
        g.setColour(colours::border.withAlpha(0.10f));
        g.drawHorizontalLine(static_cast<int>(std::round(wr.getY() + wr.getHeight() * 0.25f)), wr.getX(), wr.getRight());
        g.drawHorizontalLine(static_cast<int>(std::round(wr.getY() + wr.getHeight() * 0.75f)), wr.getX(), wr.getRight());
    }

    drawSpecularTopEdge(g, outer, 16.0f, 0.11f, colours::accentText.interpolatedWith(juce::Colours::white, 0.6f));
    const auto borderCol = fileDragHover_
                               ? colours::accent
                               : colours::border.withAlpha(0.75f);
    g.setColour(borderCol);
    g.drawRoundedRectangle(outer, rad, fileDragHover_ ? 1.45f : 0.85f);

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, outer, rad, colours::accent, 0.45f, 4.0f);

    if (!source_ || durationSec_ <= 0.0)
    {
        // Minimalist living drop-zone empty state with gentle floating equalizer wave
        const auto inner = outer.reduced(20.0f, 15.0f);
        if (dropHoverAnim_ > 0.02f)
        {
            g.setColour(colours::accent.withAlpha(0.06f * dropHoverAnim_));
            g.fillRoundedRectangle(inner, 8.0f);
        }

        const float dLen = 6.0f;
        const float dGap = 6.0f;
        float dashLens[] = { dLen, dGap };
        juce::Path dashRect;
        dashRect.addRoundedRectangle(inner, 8.0f);
        juce::Path dashed;
        juce::PathStrokeType(fileDragHover_ ? 1.35f : 0.9f).createDashedStroke(
            dashed, dashRect, dashLens, 2, juce::AffineTransform(), 0.5f);
        g.setColour(fileDragHover_ ? colours::accent.withAlpha(0.75f + 0.22f * std::sin(dashPhase_))
                                   : colours::border.withAlpha(0.45f));
        g.fillPath(dashed);

        // Animated inward-pulsing corner L-brackets when dragging an audio file over the drop zone
        if (dropHoverAnim_ > 0.02f)
        {
            const float inset = (1.0f - dropHoverAnim_) * 8.0f + (fileDragHover_ ? (1.8f * std::sin(dashPhase_)) : 0.0f);
            const auto br = inner.reduced(inset);
            const float cLen = 14.0f;
            juce::Path corners;
            corners.startNewSubPath(br.getX(), br.getY() + cLen);
            corners.lineTo(br.getX(), br.getY());
            corners.lineTo(br.getX() + cLen, br.getY());
            corners.startNewSubPath(br.getRight() - cLen, br.getY());
            corners.lineTo(br.getRight(), br.getY());
            corners.lineTo(br.getRight(), br.getY() + cLen);
            corners.startNewSubPath(br.getX(), br.getBottom() - cLen);
            corners.lineTo(br.getX(), br.getBottom());
            corners.lineTo(br.getX() + cLen, br.getBottom());
            corners.startNewSubPath(br.getRight() - cLen, br.getBottom());
            corners.lineTo(br.getRight(), br.getBottom());
            corners.lineTo(br.getRight(), br.getBottom() - cLen);
            g.setColour(colours::accentText.withAlpha(0.92f * dropHoverAnim_));
            g.strokePath(corners, juce::PathStrokeType(2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }

        const float cy = inner.getCentreY();
        drawAnimatedUploadWaveIcon(
            g,
            juce::Rectangle<float>(inner.getCentreX() - 32.0f, cy - 34.0f, 64.0f, 28.0f),
            fileDragHover_ ? colours::accentText : colours::accent,
            idleWavePhase_,
            dropHoverAnim_);

        g.setColour(fileDragHover_ ? colours::accentText : colours::textPrimary);
        g.setFont(makeDisplayFont(14.0f, 0.055f));
        g.drawText(fileDragHover_ ? "Release to load audio"
                                  : "Drop an audio sample here",
                   inner.withY(cy - 1.0f).withHeight(20.0f),
                   juce::Justification::centred, false);

        g.setColour(colours::textDim);
        g.setFont(makeMediumFont(10.8f, 0.02f));
        g.drawText("or click to browse   -   WAV  FLAC  AIFF  OGG  MP3",
                   inner.withY(cy + 19.0f).withHeight(15.0f),
                   juce::Justification::centred, false);
        return;
    }

    // Ultra-clean top metadata whisper: tiny glowing dot + filename + concise mono duration
    auto header = getLocalBounds().toFloat().reduced(15.0f, 6.0f).removeFromTop(20.0f);
    g.setColour(colours::accent.withAlpha(0.30f));
    g.fillEllipse(header.getX() - 1.0f, header.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour(colours::accentText);
    g.fillEllipse(header.getX() + 1.0f, header.getCentreY() - 2.0f, 4.0f, 4.0f);
    header.removeFromLeft(12.0f);

    const auto textZone = header.withTrimmedRight(120.0f);
    const auto titleFont = makeSemiBoldFont(11.6f, 0.01f);
    const float titleW = std::min(textZone.getWidth() - 48.0f,
                                  std::ceil(juce::TextLayout::getStringWidth(titleFont, badgeTitle_)) + 6.0f);
    g.setFont(titleFont);
    g.setColour(colours::textPrimary);
    g.drawFittedText(badgeTitle_, textZone.withWidth(std::max(24.0f, titleW)).toNearestInt(),
                     juce::Justification::centredLeft, 1);

    if (textZone.getWidth() - titleW > 42.0f)
    {
        g.setFont(makeMonoFont(9.7f));
        g.setColour(colours::textDim);
        g.drawFittedText("  " + badgeSpecs_, textZone.withTrimmedLeft(std::max(24.0f, titleW)).toNearestInt(),
                         juce::Justification::centredLeft, 1);
    }

    const auto wr = getWaveRect();
    const float sx = secToX(regionStartSec_);
    const float ex = secToX(regionEndSec_);
    const float midY = wr.getCentreY();
    const float revealEased = easeOutCubic(sourceRevealAnim_);
    const float halfH = wr.getHeight() * 0.45f * revealEased;

    // Playhead X for local reactive bar bloom
    const bool hasHead = (playheadNorm_ >= 0.0 && playheadNorm_ <= 1.0);
    const float headX = hasHead
                            ? (playheadIsRendered_
                                   ? (sx + static_cast<float>(playheadNorm_) * (ex - sx))
                                   : (wr.getX() + static_cast<float>(playheadNorm_) * wr.getWidth()))
                            : -1000.0f;

    // Dim masks outside trimmed region
    if (sx > wr.getX())
    {
        g.setColour(juce::Colour(0x7804060c));
        g.fillRect(wr.getX(), wr.getY(), sx - wr.getX(), wr.getHeight());
    }
    if (ex < wr.getRight())
    {
        g.setColour(juce::Colour(0x7804060c));
        g.fillRect(ex, wr.getY(), wr.getRight() - ex, wr.getHeight());
    }

    // Whisper-soft cyan ambient bed under selected region
    if (ex > sx)
    {
        juce::ColourGradient selBed(colours::accent.withAlpha(0.065f), sx, wr.getY(),
                                    colours::accentDeep.withAlpha(0.025f), sx, wr.getBottom(), false);
        g.setGradientFill(selBed);
        g.fillRect(sx, wr.getY(), ex - sx, wr.getHeight());
    }

    // Highlighted Reverse-Reverb Auto-Slice capture zone inside selected region (v1.1+)
    if (autoSliceEndSec_ > autoSliceStartSec_ + 1e-4 && durationSec_ > 0.0)
    {
        const float cx0 = std::max(sx, secToX(autoSliceStartSec_));
        const float cx1 = std::min(ex, secToX(autoSliceEndSec_));
        if (cx1 > cx0 + 1.5f)
        {
            juce::ColourGradient capGrad(colours::ok.withAlpha(0.14f), cx0, wr.getY(),
                                         colours::accent.withAlpha(0.05f), cx0, wr.getBottom(), false);
            g.setGradientFill(capGrad);
            g.fillRect(cx0, wr.getY(), cx1 - cx0, wr.getHeight());

            // Crisp top accent bar over captured slice
            g.setColour(colours::ok.withAlpha(0.68f));
            g.fillRect(cx0, wr.getY(), cx1 - cx0, 1.8f);

            // Subtle vertical boundary markers for auto-slice start (when silence skipped) & end
            if (autoSliceSkippedSilence_ && cx0 > sx + 2.0f)
            {
                g.setColour(colours::ok.withAlpha(0.55f));
                g.drawVerticalLine(static_cast<int>(std::round(cx0)), wr.getY(), wr.getBottom());
            }
            if (cx1 < ex - 2.0f)
            {
                const float dashLen = 3.5f;
                const float gapLen = 3.0f;
                g.setColour(colours::ok.withAlpha(0.62f));
                for (float yy = wr.getY() + 2.0f; yy < wr.getBottom() - 1.0f; yy += dashLen + gapLen)
                    g.fillRect(cx1 - 0.6f, yy, 1.2f, std::min(dashLen, wr.getBottom() - yy));
            }

            // Quiet floating mono badge showing exact captured duration
            const double actualDur = autoSliceEndSec_ - autoSliceStartSec_;
            const juce::String capLbl = "REV SLICE " + juce::String(actualDur, 2) + "s";
            const auto capFont = makeTrackedLabelFont(6.8f, true);
            const float capW = std::ceil(juce::TextLayout::getStringWidth(capFont, capLbl)) + 10.0f;
            const float pillX = std::clamp(cx0 + 4.0f, wr.getX() + 4.0f,
                                           std::max(wr.getX() + 4.0f, wr.getRight() - capW - 4.0f));
            const juce::Rectangle<float> capPill(pillX, wr.getY() + 4.0f, capW, 13.5f);
            g.setColour(juce::Colour(0xc8071019));
            g.fillRoundedRectangle(capPill, 3.5f);
            g.setColour(colours::ok.withAlpha(0.45f));
            g.drawRoundedRectangle(capPill, 3.5f, 0.7f);
            g.setFont(capFont);
            g.setColour(colours::ok.brighter(0.25f));
            g.drawText(capLbl, capPill, juce::Justification::centred, false);
        }
    }

    // Dual-layer luminous Peak + RMS waveform bars with playhead-local reactive energy.
    // Static bars are batched into RectangleLists (~5 draw calls instead of ~1,100) for
    // rock-solid 60-240 Hz VBlank rendering; only bars right under the playhead shade individually.
    const auto n = peaks_.size();
    if (n > 0U)
    {
        const float step = wr.getWidth() / static_cast<float>(n);
        const float barW = std::max(1.2f, step - 0.6f);

        juce::RectangleList<float> insideGlowRects;
        juce::RectangleList<float> insidePeakRects;
        juce::RectangleList<float> outsidePeakRects;
        juce::RectangleList<float> insideRmsRects;
        juce::RectangleList<float> outsideRmsRects;
        insideGlowRects.ensureStorageAllocated(static_cast<int>(n));
        insidePeakRects.ensureStorageAllocated(static_cast<int>(n));
        outsidePeakRects.ensureStorageAllocated(static_cast<int>(n / 2U + 1U));
        insideRmsRects.ensureStorageAllocated(static_cast<int>(n));
        outsideRmsRects.ensureStorageAllocated(static_cast<int>(n / 2U + 1U));

        for (std::size_t i = 0; i < n; ++i)
        {
            const float bx = wr.getX() + static_cast<float>(i) * step;
            const float center = bx + barW * 0.5f;
            const bool inside = (center >= sx && center <= ex);
            const float prox = hasHead ? std::max(0.0f, 1.0f - std::abs(center - headX) / 26.0f) : 0.0f;
            if (prox > 0.01f)
                continue;

            const auto& b = peaks_[i];
            const float yTop = midY - std::clamp(b.maxVal, 0.0f, 1.0f) * halfH;
            const float yBot = midY - std::clamp(b.minVal, -1.0f, 0.0f) * halfH;
            const float barH = std::max(1.3f, yBot - yTop);
            const float rmsHalf = std::clamp(b.rms, 0.0f, 1.0f) * halfH;

            if (inside)
            {
                if (barH > 4.0f)
                    insideGlowRects.addWithoutMerging({ bx - 0.5f, yTop - 1.5f, barW + 1.0f, barH + 3.0f });
                insidePeakRects.addWithoutMerging({ bx, yTop, barW, barH });
                if (rmsHalf > 0.7f)
                    insideRmsRects.addWithoutMerging({ bx, midY - rmsHalf, barW, rmsHalf * 2.0f });
            }
            else
            {
                outsidePeakRects.addWithoutMerging({ bx, yTop, barW, barH });
                if (rmsHalf > 0.7f)
                    outsideRmsRects.addWithoutMerging({ bx, midY - rmsHalf, barW, rmsHalf * 2.0f });
            }
        }

        if (!insideGlowRects.isEmpty())
        {
            g.setColour(colours::accent.withAlpha(0.09f));
            g.fillRectList(insideGlowRects);
        }
        if (!outsidePeakRects.isEmpty())
        {
            g.setColour(colours::waveDim.withAlpha(0.75f));
            g.fillRectList(outsidePeakRects);
        }
        if (!insidePeakRects.isEmpty())
        {
            g.setColour(colours::wavePeak.withAlpha(0.82f));
            g.fillRectList(insidePeakRects);
        }
        if (!outsideRmsRects.isEmpty())
        {
            g.setColour(colours::waveDimRms.withAlpha(0.60f));
            g.fillRectList(outsideRmsRects);
        }
        if (!insideRmsRects.isEmpty())
        {
            g.setColour(colours::waveRms.withAlpha(0.68f));
            g.fillRectList(insideRmsRects);
        }

        // Playhead-local reactive energy bars (only ~12-20 bars near headX)
        if (hasHead)
        {
            const int iStart = std::max(0, static_cast<int>(std::floor((headX - 28.0f - wr.getX()) / step)));
            const int iEnd = std::min(static_cast<int>(n) - 1,
                                      static_cast<int>(std::ceil((headX + 28.0f - wr.getX()) / step)));
            for (int ii = iStart; ii <= iEnd; ++ii)
            {
                const float bx = wr.getX() + static_cast<float>(ii) * step;
                const float center = bx + barW * 0.5f;
                const float prox = std::max(0.0f, 1.0f - std::abs(center - headX) / 26.0f);
                if (prox <= 0.01f)
                    continue;

                const bool inside = (center >= sx && center <= ex);
                const auto& b = peaks_[static_cast<std::size_t>(ii)];
                const float boost = 1.0f + prox * 0.08f;
                const float yTop = midY - std::clamp(b.maxVal * boost, 0.0f, 1.0f) * halfH;
                const float yBot = midY - std::clamp(b.minVal * boost, -1.0f, 0.0f) * halfH;
                const float barH = std::max(1.3f, yBot - yTop);

                if (inside && (barH > 4.0f || prox > 0.05f))
                {
                    const auto glowC = (prox > 0.1f && playheadIsRendered_) ? colours::ok : colours::accent;
                    g.setColour(glowC.withAlpha(0.09f + prox * 0.22f));
                    g.fillRect(bx - 0.5f, yTop - 1.5f, barW + 1.0f, barH + 3.0f);
                }

                const auto peakCol = inside
                                         ? colours::wavePeak.interpolatedWith(
                                               playheadIsRendered_ ? colours::ok : colours::textPrimary,
                                               prox * 0.72f).withAlpha(0.82f + 0.16f * prox)
                                         : colours::waveDim.withAlpha(0.75f);
                g.setColour(peakCol);
                g.fillRect(bx, yTop, barW, barH);

                const float rmsHalf = std::clamp(b.rms * boost, 0.0f, 1.0f) * halfH;
                if (rmsHalf > 0.7f)
                {
                    g.setColour(inside ? colours::waveRms.withAlpha(0.68f + 0.28f * prox)
                                       : colours::waveDimRms.withAlpha(0.60f));
                    g.fillRect(bx, midY - rmsHalf, barW, rmsHalf * 2.0f);
                }
            }
        }
    }

    // Smoothly morphed dual glowing synth curves: Coral Filter + Cyan Pitch
    if (ex - sx > 22.0f)
    {
        constexpr int kSegs = 60;
        const float botY = wr.getBottom() - 4.0f;
        const float topY = wr.getY() + 6.0f;
        const float spanY = botY - topY;

        if (animFilterAmt_ > 0.015f && animIntensity_ > 0.015f)
        {
            const float depth = animFilterAmt_ * animIntensity_;
            juce::Path fPath;
            for (int i = 0; i <= kSegs; ++i)
            {
                const double t = static_cast<double>(i) / static_cast<double>(kSegs);
                const double e = dsp::evaluateCurve(t, curveType_, static_cast<double>(animBend_) * 0.85);
                const float px = sx + static_cast<float>(t) * (ex - sx);
                const float py = botY - static_cast<float>(std::pow(e, 0.78)) * spanY * depth * 0.82f;
                if (i == 0) fPath.startNewSubPath(px, py);
                else        fPath.lineTo(px, py);
            }
            g.setColour(colours::curveAlt.withAlpha(0.16f));
            g.strokePath(fPath, juce::PathStrokeType(4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(colours::curveAlt.withAlpha(0.84f));
            g.strokePath(fPath, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            const auto endPt = fPath.getCurrentPosition();
            g.setColour(colours::curveAlt.withAlpha(0.32f));
            g.fillEllipse(endPt.x - 4.8f, endPt.y - 4.8f, 9.6f, 9.6f);
            g.setColour(colours::curveAlt);
            g.fillEllipse(endPt.x - 2.2f, endPt.y - 2.2f, 4.4f, 4.4f);
        }

        const float pitchDir = (animPitchSt_ < -0.5f) ? -1.0f : 1.0f;
        const float pDepth = std::clamp(animIntensity_ * (0.28f + 0.72f * std::abs(animPitchSt_) / 24.0f),
                                        0.08f, 1.0f);
        juce::Path pPath;
        juce::Path pFill;
        for (int i = 0; i <= kSegs; ++i)
        {
            const double t = static_cast<double>(i) / static_cast<double>(kSegs);
            const double e = dsp::evaluateCurve(t, curveType_, static_cast<double>(animBend_));
            const float hNorm = (pitchDir > 0.0f) ? (static_cast<float>(e) * pDepth)
                                                  : ((1.0f - static_cast<float>(e)) * pDepth);
            const float px = sx + static_cast<float>(t) * (ex - sx);
            const float py = botY - hNorm * spanY * 0.94f;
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

        juce::ColourGradient fillGrad(colours::accent.withAlpha(0.095f), sx, topY,
                                      juce::Colours::transparentBlack, sx, botY, false);
        g.setGradientFill(fillGrad);
        g.fillPath(pFill);

        g.setColour(colours::accent.withAlpha(0.20f));
        g.strokePath(pPath, juce::PathStrokeType(5.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(colours::accentText.withAlpha(0.94f));
        g.strokePath(pPath, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto endPt = pPath.getCurrentPosition();
        g.setColour(colours::accent.withAlpha(0.36f));
        g.fillEllipse(endPt.x - 5.2f, endPt.y - 5.2f, 10.4f, 10.4f);
        g.setColour(colours::textPrimary);
        g.fillEllipse(endPt.x - 2.4f, endPt.y - 2.4f, 4.8f, 4.8f);
    }

    // Live rendering scanline shimmer sweep
    if (rendering_)
    {
        const float progX = wr.getX() + static_cast<float>(renderProg_) * wr.getWidth();
        const float sweepX = wr.getX() + shimmerPhase_ * wr.getWidth();
        juce::ColourGradient shGrad(juce::Colours::transparentBlack, sweepX - 58.0f, wr.getY(),
                                    juce::Colours::transparentBlack, sweepX + 58.0f, wr.getY(), false);
        shGrad.addColour(0.5, colours::accent.withAlpha(0.26f));
        g.setGradientFill(shGrad);
        g.fillRect(wr.withRight(std::max(wr.getX(), progX)));

        g.setColour(colours::accent.withAlpha(0.32f));
        g.drawLine(progX, wr.getY(), progX, wr.getBottom(), 5.0f);
        g.setColour(colours::accentText);
        g.drawLine(progX, wr.getY(), progX, wr.getBottom(), 1.6f);
    }

    // Live luminous playhead beam with smooth gradient wake
    if (hasHead)
    {
        const auto headCol = playheadIsRendered_ ? colours::ok : colours::textPrimary;
        const float trailW = 34.0f;
        juce::ColourGradient trail(juce::Colours::transparentBlack, headX - trailW, wr.getY(),
                                   headCol.withAlpha(0.25f), headX, wr.getY(), false);
        g.setGradientFill(trail);
        g.fillRect(std::max(wr.getX(), headX - trailW), wr.getY(),
                   std::min(trailW, headX - wr.getX()), wr.getHeight());

        g.setColour(headCol.withAlpha(0.34f));
        g.drawLine(headX, wr.getY(), headX, wr.getBottom(), 5.2f);
        g.setColour(headCol);
        g.drawLine(headX, wr.getY(), headX, wr.getBottom(), 1.65f);

        juce::Path cap;
        cap.addTriangle(headX - 3.8f, wr.getY() - 1.0f, headX + 3.8f, wr.getY() - 1.0f, headX, wr.getY() + 4.8f);
        g.fillPath(cap);
    }

    // Sleek laser Start / End trim handles with animated hover glow
    auto drawHandle = [&](float hx, float hoverAmt, bool isStart)
    {
        const auto col = colours::accent.interpolatedWith(colours::textPrimary, hoverAmt * 0.50f);
        g.setColour(colours::accent.withAlpha(0.14f + 0.34f * hoverAmt));
        g.drawLine(hx, wr.getY(), hx, wr.getBottom(), 5.0f + hoverAmt * 3.2f);

        g.setColour(col.withAlpha(0.85f + 0.15f * hoverAmt));
        g.drawLine(hx, wr.getY(), hx, wr.getBottom(), 1.5f + hoverAmt * 0.6f);

        const float tw = 7.0f + hoverAmt * 1.5f;
        const float th = 13.0f + hoverAmt * 2.0f;
        const float tx = isStart ? hx : (hx - tw);
        const juce::Rectangle<float> tab(tx, wr.getY(), tw, th);
        g.setColour(col);
        g.fillRoundedRectangle(tab, 2.2f);
        g.setColour(colours::textOnAccent.withAlpha(0.85f));
        g.drawLine(tab.getCentreX(), tab.getY() + 3.2f, tab.getCentreX(), tab.getBottom() - 3.2f, 1.05f);
    };
    drawHandle(sx, startHoverAnim_, true);
    drawHandle(ex, endHoverAnim_, false);

    // Bottom minimalist footer: soft fade-in timestamp pills + color-dot curve legend
    const float lblY = wr.getBottom() + 2.5f;
    const float lblH = 13.5f;
    const float pillA = 0.58f + 0.42f * regionPillAnim_;
    const float pillW = 42.0f;
    const float sxPill = std::clamp(sx - pillW * 0.5f, wr.getX(), wr.getRight() - pillW);
    const float exPill = std::clamp(ex - pillW * 0.5f, wr.getX(), wr.getRight() - pillW);

    auto drawTimePill = [&](float px, const juce::String& txt, float boost)
    {
        const juce::Rectangle<float> pr(px, lblY, pillW, lblH);
        if (regionPillAnim_ > 0.05f || boost > 0.05f)
        {
            g.setColour(colours::surfaceAlt.withAlpha(0.55f * std::max(regionPillAnim_, boost)));
            g.fillRoundedRectangle(pr, 3.5f);
        }
        g.setFont(makeMonoFont(8.8f));
        g.setColour(colours::accentText.withAlpha(std::min(1.0f, pillA + boost * 0.4f)));
        g.drawText(txt, pr, juce::Justification::centred, false);
    };
    drawTimePill(sxPill, formatSec(regionStartSec_), startHoverAnim_);
    if (std::abs(exPill - sxPill) > pillW + 6.0f)
        drawTimePill(exPill, formatSec(regionEndSec_), endHoverAnim_);

    // Minimal centered legend with glowing colored dots (only fades up gently on hover/trim!)
    const float midX = wr.getCentreX();
    const float dotY = lblY + lblH * 0.5f;
    const float legendAlpha = 0.48f + 0.45f * regionPillAnim_;
    g.setFont(makeMediumFont(8.9f));

    auto drawDotItem = [&](float x, juce::Colour c, const juce::String& label)
    {
        g.setColour(c.withAlpha(0.28f * legendAlpha));
        g.fillEllipse(x - 1.2f, dotY - 3.4f, 6.8f, 6.8f);
        g.setColour(c.withAlpha(legendAlpha));
        g.fillEllipse(x + 0.4f, dotY - 1.8f, 3.6f, 3.6f);
        g.setColour(colours::textDim.withAlpha(legendAlpha));
        g.drawText(label, juce::Rectangle<float>(x + 7.5f, lblY, 34.0f, lblH),
                   juce::Justification::centredLeft, false);
    };
    drawDotItem(midX - 42.0f, colours::accentText, "Pitch");
    drawDotItem(midX + 8.0f, colours::curveAlt, "Filter");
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
    mouseInside_ = true;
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
    mouseInside_ = false;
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
    recomputeAutoSlice();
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
