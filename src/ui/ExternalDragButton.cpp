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
                                       const juce::String& subtitleText,
                                       bool isStaleLocked)
{
    ready_ = isReady;
    staleLocked_ = (!isReady && isStaleLocked);
    title_ = titleText;
    subtitle_ = subtitleText;
    setMouseCursor(ready_ ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void ExternalDragButton::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced(0.75f);
    juce::Colour border = colours::border.withAlpha(0.60f);

    if (dragging_)
    {
        g.setColour(colours::ok.withAlpha(0.28f));
        g.fillRoundedRectangle(area, 6.5f);
        border = colours::ok;
    }
    else if (ready_)
    {
        juce::ColourGradient sheen(colours::accent.withAlpha(hovered_ ? 0.34f : 0.25f),
                                   area.getX(), area.getY(),
                                   colours::accent.withAlpha(hovered_ ? 0.18f : 0.13f),
                                   area.getX(), area.getBottom(),
                                   false);
        g.setGradientFill(sheen);
        g.fillRoundedRectangle(area, 6.5f);

        // Subtle specular top edge
        g.setColour(colours::accentText.withAlpha(hovered_ ? 0.45f : 0.28f));
        g.drawHorizontalLine(static_cast<int>(area.getY() + 1.0f),
                             area.getX() + 6.0f, area.getRight() - 6.0f);

        border = hovered_ ? colours::accentText : colours::accent;
    }
    else if (staleLocked_)
    {
        g.setColour(colours::warn.withAlpha(0.06f));
        g.fillRoundedRectangle(area, 6.5f);
        border = colours::warn.withAlpha(0.42f);
    }
    else
    {
        g.setColour(colours::surface.withAlpha(0.75f));
        g.fillRoundedRectangle(area, 6.5f);
    }

    g.setColour(border);
    g.drawRoundedRectangle(area, 6.5f, dragging_ ? 2.0f : (ready_ ? 1.5f : 1.0f));

    if (hasKeyboardFocus(true))
    {
        g.setColour(colours::accent.withAlpha(0.88f));
        g.drawRoundedRectangle(area.expanded(0.6f), 7.2f, 1.25f);
    }

    auto inner = getLocalBounds().reduced(compact_ ? 7 : 11, 4);
    if (!compact_)
    {
        auto leftIconRect = inner.removeFromLeft(18).toFloat();
        if (staleLocked_)
            drawLockIcon(g, leftIconRect, colours::warn.withAlpha(0.85f));
        else
            drawDragGripIcon(g, leftIconRect,
                             dragging_ ? colours::ok : (ready_ ? colours::accentText : colours::textDim));
        inner.removeFromLeft(4);

        auto rightIconRect = inner.removeFromRight(18).toFloat();
        if (ready_ || dragging_)
            drawArrowRightIcon(g, rightIconRect, dragging_ ? colours::ok : colours::accentText);
        inner.removeFromRight(2);
    }

    if (subtitle_.isEmpty() || compact_)
    {
        g.setColour(ready_ ? colours::textPrimary : colours::textDim);
        g.setFont(makeFont(compact_ ? 11.1f : 12.8f, true));
        g.drawText(dragging_ ? "Dragging..." : title_, inner, juce::Justification::centred, true);
        return;
    }

    auto top = inner;
    const auto bottom = top.removeFromBottom(inner.getHeight() / 2 - 1);
    g.setColour(ready_ ? colours::textPrimary : (staleLocked_ ? colours::textMuted : colours::textDim));
    g.setFont(makeFont(12.6f, true));
    g.drawText(dragging_ ? "Dragging to FL Studio..." : title_, top, juce::Justification::centredBottom, true);

    g.setColour(dragging_ ? colours::ok
                          : (ready_ ? colours::accentText
                                    : (staleLocked_ ? colours::warn : colours::textDim)));
    g.setFont(makeFont(10.3f, staleLocked_));
    g.drawText(dragging_ ? "Drop onto Playlist track" : subtitle_, bottom, juce::Justification::centredTop, true);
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

void ExternalDragButton::mouseDown(const juce::MouseEvent& event)
{
    dragDispatched_ = false;
    if (event.mods.isPopupMenu() && ready_ && !files_.isEmpty())
    {
        showContextMenu(event.getScreenPosition());
    }
}

void ExternalDragButton::mouseDrag(const juce::MouseEvent& event)
{
    if (!ready_ || dragDispatched_ || files_.isEmpty() || event.mods.isPopupMenu())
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

bool ExternalDragButton::keyPressed(const juce::KeyPress& key)
{
    if (ready_ && (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey))
    {
        if (onRevealRequested)
            onRevealRequested();
        return true;
    }
    return false;
}

void ExternalDragButton::showContextMenu(juce::Point<int> screenPos)
{
    juce::PopupMenu menu;
    menu.addSectionHeader(files_.size() > 1 ? "Exported Batch WAVs" : "Exported WAV");
    menu.addItem(1, "Reveal in Windows Explorer");
    menu.addItem(2, files_.size() > 1 ? "Copy All File Paths" : "Copy File Path");

    juce::Component::SafePointer<ExternalDragButton> safeThis(this);
    const juce::String joinedPaths = files_.joinIntoString("\n");
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(this)
            .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1)),
        [safeThis, joinedPaths](int choice)
        {
            if (safeThis == nullptr)
                return;
            if (choice == 1 && safeThis->onRevealRequested)
                safeThis->onRevealRequested();
            else if (choice == 2)
                juce::SystemClipboard::copyTextToClipboard(joinedPaths);
        });
}

} // namespace riseit::ui
