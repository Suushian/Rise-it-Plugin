#include "ui/SettingsOverlay.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace riseit::ui
{

namespace
{
juce::String pathToJuce(const std::filesystem::path& p)
{
    const auto u8 = p.u8string();
    return juce::String::fromUTF8(reinterpret_cast<const char*>(u8.data()),
                                  static_cast<int>(u8.size()));
}
} // namespace

SettingsOverlay::SettingsOverlay()
    : scaleBar_({ "100%", "125%", "150%", "200%" }, colours::accent)
{
    setWantsKeyboardFocus(true);

    pathField_.setReadOnly(true);
    pathField_.setFont(makeFont(12.0f));
    pathField_.setColour(juce::TextEditor::backgroundColourId, colours::well);
    pathField_.setColour(juce::TextEditor::outlineColourId, colours::border);
    pathField_.setColour(juce::TextEditor::textColourId, colours::textPrimary);
    pathField_.setTooltip("Rendered WAV files are saved in this folder before dragging to FL Studio.");
    addAndMakeVisible(pathField_);

    browseBtn_.setTooltip("Choose a custom local folder for rendered WAV files.");
    browseBtn_.onClick = [this] { browseExportFolder(); };
    addAndMakeVisible(browseBtn_);

    openBtn_.setTooltip("Open the current Export folder in Windows Explorer.");
    openBtn_.onClick = [this]
    {
        if (onOpenExportDir)
            onOpenExportDir();
    };
    addAndMakeVisible(openBtn_);

    resetBtn_.setTooltip("Restore the default local Documents/RiseIt/Exports folder.");
    resetBtn_.onClick = [this]
    {
        if (onResetExportDir)
            onResetExportDir();
    };
    addAndMakeVisible(resetBtn_);

    sampleRateBox_.addItem("Follow DAW (Recommended)", 1);
    sampleRateBox_.addItem("44,100 Hz", 44100);
    sampleRateBox_.addItem("48,000 Hz", 48000);
    sampleRateBox_.addItem("96,000 Hz", 96000);
    sampleRateBox_.setTooltip("Output WAV sample rate. 'Follow DAW' matches FL Studio's current rate.");
    sampleRateBox_.onChange = [this]
    {
        const int id = sampleRateBox_.getSelectedId();
        current_.exportSampleRate = (id <= 1) ? 0 : id;
        if (onApply)
            onApply(current_);
        feedbackLabel_.setText("Export sample rate saved.", juce::dontSendNotification);
        feedbackLabel_.setColour(juce::Label::textColourId, colours::ok);
    };
    addAndMakeVisible(sampleRateBox_);

    scaleBar_.setTooltip("Scale the RiseIt interface for HiDPI and 4K displays (100% to 200%).");
    scaleBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kScalePercents.size()))
            return;
        const int pct = kScalePercents[static_cast<std::size_t>(idx)];
        current_.uiScalePercent = pct;
        if (onApply)
            onApply(current_);
        feedbackLabel_.setText("UI scale set to " + juce::String(pct) + "%.", juce::dontSendNotification);
        feedbackLabel_.setColour(juce::Label::textColourId, colours::ok);
    };
    addAndMakeVisible(scaleBar_);

    closeBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.24f));
    closeBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent.withAlpha(0.75f));
    closeBtn_.setColour(juce::TextButton::textColourOffId, colours::accentText);
    closeBtn_.setTooltip("Close Settings (Esc).");
    closeBtn_.onClick = [this] { closeAnimated(); };
    addAndMakeVisible(closeBtn_);

    feedbackLabel_.setFont(makeFont(11.0f));
    feedbackLabel_.setColour(juce::Label::textColourId, colours::textMuted);
    addAndMakeVisible(feedbackLabel_);
}

void SettingsOverlay::openAnimated()
{
    openTarget_ = true;
    setVisible(true);
    toFront(true);
    resized();
    grabKeyboardFocus();
    repaint();
}

void SettingsOverlay::closeAnimated()
{
    if (!openTarget_)
        return;
    openTarget_ = false;
    repaint();
}

