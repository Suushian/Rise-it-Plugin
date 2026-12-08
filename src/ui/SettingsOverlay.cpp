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

void drawHairlineGradientDivider(juce::Graphics& g, float x0, float x1, float y, float alpha = 0.55f)
{
    if (x1 - x0 < 8.0f)
        return;
    juce::ColourGradient line(juce::Colours::transparentWhite, x0, y,
                              juce::Colours::transparentWhite, x1, y, false);
    line.addColour(0.10, colours::border.withAlpha(alpha));
    line.addColour(0.50, colours::borderLight.withAlpha(alpha));
    line.addColour(0.90, colours::border.withAlpha(alpha));
    g.setGradientFill(line);
    g.fillRect(x0, y, x1 - x0, 1.0f);
}

void drawGlassSectionCard(juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
{
    juce::ColourGradient fill(colours::well.brighter(0.03f).withAlpha(0.84f), r.getX(), r.getY(),
                              colours::well.darker(0.06f).withAlpha(0.88f), r.getX(), r.getBottom(), false);
    g.setGradientFill(fill);
    g.fillRoundedRectangle(r, rad);
    drawSpecularTopEdge(g, r, 12.0f, 0.085f);
    g.setColour(colours::border.withAlpha(0.48f));
    g.drawRoundedRectangle(r, rad, 0.85f);
}
} // namespace

SettingsOverlay::SettingsOverlay()
    : sampleRateBar_({ "Follow DAW", "44.1 kHz", "48 kHz" }, colours::accent,
                     BacklitSegmentBar::Style::SubtleGlass, false),
      scaleBar_({ "100%", "125%", "150%", "200%" }, colours::accent,
                BacklitSegmentBar::Style::SolidAccent, true)
{
    setWantsKeyboardFocus(true);

    headerCloseBtn_.setMouseClickGrabsKeyboardFocus(false);
    headerCloseBtn_.setVisualStyle(colours::borderLight, false, false, colours::textMuted);
    headerCloseBtn_.setIcon([](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        drawCloseIcon(g, r.reduced(1.5f), c);
    });
    headerCloseBtn_.setTooltip("Close Settings (Esc).");
    headerCloseBtn_.onClick = [this] { closeAnimated(); };
    addAndMakeVisible(headerCloseBtn_);

    pathField_.setReadOnly(true);
    pathField_.setJustification(juce::Justification::centredLeft);
    pathField_.setIndents(10, 0);
    pathField_.setFont(makePathMonoFont(10.5f));
    pathField_.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff070a12));
    pathField_.setColour(juce::TextEditor::outlineColourId, colours::border.withAlpha(0.55f));
    pathField_.setColour(juce::TextEditor::textColourId, colours::textPrimary);
    pathField_.setTooltip("Rendered 24-bit PCM WAV files are saved in this folder before dragging to FL Studio.");
    addAndMakeVisible(pathField_);

    browseBtn_.setMouseClickGrabsKeyboardFocus(false);
    browseBtn_.setVisualStyle(colours::accent, false, false, colours::accentText);
    browseBtn_.setIcon([](juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        drawFolderIcon(g, r.reduced(0.5f), c);
    });
    browseBtn_.setTooltip("Choose a custom local folder for rendered WAV files.");
    browseBtn_.onClick = [this] { browseExportFolder(); };
    addAndMakeVisible(browseBtn_);

    openBtn_.setMouseClickGrabsKeyboardFocus(false);
    openBtn_.setVisualStyle(colours::borderLight, false, false, colours::textPrimary);
    openBtn_.setTooltip("Open the current Export folder in Windows Explorer.");
    openBtn_.onClick = [this]
    {
        if (onOpenExportDir)
            onOpenExportDir();
    };
    addAndMakeVisible(openBtn_);

    resetBtn_.setMouseClickGrabsKeyboardFocus(false);
    resetBtn_.setVisualStyle(colours::border, false, false, colours::textMuted);
    resetBtn_.setTooltip("Restore the default local Documents/RiseIt/Exports folder.");
    resetBtn_.onClick = [this]
    {
        if (onResetExportDir)
            onResetExportDir();
        showSavedFeedback("Restored default export folder.");
    };
    addAndMakeVisible(resetBtn_);

    sampleRateBar_.setTooltip("Output WAV sample rate. Follow DAW matches FL Studio's current project rate.");
    sampleRateBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kSampleRates.size()))
            return;
        current_.exportSampleRate = kSampleRates[static_cast<std::size_t>(idx)];
        if (onApply)
            onApply(current_);
        const juce::String label = (current_.exportSampleRate == 0)
                                       ? "Follow DAW"
                                       : (juce::String(current_.exportSampleRate / 1000.0, 1) + " kHz");
        showSavedFeedback("Export sample rate set to " + label + ".");
    };
    addAndMakeVisible(sampleRateBar_);

    scaleBar_.setTooltip("Scale the RiseIt interface for HiDPI and 4K displays (100% to 200%).");
    scaleBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= static_cast<int>(kScalePercents.size()))
            return;
        const int pct = kScalePercents[static_cast<std::size_t>(idx)];
        current_.uiScalePercent = pct;
        if (onApply)
            onApply(current_);
        showSavedFeedback("UI scale set to " + juce::String(pct) + "%.");
    };
    addAndMakeVisible(scaleBar_);

    // Accent LED colour picker (6 curated hardware palette swatches)
    accentBar_ = BacklitSegmentBar(
        { "Cyan", "Magenta", "Emerald", "Amber", "Violet", "Rose" },
        colours::accent,
        BacklitSegmentBar::Style::SolidAccent,
        false);
    accentBar_.setTooltip("Choose the accent LED colour for knobs, buttons, bars, and glow.");
    accentBar_.onSelectionChanged = [this](int idx)
    {
        if (idx < 0 || idx >= 6)
            return;
        static constexpr std::uint32_t kAccentValues[6] = {
            0xff22c8ffU, 0xffd946efU, 0xff10b981U, 0xfff59e0bU, 0xff8b5cf6U, 0xffef4444U
        };
        static constexpr const char* kAccentNames[6] = {
            "Cyan", "Magenta", "Emerald", "Amber", "Violet", "Rose"
        };
        current_.accentColor = kAccentValues[static_cast<std::size_t>(idx)];
        accentBar_.setActiveColour(juce::Colour(current_.accentColor));
        if (onApply)
            onApply(current_);
        showSavedFeedback("Accent LED colour set to " + juce::String(kAccentNames[static_cast<std::size_t>(idx)]) + ".");
    };
    addAndMakeVisible(accentBar_);

    closeBtn_.setMouseClickGrabsKeyboardFocus(false);
    closeBtn_.setVisualStyle(colours::accent, true, false, colours::textOnAccent);
    closeBtn_.setTooltip("Close Settings (Esc).");
    closeBtn_.onClick = [this] { closeAnimated(); };
    addAndMakeVisible(closeBtn_);
}

