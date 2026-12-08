#pragma once

#include "common/SettingsManager.h"
#include "ui/HardwareWidgets.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <filesystem>
#include <functional>
#include <memory>

namespace riseit::ui
{

// Non-modal midnight obsidian-sapphire glass Settings overlay matching the
// main RiseIt v4 orbital theme. Edits %APPDATA%/RiseIt/settings.json.
class SettingsOverlay final : public juce::Component
{
public:
    SettingsOverlay();

    void syncFromSettings(const GlobalSettings& settings,
                          const std::filesystem::path& resolvedExportDir,
                          const std::filesystem::path& settingsFilePath);

    void openAnimated();
    void closeAnimated();
    bool isOpenOrAnimating() const noexcept { return openTarget_ || openAnim_ > 0.005f; }
    bool tickAnimation(float dtSec);

    std::function<void(const GlobalSettings&)> onApply;
    std::function<void()> onResetExportDir;
    std::function<void()> onOpenExportDir;
    std::function<void()> onClose;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void browseExportFolder();
    void showSavedFeedback(const juce::String& message);

    static constexpr std::array<int, 3> kSampleRates { 0, 44100, 48000 };
    static constexpr std::array<int, 4> kScalePercents { 100, 125, 150, 200 };

    GlobalSettings current_;
    std::filesystem::path resolvedDir_;
    juce::String settingsPathText_;
    bool isOneDrive_ = false;
    bool hasSavedFeedback_ = false;
    juce::String feedbackText_ { "Changes save automatically." };

    bool openTarget_ = false;
    float openAnim_ = 0.0f;

    juce::Rectangle<int> cardRect_;
    juce::Rectangle<int> exportCardRect_;
    juce::Rectangle<int> audioCardRect_;
    juce::Rectangle<int> srRowRect_;
    juce::Rectangle<int> scaleRowRect_;
    juce::Rectangle<int> accentRowRect_;
    juce::Rectangle<int> guideBoxRect_;
    juce::Rectangle<int> devCardRect_;
    juce::Rectangle<int> footerRect_;
    juce::Rectangle<int> computeCardRect() const;

    AnimatedActionButton headerCloseBtn_;
    juce::TextEditor pathField_;
    AnimatedActionButton browseBtn_ { "Browse..." };
    AnimatedActionButton openBtn_ { "Open Folder" };
    AnimatedActionButton resetBtn_ { "Use Default" };
    BacklitSegmentBar sampleRateBar_;
    BacklitSegmentBar scaleBar_;
    BacklitSegmentBar accentBar_;
    AnimatedActionButton closeBtn_ { "Done" };

    std::unique_ptr<juce::FileChooser> folderChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsOverlay)
};

} // namespace riseit::ui
