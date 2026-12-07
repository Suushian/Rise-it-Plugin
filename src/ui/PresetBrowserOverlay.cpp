#include "ui/PresetBrowserOverlay.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace riseit::ui
{

PresetBrowserOverlay::PresetBrowserOverlay()
{
    setWantsKeyboardFocus(true);

    searchBox_.setFont(makeFont(12.2f));
    searchBox_.setTextToShowWhenEmpty("Search presets, categories, tags...", colours::textDim);
    searchBox_.setIndents(28, 6);
    searchBox_.setColour(juce::TextEditor::backgroundColourId, colours::well.brighter(0.05f));
    searchBox_.setColour(juce::TextEditor::outlineColourId, colours::border);
    searchBox_.setColour(juce::TextEditor::focusedOutlineColourId, colours::accent);
    searchBox_.onTextChange = [this] { rebuildFilteredLists(); };
    searchBox_.onEscapeKey = [this] { closeAnimated(); };
    addAndMakeVisible(searchBox_);

    favToggleBtn_.setButtonText({});
    favToggleBtn_.setClickingTogglesState(true);
    favToggleBtn_.setTooltip("Show favorite presets only.");
    favToggleBtn_.onClick = [this]
    {
        favoritesOnly_ = favToggleBtn_.getToggleState();
        rebuildFilteredLists();
    };
    addAndMakeVisible(favToggleBtn_);

    saveBtn_.setTooltip("Save current riser settings as a reusable JSON preset.");
    saveBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.20f));
    saveBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent.withAlpha(0.65f));
    saveBtn_.setColour(juce::TextButton::textColourOffId, colours::accentText);
    saveBtn_.onClick = [this]
    {
        if (onSavePresetRequested)
            onSavePresetRequested();
    };
    addAndMakeVisible(saveBtn_);

    loadBtn_.setTooltip("Load a user preset JSON file from disk.");
    loadBtn_.setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
    loadBtn_.onClick = [this]
    {
        if (onLoadPresetRequested)
            onLoadPresetRequested();
    };
    addAndMakeVisible(loadBtn_);

    folderBtn_.setTooltip("Open the user Presets folder in Explorer.");
    folderBtn_.setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
    folderBtn_.onClick = [this]
    {
        if (onOpenFolderRequested)
            onOpenFolderRequested();
    };
    addAndMakeVisible(folderBtn_);

    closeBtn_.setButtonText({});
    closeBtn_.setTooltip("Close preset browser (Esc).");
    closeBtn_.setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
    closeBtn_.onClick = [this] { closeAnimated(); };
    addAndMakeVisible(closeBtn_);
}

void PresetBrowserOverlay::openWith(const juce::String& activePresetName,
                                    const std::vector<juce::File>& userPresetFiles,
                                    const std::filesystem::path& favoritesFilePath)
{
    favoritesPath_ = favoritesFilePath;
    activePresetName_ = activePresetName;
    loadFavorites();
    rebuildCatalog(userPresetFiles);
    rebuildFilteredLists();

    openTarget_ = true;
    setVisible(true);
    toFront(true);
    resized();
    grabKeyboardFocus();
    repaint();
}

void PresetBrowserOverlay::refreshUserPresets(const std::vector<juce::File>& userPresetFiles,
                                              const juce::String& activePresetName)
{
    activePresetName_ = activePresetName;
    rebuildCatalog(userPresetFiles);
    rebuildFilteredLists();
    repaint();
}

void PresetBrowserOverlay::closeAnimated()
{
    if (!openTarget_)
        return;
    openTarget_ = false;
    repaint();
}

bool PresetBrowserOverlay::tickAnimation(float dtSec)
{
    const float target = openTarget_ ? 1.0f : 0.0f;
    const float next = dampTowards(openAnim_, target, openTarget_ ? 20.0f : 24.0f, dtSec);
    if (next == openAnim_)
        return false;

    openAnim_ = next;
    setAlpha(std::clamp(openAnim_, 0.0f, 1.0f));
    resized();
    repaint();

    if (!openTarget_ && openAnim_ <= 0.005f)
    {
        openAnim_ = 0.0f;
        setVisible(false);
        if (onClosed)
            onClosed();
    }
    return true;
}