void SettingsOverlay::showSavedFeedback(const juce::String& message)
{
    hasSavedFeedback_ = true;
    feedbackText_ = message;
    repaint(footerRect_);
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
    bool dirty = false;
    dirty = sampleRateBar_.tickAnimation(dtSec) || dirty;
    dirty = scaleBar_.tickAnimation(dtSec) || dirty;
    dirty = headerCloseBtn_.tickAnimation(dtSec) || dirty;
    dirty = browseBtn_.tickAnimation(dtSec) || dirty;
    dirty = openBtn_.tickAnimation(dtSec) || dirty;
    dirty = resetBtn_.tickAnimation(dtSec) || dirty;
    dirty = closeBtn_.tickAnimation(dtSec) || dirty;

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
    const bool prevOneDrive = isOneDrive_;
    isOneDrive_ = SettingsManager::isLikelyOneDrivePath(resolvedExportDir);

    pathField_.setText(pathToJuce(resolvedExportDir), juce::dontSendNotification);

    int srIdx = 0;
    for (int i = 0; i < static_cast<int>(kSampleRates.size()); ++i)
        if (kSampleRates[static_cast<std::size_t>(i)] == settings.exportSampleRate)
            srIdx = i;
    sampleRateBar_.setSelectedIndex(srIdx, false);

    const int sanitized = SettingsManager::sanitize(settings).uiScalePercent;
    int scaleIdx = 0;
    for (int i = 0; i < static_cast<int>(kScalePercents.size()); ++i)
        if (kScalePercents[static_cast<std::size_t>(i)] == sanitized)
            scaleIdx = i;
    scaleBar_.setSelectedIndex(scaleIdx, false);

    // Set accent colour segment from saved setting
    static constexpr std::uint32_t kAccentValues[6] = {
        0xff22c8ffU, 0xffd946efU, 0xff10b981U, 0xfff59e0bU, 0xff8b5cf6U, 0xffef4444U
    };
    int accentIdx = 0;
    for (int i = 0; i < 6; ++i)
    {
        if (kAccentValues[i] == settings.accentColor)
        {
            accentIdx = i;
            break;
        }
    }
    accentBar_.setSelectedIndex(accentIdx, false);

    hasSavedFeedback_ = false;
    feedbackText_ = "Changes save automatically.";
    if (prevOneDrive != isOneDrive_)
        resized();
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
        resized();
        showSavedFeedback("Export folder updated.");
        repaint();
    });
}

