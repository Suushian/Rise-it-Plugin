#include "ui/ExternalDragButton.h"

#include "ui/Theme.h"

namespace riseit::ui
{

ExternalDragButton::ExternalDragButton(juce::String titleText,
                                       juce::String subtitleText,
                                       bool compact)
    : title_(std::move(titleText)),
      subtitle_(std::move(subtitleText)),
      compact_(compact)
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::NormalCursor);
}

void ExternalDragButton::setDragFiles(const juce::StringArray& files)
{
    files_ = files;
}

void ExternalDragButton::setReadyState(bool isReady,
                                       const juce::String& titleText,
                                       const juce::String& subtitleText)
{
    ready_ = isReady;
    title_ = titleText;
    subtitle_ = subtitleText;
    setMouseCursor(ready_ ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void ExternalDragButton::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced(0.75f);
    juce::Colour bg = colours::surface.withAlpha(0.65f);
    juce::Colour border = colours::border.withAlpha(0.55f);

    if (dragging_)
    {
        bg = colours::ok.withAlpha(0.28f);
        border = colours::ok;
    }
    else if (ready_)
    {
        bg = hovered_ ? colours::accent.withAlpha(0.28f) : colours::accent.withAlpha(0.18f);
        border = hovered_ ? colours::accent : colours::accent.withAlpha(0.82f);
    }

    g.setColour(bg);
    g.fillRoundedRectangle(area, 7.0f);
    g.setColour(border);
    g.drawRoundedRectangle(area, 7.0f, dragging_ ? 2.0f : (ready_ ? 1.4f : 1.0f));

    if (hasKeyboardFocus(true))
    {
        g.setColour(colours::accent.withAlpha(0.7f));
        g.drawRoundedRectangle(area.expanded(0.5f), 7.5f, 1.0f);
    }

    auto inner = getLocalBounds().reduced(compact_ ? 6 : 10, 4);
    if (!compact_)
    {
        auto gripRect = inner.removeFromLeft(18).toFloat();
        drawDragGripIcon(g, gripRect, ready_ ? colours::accent.brighter(0.25f) : colours::textDim);
        inner.removeFromLeft(4);
    }

    if (subtitle_.isEmpty() || compact_)
    {
        g.setColour(ready_ ? colours::textPrimary : colours::textDim);
        g.setFont(makeFont(compact_ ? 11.2f : 12.8f, true));
        g.drawText(title_, inner, juce::Justification::centred, true);
        return;
    }

    auto top = inner;
    const auto bottom = top.removeFromBottom(inner.getHeight() / 2 - 1);
    g.setColour(ready_ ? colours::textPrimary : colours::textDim);
    g.setFont(makeFont(12.8f, true));
    g.drawText(dragging_ ? "Dragging to host..." : title_, top, juce::Justification::centredBottom, true);

    g.setColour(ready_ ? colours::accent.brighter(0.25f) : colours::textDim.withAlpha(0.8f));
    g.setFont(makeFont(10.5f));
    g.drawText(subtitle_, bottom, juce::Justification::centredTop, true);
}

void ExternalDragButton::mouseEnter(const juce::MouseEvent&)
{
    hovered_ = true;
    repaint();
}

void ExternalDragButton::mouseExit(const juce::MouseEvent&)
{
    hovered_ = false;
    repaint();
}

void ExternalDragButton::mouseDown(const juce::MouseEvent&)
{
    dragDispatched_ = false;
}

void ExternalDragButton::mouseDrag(const juce::MouseEvent& event)
{
    if (!ready_ || dragDispatched_ || files_.isEmpty())
        return;

    if (event.getDistanceFromDragStart() < 6)
        return;

    // Verify all referenced WAV files exist on disk right before starting OS drag (AD-03).
    juce::StringArray validFiles;
    for (const auto& pathStr : files_)
    {
        const juce::File f(pathStr);
        if (f.existsAsFile())
            validFiles.add(f.getFullPathName());
    }

    if (validFiles.size() != files_.size())
    {
        if (onDragFinished)
            onDragFinished(false);
        return;
    }

    dragDispatched_ = true;
    dragging_ = true;
    repaint();

    if (onDragStarted)
        onDragStarted();

    juce::Component::SafePointer<ExternalDragButton> safeThis(this);
    const bool initiated = juce::DragAndDropContainer::performExternalDragDropOfFiles(
        validFiles,
        /*canMoveFiles=*/false,
        this,
        [safeThis]()
        {
            if (safeThis != nullptr)
            {
                safeThis->dragging_ = false;
                safeThis->repaint();
                if (safeThis->onDragFinished)
                    safeThis->onDragFinished(true);
            }
        });

    if (!initiated)
    {
        dragging_ = false;
        repaint();
        if (onDragFinished)
            onDragFinished(false);
    }
}

void ExternalDragButton::mouseUp(const juce::MouseEvent&)
{
    dragging_ = false;
    dragDispatched_ = false;
    repaint();
}

} // namespace riseit::ui
