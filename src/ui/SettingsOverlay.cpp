#include "ui/SettingsOverlay.h"

#include "plugin/PluginProcessor.h"
#include "ui/Theme.h"

#include <algorithm>

namespace riseit::ui
{

SettingsOverlay::SettingsOverlay()
{
    setWantsKeyboardFocus(true);

    pathField_.setReadOnly(true);
    pathField_.setMultiLine(false);
    pathField_.setScrollbarsShown(false);
    pathField_.setFont(makeFont(11.6f));
    pathField_.setColour(juce::TextEditor::backgroundColourId, colours::bg);
    pathField_.setColour(juce::TextEditor::outlineColourId, colours::border);
    pathField_.setColour(juce::TextEditor::textColourId, colours::textPrimary);
    pathField_.setTooltip("Active persistent folder where 24-bit WAV files are exported.");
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

    for (std::size_t i = 0; i < kScalePercents.size(); ++i)
    {
        const int pct = kScalePercents[i];
        auto& btn = scaleButtons_[i];
        btn.setButtonText(juce::String(pct) + "%");
        btn.setTooltip("Set UI scale multiplier to " + juce::String(pct)
                       + "% (works alongside Windows/FL Studio DPI scaling).");
        btn.onClick = [this, pct]
        {
            if (current_.uiScalePercent == pct)
                return;
            current_.uiScalePercent = pct;
            updateScaleButtonStyles();
            if (onApply)
                onApply(current_);
        };
        addAndMakeVisible(btn);
    }

    closeBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.24f));
    closeBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent);
    closeBtn_.setTooltip("Close settings (Esc).");
    closeBtn_.onClick = [this]
    {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(closeBtn_);

    feedbackLabel_.setFont(makeFont(10.8f));
    feedbackLabel_.setColour(juce::Label::textColourId, colours::warn);
    feedbackLabel_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(feedbackLabel_);
}

void SettingsOverlay::updateScaleButtonStyles()
{
    for (std::size_t i = 0; i < kScalePercents.size(); ++i)
    {
        const bool active = (current_.uiScalePercent == kScalePercents[i]);
        auto& btn = scaleButtons_[i];
        btn.setToggleState(active, juce::dontSendNotification);
        btn.setColour(juce::TextButton::buttonColourId,
                      active ? colours::accent.withAlpha(0.24f) : colours::surfaceAlt);
        btn.setColour(juce::TextButton::textColourOffId,
                      active ? colours::accentText : colours::textMuted);
        btn.setColour(juce::TextButton::textColourOnId, colours::textPrimary);
        btn.setColour(juce::ComboBox::outlineColourId,
                      active ? colours::accent : colours::border);
        btn.repaint();
    }
}

