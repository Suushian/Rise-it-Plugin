#include "ui/SettingsOverlay.h"

#include "plugin/PluginProcessor.h"
#include "ui/Theme.h"

#include <algorithm>

namespace riseit::ui
{

SettingsOverlay::SettingsOverlay()
{
    pathField_.setReadOnly(true);
    pathField_.setMultiLine(false);
    pathField_.setScrollbarsShown(false);
    pathField_.setFont(makeFont(11.8f));
    pathField_.setColour(juce::TextEditor::backgroundColourId, colours::bg);
    pathField_.setColour(juce::TextEditor::outlineColourId, colours::border);
    pathField_.setColour(juce::TextEditor::textColourId, colours::textPrimary);
    addAndMakeVisible(pathField_);

    browseBtn_.setTooltip("Choose a persistent local folder for exported 24-bit WAV files.");
    browseBtn_.onClick = [this] { browseExportFolder(); };
    addAndMakeVisible(browseBtn_);

    openBtn_.setTooltip("Open the current export folder in Windows Explorer.");
    openBtn_.onClick = [this]
    {
        if (onOpenExportDir)
            onOpenExportDir();
    };
    addAndMakeVisible(openBtn_);

    resetBtn_.setTooltip("Reset export directory back to Documents/RiseIt/Exports.");
    resetBtn_.onClick = [this]
    {
        if (onResetExportDir)
            onResetExportDir();
    };
    addAndMakeVisible(resetBtn_);

    sampleRateBox_.addItem("Follow Host Sample Rate (default)", 1);
    sampleRateBox_.addItem("44,100 Hz (44.1 kHz)", 2);
    sampleRateBox_.addItem("48,000 Hz (48 kHz)", 3);
    sampleRateBox_.setSelectedId(1, juce::dontSendNotification);
    sampleRateBox_.setTooltip("Output WAV sample rate. Export bit depth is fixed at 24-bit PCM.");
    sampleRateBox_.onChange = [this]
    {
        const int id = sampleRateBox_.getSelectedId();
        current_.exportSampleRate = (id == 2) ? 44100 : ((id == 3) ? 48000 : 0);
        if (onApply)
            onApply(current_);
    };
    addAndMakeVisible(sampleRateBox_);

    closeBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.24f));
    closeBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent);
    closeBtn_.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(closeBtn_);

    feedbackLabel_.setFont(makeFont(11.0f));
    feedbackLabel_.setColour(juce::Label::textColourId, colours::warn);
    feedbackLabel_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(feedbackLabel_);
}

void SettingsOverlay::syncFromSettings(const GlobalSettings& settings,
                                       const std::filesystem::path& resolvedExportDir,
                                       const std::filesystem::path& settingsFilePath)
{
    current_ = settings;
    resolvedDir_ = resolvedExportDir;
    isOneDrive_ = SettingsManager::isLikelyOneDrivePath(resolvedExportDir);

    const juce::File resolvedFile = RiseItAudioProcessor::stdPathToJuceFile(resolvedExportDir);
    pathField_.setText(resolvedFile.getFullPathName(), false);

    const juce::File cfgFile = RiseItAudioProcessor::stdPathToJuceFile(settingsFilePath);
    settingsPathText_ = "Stored globally in: " + cfgFile.getFullPathName();

    const int srId = (settings.exportSampleRate == 44100) ? 2
                   : (settings.exportSampleRate == 48000) ? 3
                                                          : 1;
    sampleRateBox_.setSelectedId(srId, juce::dontSendNotification);

    if (isOneDrive_)
    {
        feedbackLabel_.setText(
            "Tip: This folder appears to be inside OneDrive. Atomic retry is enabled, "
            "or pick a local folder (e.g. C:\\RiseIt\\Exports) to avoid sync locks.",
            juce::dontSendNotification);
    }
    else
    {
        feedbackLabel_.setText("", juce::dontSendNotification);
    }

    if (getWidth() > 0 && getHeight() > 0)
        resized();
    repaint();
}

