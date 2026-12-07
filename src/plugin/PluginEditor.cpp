#include "plugin/PluginEditor.h"

#include "common/SpikeWavGenerator.h"
#include "common/Timing.h"

#include <cmath>
#include <filesystem>

namespace riseit
{
namespace
{

// Charcoal/graphite minimal palette matching 04-ux-spec.md
const juce::Colour kBgColour      { 0xff16181d };
const juce::Colour kSurfaceColour { 0xff20232b };
const juce::Colour kSurfaceHover  { 0xff282c36 };
const juce::Colour kBorderColour  { 0xff343946 };
const juce::Colour kAccentColour  { 0xff38bdf8 };
const juce::Colour kWarnColour    { 0xfff59e0b };
const juce::Colour kOkColour      { 0xff22c55e };
const juce::Colour kTextPrimary   { 0xfff1f5f9 };
const juce::Colour kTextMuted     { 0xff94a3b8 };

constexpr std::array<int, 3> kSpikeBarChoices { 1, 2, 4 };

std::filesystem::path juceFileToStdPath(const juce::File& file)
{
#if JUCE_WINDOWS
    return std::filesystem::path(file.getFullPathName().toWideCharPointer());
#else
    return std::filesystem::path(file.getFullPathName().toRawUTF8());
#endif
}

juce::File stdPathToJuceFile(const std::filesystem::path& path)
{
#if JUCE_WINDOWS
    return juce::File(juce::String(path.c_str()));
#else
    return juce::File(juce::String::fromUTF8(path.string().c_str()));
#endif
}

void styleButton(juce::TextButton& btn, bool accent = false)
{
    btn.setColour(juce::TextButton::buttonColourId, accent ? kAccentColour.withAlpha(0.22f) : kSurfaceColour);
    btn.setColour(juce::TextButton::buttonOnColourId, kAccentColour.withAlpha(0.32f));
    btn.setColour(juce::TextButton::textColourOffId, accent ? kAccentColour.brighter(0.25f) : kTextPrimary);
    btn.setColour(juce::TextButton::textColourOnId, kTextPrimary);
    btn.setColour(juce::ComboBox::outlineColourId, accent ? kAccentColour : kBorderColour);
}

} // namespace

// ==============================================================================
// ExternalDragCard
// ==============================================================================
ExternalDragCard::ExternalDragCard(juce::String titleText, juce::String subtitleText, bool primaryStyle)
    : title_(std::move(titleText)),
      subtitle_(std::move(subtitleText)),
      primary_(primaryStyle)
{
    setMouseCursor(juce::MouseCursor::NormalCursor);
    setWantsKeyboardFocus(true);
}

void ExternalDragCard::setFiles(const juce::StringArray& files)
{
    files_ = files;
}

void ExternalDragCard::setReady(bool isReady,
                                const juce::String& updatedTitle,
                                const juce::String& updatedSubtitle)
{
    ready_ = isReady;
    if (updatedTitle.isNotEmpty())
        title_ = updatedTitle;
    if (updatedSubtitle.isNotEmpty())
        subtitle_ = updatedSubtitle;
    setMouseCursor(ready_ ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void ExternalDragCard::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced(1.0f);
    juce::Colour bg = kSurfaceColour;
    juce::Colour border = kBorderColour;

    if (dragging_)
    {
        bg = kAccentColour.withAlpha(0.26f);
        border = kAccentColour;
    }
    else if (ready_)
    {
        if (primary_)
        {
            bg = hovered_ ? kAccentColour.withAlpha(0.22f) : kAccentColour.withAlpha(0.14f);
            border = kAccentColour.withAlpha(hovered_ ? 1.0f : 0.78f);
        }
        else
        {
            bg = hovered_ ? kSurfaceHover : kSurfaceColour;
            border = hovered_ ? kAccentColour.withAlpha(0.85f) : kBorderColour.brighter(0.25f);
        }
    }
    else
    {
        bg = kSurfaceColour.withAlpha(0.55f);
        border = kBorderColour.withAlpha(0.55f);
    }

    g.setColour(bg);
    g.fillRoundedRectangle(area, 8.0f);
    g.setColour(border);
    g.drawRoundedRectangle(area, 8.0f, dragging_ ? 2.0f : 1.2f);

    if (hasKeyboardFocus(true))
    {
        g.setColour(kAccentColour.withAlpha(0.65f));
        g.drawRoundedRectangle(area.expanded(0.5f), 8.5f, 1.0f);
    }

    const auto textArea = getLocalBounds().reduced(10, 6);
    if (subtitle_.isEmpty())
    {
        g.setColour(ready_ ? kTextPrimary : kTextMuted.withAlpha(0.55f));
        g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
        g.drawText(title_, textArea, juce::Justification::centred, true);
        return;
    }

    auto top = textArea;
    const auto bottom = top.removeFromBottom(textArea.getHeight() / 2);

    g.setColour(ready_ ? kTextPrimary : kTextMuted.withAlpha(0.55f));
    g.setFont(juce::Font(juce::FontOptions(13.5f, juce::Font::bold)));
    g.drawText(title_, top, juce::Justification::centredBottom, true);

    g.setColour(ready_ ? (primary_ ? kAccentColour.brighter(0.2f) : kTextMuted) : kTextMuted.withAlpha(0.45f));
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText(subtitle_, bottom, juce::Justification::centredTop, true);
}

void ExternalDragCard::mouseEnter(const juce::MouseEvent&)
{
    hovered_ = true;
    repaint();
}

void ExternalDragCard::mouseExit(const juce::MouseEvent&)
{
    hovered_ = false;
    repaint();
}

void ExternalDragCard::mouseDown(const juce::MouseEvent&)
{
    dragDispatched_ = false;
}

void ExternalDragCard::mouseDrag(const juce::MouseEvent& event)
{
    if (!ready_ || dragDispatched_ || files_.isEmpty())
        return;

    if (event.getDistanceFromDragStart() < 6)
        return;

    // Verify all referenced files still exist on disk before starting OS drag (AD-03).
    juce::StringArray validFiles;
    for (const auto& pathStr : files_)
    {
        const juce::File f(pathStr);
        if (f.existsAsFile())
            validFiles.add(f.getFullPathName());
    }

    if (validFiles.size() != files_.size())
    {
        if (onDragFinished)
            onDragFinished(false);
        return;
    }

    dragDispatched_ = true;
    dragging_ = true;
    repaint();

    if (onDragStarted)
        onDragStarted(validFiles);

    // canMoveFiles = false so FL Studio copies/references and never deletes persistent files.
    juce::Component::SafePointer<ExternalDragCard> safeThis(this);
    const bool initiated = juce::DragAndDropContainer::performExternalDragDropOfFiles(
        validFiles,
        /*canMoveFiles=*/false,
        this,
        [safeThis]()
        {
            if (safeThis != nullptr)
            {
                safeThis->dragging_ = false;
                safeThis->repaint();
                if (safeThis->onDragFinished)
                    safeThis->onDragFinished(true);
            }
        });

    if (!initiated)
    {
        dragging_ = false;
        repaint();
        if (onDragFinished)
            onDragFinished(false);
    }
}

void ExternalDragCard::mouseUp(const juce::MouseEvent&)
{
    dragging_ = false;
    dragDispatched_ = false;
    repaint();
}

// ==============================================================================
// RiseItAudioProcessorEditor
// ==============================================================================
RiseItAudioProcessorEditor::RiseItAudioProcessorEditor(RiseItAudioProcessor& processorRef)
    : AudioProcessorEditor(&processorRef),
      processor_(processorRef),
      lastSyncedBars_(processorRef.getSpikeBars()),
      exportDir_(RiseItAudioProcessor::getPhase0ExportDirectory())
{
    formatManager_.registerBasicFormats();

    styleButton(browseButton_);
    browseButton_.setTooltip("Select a WAV/AIFF/FLAC/MP3 file using the OS file dialog.");
    browseButton_.onClick = [this] { openBrowseDialog(); };
    addAndMakeVisible(browseButton_);

    for (std::size_t i = 0; i < kSpikeBarChoices.size(); ++i)
    {
        const int barsVal = kSpikeBarChoices[i];
        auto& btn = barButtons_[i];
        btn.setButtonText(juce::String(barsVal) + (barsVal == 1 ? " bar" : " bars"));
        btn.setClickingTogglesState(false);
        btn.setTooltip("Target bar length for the generated Phase 0 spike WAVs.");
        btn.onClick = [this, barsVal]
        {
            processor_.setSpikeBars(barsVal);
            lastSyncedBars_ = barsVal;
            updateBarButtons();
            if (spikeReady_ && barsVal != lastRenderedBars_)
                markSpikeStale("Bar length changed. Click Generate Spike WAVs to update.");
        };
        styleButton(btn);
        addAndMakeVisible(btn);
    }
    updateBarButtons();

    styleButton(generateButton_, /*accent=*/true);
    generateButton_.setTooltip("Write 1 single WAV + 3 batch WAVs atomically to your persistent Exports folder.");
    generateButton_.onClick = [this] { generateSpikeFiles(); };
    addAndMakeVisible(generateButton_);

    styleButton(revealButton_);
    revealButton_.setTooltip("Fallback: open the persistent export folder in Windows Explorer.");
    revealButton_.onClick = [this]
    {
        if (!exportDir_.exists())
            exportDir_.createDirectory();

        if (singleSpikeFile_.existsAsFile())
            singleSpikeFile_.revealToUser();
        else
            exportDir_.revealToUser();

        appendLog("Opened export folder in Explorer: " + exportDir_.getFullPathName());
    };
    addAndMakeVisible(revealButton_);

    styleButton(copyLogButton_);
    copyLogButton_.setTooltip("Copy the spike test log to clipboard for docs/reports/phase-0.md.");
    copyLogButton_.onClick = [this] { copyReportToClipboard(); };
    addAndMakeVisible(copyLogButton_);

    singleDragCard_.setTooltip("Click and drag this card straight onto the FL Studio 26 Playlist.");
    singleDragCard_.onDragStarted = [this](const juce::StringArray& files)
    {
        appendLog("Drag-out START (single): " + juce::File(files[0]).getFileName());
    };
    singleDragCard_.onDragFinished = [this](bool ok)
    {
        appendLog(ok ? "Drag-out END (single): OS callback completed (verify clip in Playlist)."
                     : "Drag-out FAILED (single): could not initiate or file missing.");
    };
    addAndMakeVisible(singleDragCard_);

    batchDragCard_.setTooltip("Click and drag all 3 WAV variations onto the FL Studio 26 Playlist in one drop.");
    batchDragCard_.onDragStarted = [this](const juce::StringArray& files)
    {
        appendLog("Drag-out START (batch " + juce::String(files.size()) + " WAVs).");
    };
    batchDragCard_.onDragFinished = [this](bool ok)
    {
        appendLog(ok ? "Drag-out END (batch): OS callback completed (verify all 3 clips in Playlist)."
                     : "Drag-out FAILED (batch): use individual #1..#3 drag pills or Reveal in Explorer.");
    };
    addAndMakeVisible(batchDragCard_);

    for (std::size_t i = 0; i < batchItemCards_.size(); ++i)
    {
        const int idx = static_cast<int>(i + 1);
        auto card = std::make_unique<ExternalDragCard>("Var #" + juce::String(idx), "", false);
        card->setTooltip("Fallback: drag batch variation #" + juce::String(idx) + " individually.");
        card->onDragStarted = [this, idx](const juce::StringArray& files)
        {
            appendLog("Drag-out START (batch item #" + juce::String(idx) + "): "
                      + juce::File(files[0]).getFileName());
        };
        card->onDragFinished = [this, idx](bool ok)
        {
            appendLog(ok ? "Drag-out END (batch item #" + juce::String(idx) + "): callback completed."
                         : "Drag-out FAILED (batch item #" + juce::String(idx) + ").");
        };
        addAndMakeVisible(*card);
        batchItemCards_[i] = std::move(card);
    }

    logView_.setMultiLine(true);
    logView_.setReadOnly(true);
    logView_.setScrollbarsShown(true);
    logView_.setCaretVisible(false);
    logView_.setFont(juce::Font(juce::FontOptions(12.0f)));
    logView_.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff111318));
    logView_.setColour(juce::TextEditor::outlineColourId, kBorderColour);
    logView_.setColour(juce::TextEditor::textColourId, kTextMuted.brighter(0.15f));
    addAndMakeVisible(logView_);