void PresetBrowserOverlay::loadFavorites()
{
    favorites_.clear();
    if (favoritesPath_.empty())
        return;
    std::error_code ec;
    if (!std::filesystem::exists(favoritesPath_, ec))
        return;
    std::ifstream in(favoritesPath_, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();
        if (!line.empty())
            favorites_.insert(line);
    }
}

void PresetBrowserOverlay::saveFavorites() const
{
    if (favoritesPath_.empty())
        return;
    std::error_code ec;
    if (favoritesPath_.has_parent_path())
        std::filesystem::create_directories(favoritesPath_.parent_path(), ec);

    auto tmpPath = favoritesPath_;
    tmpPath += ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::binary | std::ios::trunc);
        if (!out)
            return;
        for (const auto& k : favorites_)
            out << k << '\n';
        out.flush();
        if (!out.good())
            return;
    }
    std::filesystem::rename(tmpPath, favoritesPath_, ec);
    if (ec)
    {
        std::filesystem::remove(favoritesPath_, ec);
        std::filesystem::rename(tmpPath, favoritesPath_, ec);
    }
}

void PresetBrowserOverlay::toggleFavorite(const juce::String& key)
{
    const std::string s = key.toStdString();
    if (favorites_.count(s) > 0U)
        favorites_.erase(s);
    else
        favorites_.insert(s);
    saveFavorites();
    if (favoritesOnly_)
        rebuildFilteredLists();
    else
        repaint();
}

void PresetBrowserOverlay::rebuildCatalog(const std::vector<juce::File>& userPresetFiles)
{
    catalog_.clear();
    categories_.clear();
    categories_.push_back("All");

    const auto& factory = dsp::getFactoryPresets();
    int num = 1;
    for (int i = 0; i < static_cast<int>(factory.size()); ++i)
    {
        const auto& fp = factory[static_cast<std::size_t>(i)];
        BrowserEntry e;
        e.isFactory = true;
        e.factoryIndex = i;
        e.name = juce::String(fp.name);
        e.category = juce::String(fp.category.empty() ? "General" : fp.category);
        e.description = juce::String(fp.description);
        e.key = "factory:" + e.name;
        e.params = fp.params;
        e.hasParsedParams = true;
        e.catalogNumber = num++;
        catalog_.push_back(e);

        if (std::find(categories_.begin(), categories_.end(), e.category) == categories_.end())
            categories_.push_back(e.category);
    }

    if (!userPresetFiles.empty())
    {
        categories_.push_back("User");
        for (const auto& file : userPresetFiles)
        {
            BrowserEntry e;
            e.isFactory = false;
            e.userFile = file;
            e.name = file.getFileNameWithoutExtension();
            e.category = "User";
            e.description = "User preset (" + file.getFileName() + ")";
            e.key = "user:" + e.name;
            e.catalogNumber = num++;

            const juce::String txt = file.loadFileAsString();
            if (txt.isNotEmpty())
            {
                std::string parsedName;
                if (dsp::parsePresetJson(txt.toStdString(), e.params, &parsedName, nullptr))
                {
                    e.hasParsedParams = true;
                    if (!parsedName.empty())
                        e.name = juce::String(parsedName);
                }
            }
            catalog_.push_back(std::move(e));
        }
    }

    if (std::find(categories_.begin(), categories_.end(), selectedCategory_) == categories_.end())
        selectedCategory_ = "All";
}

bool PresetBrowserOverlay::matchesAttribute(const BrowserEntry& e, const juce::String& attrId) const
{
    if (attrId == "all")
        return true;
    if (!e.hasParsedParams)
        return false;
    if (attrId == "stretch")  return e.params.mode == dsp::RiserMode::Stretch;
    if (attrId == "tape")     return e.params.mode == dsp::RiserMode::Tape;
    if (attrId == "cut")      return e.params.endBehavior == EndBehavior::Cut;
    if (attrId == "ring")     return e.params.endBehavior == EndBehavior::Ring;
    if (attrId == "stutter")  return e.params.stutterAmount > 0.02;
    if (attrId == "noise")    return e.params.noiseEnabled;
    if (attrId == "space")    return e.params.spaceAmount > 0.10;
    if (attrId == "pitchup")  return e.params.pitchEndSemitones > 1.0;
    return true;
}