juce::Rectangle<int> SettingsOverlay::computeCardRect() const
{
    const float ease = easeOutCubic(openAnim_);
    const int baseW = juce::jlimit(340, 612, getWidth() - 48);
    const int targetH = isOneDrive_ ? 528 : 500;
    const int baseH = std::min(targetH, std::max(380, getHeight() - 32));
    const int shrink = static_cast<int>(std::round((1.0f - ease) * 16.0f));
    const int slideY = static_cast<int>(std::round((1.0f - ease) * -12.0f));
    return getLocalBounds().withSizeKeepingCentre(baseW - shrink, baseH - shrink / 2).translated(0, slideY);
}

void SettingsOverlay::resized()
{
    cardRect_ = computeCardRect();

    // Header top strip (58 px)
    auto header = cardRect_.withHeight(58).reduced(22, 0);
    headerCloseBtn_.setBounds(header.removeFromRight(32).withSizeKeepingCentre(32, 32));

    auto body = cardRect_.withTrimmedTop(58).withTrimmedBottom(52).reduced(22, 11);

    // Module Card 1: Export Destination
    const int exportH = isOneDrive_ ? 134 : 106;
    exportCardRect_ = body.removeFromTop(exportH);
    {
        auto ec = exportCardRect_.reduced(16, 10);
        ec.removeFromTop(20); // label header row
        auto pathRow = ec.removeFromTop(28);
        browseBtn_.setBounds(pathRow.removeFromRight(110));
        pathRow.removeFromRight(8);
        pathField_.setBounds(pathRow);

        ec.removeFromTop(6);
        auto actionRow = ec.removeFromTop(27);
        openBtn_.setBounds(actionRow.removeFromLeft(116));
        actionRow.removeFromLeft(6);
        resetBtn_.setBounds(actionRow.removeFromLeft(112));
    }

    body.removeFromTop(9);

    // Module Card 2: Audio & Interface (2 horizontal rows)
    audioCardRect_ = body.removeFromTop(104);
    {
        auto ac = audioCardRect_.reduced(16, 4);
        srRowRect_ = ac.removeFromTop(47);
        ac.removeFromTop(2);
        scaleRowRect_ = ac.removeFromTop(47);

        const int segW = std::min(276, std::max(180, srRowRect_.getWidth() - 196));
        sampleRateBar_.setBounds(srRowRect_.withLeft(srRowRect_.getRight() - segW).withSizeKeepingCentre(segW, 30));
        scaleBar_.setBounds(scaleRowRect_.withLeft(scaleRowRect_.getRight() - segW).withSizeKeepingCentre(segW, 30));
    }

    body.removeFromTop(9);

    // Module Card 3: Accent LED Colour (single row)
    accentRowRect_ = body.removeFromTop(47);
    {
        auto acRow = accentRowRect_.reduced(16, 4);
        acRow.removeFromTop(10); // label header row handled by paint()
        const int accentSegW = std::min(320, std::max(220, accentRowRect_.getWidth() - 200));
        accentBar_.setBounds(accentRowRect_.withLeft(accentRowRect_.getRight() - accentSegW).withSizeKeepingCentre(accentSegW, 30));
    }

    body.removeFromTop(9);

    // Compact keyboard shortcut tray
    guideBoxRect_ = body.removeFromTop(31);

    body.removeFromTop(9);

    // Dedicated Developer Signature Banner ("DEVELOPED BY SUSHIAN")
    devCardRect_ = body.removeFromTop(44);

    // Footer bar (52 px)
    footerRect_ = cardRect_.withTop(cardRect_.getBottom() - 52).reduced(22, 10);
    closeBtn_.setBounds(footerRect_.withLeft(footerRect_.getRight() - 102));
}