    appendLog("RiseIt v" + juce::String(std::string(kPluginVersion)) + " Phase 0 Spike loaded.");
    appendLog("OS: " + juce::SystemStats::getOperatingSystemName()
              + " | JUCE: " + juce::SystemStats::getJUCEVersion());
    appendLog("Export dir: " + exportDir_.getFullPathName());

    // Create TooltipWindow after all child controls so tooltips render on top in z-order.
    tooltipWindow_ = std::make_unique<juce::TooltipWindow>(this, 450);

    // IMPORTANT: Call setSize() ONLY after all child components (including batchItemCards_)
    // have been constructed, because setSize() invokes resized() synchronously.
    setResizeLimits(660, 460, 1200, 880);
    setResizable(true, true);
    setSize(700, 520);

    startTimerHz(8);
}

RiseItAudioProcessorEditor::~RiseItAudioProcessorEditor()
{
    stopTimer();
}

void RiseItAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBgColour);

    // Header
    g.setColour(kSurfaceColour);
    g.fillRect(headerRect_);
    g.setColour(kBorderColour);
    g.drawHorizontalLine(headerRect_.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));

    auto titleArea = headerRect_.reduced(16, 0);
    g.setColour(kTextPrimary);
    g.setFont(juce::Font(juce::FontOptions(19.0f, juce::Font::bold)));
    g.drawText("RiseIt", titleArea.removeFromLeft(80), juce::Justification::centredLeft, false);

    g.setColour(kAccentColour);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText("PHASE 0 SPIKE  |  v" + juce::String(std::string(kPluginVersion)),
               titleArea.removeFromLeft(190), juce::Justification::centredLeft, false);

    const double bpm = processor_.getHostBpm();
    const bool synced = processor_.hasHostBpm();
    const int sr = static_cast<int>(std::llround(processor_.getActiveSampleRate()));
    const juce::String hostInfo = "BPM " + juce::String(bpm, 1)
                                  + (synced ? " [Host]" : " [Default]")
                                  + "  |  " + juce::String(processor_.getHostTimeSigNumerator())
                                  + "/" + juce::String(processor_.getHostTimeSigDenominator())
                                  + "  |  " + juce::String(sr) + " Hz";
    g.setColour(synced ? kOkColour : kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText(hostInfo, titleArea, juce::Justification::centredRight, true);

    // Explorer drag-in drop zone
    const auto dz = dropZoneRect_.toFloat();
    g.setColour(fileDragHover_ ? kAccentColour.withAlpha(0.16f) : kSurfaceColour);
    g.fillRoundedRectangle(dz, 8.0f);
    g.setColour(fileDragHover_ ? kAccentColour : kBorderColour);
    g.drawRoundedRectangle(dz, 8.0f, fileDragHover_ ? 2.0f : 1.0f);

    auto dzText = dropZoneRect_.reduced(14, 10);
    dzText.removeFromRight(106); // room for Browse button
    g.setColour(kTextPrimary);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    g.drawText(fileDragHover_ ? "Release to inspect audio file..." : "1. Drag-in Spike (Windows Explorer / Browse)",
               dzText.removeFromTop(20), juce::Justification::centredLeft, true);

    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.8f)));
    g.drawFittedText(droppedSummary_, dzText, juce::Justification::centredLeft, 2);

    // Section label above drag-out cards
    g.setColour(kTextMuted);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawText("2. DRAG-OUT SPIKE  (SINGLE + BATCH 3 WAVs  |  CAN_MOVE = FALSE)",
               16, dropZoneRect_.getBottom() + 48, getWidth() - 32, 16,
               juce::Justification::centredLeft, true);

    // Stale badge if applicable
    if (spikeStale_)
    {
        const auto badge = juce::Rectangle<int>(getWidth() - 166, dropZoneRect_.getBottom() + 45, 150, 20);
        g.setColour(kWarnColour.withAlpha(0.20f));
        g.fillRoundedRectangle(badge.toFloat(), 5.0f);
        g.setColour(kWarnColour);
        g.drawRoundedRectangle(badge.toFloat(), 5.0f, 1.0f);
        g.setFont(juce::Font(juce::FontOptions(10.8f, juce::Font::bold)));
        g.drawText("RE-RENDER REQUIRED", badge, juce::Justification::centred, false);
    }

    // Status bar
    g.setColour(kSurfaceColour);
    g.fillRect(statusRect_);
    g.setColour(kBorderColour);
    g.drawHorizontalLine(statusRect_.getY(), 0.0f, static_cast<float>(getWidth()));
    g.setColour(spikeStale_ ? kWarnColour : (spikeReady_ ? kOkColour : kTextMuted));
    g.setFont(juce::Font(juce::FontOptions(11.8f)));
    g.drawText(statusLine_, statusRect_.reduced(16, 0), juce::Justification::centredLeft, true);
}

void RiseItAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    headerRect_ = area.removeFromTop(48);
    statusRect_ = area.removeFromBottom(28);

    auto content = area.reduced(16, 12);

    // Drag-in zone
    dropZoneRect_ = content.removeFromTop(70);
    browseButton_.setBounds(dropZoneRect_.getRight() - 104,
                            dropZoneRect_.getCentreY() - 15,
                            92, 30);

    content.removeFromTop(10);

    // Control bar: [1 bar] [2 bars] [4 bars]   [Generate Spike WAVs] [Reveal] [Copy Log]
    auto barRow = content.removeFromTop(30);
    for (auto& btn : barButtons_)
    {
        btn.setBounds(barRow.removeFromLeft(54));
        barRow.removeFromLeft(4);
    }
    barRow.removeFromLeft(8);
    generateButton_.setBounds(barRow.removeFromLeft(162));
    copyLogButton_.setBounds(barRow.removeFromRight(112));
    barRow.removeFromRight(6);
    revealButton_.setBounds(barRow.removeFromRight(126));

    // Space for section header drawn in paint()
    content.removeFromTop(26);

    // Primary drag cards side-by-side
    auto dragRow = content.removeFromTop(64);
    const int halfW = (dragRow.getWidth() - 10) / 2;
    singleDragCard_.setBounds(dragRow.removeFromLeft(halfW));
    dragRow.removeFromLeft(10);
    batchDragCard_.setBounds(dragRow);

    content.removeFromTop(8);

    // Individual batch item fallback pills (#1, #2, #3)
    auto pillRow = content.removeFromTop(28);
    const int pillW = (pillRow.getWidth() - 16) / 3;
    for (std::size_t i = 0; i < batchItemCards_.size(); ++i)
    {
        const auto cell = pillRow.removeFromLeft(pillW);
        if (batchItemCards_[i] != nullptr)
            batchItemCards_[i]->setBounds(cell);
        if (i + 1 < batchItemCards_.size())
            pillRow.removeFromLeft(8);
    }

    content.removeFromTop(10);

    // Event log fills remaining space
    logView_.setBounds(content);
}