void PresetBrowserOverlay::rebuildFilteredLists()
{
    const juce::String query = searchBox_.getText().trim().toLowerCase();

    auto passesBaseFilter = [&](const BrowserEntry& e) -> bool
    {
        if (selectedCategory_ != "All" && e.category != selectedCategory_)
            return false;
        if (favoritesOnly_ && favorites_.count(e.key.toStdString()) == 0U)
            return false;
        if (query.isNotEmpty())
        {
            const juce::String hay = (e.name + " " + e.category + " " + e.description + " " + formatEntryTags(e)).toLowerCase();
            if (!hay.contains(query))
                return false;
        }
        return true;
    };

    attributes_ = {
        { "all",     "All Styles",    0 },
        { "stretch", "Stretch Mode",  0 },
        { "tape",    "Tape Mode",     0 },
        { "cut",     "Cut Drop",      0 },
        { "ring",    "Ring Tail",     0 },
        { "stutter", "Stutter Roll",  0 },
        { "space",   "Space / Wash",  0 },
        { "noise",   "Noise Layer",   0 },
        { "pitchup", "Pitch Climb",   0 },
    };

    for (const auto& e : catalog_)
    {
        if (!passesBaseFilter(e))
            continue;
        for (auto& a : attributes_)
        {
            if (matchesAttribute(e, a.id))
                ++a.count;
        }
    }

    filteredIndices_.clear();
    for (int i = 0; i < static_cast<int>(catalog_.size()); ++i)
    {
        const auto& e = catalog_[static_cast<std::size_t>(i)];
        if (passesBaseFilter(e) && matchesAttribute(e, selectedAttribute_))
            filteredIndices_.push_back(i);
    }

    presetScrollY_ = 0.0f;
    hoverPreset_ = -1;
    repaint();
}

juce::String PresetBrowserOverlay::formatEntryTags(const BrowserEntry& e) const
{
    if (!e.hasParsedParams)
        return "User JSON";
    const auto& p = e.params;
    juce::StringArray tags;
    tags.add(p.mode == dsp::RiserMode::Tape ? "Tape" : "Stretch");
    const int st = static_cast<int>(std::llround(p.pitchEndSemitones));
    tags.add((st > 0 ? "+" : "") + juce::String(st) + " st");
    if (p.endBehavior == EndBehavior::Ring)
        tags.add("Ring " + juce::String(p.tailSec, 1) + "s");
    else
        tags.add("Cut");
    if (p.stutterAmount > 0.02)
        tags.add("Stutter " + juce::String(dsp::stutterRateLabel(p.stutterMaxRate)));
    if (p.spaceAmount > 0.05)
        tags.add("Space " + juce::String(static_cast<int>(std::llround(p.spaceAmount * 100.0))) + "%");
    if (p.noiseEnabled)
        tags.add(p.noiseType == dsp::NoiseType::Pink ? "Pink Noise" : "White Noise");
    return tags.joinIntoString("  |  ");
}

void PresetBrowserOverlay::applyEntry(const BrowserEntry& entry, bool closeAfter)
{
    activePresetName_ = entry.name;
    if (entry.isFactory)
    {
        if (onApplyFactoryPreset)
            onApplyFactoryPreset(entry.factoryIndex);
    }
    else
    {
        if (onApplyUserPreset)
            onApplyUserPreset(entry.userFile);
    }
    repaint();
    if (closeAfter)
        closeAnimated();
}

juce::Rectangle<int> PresetBrowserOverlay::cardBounds() const
{
    const int w = juce::jlimit(620, 816, getWidth() - 72);
    const int h = juce::jlimit(380, 480, getHeight() - 88);
    const int slideOffset = static_cast<int>(std::round((1.0f - openAnim_) * -18.0f));
    return getLocalBounds().withSizeKeepingCentre(w, h).translated(0, slideOffset);
}

juce::Rectangle<int> PresetBrowserOverlay::categoryListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(52);    // search toolbar
    body.removeFromBottom(44); // footer details bar
    body.removeFromTop(28);    // column header row
    return body.removeFromLeft(190).reduced(1, 0);
}

juce::Rectangle<int> PresetBrowserOverlay::attributeListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(52);
    body.removeFromBottom(44);
    body.removeFromTop(28);
    body.removeFromLeft(190);
    return body.removeFromLeft(195).reduced(1, 0);
}

