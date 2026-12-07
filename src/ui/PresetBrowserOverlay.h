#pragma once

#include "dsp/PresetLibrary.h"
#include "ui/Theme.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace riseit::ui
{

// ==============================================================================
// PresetBrowserOverlay - Sleek non-modal 3-column dark VST Preset Browser (v3):
//   [ Category ]  |  [ Attribute / Style ]  |  [ Preset (star + index) ]
// Smooth gliding active selection bars across all 3 columns, star favorite
// micro-pop animation, pill DNA tag chips in footer, custom thin rounded
// scrollbar, instant live search, persistent favorites.txt, Save/Load/Folder.
// ==============================================================================
class PresetBrowserOverlay final : public juce::Component
{
public:
    PresetBrowserOverlay();

    void openWith(const juce::String& activePresetName,
                  const std::vector<juce::File>& userPresetFiles,
                  const std::filesystem::path& favoritesFilePath);
    void refreshUserPresets(const std::vector<juce::File>& userPresetFiles,
                            const juce::String& activePresetName);
    void closeAnimated();

    bool isOpenOrAnimating() const noexcept { return openTarget_ || openAnim_ > 0.005f; }
    bool tickAnimation(float dtSec);

    std::function<void(int factoryIndex)> onApplyFactoryPreset;
    std::function<void(const juce::File& file)> onApplyUserPreset;
    std::function<void()> onSavePresetRequested;
    std::function<void()> onLoadPresetRequested;
    std::function<void()> onOpenFolderRequested;
    std::function<void()> onClosed;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;
    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    struct BrowserEntry
    {
        bool isFactory = true;
        int factoryIndex = -1;
        juce::File userFile;
        juce::String key;
        juce::String name;
        juce::String category;
        juce::String description;
        dsp::RenderParams params;
        bool hasParsedParams = false;
        int catalogNumber = 1;
    };

    struct AttributeBucket
    {
        juce::String id;
        juce::String label;
        int count = 0;
    };

    void rebuildCatalog(const std::vector<juce::File>& userPresetFiles);
    void rebuildFilteredLists();
    bool matchesAttribute(const BrowserEntry& e, const juce::String& attrId) const;
    void loadFavorites();
    void saveFavorites() const;
    void toggleFavorite(const juce::String& key, int visualRow);
    void applyEntry(const BrowserEntry& entry, bool closeAfter);
    juce::StringArray collectEntryTags(const BrowserEntry& entry) const;
    int findActiveCategoryRow() const;
    int findActiveAttributeRow() const;
    int findActivePresetRow() const;

    juce::Rectangle<int> cardBounds() const;
    juce::Rectangle<int> categoryListBounds() const;
    juce::Rectangle<int> attributeListBounds() const;
    juce::Rectangle<int> presetListBounds() const;
    int hitRow(juce::Rectangle<int> listArea, float scrollY, int rowH, int count, juce::Point<int> pt) const;

    std::filesystem::path favoritesPath_;
    std::set<std::string> favorites_;

    std::vector<BrowserEntry> catalog_;
    std::vector<juce::String> categories_;
    std::vector<AttributeBucket> attributes_;
    std::vector<int> filteredIndices_;

    juce::String selectedCategory_ { "All" };
    juce::String selectedAttribute_ { "all" };
    juce::String activePresetName_;
    bool favoritesOnly_ = false;

    int hoverCategory_ = -1;
    int hoverAttribute_ = -1;
    int hoverPreset_ = -1;
    int hoverStarRow_ = -1;
    float catScrollY_ = 0.0f;
    float targetCatScrollY_ = 0.0f;
    float presetScrollY_ = 0.0f;
    float targetPresetScrollY_ = 0.0f;

    // Smooth gliding row selection bars + star favorite pop micro-animation
    float animCatRow_ = 0.0f;
    float animAttrRow_ = 0.0f;
    float animPresetRow_ = -1.0f;
    int starPopRow_ = -1;
    float starPopAnim_ = 0.0f;

    bool openTarget_ = false;
    float openAnim_ = 0.0f;
    juce::Rectangle<int> lastLayoutCard_;

    juce::TextEditor searchBox_;
    juce::TextButton favToggleBtn_;
    juce::TextButton saveBtn_ { "+ Save" };
    juce::TextButton loadBtn_ { "Load..." };
    juce::TextButton folderBtn_ { "Folder" };
    juce::TextButton closeBtn_;

    static constexpr int kCatRowH = 32;
    static constexpr int kAttrRowH = 30;
    static constexpr int kPresetRowH = 32;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBrowserOverlay)
};

} // namespace riseit::ui
