#include "ui/PresetBrowserOverlay.h"
#include "common/RiseItConfig.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>

namespace riseit::ui
{

namespace
{
void drawThinScrollbar(juce::Graphics& g,
                       juce::Rectangle<int> listArea,
                       float scrollY,
                       float contentH)
{
    const float viewH = static_cast<float>(listArea.getHeight());
    if (contentH <= viewH + 2.0f)
        return;
    const float ratio = viewH / contentH;
    const float thumbH = std::max(22.0f, viewH * ratio);
    const float maxScroll = contentH - viewH;
    const float frac = std::clamp(scrollY / std::max(1.0f, maxScroll), 0.0f, 1.0f);
    const float ty = static_cast<float>(listArea.getY()) + frac * (viewH - thumbH);
    const float tx = static_cast<float>(listArea.getRight()) - 5.0f;

    g.setColour(colours::borderLight.withAlpha(0.45f));
    g.fillRoundedRectangle(tx, ty + 2.0f, 3.0f, thumbH - 4.0f, 1.5f);
}
} // namespace

PresetBrowserOverlay::PresetBrowserOverlay()
{
    setWantsKeyboardFocus(true);

    searchBox_.setFont(makeFont(12.0f));
    searchBox_.setTextToShowWhenEmpty("Search presets, styles, tags...", colours::textDim);
    searchBox_.setIndents(28, 6);
    searchBox_.setColour(juce::TextEditor::backgroundColourId, colours::well.brighter(0.05f));
    searchBox_.setColour(juce::TextEditor::outlineColourId, colours::border.withAlpha(0.65f));
    searchBox_.setColour(juce::TextEditor::focusedOutlineColourId, colours::accent.withAlpha(0.85f));
    searchBox_.onTextChange = [this] { rebuildFilteredLists(); };
    searchBox_.onEscapeKey = [this] { closeAnimated(); };
    addAndMakeVisible(searchBox_);

    favToggleBtn_.setButtonText({});
    favToggleBtn_.setClickingTogglesState(true);
    favToggleBtn_.setMouseClickGrabsKeyboardFocus(false);
    favToggleBtn_.setTooltip("Show favorite presets only.");
    favToggleBtn_.onClick = [this]
    {
        favoritesOnly_ = favToggleBtn_.getToggleState();
        rebuildFilteredLists();
    };
    addAndMakeVisible(favToggleBtn_);

    saveBtn_.setMouseClickGrabsKeyboardFocus(false);
    saveBtn_.setTooltip("Save current riser settings as a reusable JSON preset.");
    saveBtn_.setColour(juce::TextButton::buttonColourId, colours::accent.withAlpha(0.18f));
    saveBtn_.setColour(juce::ComboBox::outlineColourId, colours::accent.withAlpha(0.58f));
    saveBtn_.setColour(juce::TextButton::textColourOffId, colours::accentText);
    saveBtn_.onClick = [this]
    {
        if (onSavePresetRequested)
            onSavePresetRequested();
    };
    addAndMakeVisible(saveBtn_);

    loadBtn_.setMouseClickGrabsKeyboardFocus(false);
    loadBtn_.setTooltip("Load a user preset JSON file from disk.");
    loadBtn_.setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
    loadBtn_.onClick = [this]
    {
        if (onLoadPresetRequested)
            onLoadPresetRequested();
    };
    addAndMakeVisible(loadBtn_);

    folderBtn_.setMouseClickGrabsKeyboardFocus(false);
    folderBtn_.setTooltip("Open the user Presets folder in Explorer.");
    folderBtn_.setColour(juce::TextButton::buttonColourId, colours::surfaceAlt);
    folderBtn_.onClick = [this]
    {
        if (onOpenFolderRequested)
            onOpenFolderRequested();
    };
    addAndMakeVisible(folderBtn_);

    closeBtn_.setButtonText({});
    closeBtn_.setMouseClickGrabsKeyboardFocus(false);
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

    animCatRow_ = static_cast<float>(std::max(0, findActiveCategoryRow()));
    animAttrRow_ = static_cast<float>(std::max(0, findActiveAttributeRow()));
    animPresetRow_ = static_cast<float>(findActivePresetRow());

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

int PresetBrowserOverlay::findActiveCategoryRow() const
{
    for (int i = 0; i < static_cast<int>(categories_.size()); ++i)
        if (categories_[static_cast<std::size_t>(i)] == selectedCategory_)
            return i;
    return 0;
}

int PresetBrowserOverlay::findActiveAttributeRow() const
{
    for (int i = 0; i < static_cast<int>(attributes_.size()); ++i)
        if (attributes_[static_cast<std::size_t>(i)].id == selectedAttribute_)
            return i;
    return 0;
}

int PresetBrowserOverlay::findActivePresetRow() const
{
    for (int i = 0; i < static_cast<int>(filteredIndices_.size()); ++i)
        if (catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(i)])].name.equalsIgnoreCase(activePresetName_))
            return i;
    return -1;
}

