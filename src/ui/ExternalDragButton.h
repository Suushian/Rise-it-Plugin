#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace riseit::ui
{

// External OS file drag button strictly active ONLY in WorkflowState::Ready (AD-12).
// Styled as an illuminated frosted electric-cyan hardware action card when Ready,
// emerald while actively dragging to FL Studio, and amber-locked in Stale.
class ExternalDragButton final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    ExternalDragButton(juce::String titleText = "Drag WAV to Playlist",
                       juce::String subtitleText = "Render first",
                       bool compact = false);

    void setDragFiles(const juce::StringArray& files);
    void setReadyState(bool isReady,
                       const juce::String& titleText,
                       const juce::String& subtitleText = {},
                       bool isStaleLocked = false);
    bool isReady() const noexcept { return ready_; }
    bool isDraggingFiles() const noexcept { return dragging_; }

    // Smooth hover bloom animation; returns true while still interpolating.
    bool tickAnimation(float dtSec);

    std::function<void()> onDragStarted;
    std::function<void(bool ok)> onDragFinished;
    std::function<void()> onRevealRequested;

    void paint(juce::Graphics& g) override;
    void mouseEnter(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;
    bool keyPressed(const juce::KeyPress& key) override;

private:
    void showContextMenu(juce::Point<int> screenPos);

    juce::String title_;
    juce::String subtitle_;
    juce::StringArray files_;
    bool compact_ = false;
    bool ready_ = false;
    bool staleLocked_ = false;
    bool hovered_ = false;
    bool dragging_ = false;
    bool dragDispatched_ = false;
    float hoverAnim_ = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ExternalDragButton)
};

} // namespace riseit::ui
