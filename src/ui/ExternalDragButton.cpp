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
    repaint();
}

void ExternalDragButton::setReadyState(bool isReady,
                                       const juce::String& titleText,
                                       const juce::String& subtitleText,
                                       bool isStaleLocked)
{
    ready_ = isReady;
    title_ = titleText;
    subtitle_ = subtitleText;
    staleLocked_ = isStaleLocked && !isReady;
    if (!ready_)
    {
        dragging_ = false;
        dragDispatched_ = false;
    }
    setMouseCursor(ready_ ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

bool ExternalDragButton::tickAnimation(float dtSec)
{
    const float target = (ready_ && (hovered_ || dragging_)) ? 1.0f : 0.0f;
    const float next = dampTowards(hoverAnim_, target, 14.0f, dtSec);
    if (next == hoverAnim_)
        return false;
    hoverAnim_ = next;
    repaint();
    return true;
}

void ExternalDragButton::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(compact_ ? 1.5f : 3.0f);
    const float rad = compact_ ? 5.5f : 7.5f;

    if (dragging_)
    {
        drawSoftGlowRect(g, bounds, rad, colours::ok, 1.15f, 7.0f);
        juce::ColourGradient grad(colours::ok.interpolatedWith(juce::Colours::white, 0.22f),
                                  bounds.getX(), bounds.getY(),
                                  colours::ok.darker(0.18f),
                                  bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(juce::Colours::white.withAlpha(0.45f));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
    }
    else if (ready_)
    {
        // Backlit frosted electric-cyan glowing card (AAA contrast dark ink #05111d!)
        drawSoftGlowRect(g, bounds, rad, colours::accent, 0.85f + 0.55f * hoverAnim_, compact_ ? 5.0f : 7.5f);
        const auto topCol = colours::accent.interpolatedWith(juce::Colours::white, 0.22f + 0.12f * hoverAnim_);
        const auto botCol = colours::accent.darker(0.16f - 0.08f * hoverAnim_);
        juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                                  botCol, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, rad);

        g.setColour(juce::Colours::white.withAlpha(0.48f));
        g.drawHorizontalLine(static_cast<int>(bounds.getY() + 1.0f), bounds.getX() + 6.0f, bounds.getRight() - 6.0f);
        g.setColour(colours::accentText);
        g.drawRoundedRectangle(bounds, rad, 1.0f);
    }
    else if (staleLocked_)
    {
        g.setColour(colours::warn.withAlpha(0.10f));
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(colours::warn.withAlpha(0.55f));
        g.drawRoundedRectangle(bounds, rad, 1.15f);
    }
    else
    {
        g.setColour(colours::well.brighter(0.05f));
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(colours::border.withAlpha(0.65f));
        g.drawRoundedRectangle(bounds, rad, 1.0f);
    }

    if (hasKeyboardFocus(true))
    {
        g.setColour(colours::accent.withAlpha(0.95f));
        g.drawRoundedRectangle(bounds.expanded(1.2f), rad + 1.2f, 1.35f);
    }

    auto content = bounds.reduced(compact_ ? 6.0f : 11.0f, compact_ ? 2.0f : 4.0f);
    const juce::Colour ink = (ready_ || dragging_)
                                 ? colours::textOnAccent
                                 : (staleLocked_ ? colours::warn : colours::textDim);

    if (ready_ || dragging_)
    {
        drawDragGripIcon(g, content.removeFromLeft(compact_ ? 12.0f : 16.0f), ink.withAlpha(0.85f));
        drawArrowRightIcon(g, content.removeFromRight(compact_ ? 12.0f : 16.0f), ink.withAlpha(0.85f));
    }
    else if (staleLocked_)
    {
        drawLockIcon(g, content.removeFromLeft(compact_ ? 14.0f : 18.0f), colours::warn);
    }

    if (compact_ || subtitle_.isEmpty())
    {
        g.setColour(ink);
        g.setFont(makeFont(compact_ ? 10.6f : 12.0f, true));
        g.drawFittedText(title_, content.toNearestInt(), juce::Justification::centred, 1);
    }
    else
    {
        auto topR = content.removeFromTop(content.getHeight() * 0.57f);
        g.setColour(ink);
        g.setFont(makeFont(12.2f, true));
        g.drawFittedText(title_, topR.toNearestInt(), juce::Justification::centred, 1);

        g.setColour((ready_ || dragging_) ? ink.withAlpha(0.80f) : colours::textLabel);
        g.setFont(makeFont(9.5f, false));
        g.drawFittedText(subtitle_, content.toNearestInt(), juce::Justification::centred, 1);
    }
}

void ExternalDragButton::showContextMenu(juce::Point<int> screenPos)
{
    const bool hasFile = (ready_ && !files_.isEmpty());
    juce::PopupMenu menu;
    menu.addSectionHeader("Exported WAV");
    menu.addItem(1, "Reveal in Explorer", hasFile && static_cast<bool>(onRevealRequested));
    menu.addItem(2, "Copy File Path", hasFile);
    if (!hasFile && staleLocked_)
        menu.addItem(99, "Locked: Re-render to update file", false);

    juce::Component::SafePointer<ExternalDragButton> safeThis(this);
    const juce::String firstPath = files_.isEmpty() ? juce::String() : files_[0];
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(this)
            .withTargetScreenArea(juce::Rectangle<int>(screenPos.x, screenPos.y, 1, 1)),
        [safeThis, firstPath](int choice)
        {
            if (safeThis == nullptr)
                return;
            if (choice == 1 && safeThis->onRevealRequested)
                safeThis->onRevealRequested();
            else if (choice == 2 && firstPath.isNotEmpty())
                juce::SystemClipboard::copyTextToClipboard(firstPath);
        });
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
    if (event.mods.isPopupMenu())
    {
        showContextMenu(event.getScreenPosition());
        return;
    }
    dragDispatched_ = false;
}

void ExternalDragButton::mouseDrag(const juce::MouseEvent& event)
{
    if (!ready_ || dragDispatched_ || files_.isEmpty() || !event.mods.isLeftButtonDown())
        return;
    if (event.getDistanceFromDragStart() < 4)
        return;

    for (const auto& p : files_)
    {
        if (!juce::File(p).existsAsFile())
            return;
    }

    dragDispatched_ = true;
    dragging_ = true;
    repaint();

    if (onDragStarted)
        onDragStarted();

    const bool ok = juce::DragAndDropContainer::performExternalDragDropOfFiles(
        files_, /*canMoveFiles=*/false, this);

    dragging_ = false;
    repaint();

    if (onDragFinished)
        onDragFinished(ok);
}

void ExternalDragButton::mouseUp(const juce::MouseEvent&)
{
    dragDispatched_ = false;
    if (dragging_)
    {
        dragging_ = false;
        repaint();
    }
}

bool ExternalDragButton::keyPressed(const juce::KeyPress& key)
{
    if ((key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
        && ready_ && onRevealRequested)
    {
        onRevealRequested();
        return true;
    }
    return false;
}

} // namespace riseit::ui