bool PresetBrowserOverlay::tickAnimation(float dtSec)
{
    bool dirty = false;

    const float target = openTarget_ ? 1.0f : 0.0f;
    const float nextOpen = dampTowards(openAnim_, target, openTarget_ ? 18.0f : 23.0f, dtSec);
    if (nextOpen != openAnim_)
    {
        openAnim_ = nextOpen;
        setAlpha(std::clamp(openAnim_, 0.0f, 1.0f));
        const auto nextCard = cardBounds();
        if (nextCard != lastLayoutCard_)
            resized();
        dirty = true;

        if (!openTarget_ && openAnim_ <= 0.002f)
        {
            openAnim_ = 0.0f;
            setVisible(false);
            if (onClosed)
                onClosed();
            return true;
        }
    }

    // Smooth damped wheel/keyboard scrolling at native VBlank rate
    const float nextCatScroll = dampTowards(catScrollY_, targetCatScrollY_, 22.0f, dtSec);
    if (nextCatScroll != catScrollY_) { catScrollY_ = nextCatScroll; dirty = true; }
    const float nextPresetScroll = dampTowards(presetScrollY_, targetPresetScrollY_, 22.0f, dtSec);
    if (nextPresetScroll != presetScrollY_) { presetScrollY_ = nextPresetScroll; dirty = true; }

    // Smooth gliding selection bars inside all 3 columns!
    const float tgtCat = static_cast<float>(findActiveCategoryRow());
    const float nextCat = dampTowards(animCatRow_, tgtCat, 22.0f, dtSec);
    if (nextCat != animCatRow_) { animCatRow_ = nextCat; dirty = true; }

    const float tgtAttr = static_cast<float>(findActiveAttributeRow());
    const float nextAttr = dampTowards(animAttrRow_, tgtAttr, 22.0f, dtSec);
    if (nextAttr != animAttrRow_) { animAttrRow_ = nextAttr; dirty = true; }

    const int pRow = findActivePresetRow();
    if (pRow >= 0)
    {
        const float tgtP = static_cast<float>(pRow);
        const float nextP = (animPresetRow_ < 0.0f) ? tgtP : dampTowards(animPresetRow_, tgtP, 24.0f, dtSec);
        if (nextP != animPresetRow_) { animPresetRow_ = nextP; dirty = true; }
    }
    else if (animPresetRow_ >= 0.0f)
    {
        animPresetRow_ = -1.0f;
        dirty = true;
    }

    if (starPopRow_ >= 0)
    {
        starPopAnim_ += dtSec * 4.5f;
        if (starPopAnim_ >= 1.0f)
        {
            starPopRow_ = -1;
            starPopAnim_ = 0.0f;
        }
        dirty = true;
    }

    if (dirty)
        repaint();
    return dirty;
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

void PresetBrowserOverlay::toggleFavorite(const juce::String& key, int visualRow)
{
    const std::string s = key.toStdString();
    if (favorites_.count(s) > 0U)
        favorites_.erase(s);
    else
        favorites_.insert(s);
    saveFavorites();
    starPopRow_ = visualRow;
    starPopAnim_ = 0.01f;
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
    if (attrId == "space")     return e.params.spaceAmount > 0.10;
    if (attrId == "pitchup")   return e.params.pitchEndSemitones > e.params.pitchStartSemitones + 0.5;
    if (attrId == "pitchdown") return e.params.pitchEndSemitones < e.params.pitchStartSemitones - 0.5;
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
            const juce::String hay = (e.name + " " + e.category + " " + e.description + " "
                                      + collectEntryTags(e).joinIntoString(" ")).toLowerCase();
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
        { "noise",     "Noise Layer",   0 },
        { "pitchup",   "Pitch Climb",   0 },
        { "pitchdown", "Pitch Fall",    0 },
    };

    for (const auto& e : catalog_)
    {
        if (!passesBaseFilter(e))
            continue;
        for (auto& a : attributes_)
            if (matchesAttribute(e, a.id))
                ++a.count;
    }

    filteredIndices_.clear();
    for (int i = 0; i < static_cast<int>(catalog_.size()); ++i)
    {
        const auto& e = catalog_[static_cast<std::size_t>(i)];
        if (passesBaseFilter(e) && matchesAttribute(e, selectedAttribute_))
            filteredIndices_.push_back(i);
    }

    presetScrollY_ = 0.0f;
    targetPresetScrollY_ = 0.0f;
    hoverPreset_ = -1;
    animPresetRow_ = static_cast<float>(findActivePresetRow());
    repaint();
}