void SettingsOverlay::paint(juce::Graphics& g)
{
    // Deep dimmed obsidian glass vignette backdrop matching PresetBrowserOverlay
    const auto full = getLocalBounds().toFloat();
    juce::ColourGradient vig(juce::Colour(0xc804060d), full.getCentreX(), full.getCentreY(),
                             juce::Colour(0xe8020308), full.getX(), full.getY(), true);
    g.setGradientFill(vig);
    g.fillRect(full);

    const auto card = cardRect_.toFloat();
    const float rad = 14.0f;

    // Soft ambient luminous cyan halo + layered cast shadow
    drawSoftGlowRect(g, card, rad, colours::accent, 0.25f, 15.0f);
    for (int s = 3; s >= 1; --s)
    {
        const float sf = static_cast<float>(s);
        g.setColour(juce::Colours::black.withAlpha(0.42f / sf));
        g.fillRoundedRectangle(card.expanded(sf * 1.4f).translated(0.0f, 3.0f + sf * 3.0f), rad + sf);
    }

    // Exact main-app midnight obsidian-sapphire chassis gradient
    juce::ColourGradient cardGrad(juce::Colour(0xff111728), card.getX(), card.getY(),
                                  juce::Colour(0xff080b13), card.getX(), card.getBottom(), false);
    cardGrad.addColour(0.48, colours::bg);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(card, rad);

    // Clipped interior atmospheric radial glow + recessed top/bottom bands
    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(card, rad);
        g.reduceClipRegion(clip);

        // Whisper-soft cyan aura behind header mirroring the orbital stage glow
        const float auraR = card.getWidth() * 0.48f;
        juce::ColourGradient aura(colours::accent.withAlpha(0.068f), card.getCentreX(), card.getY() + 14.0f,
                                  juce::Colours::transparentBlack, card.getCentreX() + auraR, card.getY() + 14.0f, true);
        g.setGradientFill(aura);
        g.fillRect(card.withHeight(180.0f));

        // Subtle recessed header band
        g.setColour(colours::well.withAlpha(0.46f));
        g.fillRect(card.withHeight(58.0f));

        // Faint ornamental orbital guide arc echo from the main stage
        const float arcRx = card.getWidth() * 0.44f;
        const float arcRy = 95.0f;
        g.setColour(colours::border.withAlpha(0.09f));
        g.drawEllipse(card.getCentreX() - arcRx, card.getBottom() - arcRy * 0.45f,
                      arcRx * 2.0f, arcRy * 2.0f, 0.75f);

        // Subtle recessed footer band
        g.setColour(colours::well.withAlpha(0.54f));
        g.fillRect(card.withTop(card.getBottom() - 52.0f));
    }

    // Cyan-kissed top specular catchlight & beveled chassis hairline
    drawSpecularTopEdge(g, card, 24.0f, 0.20f,
                        colours::accentText.interpolatedWith(juce::Colours::white, 0.50f));
    g.setColour(colours::borderLight.interpolatedWith(colours::accent, 0.16f).withAlpha(0.70f));
    g.drawRoundedRectangle(card, rad, 1.0f);

    // ---- Header strip ----
    const auto hdr = cardRect_.withHeight(58).reduced(22, 0).toFloat();
    const juce::Rectangle<float> iconTile(hdr.getX(), hdr.getCentreY() - 16.0f, 32.0f, 32.0f);
    drawSoftGlowRect(g, iconTile, 8.0f, colours::accent, 0.22f, 4.0f);
    juce::ColourGradient tileGrad(juce::Colour(0xff11192b), iconTile.getX(), iconTile.getY(),
                                  juce::Colour(0xff070b14), iconTile.getX(), iconTile.getBottom(), false);
    g.setGradientFill(tileGrad);
    g.fillRoundedRectangle(iconTile, 8.0f);
    g.setColour(colours::accent.withAlpha(0.40f));
    g.drawRoundedRectangle(iconTile, 8.0f, 0.85f);
    drawGearIcon(g, iconTile.reduced(7.5f), colours::accentText);

    const float titleX = iconTile.getRight() + 12.0f;
    const auto tagFont = makeTrackedLabelFont(8.3f, true);
    const auto authTagFont = makeOrbitronLabelFont(8.2f, 0.13f, true);
    const juce::String verStr = "V" + juce::String::fromUTF8(kPluginVersion.data(), static_cast<int>(kPluginVersion.size()));
    const juce::String authorStr = juce::String::fromUTF8(kPluginAuthor.data(), static_cast<int>(kPluginAuthor.size()));
    const float verW = std::ceil(juce::TextLayout::getStringWidth(tagFont, verStr)) + 13.0f;
    const float authorW = std::ceil(juce::TextLayout::getStringWidth(authTagFont, authorStr)) + 16.0f;
    const float verX = static_cast<float>(headerCloseBtn_.getX()) - verW - 10.0f;
    const float authorX = verX - authorW - 6.0f;
    const float titleMaxW = std::max(60.0f, authorX - titleX - 10.0f);

    g.setColour(colours::textPrimary);
    g.setFont(makeDisplayFont(16.6f, 0.05f));
    g.drawText("Settings",
               juce::Rectangle<float>(titleX, hdr.getY() + 10.0f, titleMaxW, 20.0f),
               juce::Justification::centredLeft, false);

    g.setColour(colours::textDim);
    g.setFont(makePathMonoFont(9.0f));
    g.drawText(settingsPathText_,
               juce::Rectangle<float>(titleX, hdr.getY() + 31.0f, titleMaxW, 15.0f),
               juce::Justification::centredLeft, true);

    drawTagChip(g, authorX, hdr.getCentreY(), authorStr, colours::accentText, true, true);
    drawTagChip(g, verX, hdr.getCentreY(), verStr, colours::indigoGlow.brighter(0.35f), true, false);

    drawHairlineGradientDivider(g, card.getX() + 1.0f, card.getRight() - 1.0f, card.getY() + 58.0f, 0.58f);

    // ---- Module Card 1: Export Folder ----
    const auto expF = exportCardRect_.toFloat();
    drawGlassSectionCard(g, expF, 10.0f);
    {
        const float lx = expF.getX() + 16.0f;
        const float ly = expF.getY() + 11.0f;
        drawFolderIcon(g, { lx, ly + 2.0f, 12.5f, 12.5f }, colours::accentText.withAlpha(0.85f));
        g.setColour(colours::textLabel);
        g.setFont(makeTrackedLabelFont(8.7f, true));
        g.drawText("EXPORT FOLDER",
                   juce::Rectangle<float>(lx + 18.0f, ly, 160.0f, 16.5f),
                   juce::Justification::centredLeft, false);

        const juce::String fmtTag = "24-BIT PCM WAV";
        const float tagW = std::ceil(juce::TextLayout::getStringWidth(makeTrackedLabelFont(8.3f, true), fmtTag)) + 13.0f;
        drawTagChip(g, expF.getRight() - 16.0f - tagW, ly + 8.2f, fmtTag, colours::textLabel, false);

        if (isOneDrive_)
        {
            const juce::Rectangle<float> warnBox(expF.getX() + 16.0f, expF.getBottom() - 31.0f,
                                                 expF.getWidth() - 32.0f, 22.0f);
            g.setColour(colours::warn.withAlpha(0.11f));
            g.fillRoundedRectangle(warnBox, 5.5f);
            g.setColour(colours::warn.withAlpha(0.42f));
            g.drawRoundedRectangle(warnBox, 5.5f, 0.75f);
            g.setColour(colours::warn);
            g.fillEllipse(warnBox.getX() + 8.0f, warnBox.getCentreY() - 2.5f, 5.0f, 5.0f);
            g.setFont(makeFont(9.8f));
            g.drawText("OneDrive path detected - a local folder avoids sync locks during DAW playback.",
                       warnBox.withTrimmedLeft(18.0f).withTrimmedRight(8.0f),
                       juce::Justification::centredLeft, true);
        }
    }

    // ---- Module Card 2: Export Sample Rate & UI Scale ----
    const auto audF = audioCardRect_.toFloat();
    drawGlassSectionCard(g, audF, 10.0f);
    {
        auto drawRowLabel = [&](juce::Rectangle<int> row, const juce::String& title, const juce::String& sub)
        {
            const float maxW = std::max(80.0f, static_cast<float>(sampleRateBar_.getX() - row.getX() - 12));
            const float rx = static_cast<float>(row.getX());
            const float cy = static_cast<float>(row.getCentreY());
            g.setColour(colours::textPrimary);
            g.setFont(makeTrackedLabelFont(8.8f, true));
            g.drawText(title, juce::Rectangle<float>(rx, cy - 14.5f, maxW, 14.0f),
                       juce::Justification::centredLeft, false);
            g.setColour(colours::textDim);
            g.setFont(makeFont(10.1f));
            g.drawText(sub, juce::Rectangle<float>(rx, cy + 1.0f, maxW, 14.0f),
                       juce::Justification::centredLeft, true);
        };

        drawRowLabel(srRowRect_, "EXPORT SAMPLE RATE", "Matches FL Studio project rate");
        drawHairlineGradientDivider(g, audF.getX() + 14.0f, audF.getRight() - 14.0f,
                                    static_cast<float>(srRowRect_.getBottom()) + 0.5f, 0.36f);
        drawRowLabel(scaleRowRect_, "UI SCALE", "HiDPI & 4K display scaling");

        // Accent colour row label
        {
            const float maxW = std::max(80.0f, static_cast<float>(accentBar_.getX() - accentRowRect_.getX() - 12));
            const float rx = static_cast<float>(accentRowRect_.getX());
            const float cy = static_cast<float>(accentRowRect_.getCentreY());
            g.setColour(colours::textPrimary);
            g.setFont(makeTrackedLabelFont(8.8f, true));
            g.drawText("ACCENT LED COLOUR",
                       juce::Rectangle<float>(rx, cy - 14.5f, maxW, 14.0f),
                       juce::Justification::centredLeft, false);
            g.setColour(colours::textDim);
            g.setFont(makeFont(10.1f));
            g.drawText("Knobs, buttons, bars, glow",
                       juce::Rectangle<float>(rx, cy + 1.0f, maxW, 14.0f),
                       juce::Justification::centredLeft, true);
        }
    }

    // ---- Keyboard Shortcuts Tray (mathematically centered) ----
    const auto guideF = guideBoxRect_.toFloat();
    g.setColour(colours::well.withAlpha(0.70f));
    g.fillRoundedRectangle(guideF, 8.5f);
    g.setColour(colours::border.withAlpha(0.38f));
    g.drawRoundedRectangle(guideF, 8.5f, 0.75f);

    struct ShortcutDef { const char* key; const char* desc; };
    constexpr std::array<ShortcutDef, 6> kShortcuts {{
        { "P",     "Presets" },
        { "Space", "Preview" },
        { "Enter", "Render"  },
        { "A",     "More"    },
        { "1-5",   "Bars"    },
        { "Esc",   "Close"   },
    }};
    float totalKeysW = 0.0f;
    for (std::size_t i = 0; i < kShortcuts.size(); ++i)
        totalKeysW += measureKeycapBadgeWidth(kShortcuts[i].key, kShortcuts[i].desc, i + 1U < kShortcuts.size());

    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(guideBoxRect_.reduced(8, 0));
        float kx = std::max(guideF.getX() + 10.0f, guideF.getCentreX() - totalKeysW * 0.5f);
        const float kcy = guideF.getCentreY();
        for (const auto& sc : kShortcuts)
            kx += drawKeycapBadge(g, kx, kcy, sc.key, sc.desc);
    }

    // ---- Dedicated Developer Signature Banner ("DEVELOPED BY SUSHIAN") ----
    if (devCardRect_.getHeight() >= 28)
    {
        const auto devF = devCardRect_.toFloat();
        const float devRad = 10.0f;
        drawSoftGlowRect(g, devF, devRad, colours::accent, 0.16f, 6.0f);

        juce::ColourGradient devGrad(juce::Colour(0xff101a2f), devF.getX(), devF.getY(),
                                     juce::Colour(0xff13142a), devF.getRight(), devF.getBottom(), false);
        devGrad.addColour(0.55, juce::Colour(0xff0b1222));
        g.setGradientFill(devGrad);
        g.fillRoundedRectangle(devF, devRad);

        // Ambient left cyan aura wash inside the banner
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clip;
            clip.addRoundedRectangle(devF, devRad);
            g.reduceClipRegion(clip);
            juce::ColourGradient wash(colours::accent.withAlpha(0.11f), devF.getX() + 28.0f, devF.getCentreY(),
                                      juce::Colours::transparentBlack, devF.getX() + 220.0f, devF.getCentreY(), true);
            g.setGradientFill(wash);
            g.fillRect(devF);
        }

        drawSpecularTopEdge(g, devF, 14.0f, 0.18f, colours::accentText);

        juce::ColourGradient rim(colours::accent.withAlpha(0.46f), devF.getX(), devF.getY(),
                                 colours::indigoGlow.brighter(0.20f).withAlpha(0.42f), devF.getRight(), devF.getBottom(), false);
        g.setGradientFill(rim);
        g.drawRoundedRectangle(devF, devRad, 0.90f);

        // Signature left vertical cyan-to-indigo pill accent
        const juce::Rectangle<float> bar(devF.getX() + 8.0f, devF.getY() + 9.0f, 2.5f, devF.getHeight() - 18.0f);
        juce::ColourGradient barG(colours::accentText, bar.getX(), bar.getY(),
                                  colours::indigoGlow.brighter(0.25f), bar.getX(), bar.getBottom(), false);
        g.setGradientFill(barG);
        g.fillRoundedRectangle(bar, 1.25f);

        const juce::Rectangle<float> markR(devF.getX() + 18.0f, devF.getCentreY() - 12.0f, 24.0f, 24.0f);
        drawBrandMark(g, markR);

        const float tx = markR.getRight() + 11.0f;
        const float midY = devF.getCentreY();
        const float rightMetaW = 225.0f;
        const float leftW = std::max(100.0f, devF.getRight() - tx - rightMetaW - 14.0f);

        g.setFont(makeTrackedLabelFont(7.8f, true));
        g.setColour(colours::accentText.withAlpha(0.82f));
        g.drawText("DEVELOPED & DESIGNED BY",
                   juce::Rectangle<float>(tx, midY - 15.5f, leftW, 11.5f),
                   juce::Justification::centredLeft, false);

        const auto devNameFont = makeBrandFont(15.4f, 0.17f, true);
        const juce::Rectangle<float> nameR(tx, midY - 2.5f, leftW, 19.5f);
        g.setFont(devNameFont);
        g.setColour(colours::accent.withAlpha(0.36f));
        g.drawText(authorStr, nameR.translated(0.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour(colours::textPrimary.interpolatedWith(colours::accentText, 0.24f));
        g.drawText(authorStr, nameR, juce::Justification::centredLeft, false);

        // Right-aligned plugin identity summary
        const auto rightArea = juce::Rectangle<float>(devF.getRight() - rightMetaW - 14.0f,
                                                      devF.getY(), rightMetaW, devF.getHeight());
        g.setFont(makeOrbitronLabelFont(8.8f, 0.12f, true));
        g.setColour(colours::textPrimary.withAlpha(0.88f));
        g.drawText("RISEIT " + verStr,
                   juce::Rectangle<float>(rightArea.getX(), midY - 12.5f, rightArea.getWidth(), 12.0f),
                   juce::Justification::centredRight, false);
        g.setFont(makeMediumFont(9.2f, 0.01f));
        g.setColour(colours::textDim);
        g.drawText("Reverse-Reverb Riser Engine  -  VST3",
                   juce::Rectangle<float>(rightArea.getX(), midY + 1.5f, rightArea.getWidth(), 12.5f),
                   juce::Justification::centredRight, true);
    }

    // ---- Footer strip ----
    drawHairlineGradientDivider(g, card.getX() + 1.0f, card.getRight() - 1.0f, card.getBottom() - 52.0f, 0.50f);

    const auto fF = footerRect_.toFloat();
    const juce::Colour dotCol = hasSavedFeedback_ ? colours::ok : colours::accentText.withAlpha(0.55f);
    if (hasSavedFeedback_)
    {
        g.setColour(colours::ok.withAlpha(0.24f));
        g.fillEllipse(fF.getX() - 2.0f, fF.getCentreY() - 5.5f, 11.0f, 11.0f);
    }
    g.setColour(dotCol);
    g.fillEllipse(fF.getX() + 0.5f, fF.getCentreY() - 3.0f, 6.0f, 6.0f);

    g.setColour(hasSavedFeedback_ ? colours::ok : colours::textDim);
    g.setFont(makeMediumFont(10.8f));
    const float msgW = std::max(40.0f, static_cast<float>(closeBtn_.getX() - footerRect_.getX() - 24));
    g.drawText(feedbackText_,
               juce::Rectangle<float>(fF.getX() + 14.0f, fF.getY(), msgW, fF.getHeight()),
               juce::Justification::centredLeft, true);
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