bool SettingsOverlay::tickAnimation(float dtSec)
{
    bool dirty = scaleBar_.tickAnimation(dtSec);
    const float target = openTarget_ ? 1.0f : 0.0f;
    const float next = dampTowards(openAnim_, target, openTarget_ ? 20.0f : 24.0f, dtSec);
    if (next != openAnim_)
    {
        openAnim_ = next;
        setAlpha(std::clamp(openAnim_, 0.0f, 1.0f));
        resized();
        repaint();
        dirty = true;

        if (!openTarget_ && openAnim_ <= 0.005f)
        {
            openAnim_ = 0.0f;
            setVisible(false);
            if (onClose)
                onClose();
        }
    }
    return dirty;
}

void SettingsOverlay::syncFromSettings(const GlobalSettings& settings,
                                       const std::filesystem::path& resolvedExportDir,
                                       const std::filesystem::path& settingsFilePath)
{
    current_ = settings;
    resolvedDir_ = resolvedExportDir;
    settingsPathText_ = pathToJuce(settingsFilePath);
    isOneDrive_ = SettingsManager::isLikelyOneDrivePath(resolvedExportDir);

    pathField_.setText(pathToJuce(resolvedExportDir), juce::dontSendNotification);

    const int srId = (settings.exportSampleRate == 44100
                      || settings.exportSampleRate == 48000
                      || settings.exportSampleRate == 96000)
                         ? settings.exportSampleRate
                         : 1;
    sampleRateBox_.setSelectedId(srId, juce::dontSendNotification);

    const int sanitized = sanitizeUiScalePercent(settings.uiScalePercent);
    int scaleIdx = 0;
    for (int i = 0; i < static_cast<int>(kScalePercents.size()); ++i)
        if (kScalePercents[static_cast<std::size_t>(i)] == sanitized)
            scaleIdx = i;
    scaleBar_.setSelectedIndex(scaleIdx, false);

    feedbackLabel_.setText({}, juce::dontSendNotification);
    repaint();
}

void SettingsOverlay::browseExportFolder()
{
    const juce::File initial(pathToJuce(resolvedDir_));
    folderChooser_ = std::make_unique<juce::FileChooser>(
        "Select RiseIt Export Folder", initial);
    const auto flags = juce::FileBrowserComponent::openMode
                       | juce::FileBrowserComponent::canSelectDirectories;
    folderChooser_->launchAsync(flags, [this](const juce::FileChooser& chooser)
    {
        const auto selected = chooser.getResult();
        if (!selected.exists())
            return;

        const auto utf8 = selected.getFullPathName().toRawUTF8();
        current_.exportDirectoryUtf8 = utf8;
        resolvedDir_ = std::filesystem::path(
            reinterpret_cast<const char8_t*>(utf8));
        isOneDrive_ = SettingsManager::isLikelyOneDrivePath(resolvedDir_);
        pathField_.setText(selected.getFullPathName(), juce::dontSendNotification);

        if (onApply)
            onApply(current_);
        feedbackLabel_.setText("Export folder updated.", juce::dontSendNotification);
        feedbackLabel_.setColour(juce::Label::textColourId, colours::ok);
        repaint();
    });
}

void SettingsOverlay::resized()
{
    const int cardW = juce::jmin(568, getWidth() - 56);
    const int cardH = 382;
    const int slideOffset = static_cast<int>(std::round((1.0f - openAnim_) * -16.0f));
    cardRect_ = getLocalBounds().withSizeKeepingCentre(cardW, cardH).translated(0, slideOffset);

    auto inner = cardRect_.reduced(24, 20);
    inner.removeFromTop(42); // title & subtitle

    inner.removeFromTop(18); // "EXPORT FOLDER" label
    auto pathRow = inner.removeFromTop(30);
    browseBtn_.setBounds(pathRow.removeFromRight(92));
    pathRow.removeFromRight(8);
    pathField_.setBounds(pathRow);

    inner.removeFromTop(8);
    auto btnRow = inner.removeFromTop(27);
    openBtn_.setBounds(btnRow.removeFromLeft(110));
    btnRow.removeFromLeft(8);
    resetBtn_.setBounds(btnRow.removeFromLeft(110));

    inner.removeFromTop(isOneDrive_ ? 34 : 18);

    inner.removeFromTop(18); // "EXPORT SAMPLE RATE" label
    sampleRateBox_.setBounds(inner.removeFromTop(28).removeFromLeft(252));

    inner.removeFromTop(16);
    inner.removeFromTop(18); // "UI SCALE" label
    scaleBar_.setBounds(inner.removeFromTop(32).removeFromLeft(280));

    auto footer = cardRect_.reduced(24, 18).removeFromBottom(30);
    closeBtn_.setBounds(footer.removeFromRight(92));
    feedbackLabel_.setBounds(footer.withTrimmedRight(12));
}

