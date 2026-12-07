#include "ui/SettingsOverlay.h"
#include "common/RiseItConfig.h"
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
    : scaleBar_({ "100%", "125%", "150%", "200%" }, colours::accent,
                BacklitSegmentBar::Style::SolidAccent, true)
{
    setWantsKeyboardFocus(true);

    pathField_.setReadOnly(true);
    pathField_.setFont(makeFont(11.8f));
    pathField_.setColour(juce::TextEditor::backgroundColourId, colours::well);
    pathField_.setColour(juce::TextEditor::outlineColourId, colours::border.withAlpha(0.65f));
    pathField_.setColour(juce::TextEditor::textColourId, colours::textPrimary);
    pathField_.setTooltip("Rendered WAV files are saved in this folder before dragging to FL Studio.");
    addAndMakeVisible(pathField_);

    browseBtn_.setMouseClickGrabsKeyboardFocus(false);
    browseBtn_.setTooltip("Choose a custom local folder for rendered WAV files.");
    browseBtn_.onClick = [this] { browseExportFolder(); };
    addAndMakeVisible(browseBtn_);

    openBtn_.setMouseClickGrabsKeyboardFocus(false);
    openBtn_.setTooltip("Open the current Export folder in Windows Explorer.");
    openBtn_.onClick = [this]
    {
        if (onOpenExportDir)
            onOpenExportDir();
    };
    addAndMakeVisible(openBtn_);

    resetBtn_.setMouseClickGrabsKeyboardFocus(false);
    resetBtn_.setTooltip("Restore the default local Documents/RiseIt/Exports folder.");
    resetBtn_.onClick = [this]
    {
        if (onResetExportDir)
            onResetExportDir();
    };
    addAndMakeVisible(resetBtn_);

    sampleRateBox_.setMouseClickGrabsKeyboardFocus(false);
    sampleRateBox_.addItem("Follow DAW (Recommended)", 1);
    sampleRateBox_.addItem("44,100 Hz", 44100);
    sampleRateBox_.addItem("48,000 Hz", 48000);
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

    closeBtn_.setMouseClickGrabsKeyboardFocus(false);
    closeBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.22f));
    closeBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent.withAlpha(0.72f));
    closeBtn_.setColour(juce::TextButton::textColourOffId, colours::accentText);
    closeBtn_.setTooltip("Close Settings (Esc).");
    closeBtn_.onClick = [this] { closeAnimated(); };
    addAndMakeVisible(closeBtn_);

    feedbackLabel_.setFont(makeFont(10.8f));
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
    const float next = dampTowards(openAnim_, target, openTarget_ ? 18.0f : 23.0f, dtSec);
    if (next != openAnim_)
    {
        openAnim_ = next;
        setAlpha(std::clamp(openAnim_, 0.0f, 1.0f));
        if (computeCardRect() != cardRect_)
            resized();
        repaint();
        dirty = true;

        if (!openTarget_ && openAnim_ <= 0.002f)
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

    const int srId = (settings.exportSampleRate == 44100 || settings.exportSampleRate == 48000)
                         ? settings.exportSampleRate
                         : 1;
    sampleRateBox_.setSelectedId(srId, juce::dontSendNotification);

    const int sanitized = SettingsManager::sanitize(settings).uiScalePercent;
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
        current_.exportDirectory = utf8;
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

juce::Rectangle<int> SettingsOverlay::computeCardRect() const
{
    const float ease = easeOutCubic(openAnim_);
    const int baseW = juce::jlimit(280, 578, getWidth() - 56);
    const int baseH = 418;
    const int shrink = static_cast<int>(std::round((1.0f - ease) * 16.0f));
    const int slideY = static_cast<int>(std::round((1.0f - ease) * -12.0f));
    return getLocalBounds().withSizeKeepingCentre(baseW - shrink, baseH - shrink / 2).translated(0, slideY);
}

void SettingsOverlay::resized()
{
    cardRect_ = computeCardRect();

    auto inner = cardRect_.reduced(24, 20);
    inner.removeFromTop(42);

    inner.removeFromTop(18);
    auto pathRow = inner.removeFromTop(30);
    browseBtn_.setBounds(pathRow.removeFromRight(90));
    pathRow.removeFromRight(8);
    pathField_.setBounds(pathRow);

    inner.removeFromTop(8);
    auto btnRow = inner.removeFromTop(27);
    openBtn_.setBounds(btnRow.removeFromLeft(108));
    btnRow.removeFromLeft(8);
    resetBtn_.setBounds(btnRow.removeFromLeft(108));

    inner.removeFromTop(isOneDrive_ ? 34 : 18);

    inner.removeFromTop(18);
    sampleRateBox_.setBounds(inner.removeFromTop(28).removeFromLeft(248));

    inner.removeFromTop(14);
    inner.removeFromTop(18);
    scaleBar_.setBounds(inner.removeFromTop(32).removeFromLeft(276));

    auto footer = cardRect_.reduced(24, 16).removeFromBottom(30);
    closeBtn_.setBounds(footer.removeFromRight(90));
    feedbackLabel_.setBounds(footer.withTrimmedRight(12));
}

void SettingsOverlay::paint(juce::Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    juce::ColourGradient vig(juce::Colour(0xc204060d), full.getCentreX(), full.getCentreY(),
                             juce::Colour(0xe2020308), full.getX(), full.getY(), true);
    g.setGradientFill(vig);
    g.fillRect(full);

    const auto card = cardRect_.toFloat();
    drawSoftGlowRect(g, card, 13.0f, colours::accent, 0.28f, 14.0f);
    g.setColour(juce::Colours::black.withAlpha(0.76f));
    g.fillRoundedRectangle(card.translated(0.0f, 10.0f), 13.0f);

    juce::ColourGradient cardGrad(colours::surface.brighter(0.03f), card.getX(), card.getY(),
                                  colours::bg, card.getX(), card.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(card, 12.0f);
    drawSpecularTopEdge(g, card, 18.0f, 0.14f);
    g.setColour(colours::borderLight.withAlpha(0.68f));
    g.drawRoundedRectangle(card, 12.0f, 1.0f);

    auto inner = cardRect_.reduced(24, 20);
    auto hdr = inner.removeFromTop(42);

    drawGearIcon(g, { static_cast<float>(hdr.getX()), static_cast<float>(hdr.getY() + 2), 18.0f, 18.0f },
                 colours::accentText);
    g.setColour(colours::textPrimary);
    g.setFont(makeDisplayFont(16.8f, -0.01f));
    g.drawText("Settings", hdr.withTrimmedLeft(25).removeFromTop(22), juce::Justification::centredLeft);

    const juce::String verStr = "RiseIt  v"
                                + juce::String::fromUTF8(kPluginVersion.data(), static_cast<int>(kPluginVersion.size()));
    g.setColour(colours::textDim);
    g.setFont(makeMonoFont(9.8f));
    g.drawText(verStr, hdr.removeFromTop(22), juce::Justification::centredRight, false);

    g.setColour(colours::textDim);
    g.setFont(makeMonoFont(9.5f));
    g.drawText(settingsPathText_, hdr, juce::Justification::centredLeft, true);

    g.setColour(colours::border.withAlpha(0.55f));
    g.drawHorizontalLine(hdr.getBottom() - 2, card.getX() + 24.0f, card.getRight() - 24.0f);

    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(8.9f, true));
    g.drawText("EXPORT FOLDER  (24-BIT PCM WAV)", inner.removeFromTop(18), juce::Justification::bottomLeft);
    inner.removeFromTop(30 + 8 + 27);

    if (isOneDrive_)
    {
        auto warnBox = inner.removeFromTop(28).reduced(0, 3).toFloat();
        g.setColour(colours::warn.withAlpha(0.11f));
        g.fillRoundedRectangle(warnBox, 5.5f);
        g.setColour(colours::warn.withAlpha(0.45f));
        g.drawRoundedRectangle(warnBox, 5.5f, 0.85f);
        g.setColour(colours::warn);
        g.setFont(makeFont(10.1f));
        g.drawText("Tip: OneDrive path detected. A local folder avoids sync locks during DAW playback.",
                   warnBox.reduced(8.0f, 0.0f), juce::Justification::centredLeft, true);
        inner.removeFromTop(6);
    }
    else
    {
        inner.removeFromTop(18);
    }

    g.setColour(colours::textLabel);
    g.setFont(makeTrackedLabelFont(8.9f, true));
    g.drawText("EXPORT SAMPLE RATE", inner.removeFromTop(18), juce::Justification::bottomLeft);
    inner.removeFromTop(28 + 14);

    g.drawText("UI SCALE  (HIDPI / 4K)", inner.removeFromTop(18), juce::Justification::bottomLeft);

    // Compact minimalist keyboard shortcut keycap guide tucked cleanly inside Settings
    const float guideY = static_cast<float>(cardRect_.getBottom() - 94);
    const juce::Rectangle<float> guideBox(card.getX() + 24.0f, guideY, card.getWidth() - 48.0f, 30.0f);
    g.setColour(colours::well.withAlpha(0.68f));
    g.fillRoundedRectangle(guideBox, 6.0f);
    g.setColour(colours::border.withAlpha(0.42f));
    g.drawRoundedRectangle(guideBox, 6.0f, 0.75f);

    float kx = guideBox.getX() + 10.0f;
    const float kcy = guideBox.getCentreY();
    kx += drawKeycapBadge(g, kx, kcy, "P", "Presets");
    kx += drawKeycapBadge(g, kx, kcy, "Space", "Preview");
    kx += drawKeycapBadge(g, kx, kcy, "Enter", "Render");
    kx += drawKeycapBadge(g, kx, kcy, "A", "Advanced");
    kx += drawKeycapBadge(g, kx, kcy, "1-5", "Bars");
    drawKeycapBadge(g, kx, kcy, "Esc", "Close");

    g.setColour(colours::border.withAlpha(0.50f));
    g.drawHorizontalLine(cardRect_.getBottom() - 54, card.getX() + 24.0f, card.getRight() - 24.0f);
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