juce::Rectangle<int> PresetBrowserOverlay::presetListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(52);
    body.removeFromBottom(44);
    body.removeFromTop(28);
    body.removeFromLeft(385);
    return body.reduced(1, 0);
}

int PresetBrowserOverlay::hitRow(juce::Rectangle<int> listArea,
                                 float scrollY,
                                 int rowH,
                                 int count,
                                 juce::Point<int> pt) const
{
    if (!listArea.contains(pt) || count <= 0)
        return -1;
    const float localY = static_cast<float>(pt.y - listArea.getY()) + scrollY;
    const int row = static_cast<int>(std::floor(localY / static_cast<float>(rowH)));
    return (row >= 0 && row < count) ? row : -1;
}

void PresetBrowserOverlay::resized()
{
    auto card = cardBounds();
    auto topBar = card.removeFromTop(52).reduced(12, 10);

    // Space for left grid emblem drawn in paint()
    topBar.removeFromLeft(34);
    favToggleBtn_.setBounds(topBar.removeFromLeft(32));
    topBar.removeFromLeft(8);

    closeBtn_.setBounds(topBar.removeFromRight(32));
    topBar.removeFromRight(8);
    folderBtn_.setBounds(topBar.removeFromRight(62));
    topBar.removeFromRight(6);
    loadBtn_.setBounds(topBar.removeFromRight(66));
    topBar.removeFromRight(6);
    saveBtn_.setBounds(topBar.removeFromRight(68));
    topBar.removeFromRight(10);

    searchBox_.setBounds(topBar);
}

