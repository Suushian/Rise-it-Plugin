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

// Non-modal obsidian glass Settings overlay editing %APPDATA%/RiseIt/settings.json.
// Configures Export Folder, Export Sample Rate, and UI Scale (100/125/150/200%).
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

    static constexpr std::array<int, 4> kScalePercents { 100, 125, 150, 200 };

    GlobalSettings current_;
    std::filesystem::path resolvedDir_;
    juce::String settingsPathText_;
    bool isOneDrive_ = false;

    bool openTarget_ = false;
    float openAnim_ = 0.0f;

    juce::Rectangle<int> cardRect_;
    juce::Rectangle<int> computeCardRect() const;
    juce::TextEditor pathField_;
    juce::TextButton browseBtn_ { "Browse..." };
    juce::TextButton openBtn_ { "Open Folder" };
    juce::TextButton resetBtn_ { "Use Default" };
    juce::ComboBox sampleRateBox_;
    BacklitSegmentBar scaleBar_;
    juce::TextButton closeBtn_ { "Done" };
    juce::Label feedbackLabel_;

    std::unique_ptr<juce::FileChooser> folderChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsOverlay)
};

} // namespace riseit::ui