bool RiseItAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& pathStr : files)
    {
        if (hasSupportedAudioExtension(juce::File(pathStr)))
            return true;
    }
    return false;
}

void RiseItAudioProcessorEditor::fileDragEnter(const juce::StringArray&, int, int)
{
    fileDragHover_ = true;
    repaint(dropZoneRect_);
}

void RiseItAudioProcessorEditor::fileDragExit(const juce::StringArray&)
{
    fileDragHover_ = false;
    repaint(dropZoneRect_);
}

void RiseItAudioProcessorEditor::filesDropped(const juce::StringArray& files, int, int)
{
    fileDragHover_ = false;
    repaint(dropZoneRect_);

    if (files.isEmpty())
        return;

    const juce::File firstFile(files[0]);
    if (!hasSupportedAudioExtension(firstFile))
    {
        droppedSummary_ = "Unsupported file type: " + firstFile.getFileName();
        appendLog("Drag-in REJECTED: unsupported extension (" + firstFile.getFileName() + ").");
        repaint(dropZoneRect_);
        return;
    }

    inspectInputFile(firstFile, "Drag-in");
}

void RiseItAudioProcessorEditor::timerCallback()
{
    const int currentBars = processor_.getSpikeBars();
    if (currentBars != lastSyncedBars_)
    {
        lastSyncedBars_ = currentBars;
        updateBarButtons();
        if (spikeReady_ && !spikeStale_ && currentBars != lastRenderedBars_)
            markSpikeStale("Bar length updated from restored state. Click Generate Spike WAVs.");
    }

    const double currentBpm = processor_.getHostBpm();
    if (spikeReady_ && !spikeStale_ && std::abs(currentBpm - lastRenderedBpm_) >= 0.05)
    {
        markSpikeStale("BPM changed (" + juce::String(lastRenderedBpm_, 1)
                       + " -> " + juce::String(currentBpm, 1)
                       + "). Click Generate Spike WAVs to update.");
    }
    repaint(headerRect_);
}