void PresetBrowserOverlay::paint(juce::Graphics& g)
{
    // Dimmed obsidian glass backdrop
    g.fillAll(juce::Colour(0xc805070e));

    const auto card = cardBounds().toFloat();
    // Soft ambient shadow & luminous cyan edge aura
    drawSoftGlowRect(g, card, 12.0f, colours::accent, 0.30f, 12.0f);
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.fillRoundedRectangle(card.translated(0.0f, 8.0f), 12.0f);

    // Main browser chassis
    g.setColour(colours::surface);
    g.fillRoundedRectangle(card, 11.0f);

    // Top search bar header
    const auto topArea = card.withHeight(52.0f);
    g.setColour(colours::bg.brighter(0.03f));
    g.fillRoundedRectangle(topArea, 11.0f);
    g.fillRect(topArea.getX(), topArea.getBottom() - 10.0f, topArea.getWidth(), 10.0f);

    // Grid emblem tile on far left of top bar
    const juce::Rectangle<float> gridTile(card.getX() + 12.0f, card.getY() + 10.0f, 28.0f, 32.0f);
    g.setColour(colours::well);
    g.fillRoundedRectangle(gridTile, 5.5f);
    g.setColour(colours::border);
    g.drawRoundedRectangle(gridTile, 5.5f, 0.9f);
    drawGridDotsIcon(g, gridTile, colours::accentText);

    // Star & Close icons drawn over child buttons after super would? Better: draw directly in paintOverChildren-free way?
    // Wait: JUCE calls paint() BEFORE child components paint, so we paint the magnifier/star/close via simple translucent tint?
    // Even cleaner: draw vertical column dividers, headers, rows, and bottom bar here.

    // Column Header strip (Category | Attribute | Preset)
    const float colHdrY = card.getY() + 52.0f;
    const float colHdrH = 28.0f;
    g.setColour(colours::well.brighter(0.06f));
    g.fillRect(card.getX() + 1.0f, colHdrY, card.getWidth() - 2.0f, colHdrH);
    g.setColour(colours::border);
    g.drawHorizontalLine(static_cast<int>(colHdrY), card.getX(), card.getRight());
    g.drawHorizontalLine(static_cast<int>(colHdrY + colHdrH), card.getX(), card.getRight());

    const auto drawColHeader = [&](float x, float w, const juce::String& title)
    {
        g.setColour(colours::textLabel);
        g.setFont(makeTrackedLabelFont(10.0f, true));
        g.drawText(title, juce::Rectangle<float>(x, colHdrY, w, colHdrH), juce::Justification::centred, false);
    };
    drawColHeader(card.getX(), 190.0f, "CATEGORY");
    drawColHeader(card.getX() + 190.0f, 195.0f, "ATTRIBUTE");
    drawColHeader(card.getX() + 385.0f, card.getWidth() - 385.0f,
                  "PRESET (" + juce::String(static_cast<int>(filteredIndices_.size())) + ")");

    // Column body areas
    const auto catArea = categoryListBounds();
    const auto attrArea = attributeListBounds();
    const auto presetArea = presetListBounds();

    // Subtle tonal depth distinction between the 3 columns (just like image-4.png!)
    g.setColour(colours::well.brighter(0.02f));
    g.fillRect(catArea);
    g.setColour(colours::bg);
    g.fillRect(attrArea);
    g.setColour(colours::surface);
    g.fillRect(presetArea);

    // ---- Column 1: Category (with signature cyan-to-indigo gradient banner on active row!) ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(catArea);
        for (int i = 0; i < static_cast<int>(categories_.size()); ++i)
        {
            const auto& cat = categories_[static_cast<std::size_t>(i)];
            const bool active = (cat == selectedCategory_);
            const bool hovered = (i == hoverCategory_);
            const float ry = static_cast<float>(catArea.getY() + i * kCatRowH) - catScrollY_;
            const juce::Rectangle<float> rowR(static_cast<float>(catArea.getX()), ry,
                                              static_cast<float>(catArea.getWidth()), static_cast<float>(kCatRowH));

            if (active)
            {
                juce::ColourGradient banner(colours::accentDeep.brighter(0.18f), rowR.getX(), rowR.getY(),
                                            colours::indigoGlow.darker(0.10f), rowR.getRight(), rowR.getBottom(), false);
                g.setGradientFill(banner);
                g.fillRect(rowR.reduced(2.0f, 1.0f));
                g.setColour(colours::accentText);
                g.fillRect(rowR.getX() + 2.0f, rowR.getY() + 1.0f, 3.0f, rowR.getHeight() - 2.0f);
            }
            else if (hovered)
            {
                g.setColour(colours::surfaceHover.withAlpha(0.55f));
                g.fillRect(rowR.reduced(2.0f, 1.0f));
            }

            // Count entries inside this category
            int catCount = 0;
            for (const auto& ce : catalog_)
                if (cat == "All" || ce.category == cat)
                    ++catCount;

            g.setColour(active ? colours::textPrimary : (hovered ? colours::textPrimary : colours::textMuted));
            g.setFont(makeFont(12.2f, active));
            g.drawText(cat, rowR.reduced(14.0f, 0.0f), juce::Justification::centredLeft, true);

            g.setColour(active ? colours::textPrimary.withAlpha(0.85f) : colours::textDim);
            g.setFont(makeFont(10.6f, active));
            g.drawText(juce::String(catCount).paddedLeft('0', 2),
                       rowR.reduced(12.0f, 0.0f), juce::Justification::centredRight, false);
        }
    }

    // ---- Column 2: Attribute / Style (with right count badges & left cyan bar) ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(attrArea);
        for (int i = 0; i < static_cast<int>(attributes_.size()); ++i)
        {
            const auto& attr = attributes_[static_cast<std::size_t>(i)];
            const bool active = (attr.id == selectedAttribute_);
            const bool hovered = (i == hoverAttribute_);
            const bool empty = (attr.count == 0 && attr.id != "all");
            const float ry = static_cast<float>(attrArea.getY() + i * kAttrRowH);
            const juce::Rectangle<float> rowR(static_cast<float>(attrArea.getX()), ry,
                                              static_cast<float>(attrArea.getWidth()), static_cast<float>(kAttrRowH));

            if (active)
            {
                g.setColour(colours::accent.withAlpha(0.16f));
                g.fillRect(rowR);
                g.setColour(colours::accent);
                g.fillRect(rowR.getX(), rowR.getY() + 3.0f, 2.5f, rowR.getHeight() - 6.0f);
            }
            else if (hovered && !empty)
            {
                g.setColour(colours::surfaceHover.withAlpha(0.45f));
                g.fillRect(rowR);
            }

            g.setColour(empty ? colours::textDim.withAlpha(0.5f)
                              : (active ? colours::textPrimary : colours::textMuted));
            g.setFont(makeFont(11.8f, active));
            g.drawText(attr.label, rowR.reduced(14.0f, 0.0f), juce::Justification::centredLeft, true);

            g.setColour(active ? colours::accentText : colours::textDim);
            g.setFont(makeFont(10.6f, active));
            g.drawText(juce::String(attr.count).paddedLeft('0', 2),
                       rowR.reduced(12.0f, 0.0f), juce::Justification::centredRight, false);
        }
    }

    // ---- Column 3: Presets (star favorite + name + zero-padded index + cyan active bar) ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(presetArea);
        if (filteredIndices_.empty())
        {
            g.setColour(colours::textMuted);
            g.setFont(makeFont(12.2f));
            g.drawText("No presets match your current filter.",
                       presetArea.toFloat(), juce::Justification::centred, false);
        }
        else
        {
            for (int row = 0; row < static_cast<int>(filteredIndices_.size()); ++row)
            {
                const auto& e = catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(row)])];
                const bool active = (e.name.equalsIgnoreCase(activePresetName_));
                const bool hovered = (row == hoverPreset_);
                const bool isFav = (favorites_.count(e.key.toStdString()) > 0U);
                const float ry = static_cast<float>(presetArea.getY() + row * kPresetRowH) - presetScrollY_;
                const juce::Rectangle<float> rowR(static_cast<float>(presetArea.getX()), ry,
                                                  static_cast<float>(presetArea.getWidth()), static_cast<float>(kPresetRowH));

                if (active)
                {
                    juce::ColourGradient actGrad(colours::accent.withAlpha(0.22f), rowR.getX(), rowR.getY(),
                                                 colours::accentDeep.withAlpha(0.06f), rowR.getRight(), rowR.getY(), false);
                    g.setGradientFill(actGrad);
                    g.fillRect(rowR);
                    g.setColour(colours::accent);
                    g.fillRect(rowR.getX(), rowR.getY() + 2.0f, 3.0f, rowR.getHeight() - 4.0f);
                }
                else if (hovered)
                {
                    g.setColour(colours::surfaceHover.withAlpha(0.50f));
                    g.fillRect(rowR);
                }

                // Subtle bottom hairline
                g.setColour(colours::border.withAlpha(0.28f));
                g.drawHorizontalLine(static_cast<int>(rowR.getBottom()), rowR.getX() + 10.0f, rowR.getRight() - 10.0f);

                // Favorite star icon
                const juce::Rectangle<float> starBox(rowR.getX() + 11.0f, rowR.getCentreY() - 7.0f, 14.0f, 14.0f);
                const bool starHover = (row == hoverStarRow_);
                drawStarIcon(g, starBox, isFav,
                             isFav ? colours::accentText : (starHover ? colours::textPrimary : colours::textDim));

                // Preset title
                auto textR = rowR.withTrimmedLeft(33.0f).withTrimmedRight(88.0f);
                g.setColour(active ? colours::textPrimary : (hovered ? colours::textPrimary : colours::textMuted));
                g.setFont(makeFont(12.2f, active));
                g.drawFittedText(e.name, textR.toNearestInt(), juce::Justification::centredLeft, 1);

                // Small USER badge if custom preset
                if (!e.isFactory)
                {
                    const juce::Rectangle<float> badge(rowR.getRight() - 82.0f, rowR.getCentreY() - 7.5f, 38.0f, 15.0f);
                    g.setColour(colours::accent.withAlpha(0.16f));
                    g.fillRoundedRectangle(badge, 3.0f);
                    g.setColour(colours::accentText);
                    g.setFont(makeTrackedLabelFont(8.0f, true));
                    g.drawText("USER", badge, juce::Justification::centred, false);
                }

                // Right-aligned 3-digit catalog index (001, 002, ... just like image-4.png!)
                g.setColour(active ? colours::accentText : colours::textDim);
                g.setFont(makeFont(10.8f, active));
                g.drawText(juce::String(e.catalogNumber).paddedLeft('0', 3),
                           rowR.withTrimmedRight(14.0f), juce::Justification::centredRight, false);
            }
        }
    }

    // Vertical column divider hairlines
    g.setColour(colours::border);
    g.drawVerticalLine(static_cast<int>(card.getX() + 190.0f), colHdrY, card.getBottom() - 44.0f);
    g.drawVerticalLine(static_cast<int>(card.getX() + 385.0f), colHdrY, card.getBottom() - 44.0f);

    // Bottom info & tag footer bar
    const auto footer = card.withTop(card.getBottom() - 44.0f);
    g.setColour(colours::well.brighter(0.04f));
    g.fillRoundedRectangle(footer, 11.0f);
    g.fillRect(footer.getX(), footer.getY(), footer.getWidth(), 10.0f);
    g.setColour(colours::border);
    g.drawHorizontalLine(static_cast<int>(footer.getY()), footer.getX(), footer.getRight());

    const BrowserEntry* focusEntry = nullptr;
    if (hoverPreset_ >= 0 && hoverPreset_ < static_cast<int>(filteredIndices_.size()))
        focusEntry = &catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(hoverPreset_)])];
    else
    {
        for (const auto& e : catalog_)
            if (e.name.equalsIgnoreCase(activePresetName_))
                focusEntry = &e;
    }

    auto fInner = footer.reduced(16.0f, 6.0f);
    if (focusEntry != nullptr)
    {
        g.setColour(colours::textPrimary);
        g.setFont(makeFont(11.4f, true));
        g.drawFittedText(focusEntry->name + "  -  " + focusEntry->description,
                         fInner.removeFromTop(16.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        g.setColour(colours::accentText);
        g.setFont(makeFont(10.2f, false));
        g.drawFittedText(formatEntryTags(*focusEntry),
                         fInner.toNearestInt(),
                         juce::Justification::centredLeft, 1);
    }
    else
    {
        g.setColour(colours::textMuted);
        g.setFont(makeFont(11.0f));
        g.drawText("Single-click a preset to apply live. Double-click or press Enter to apply and close.",
                   fInner, juce::Justification::centredLeft, true);
    }

    g.setColour(colours::textDim);
    g.setFont(makeFont(9.8f));
    g.drawText("Click: Apply  |  Dbl-Click: Close  |  Esc: Dismiss",
               footer.reduced(14.0f, 0.0f), juce::Justification::centredRight, false);

    // Crisp outer glass bezel rim
    g.setColour(colours::borderLight.withAlpha(0.85f));
    g.drawRoundedRectangle(card, 11.0f, 1.15f);
    juce::ignoreUnused(topArea);
}

void PresetBrowserOverlay::paintOverChildren(juce::Graphics& g)
{
    // Draw pure-vector icons crisply on top of child controls (search glass, fav star, close X)
    const auto sb = searchBox_.getBounds().toFloat();
    drawSearchIcon(g, { sb.getX() + 6.0f, sb.getCentreY() - 8.0f, 16.0f, 16.0f },
                   searchBox_.hasKeyboardFocus(true) ? colours::accentText : colours::textLabel);

    const auto fb = favToggleBtn_.getBounds().toFloat().reduced(7.0f);
    drawStarIcon(g, fb, favoritesOnly_, favoritesOnly_ ? colours::accentText : colours::textMuted);

    const auto cb = closeBtn_.getBounds().toFloat().reduced(3.0f);
    drawCloseIcon(g, cb, closeBtn_.isMouseOver() ? colours::textPrimary : colours::textMuted);
}

void PresetBrowserOverlay::mouseMove(const juce::MouseEvent& event)
{
    const auto pt = event.getPosition();
    const int nc = hitRow(categoryListBounds(), catScrollY_, kCatRowH, static_cast<int>(categories_.size()), pt);
    const int na = hitRow(attributeListBounds(), 0.0f, kAttrRowH, static_cast<int>(attributes_.size()), pt);
    const int np = hitRow(presetListBounds(), presetScrollY_, kPresetRowH, static_cast<int>(filteredIndices_.size()), pt);
    const int ns = (np >= 0 && pt.x <= presetListBounds().getX() + 30) ? np : -1;

    if (nc != hoverCategory_ || na != hoverAttribute_ || np != hoverPreset_ || ns != hoverStarRow_)
    {
        hoverCategory_ = nc;
        hoverAttribute_ = na;
        hoverPreset_ = np;
        hoverStarRow_ = ns;
        setMouseCursor((nc >= 0 || na >= 0 || np >= 0) ? juce::MouseCursor::PointingHandCursor
                                                       : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PresetBrowserOverlay::mouseExit(const juce::MouseEvent&)
{
    hoverCategory_ = hoverAttribute_ = hoverPreset_ = hoverStarRow_ = -1;
    setMouseCursor(juce::MouseCursor::NormalCursor);
    repaint();
}

void PresetBrowserOverlay::mouseDown(const juce::MouseEvent& event)
{
    const auto pt = event.getPosition();
    if (!cardBounds().contains(pt))
    {
        closeAnimated();
        return;
    }

    if (const int cRow = hitRow(categoryListBounds(), catScrollY_, kCatRowH, static_cast<int>(categories_.size()), pt);
        cRow >= 0)
    {
        selectedCategory_ = categories_[static_cast<std::size_t>(cRow)];
        rebuildFilteredLists();
        return;
    }

    if (const int aRow = hitRow(attributeListBounds(), 0.0f, kAttrRowH, static_cast<int>(attributes_.size()), pt);
        aRow >= 0)
    {
        const auto& attr = attributes_[static_cast<std::size_t>(aRow)];
        if (attr.count > 0 || attr.id == "all")
        {
            selectedAttribute_ = attr.id;
            rebuildFilteredLists();
        }
        return;
    }

    if (const int pRow = hitRow(presetListBounds(), presetScrollY_, kPresetRowH, static_cast<int>(filteredIndices_.size()), pt);
        pRow >= 0)
    {
        const auto& entry = catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(pRow)])];
        if (pt.x <= presetListBounds().getX() + 30)
        {
            toggleFavorite(entry.key);
            return;
        }
        applyEntry(entry, false);
    }
}

void PresetBrowserOverlay::mouseDoubleClick(const juce::MouseEvent& event)
{
    const auto pt = event.getPosition();
    const int pRow = hitRow(presetListBounds(), presetScrollY_, kPresetRowH, static_cast<int>(filteredIndices_.size()), pt);
    if (pRow >= 0 && pt.x > presetListBounds().getX() + 30)
    {
        const auto& entry = catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(pRow)])];
        applyEntry(entry, true);
    }
}