juce::StringArray PresetBrowserOverlay::collectEntryTags(const BrowserEntry& e) const
{
    juce::StringArray tags;
    if (!e.hasParsedParams)
    {
        tags.add("USER JSON");
        return tags;
    }
    const auto& p = e.params;
    tags.add(p.mode == dsp::RiserMode::Tape ? "TAPE" : "STRETCH");
    const int stStart = static_cast<int>(std::llround(p.pitchStartSemitones));
    const int stEnd = static_cast<int>(std::llround(p.pitchEndSemitones));
    auto fmtSt = [](int v) -> juce::String { return (v > 0 ? "+" : "") + juce::String(v); };
    if (stStart != 0)
        tags.add(fmtSt(stStart) + "->" + fmtSt(stEnd) + " ST");
    else
        tags.add(fmtSt(stEnd) + " ST");
    if (p.endBehavior == EndBehavior::Ring)
        tags.add("RING " + juce::String(p.tailSec, 1) + "S");
    else
        tags.add("CUT");
    if (p.stutterAmount > 0.02)
        tags.add("STUTTER " + juce::String(dsp::stutterRateLabel(p.stutterMaxRate)).toUpperCase());
    if (p.spaceAmount > 0.05)
        tags.add("SPACE " + juce::String(static_cast<int>(std::llround(p.spaceAmount * 100.0))) + "%");
    if (p.noiseEnabled)
        tags.add(p.noiseType == dsp::NoiseType::Pink ? "PINK NOISE" : "WHITE NOISE");
    return tags;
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
    const float ease = easeOutCubic(openAnim_);
    const int baseW = juce::jlimit(620, 824, getWidth() - 72);
    const int baseH = juce::jlimit(380, 488, getHeight() - 88);
    const int shrink = static_cast<int>(std::round((1.0f - ease) * 18.0f));
    const int slideY = static_cast<int>(std::round((1.0f - ease) * -14.0f));
    return getLocalBounds().withSizeKeepingCentre(baseW - shrink, baseH - shrink / 2).translated(0, slideY);
}

juce::Rectangle<int> PresetBrowserOverlay::categoryListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(54);
    body.removeFromBottom(50);
    body.removeFromTop(27);
    return body.removeFromLeft(190).reduced(1, 0);
}

juce::Rectangle<int> PresetBrowserOverlay::attributeListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(54);
    body.removeFromBottom(50);
    body.removeFromTop(27);
    body.removeFromLeft(190);
    return body.removeFromLeft(195).reduced(1, 0);
}