void SettingsOverlay::syncFromSettings(const GlobalSettings& settings,
                                       const std::filesystem::path& resolvedExportDir,
                                       const std::filesystem::path& settingsFilePath)
{
    current_ = SettingsManager::sanitize(settings);
    resolvedDir_ = resolvedExportDir;
    isOneDrive_ = SettingsManager::isLikelyOneDrivePath(resolvedExportDir);

    const juce::File resolvedFile = RiseItAudioProcessor::stdPathToJuceFile(resolvedExportDir);
    pathField_.setText(resolvedFile.getFullPathName(), false);

    const juce::File cfgFile = RiseItAudioProcessor::stdPathToJuceFile(settingsFilePath);
    settingsPathText_ = "Config: " + cfgFile.getFullPathName();

    const int srId = (current_.exportSampleRate == 44100) ? 2
                   : (current_.exportSampleRate == 48000) ? 3
                                                          : 1;
    sampleRateBox_.setSelectedId(srId, juce::dontSendNotification);
    updateScaleButtonStyles();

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
    g.fillAll(colours::bg.withAlpha(0.78f));

    const auto card = cardRect_.toFloat();
    // Soft outer drop shadow
    g.setColour(juce::Colours::black.withAlpha(0.42f));
    g.fillRoundedRectangle(card.expanded(3.0f).translated(0.0f, 5.0f), 12.0f);

    g.setColour(colours::surface);
    g.fillRoundedRectangle(card, 10.0f);
    g.setColour(colours::borderLight);
    g.drawRoundedRectangle(card, 10.0f, 1.15f);

    auto inner = cardRect_.reduced(22, 16);
    g.setColour(colours::textPrimary);
    g.setFont(makeFont(16.0f, true));
    g.drawText("Global Settings", inner.removeFromTop(23), juce::Justification::centredLeft, false);

    g.setColour(colours::textMuted);
    g.setFont(makeFont(10.9f));
    g.drawText("Stored globally outside .flp project files so projects stay portable across machines.",
               inner.removeFromTop(17), juce::Justification::centredLeft, true);

    inner.removeFromTop(8);
    g.setColour(colours::border);
    g.drawHorizontalLine(inner.getY(), static_cast<float>(inner.getX()), static_cast<float>(inner.getRight()));
    inner.removeFromTop(11);

    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(9.6f));
    g.drawText("PERSISTENT EXPORT FOLDER (24-BIT WAV, NON-OVERWRITING vNN)",
               inner.removeFromTop(15), juce::Justification::centredLeft, true);

    // Row headers anchored directly to actual control positions
    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(9.6f));
    g.drawText("EXPORT SAMPLE RATE",
               sampleRateBox_.getX(), sampleRateBox_.getY() - 16, sampleRateBox_.getWidth(), 13,
               juce::Justification::centredLeft, false);

    g.drawText("UI SCALE (DPI MULTIPLIER)",
               scaleButtons_[0].getX(), scaleButtons_[0].getY() - 16, 220, 13,
               juce::Justification::centredLeft, false);

    // Keyboard shortcut reference strip
    const auto kbRect = juce::Rectangle<int>(
        cardRect_.getX() + 22, cardRect_.getBottom() - 74, cardRect_.getWidth() - 44, 24);
    g.setColour(colours::bg.withAlpha(0.75f));
    g.fillRoundedRectangle(kbRect.toFloat(), 5.0f);
    g.setColour(colours::border.withAlpha(0.7f));
    g.drawRoundedRectangle(kbRect.toFloat(), 5.0f, 0.85f);
    g.setColour(colours::textMuted);
    g.setFont(makeFont(10.0f));
    g.drawText("Shortcuts:  Space Preview  |  Enter Render  |  Esc Cancel/Close  |  A Advanced  |  1-5 Variations  |  Right-click Reset/Copy",
               kbRect.reduced(8, 0), juce::Justification::centred, true);

    // Footer config path caption
    auto footer = cardRect_.reduced(22, 13).removeFromBottom(24);
    footer.removeFromRight(94);
    g.setColour(colours::textDim);
    g.setFont(makeFont(10.0f));
    g.drawText(settingsPathText_, footer, juce::Justification::centredLeft, true);
}

void SettingsOverlay::resized()
{
    const int cardW = std::min(610, getWidth() - 44);
    const int cardH = std::min(isOneDrive_ ? 352 : 322, getHeight() - 40);
    cardRect_ = juce::Rectangle<int>(0, 0, cardW, cardH).withCentre(getLocalBounds().getCentre());

    auto inner = cardRect_.reduced(22, 16);
    inner.removeFromTop(23 + 17 + 8 + 11 + 17); // header + divider + export label

    pathField_.setBounds(inner.removeFromTop(28));
    inner.removeFromTop(8);

    auto btnRow = inner.removeFromTop(27);
    browseBtn_.setBounds(btnRow.removeFromLeft(98));
    btnRow.removeFromLeft(7);
    openBtn_.setBounds(btnRow.removeFromLeft(102));
    btnRow.removeFromLeft(7);
    resetBtn_.setBounds(btnRow.removeFromLeft(98));

    if (isOneDrive_)
    {
        inner.removeFromTop(6);
        feedbackLabel_.setBounds(inner.removeFromTop(28));
    }
    else
    {
        feedbackLabel_.setBounds({});
    }

    inner.removeFromTop(28); // Export SR + UI Scale header row
    auto splitRow = inner.removeFromTop(28);
    sampleRateBox_.setBounds(splitRow.removeFromLeft(252));
    splitRow.removeFromLeft(20);
    const int sBtnW = std::max(50, (splitRow.getWidth() - 12) / 4);
    for (std::size_t i = 0; i < scaleButtons_.size(); ++i)
    {
        scaleButtons_[i].setBounds(splitRow.removeFromLeft(sBtnW));
        if (i + 1U < scaleButtons_.size())
            splitRow.removeFromLeft(4);
    }

    closeBtn_.setBounds(cardRect_.getRight() - 104, cardRect_.getBottom() - 40, 82, 27);
}

void SettingsOverlay::mouseDown(const juce::MouseEvent& event)
{
    // Click outside card dismisses overlay cleanly.
    if (!cardRect_.contains(event.getPosition()) && onClose)
        onClose();
}

bool SettingsOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();
        return true;
    }
    return false;
}

} // namespace riseit::ui