void RiseItAudioProcessorEditor::openBrowseDialog()
{
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Select an audio sample",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3");

    const int flags = juce::FileBrowserComponent::openMode
                      | juce::FileBrowserComponent::canSelectFiles;

    juce::Component::SafePointer<RiseItAudioProcessorEditor> safeThis(this);
    fileChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;
        const juce::File chosen = chooser.getResult();
        if (chosen.existsAsFile())
            safeThis->inspectInputFile(chosen, "Browse");
    });
}

void RiseItAudioProcessorEditor::inspectInputFile(const juce::File& file, const juce::String& sourceTag)
{
    const std::int64_t fileBytes = file.getSize();
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(file));

    if (reader == nullptr)
    {
        droppedSummary_ = "Could not decode file: " + file.getFileName();
        appendLog(sourceTag + " ERROR: decoder failed for " + file.getFullPathName());
        repaint(dropZoneRect_);
        return;
    }

    const double durSec = (reader->sampleRate > 0.0)
                              ? static_cast<double>(reader->lengthInSamples) / reader->sampleRate
                              : 0.0;
    const double sizeMb = static_cast<double>(fileBytes) / (1024.0 * 1024.0);
    const juce::String formatNote = juce::String(reader->bitsPerSample) + "-bit"
                                    + (reader->usesFloatingPointData ? " float" : " PCM");

    juce::String warnings;
    if (durSec > kMaxSourceDurationSec)
        warnings += " [WARN > 60s limit]";
    if (static_cast<std::uint64_t>(fileBytes) > kMaxSourceFileBytes)
        warnings += " [WARN > 50 MB limit]";

    droppedSummary_ = file.getFileName() + "  |  "
                      + juce::String(static_cast<int>(std::llround(reader->sampleRate))) + " Hz  |  "
                      + juce::String(reader->numChannels) + " ch  |  "
                      + formatNote + "  |  "
                      + juce::String(durSec, 2) + " s  |  "
                      + juce::String(sizeMb, 2) + " MB" + warnings;

    appendLog(sourceTag + " PASS: " + droppedSummary_);
    repaint(dropZoneRect_);
}