void SettingsOverlay::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xc805070e));

    const auto card = cardRect_.toFloat();
    drawSoftGlowRect(g, card, 12.0f, colours::accent, 0.30f, 12.0f);
    g.setColour(juce::Colours::black.withAlpha(0.72f));
    g.fillRoundedRectangle(card.translated(0.0f, 8.0f), 12.0f);

    juce::ColourGradient cardGrad(colours::surface.brighter(0.04f), card.getX(), card.getY(),
                                  colours::bg, card.getX(), card.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(card, 11.0f);
    g.setColour(colours::borderLight.withAlpha(0.85f));
    g.drawRoundedRectangle(card, 11.0f, 1.15f);

    auto inner = cardRect_.reduced(24, 20);
    auto hdr = inner.removeFromTop(42);

    // Subtle gear emblem next to Settings heading
    drawGearIcon(g, { static_cast<float>(hdr.getX()), static_cast<float>(hdr.getY() + 2), 18.0f, 18.0f },
                 colours::accentText);
    g.setColour(colours::textPrimary);
    g.setFont(makeFont(16.0f, true));
    g.drawText("Settings", hdr.withTrimmedLeft(25).removeFromTop(22), juce::Justification::centredLeft);

    g.setColour(colours::textMuted);
    g.setFont(makeFont(10.8f));
    g.drawText("Persistent configuration  |  " + settingsPathText_,
               hdr.withTrimmedTop(22), juce::Justification::centredLeft, true);

    g.setColour(colours::border);
    g.drawHorizontalLine(hdr.getBottom() - 2, card.getX() + 24.0f, card.getRight() - 24.0f);

    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(9.4f, true));
    g.drawText("EXPORT FOLDER (24-BIT PCM WAV)", inner.removeFromTop(18), juce::Justification::bottomLeft);
    inner.removeFromTop(30 + 8 + 27);

    if (isOneDrive_)
    {
        auto warnBox = inner.removeFromTop(28).reduced(0, 3).toFloat();
        g.setColour(colours::warn.withAlpha(0.13f));
        g.fillRoundedRectangle(warnBox, 5.0f);
        g.setColour(colours::warn.withAlpha(0.55f));
        g.drawRoundedRectangle(warnBox, 5.0f, 1.0f);
        g.setColour(colours::warn);
        g.setFont(makeFont(10.3f));
        g.drawText("Tip: OneDrive path detected. A local folder avoids sync locks during DAW playback.",
                   warnBox.reduced(8.0f, 0.0f), juce::Justification::centredLeft, true);
        inner.removeFromTop(6);
    }
    else
    {
        inner.removeFromTop(18);
    }

    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(9.4f, true));
    g.drawText("EXPORT SAMPLE RATE", inner.removeFromTop(18), juce::Justification::bottomLeft);
    inner.removeFromTop(28 + 16);

    g.drawText("UI SCALE (HIDPI / 4K)", inner.removeFromTop(18), juce::Justification::bottomLeft);

    g.setColour(colours::border.withAlpha(0.75f));
    g.drawHorizontalLine(cardRect_.getBottom() - 56, card.getX() + 24.0f, card.getRight() - 24.0f);
}

void SettingsOverlay::mouseDown(const juce::MouseEvent& event)
{
    if (!cardRect_.contains(event.getPosition()))
        closeAnimated();
}

bool SettingsOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        closeAnimated();
        return true;
    }
    return false;
}

} // namespace riseit::ui