void SettingsOverlay::browseExportFolder()
{
    const juce::File startDir = RiseItAudioProcessor::stdPathToJuceFile(resolvedDir_);
    folderChooser_ = std::make_unique<juce::FileChooser>(
        "Select RiseIt Export Folder",
        startDir.exists() ? startDir : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));

    const int flags = juce::FileBrowserComponent::openMode
                      | juce::FileBrowserComponent::canSelectDirectories;

    juce::Component::SafePointer<SettingsOverlay> safeThis(this);
    folderChooser_->launchAsync(flags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;
        const juce::File chosen = chooser.getResult();
        if (chosen.exists() && chosen.isDirectory())
        {
            safeThis->current_.exportDirectory = chosen.getFullPathName().toStdString();
            if (safeThis->onApply)
                safeThis->onApply(safeThis->current_);
        }
    });
}

void SettingsOverlay::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg.withAlpha(0.76f));

    const auto card = cardRect_.toFloat();
    g.setColour(colours::surface);
    g.fillRoundedRectangle(card, 10.0f);
    g.setColour(colours::borderLight);
    g.drawRoundedRectangle(card, 10.0f, 1.2f);

    auto inner = cardRect_.reduced(20, 16);
    g.setColour(colours::textPrimary);
    g.setFont(makeFont(16.0f, true));
    g.drawText("Global Settings", inner.removeFromTop(24), juce::Justification::centredLeft, false);

    g.setColour(colours::textMuted);
    g.setFont(makeFont(11.0f));
    g.drawText("Saved outside project .flp files so projects stay portable across machines.",
               inner.removeFromTop(18), juce::Justification::centredLeft, true);

    inner.removeFromTop(14);
    g.setColour(colours::textPrimary);
    g.setFont(makeFont(12.2f, true));
    g.drawText("Persistent Export Folder (24-bit WAV, non-overwriting vNN)",
               inner.removeFromTop(18), juce::Justification::centredLeft, true);

    inner.removeFromTop(74); // pathField + button row
    if (isOneDrive_)
        inner.removeFromTop(30);

    inner.removeFromTop(8);
    g.setColour(colours::textPrimary);
    g.setFont(makeFont(12.2f, true));
    g.drawText("Export Sample Rate", inner.removeFromTop(18), juce::Justification::centredLeft, true);

    // Footer path caption
    auto footer = cardRect_.reduced(20, 14).removeFromBottom(20);
    footer.removeFromRight(92);
    g.setColour(colours::textDim);
    g.setFont(makeFont(10.2f));
    g.drawText(settingsPathText_, footer, juce::Justification::centredLeft, true);
}

void SettingsOverlay::resized()
{
    const int cardW = std::min(560, getWidth() - 48);
    const int cardH = std::min(320, getHeight() - 48);
    cardRect_ = juce::Rectangle<int>(0, 0, cardW, cardH).withCentre(getLocalBounds().getCentre());

    auto inner = cardRect_.reduced(20, 16);
    inner.removeFromTop(24 + 18 + 14 + 20); // title + subtitle + section header

    pathField_.setBounds(inner.removeFromTop(28));
    inner.removeFromTop(8);

    auto btnRow = inner.removeFromTop(28);
    browseBtn_.setBounds(btnRow.removeFromLeft(100));
    btnRow.removeFromLeft(8);
    openBtn_.setBounds(btnRow.removeFromLeft(104));
    btnRow.removeFromLeft(8);
    resetBtn_.setBounds(btnRow.removeFromLeft(100));

    inner.removeFromTop(6);
    if (isOneDrive_)
        feedbackLabel_.setBounds(inner.removeFromTop(30));
    else
        feedbackLabel_.setBounds({});

    inner.removeFromTop(28); // Export Sample Rate header
    sampleRateBox_.setBounds(inner.removeFromTop(28).removeFromLeft(280));

    closeBtn_.setBounds(cardRect_.getRight() - 102, cardRect_.getBottom() - 42, 82, 28);
}

void SettingsOverlay::mouseDown(const juce::MouseEvent& event)
{
    // Click outside card dismisses overlay cleanly.
    if (!cardRect_.contains(event.getPosition()) && onClose)
        onClose();
}

} // namespace riseit::ui