void RiseItAudioProcessorEditor::generateSpikeFiles()
{
    const auto dirPath = juceFileToStdPath(exportDir_);
    const int bars = processor_.getSpikeBars();
    const double bpm = processor_.getHostBpm();
    const double sr = processor_.getActiveSampleRate();

    SpikeWavSpec singleSpec;
    singleSpec.bars = bars;
    singleSpec.bpm = bpm;
    singleSpec.sampleRate = sr;
    singleSpec.seed = 1;
    singleSpec.modeLabel = "SpikeSingle";

    const auto singleRes = writeSpikeWavFile(dirPath, singleSpec);
    if (!singleRes.ok)
    {
        statusLine_ = "Error: Could not write output file. Check your Export folder path.";
        appendLog("EXPORT ERROR (single): " + juce::String(singleRes.error));
        spikeReady_ = false;
        singleDragCard_.setReady(false, "Drag 1 WAV to Playlist", "Export failed");
        repaint();
        return;
    }

    SpikeWavSpec batchSpec;
    batchSpec.bars = bars;
    batchSpec.bpm = bpm;
    batchSpec.sampleRate = sr;
    batchSpec.seed = 101;
    batchSpec.modeLabel = "SpikeBatch";

    const auto batchRes = writeSpikeBatchWavFiles(dirPath, batchSpec, 3);
    juce::StringArray batchPaths;
    for (const auto& item : batchRes)
    {
        if (!item.ok)
        {
            statusLine_ = "Error: Batch write failed. Check your Export folder path.";
            appendLog("EXPORT ERROR (batch): " + juce::String(item.error));
            spikeReady_ = false;
            batchDragCard_.setReady(false, "Drag 3 WAVs to Playlist (Batch)", "Export failed");
            repaint();
            return;
        }
        batchPaths.add(stdPathToJuceFile(item.filePath).getFullPathName());
    }

    singleSpikeFile_ = stdPathToJuceFile(singleRes.filePath);
    batchSpikeFiles_ = batchPaths;
    lastRenderedBpm_ = bpm;
    lastRenderedBars_ = bars;
    spikeReady_ = true;
    spikeStale_ = false;

    singleDragCard_.setFiles({ singleSpikeFile_.getFullPathName() });
    singleDragCard_.setReady(true,
                             "Drag 1 WAV to Playlist",
                             singleSpikeFile_.getFileName());

    batchDragCard_.setFiles(batchSpikeFiles_);
    batchDragCard_.setReady(true,
                            "Drag 3 WAVs to Playlist (Batch)",
                            juce::String(bars) + " bars | seeds 101-103 | 24-bit WAV");

    for (std::size_t i = 0; i < batchItemCards_.size(); ++i)
    {
        if (batchItemCards_[i] == nullptr)
            continue;
        const juce::String itemPath = batchSpikeFiles_[static_cast<int>(i)];
        batchItemCards_[i]->setFiles({ itemPath });
        batchItemCards_[i]->setReady(true,
                                     "Drag Var #" + juce::String(static_cast<int>(i + 1)) + " (seed "
                                         + juce::String(static_cast<int>(101 + i)) + ")");
    }

    const int srInt = static_cast<int>(std::llround(sr));
    statusLine_ = "Status: Ready | " + juce::String(bars) + " bars | "
                  + juce::String(srInt) + " Hz/24-bit | "
                  + juce::String(singleRes.durationSec, 2) + " s | peak "
                  + juce::String(singleRes.peakDbfs, 1) + " dBFS";

    appendLog("Generated single: " + singleSpikeFile_.getFileName()
              + " (" + juce::String(singleRes.durationSec, 2) + " s, peak "
              + juce::String(singleRes.peakDbfs, 2) + " dBFS)");
    appendLog("Generated batch (3): "
              + juce::File(batchSpikeFiles_[0]).getFileName() + " .. "
              + juce::File(batchSpikeFiles_[2]).getFileName());
    repaint();
}