void PresetBrowserOverlay::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    const auto pt = event.getPosition();
    if (presetListBounds().contains(pt))
    {
        const float contentH = static_cast<float>(filteredIndices_.size()) * static_cast<float>(kPresetRowH);
        const float maxScroll = std::max(0.0f, contentH - static_cast<float>(presetListBounds().getHeight()));
        presetScrollY_ = std::clamp(presetScrollY_ - wheel.deltaY * 72.0f, 0.0f, maxScroll);
        repaint();
    }
    else if (categoryListBounds().contains(pt))
    {
        const float contentH = static_cast<float>(categories_.size()) * static_cast<float>(kCatRowH);
        const float maxScroll = std::max(0.0f, contentH - static_cast<float>(categoryListBounds().getHeight()));
        catScrollY_ = std::clamp(catScrollY_ - wheel.deltaY * 72.0f, 0.0f, maxScroll);
        repaint();
    }
}

bool PresetBrowserOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        closeAnimated();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        closeAnimated();
        return true;
    }
    if ((key == juce::KeyPress::downKey || key == juce::KeyPress::upKey) && !filteredIndices_.empty())
    {
        int cur = -1;
        for (int i = 0; i < static_cast<int>(filteredIndices_.size()); ++i)
        {
            if (catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(i)])].name.equalsIgnoreCase(activePresetName_))
            {
                cur = i;
                break;
            }
        }
        const int delta = (key == juce::KeyPress::downKey) ? 1 : -1;
        const int next = std::clamp(cur < 0 ? 0 : (cur + delta), 0, static_cast<int>(filteredIndices_.size()) - 1);
        applyEntry(catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(next)])], false);

        // Keep selected row scrolled into view
        const float rowTop = static_cast<float>(next * kPresetRowH);
        const float viewH = static_cast<float>(presetListBounds().getHeight());
        if (rowTop < presetScrollY_)
            presetScrollY_ = rowTop;
        else if (rowTop + static_cast<float>(kPresetRowH) > presetScrollY_ + viewH)
            presetScrollY_ = rowTop + static_cast<float>(kPresetRowH) - viewH;
        return true;
    }
    return false;
}

} // namespace riseit::ui