juce::Rectangle<int> PresetBrowserOverlay::presetListBounds() const
{
    auto body = cardBounds();
    body.removeFromTop(54);
    body.removeFromBottom(50);
    body.removeFromTop(27);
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
    lastLayoutCard_ = card;
    auto topBar = card.removeFromTop(54).reduced(14, 11);

    topBar.removeFromLeft(36);
    favToggleBtn_.setBounds(topBar.removeFromLeft(32));
    topBar.removeFromLeft(8);

    closeBtn_.setBounds(topBar.removeFromRight(32));
    topBar.removeFromRight(8);
    folderBtn_.setBounds(topBar.removeFromRight(60));
    topBar.removeFromRight(6);
    loadBtn_.setBounds(topBar.removeFromRight(62));
    topBar.removeFromRight(6);
    saveBtn_.setBounds(topBar.removeFromRight(66));
    topBar.removeFromRight(10);

    searchBox_.setBounds(topBar);
}

void PresetBrowserOverlay::paint(juce::Graphics& g)
{
    // Dimmed obsidian glass vignette backdrop
    const auto full = getLocalBounds().toFloat();
    juce::ColourGradient vig(juce::Colour(0xc204060d), full.getCentreX(), full.getCentreY(),
                             juce::Colour(0xe2020308), full.getX(), full.getY(), true);
    g.setGradientFill(vig);
    g.fillRect(full);

    const auto card = cardBounds().toFloat();
    drawSoftGlowRect(g, card, 13.0f, colours::accent, 0.28f, 14.0f);
    g.setColour(juce::Colours::black.withAlpha(0.78f));
    g.fillRoundedRectangle(card.translated(0.0f, 10.0f), 13.0f);

    g.setColour(colours::surface);
    g.fillRoundedRectangle(card, 12.0f);

    // Top toolbar
    const auto topArea = card.withHeight(54.0f);
    g.setColour(colours::bg.brighter(0.02f));
    g.fillRoundedRectangle(topArea, 12.0f);
    g.fillRect(topArea.getX(), topArea.getBottom() - 10.0f, topArea.getWidth(), 10.0f);

    const juce::Rectangle<float> gridTile(card.getX() + 14.0f, card.getY() + 11.0f, 28.0f, 32.0f);
    g.setColour(colours::well);
    g.fillRoundedRectangle(gridTile, 6.0f);
    g.setColour(colours::border.withAlpha(0.65f));
    g.drawRoundedRectangle(gridTile, 6.0f, 0.85f);
    drawGridDotsIcon(g, gridTile, colours::accentText);

    // Column Header strip
    const float colHdrY = card.getY() + 54.0f;
    const float colHdrH = 27.0f;
    g.setColour(colours::well.brighter(0.04f));
    g.fillRect(card.getX() + 1.0f, colHdrY, card.getWidth() - 2.0f, colHdrH);
    g.setColour(colours::border.withAlpha(0.55f));
    g.drawHorizontalLine(static_cast<int>(colHdrY), card.getX(), card.getRight());
    g.drawHorizontalLine(static_cast<int>(colHdrY + colHdrH), card.getX(), card.getRight());

    const auto drawColHeader = [&](float x, float w, const juce::String& title)
    {
        g.setColour(colours::textDim);
        g.setFont(makeOrbitronLabelFont(7.7f, 0.12f, true));
        g.drawText(title, juce::Rectangle<float>(x + 14.0f, colHdrY, w - 28.0f, colHdrH),
                   juce::Justification::centredLeft, false);
    };
    drawColHeader(card.getX(), 190.0f, "CATEGORY");
    drawColHeader(card.getX() + 190.0f, 195.0f, "STYLE");
    drawColHeader(card.getX() + 385.0f, card.getWidth() - 385.0f,
                  "PRESETS   (" + juce::String(static_cast<int>(filteredIndices_.size())) + ")");

    const auto catArea = categoryListBounds();
    const auto attrArea = attributeListBounds();
    const auto presetArea = presetListBounds();

    g.setColour(juce::Colour(0xff0a0d16));
    g.fillRect(catArea);
    g.setColour(colours::bg);
    g.fillRect(attrArea);
    g.setColour(colours::surface.darker(0.06f));
    g.fillRect(presetArea);

    // ---- Column 1: Category with gliding cyan-to-indigo gradient banner ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(catArea);

        if (!categories_.empty())
        {
            const float hy = static_cast<float>(catArea.getY()) + animCatRow_ * static_cast<float>(kCatRowH) - catScrollY_;
            const juce::Rectangle<float> bannerR(static_cast<float>(catArea.getX()) + 5.0f, hy + 2.0f,
                                                 static_cast<float>(catArea.getWidth()) - 10.0f,
                                                 static_cast<float>(kCatRowH) - 4.0f);
            juce::ColourGradient banner(colours::accentDeep.brighter(0.20f), bannerR.getX(), bannerR.getY(),
                                        colours::indigoGlow.darker(0.08f), bannerR.getRight(), bannerR.getBottom(), false);
            g.setGradientFill(banner);
            g.fillRoundedRectangle(bannerR, 5.5f);
            drawSpecularTopEdge(g, bannerR, 5.0f, 0.25f);
            g.setColour(colours::accentText);
            g.fillRoundedRectangle(bannerR.getX(), bannerR.getY() + 4.0f, 2.8f, bannerR.getHeight() - 8.0f, 1.4f);
        }

        for (int i = 0; i < static_cast<int>(categories_.size()); ++i)
        {
            const float ry = static_cast<float>(catArea.getY() + i * kCatRowH) - catScrollY_;
            if (ry + static_cast<float>(kCatRowH) < static_cast<float>(catArea.getY())
                || ry > static_cast<float>(catArea.getBottom()))
                continue;

            const auto& cat = categories_[static_cast<std::size_t>(i)];
            const bool active = (cat == selectedCategory_);
            const bool hovered = (i == hoverCategory_);
            const juce::Rectangle<float> rowR(static_cast<float>(catArea.getX()), ry,
                                              static_cast<float>(catArea.getWidth()), static_cast<float>(kCatRowH));

            if (!active && hovered)
            {
                g.setColour(colours::surfaceHover.withAlpha(0.42f));
                g.fillRoundedRectangle(rowR.reduced(5.0f, 2.0f), 5.0f);
            }

            int catCount = 0;
            for (const auto& ce : catalog_)
                if (cat == "All" || ce.category == cat)
                    ++catCount;

            g.setColour(active ? colours::textPrimary : (hovered ? colours::textPrimary : colours::textMuted));
            g.setFont(active ? makeFont(12.2f, true) : makeMediumFont(12.0f));
            g.drawText(cat, rowR.reduced(15.0f, 0.0f), juce::Justification::centredLeft, true);

            g.setColour(active ? colours::textPrimary.withAlpha(0.88f) : colours::textDim);
            g.setFont(makeMonoFont(9.8f));
            g.drawText(juce::String(catCount).paddedLeft('0', 2),
                       rowR.reduced(13.0f, 0.0f), juce::Justification::centredRight, false);
        }

        drawThinScrollbar(g, catArea, catScrollY_, static_cast<float>(categories_.size()) * static_cast<float>(kCatRowH));
    }

    // ---- Column 2: Attribute with gliding translucent highlight pill ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(attrArea);

        if (!attributes_.empty())
        {
            const float hy = static_cast<float>(attrArea.getY()) + animAttrRow_ * static_cast<float>(kAttrRowH);
            const juce::Rectangle<float> hiR(static_cast<float>(attrArea.getX()) + 5.0f, hy + 2.0f,
                                             static_cast<float>(attrArea.getWidth()) - 10.0f,
                                             static_cast<float>(kAttrRowH) - 4.0f);
            g.setColour(colours::accent.withAlpha(0.14f));
            g.fillRoundedRectangle(hiR, 5.0f);
            g.setColour(colours::accent);
            g.fillRoundedRectangle(hiR.getX(), hiR.getY() + 4.0f, 2.5f, hiR.getHeight() - 8.0f, 1.25f);
        }

        for (int i = 0; i < static_cast<int>(attributes_.size()); ++i)
        {
            const auto& attr = attributes_[static_cast<std::size_t>(i)];
            const bool active = (attr.id == selectedAttribute_);
            const bool hovered = (i == hoverAttribute_);
            const bool empty = (attr.count == 0 && attr.id != "all");
            const float ry = static_cast<float>(attrArea.getY() + i * kAttrRowH);
            const juce::Rectangle<float> rowR(static_cast<float>(attrArea.getX()), ry,
                                              static_cast<float>(attrArea.getWidth()), static_cast<float>(kAttrRowH));

            if (!active && hovered && !empty)
            {
                g.setColour(colours::surfaceHover.withAlpha(0.38f));
                g.fillRoundedRectangle(rowR.reduced(5.0f, 2.0f), 5.0f);
            }

            g.setColour(empty ? colours::textDim.withAlpha(0.45f)
                              : (active ? colours::textPrimary : colours::textMuted));
            g.setFont(active ? makeFont(11.7f, true) : makeMediumFont(11.5f));
            g.drawText(attr.label, rowR.reduced(15.0f, 0.0f), juce::Justification::centredLeft, true);

            g.setColour(active ? colours::accentText : colours::textDim);
            g.setFont(makeMonoFont(9.8f));
            g.drawText(juce::String(attr.count).paddedLeft('0', 2),
                       rowR.reduced(13.0f, 0.0f), juce::Justification::centredRight, false);
        }
    }

    // ---- Column 3: Preset list with gliding active bar, star pop & custom scrollbar ----
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(presetArea);
        if (filteredIndices_.empty())
        {
            g.setColour(colours::textMuted);
            g.setFont(makeFont(12.0f));
            g.drawText("No presets match your filter.", presetArea.toFloat(), juce::Justification::centred, false);
        }
        else
        {
            if (animPresetRow_ >= 0.0f)
            {
                const float hy = static_cast<float>(presetArea.getY()) + animPresetRow_ * static_cast<float>(kPresetRowH) - presetScrollY_;
                const juce::Rectangle<float> hiR(static_cast<float>(presetArea.getX()) + 5.0f, hy + 1.5f,
                                                 static_cast<float>(presetArea.getWidth()) - 12.0f,
                                                 static_cast<float>(kPresetRowH) - 3.0f);
                juce::ColourGradient actGrad(colours::accent.withAlpha(0.20f), hiR.getX(), hiR.getY(),
                                             colours::accentDeep.withAlpha(0.05f), hiR.getRight(), hiR.getY(), false);
                g.setGradientFill(actGrad);
                g.fillRoundedRectangle(hiR, 5.5f);
                g.setColour(colours::accentText);
                g.fillRoundedRectangle(hiR.getX(), hiR.getY() + 4.0f, 2.8f, hiR.getHeight() - 8.0f, 1.4f);
            }

            for (int row = 0; row < static_cast<int>(filteredIndices_.size()); ++row)
            {
                const float ry = static_cast<float>(presetArea.getY() + row * kPresetRowH) - presetScrollY_;
                if (ry + static_cast<float>(kPresetRowH) < static_cast<float>(presetArea.getY())
                    || ry > static_cast<float>(presetArea.getBottom()))
                    continue;

                const auto& e = catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(row)])];
                const bool active = (e.name.equalsIgnoreCase(activePresetName_));
                const bool hovered = (row == hoverPreset_);
                const bool isFav = (favorites_.count(e.key.toStdString()) > 0U);
                const juce::Rectangle<float> rowR(static_cast<float>(presetArea.getX()), ry,
                                                  static_cast<float>(presetArea.getWidth()), static_cast<float>(kPresetRowH));

                if (!active && hovered)
                {
                    g.setColour(colours::surfaceHover.withAlpha(0.42f));
                    g.fillRoundedRectangle(rowR.reduced(5.0f, 1.5f).withTrimmedRight(2.0f), 5.0f);
                }

                // Star icon with elastic micro-pop when clicked!
                float starScale = 1.0f;
                if (row == starPopRow_)
                    starScale = 1.0f + 0.42f * std::sin(starPopAnim_ * std::numbers::pi_v<float>);
                const juce::Rectangle<float> starBox(rowR.getX() + 14.0f, rowR.getCentreY() - 7.0f, 14.0f, 14.0f);
                const bool starHover = (row == hoverStarRow_);
                drawStarIcon(g, starBox, isFav,
                             isFav ? colours::accentText : (starHover ? colours::textPrimary : colours::textDim),
                             starScale);

                auto textR = rowR.withTrimmedLeft(36.0f).withTrimmedRight(88.0f);
                g.setColour(active ? colours::textPrimary : (hovered ? colours::textPrimary : colours::textMuted));
                g.setFont(active ? makeFont(12.2f, true) : makeMediumFont(12.0f));
                g.drawText(e.name, textR, juce::Justification::centredLeft, true);

                if (!e.isFactory)
                    drawTagChip(g, rowR.getRight() - 86.0f, rowR.getCentreY(), "USER", colours::accentText, true);

                g.setColour(active ? colours::accentText : colours::textDim);
                g.setFont(makeMonoFont(9.8f));
                g.drawText(juce::String(e.catalogNumber).paddedLeft('0', 3),
                           rowR.withTrimmedRight(16.0f), juce::Justification::centredRight, false);
            }

            drawThinScrollbar(g, presetArea, presetScrollY_,
                              static_cast<float>(filteredIndices_.size()) * static_cast<float>(kPresetRowH));
        }
    }

    // Whisper-thin vertical column dividers
    g.setColour(colours::border.withAlpha(0.45f));
    g.drawVerticalLine(static_cast<int>(card.getX() + 190.0f), colHdrY, card.getBottom() - 50.0f);
    g.drawVerticalLine(static_cast<int>(card.getX() + 385.0f), colHdrY, card.getBottom() - 50.0f);

    // Bottom info footer with pill-shaped DNA tag chips
    const auto footer = card.withTop(card.getBottom() - 50.0f);
    g.setColour(colours::well.brighter(0.03f));
    g.fillRoundedRectangle(footer, 12.0f);
    g.fillRect(footer.getX(), footer.getY(), footer.getWidth(), 10.0f);
    g.setColour(colours::border.withAlpha(0.55f));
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
        auto topLine = fInner.removeFromTop(17.0f);
        g.setColour(colours::textPrimary);
        g.setFont(makeFont(11.1f, true));
        g.drawFittedText(focusEntry->name + "  -  " + focusEntry->description,
                         topLine.withTrimmedRight(150.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        const auto tags = collectEntryTags(*focusEntry);
        float cx = fInner.getX();
        const float cy = fInner.getCentreY() + 1.0f;
        for (int t = 0; t < tags.size(); ++t)
        {
            const bool isFirst = (t == 0);
            const auto tint = (t == 1) ? colours::curveAlt : colours::accentText;
            const float w = drawTagChip(g, cx, cy, tags[t], tint, isFirst || t == 1);
            cx += w + 5.0f;
            if (cx > fInner.getRight() - 235.0f)
                break;
        }
    }

    const auto fRight = footer.reduced(16.0f, 7.0f);
    g.setColour(colours::textDim);
    g.setFont(makeFont(9.4f));
    g.drawText("Click: Apply  |  Dbl-Click: Close",
               fRight.withHeight(15.0f), juce::Justification::centredRight, false);

    // Subtle engraved developer signature tucked beneath the action hint
    {
        const juce::String author = juce::String::fromUTF8(
            kPluginAuthor.data(), static_cast<int>(kPluginAuthor.size()));
        const auto preFont = makeTrackedLabelFont(7.5f, false);
        const auto authFont = makeBrandFont(9.2f, 0.14f, false);
        const juce::String preTxt = "FACTORY SOUND DESIGN BY";
        const float preW = std::ceil(juce::TextLayout::getStringWidth(preFont, preTxt));
        const float authW = std::ceil(juce::TextLayout::getStringWidth(authFont, author));
        const float rowY = fRight.getBottom() - 16.0f;
        const float rowH = 15.0f;
        const float authX = fRight.getRight() - authW;
        const float preX = authX - 5.0f - preW;
        const float dotX = preX - 8.0f;
        const float dotY = rowY + rowH * 0.5f;

        g.setColour(colours::accent.withAlpha(0.28f));
        g.fillEllipse(dotX - 2.6f, dotY - 2.6f, 5.2f, 5.2f);
        g.setColour(colours::accentText.withAlpha(0.88f));
        g.fillEllipse(dotX - 1.3f, dotY - 1.3f, 2.6f, 2.6f);

        g.setFont(preFont);
        g.setColour(colours::textDim.withAlpha(0.85f));
        g.drawText(preTxt, juce::Rectangle<float>(preX, rowY, preW + 2.0f, rowH),
                   juce::Justification::centredLeft, false);

        g.setFont(authFont);
        g.setColour(colours::accentText.withAlpha(0.92f));
        g.drawText(author, juce::Rectangle<float>(authX, rowY, authW + 2.0f, rowH),
                   juce::Justification::centredLeft, false);
    }

    drawSpecularTopEdge(g, card, 18.0f, 0.14f);
    g.setColour(colours::borderLight.withAlpha(0.68f));
    g.drawRoundedRectangle(card, 12.0f, 1.0f);
}