void RiseItAudioProcessorEditor::updateBarButtons()
{
    const int activeBars = processor_.getSpikeBars();
    for (std::size_t i = 0; i < kSpikeBarChoices.size(); ++i)
    {
        const bool selected = (kSpikeBarChoices[i] == activeBars);
        styleButton(barButtons_[i], selected);
        barButtons_[i].repaint();
    }
}

void RiseItAudioProcessorEditor::markSpikeStale(const juce::String& reason)
{
    spikeStale_ = true;
    // Per AD-12: drag MUST be disabled while output is stale.
    singleDragCard_.setReady(false, "Drag 1 WAV to Playlist", "Stale - regenerate first");
    batchDragCard_.setReady(false, "Drag 3 WAVs to Playlist (Batch)", "Stale - regenerate first");
    for (std::size_t i = 0; i < batchItemCards_.size(); ++i)
    {
        if (batchItemCards_[i] != nullptr)
            batchItemCards_[i]->setReady(false, "Var #" + juce::String(static_cast<int>(i + 1)) + " (stale)");
    }

    statusLine_ = "Stale: " + reason;
    appendLog("STALE: " + reason);
    repaint();
}

void RiseItAudioProcessorEditor::appendLog(const juce::String& line)
{
    const auto stamp = juce::Time::getCurrentTime().formatted("%H:%M:%S");
    eventLog_.add("[" + stamp + "] " + line);
    logView_.setText(eventLog_.joinIntoString("\n"), false);
    logView_.moveCaretToEnd();
}

void RiseItAudioProcessorEditor::copyReportToClipboard()
{
    juce::SystemClipboard::copyTextToClipboard(eventLog_.joinIntoString("\n"));
    statusLine_ = "Status: Spike log copied to clipboard.";
    repaint(statusRect_);
}

bool RiseItAudioProcessorEditor::hasSupportedAudioExtension(const juce::File& file)
{
    const juce::String ext = file.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3";
}

} // namespace riseit