void PresetBrowserOverlay::paintOverChildren(juce::Graphics& g)
{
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
    const int ns = (np >= 0 && pt.x <= presetListBounds().getX() + 34) ? np : -1;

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
        if (pt.x <= presetListBounds().getX() + 34)
        {
            toggleFavorite(entry.key, pRow);
            return;
        }
        applyEntry(entry, false);
    }
}

void PresetBrowserOverlay::mouseDoubleClick(const juce::MouseEvent& event)
{
    const auto pt = event.getPosition();
    const int pRow = hitRow(presetListBounds(), presetScrollY_, kPresetRowH, static_cast<int>(filteredIndices_.size()), pt);
    if (pRow >= 0 && pt.x > presetListBounds().getX() + 34)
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
        targetPresetScrollY_ = std::clamp(targetPresetScrollY_ - wheel.deltaY * 116.0f, 0.0f, maxScroll);
    }
    else if (categoryListBounds().contains(pt))
    {
        const float contentH = static_cast<float>(categories_.size()) * static_cast<float>(kCatRowH);
        const float maxScroll = std::max(0.0f, contentH - static_cast<float>(categoryListBounds().getHeight()));
        targetCatScrollY_ = std::clamp(targetCatScrollY_ - wheel.deltaY * 92.0f, 0.0f, maxScroll);
    }
}

bool PresetBrowserOverlay::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey)
    {
        closeAnimated();
        return true;
    }
    if ((key == juce::KeyPress::downKey || key == juce::KeyPress::upKey) && !filteredIndices_.empty())
    {
        const int cur = findActivePresetRow();
        const int delta = (key == juce::KeyPress::downKey) ? 1 : -1;
        const int next = std::clamp(cur < 0 ? 0 : (cur + delta), 0, static_cast<int>(filteredIndices_.size()) - 1);
        applyEntry(catalog_[static_cast<std::size_t>(filteredIndices_[static_cast<std::size_t>(next)])], false);

        const float rowTop = static_cast<float>(next * kPresetRowH);
        const float viewH = static_cast<float>(presetListBounds().getHeight());
        if (rowTop < targetPresetScrollY_)
            targetPresetScrollY_ = rowTop;
        else if (rowTop + static_cast<float>(kPresetRowH) > targetPresetScrollY_ + viewH)
            targetPresetScrollY_ = rowTop + static_cast<float>(kPresetRowH) - viewH;
        return true;
    }
    return false;
}

} // namespace riseit::ui
