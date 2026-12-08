#include "ui/ExternalDragButton.h"
#include "ui/Theme.h"

#include <cmath>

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
    setMouseClickGrabsKeyboardFocus(false);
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
    const bool becameReady = (!ready_ && isReady);
    ready_ = isReady;
    title_ = titleText;
    subtitle_ = subtitleText;
    staleLocked_ = isStaleLocked && !isReady;
    if (becameReady)
        sheenCycle_ = 0.0f; // welcome glass sheen the instant render completes!
    if (!ready_)
    {
        dragging_ = false;
        pressed_ = false;
        dragDispatched_ = false;
    }
    setMouseCursor(ready_ ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

bool ExternalDragButton::tickAnimation(float dtSec)
{
    const float tgtHover = (ready_ && (hovered_ || dragging_)) ? 1.0f : 0.0f;
    const float tgtPress = (ready_ && (pressed_ || dragging_)) ? 1.0f : 0.0f;
    const float nh = dampTowards(hoverAnim_, tgtHover, 14.0f, dtSec);
    const float np = dampTowards(pressAnim_, tgtPress, 26.0f, dtSec);

    bool dirty = (nh != hoverAnim_) || (np != pressAnim_);
    hoverAnim_ = nh;
    pressAnim_ = np;

    // Tasteful diagonal glass light sheen once every 4.4 s on main Ready card
    if (ready_ && !dragging_ && !compact_)
    {
        const float prev = sheenCycle_;
        sheenCycle_ = std::fmod(sheenCycle_ + dtSec, 4.4f);
        if (prev < 0.78f || sheenCycle_ < 0.78f)
            dirty = true;
    }

    if (dirty)
        repaint();
    return dirty;
}

void ExternalDragButton::paint(juce::Graphics& g)
{
    if (getWidth() < 16 || getHeight() < 12)
        return;

    const float yPush = pressAnim_ * 1.1f;
    const auto bounds = getLocalBounds().toFloat().reduced(compact_ ? 1.5f : 2.0f).translated(0.0f, yPush);
    const float rad = compact_ ? 6.5f : std::min(10.0f, bounds.getHeight() * 0.44f);

    if (dragging_)
    {
        drawSoftGlowRect(g, bounds, rad, colours::ok, 1.15f, 7.5f);
        juce::ColourGradient grad(colours::ok.interpolatedWith(juce::Colours::white, 0.24f),
                                  bounds.getX(), bounds.getY(),
                                  colours::ok.darker(0.16f),
                                  bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, rad);
        drawSpecularTopEdge(g, bounds, 8.0f, 0.52f);
    }
    else if (ready_)
    {
        // Backlit frosted electric-cyan glowing card (AAA dark ink #05111d)
        drawSoftGlowRect(g, bounds, rad, colours::accent, 0.76f + 0.58f * hoverAnim_, compact_ ? 5.0f : 8.0f);
        const auto topCol = colours::accent.interpolatedWith(juce::Colours::white, 0.24f + 0.12f * hoverAnim_);
        const auto botCol = colours::accent.darker(0.15f - 0.08f * hoverAnim_);
        juce::ColourGradient grad(topCol, bounds.getX(), bounds.getY(),
                                  botCol, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, rad);

        drawSpecularTopEdge(g, bounds, 10.0f, 0.55f);
        if (!compact_ && sheenCycle_ < 0.75f)
            drawDiagonalSheen(g, bounds, rad, sheenCycle_ / 0.75f, 0.34f);

        g.setColour(colours::accentText.withAlpha(0.85f));
        g.drawRoundedRectangle(bounds, rad, 0.9f);
    }
    else if (staleLocked_)
    {
        g.setColour(colours::warn.withAlpha(0.08f));
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(colours::warn.withAlpha(0.42f));
        g.drawRoundedRectangle(bounds, rad, 0.95f);
    }
    else
    {
        g.setColour(colours::well.brighter(0.04f));
        g.fillRoundedRectangle(bounds, rad);
        g.setColour(colours::border.withAlpha(0.45f));
        g.drawRoundedRectangle(bounds, rad, 0.85f);
    }

    if (hasKeyboardFocus(true))
        drawSoftGlowRect(g, bounds, rad, colours::accent, 0.55f, 3.8f);

    auto content = bounds.reduced(compact_ ? 6.0f : 12.0f, compact_ ? 2.0f : 4.0f);
    const juce::Colour ink = (ready_ || dragging_)
                                 ? colours::textOnAccent
                                 : (staleLocked_ ? colours::warn : colours::textDim);

    if (ready_ || dragging_)
    {
        drawDragGripIcon(g, content.removeFromLeft(compact_ ? 12.0f : 16.0f), ink.withAlpha(0.82f));
        // Subtle 2 px forward arrow nudge on hover inviting the drag!
        auto arrowR = content.removeFromRight(compact_ ? 12.0f : 16.0f).translated(hoverAnim_ * 2.4f, 0.0f);
        drawArrowRightIcon(g, arrowR, ink.withAlpha(0.88f));
    }
    else if (staleLocked_)
    {
        drawLockIcon(g, content.removeFromLeft(compact_ ? 14.0f : 18.0f), colours::warn.withAlpha(0.88f));
    }

    if (compact_ || subtitle_.isEmpty())
    {
        g.setColour(ink);
        g.setFont(compact_ ? makeSemiBoldFont(10.8f, 0.01f) : makeDisplayFont(13.4f, 0.05f));
        g.drawFittedText(title_, content.toNearestInt(), juce::Justification::centred, 1);
    }
    else
    {
        auto topR = content.removeFromTop(content.getHeight() * 0.58f);
        g.setColour(ink);
        g.setFont(makeDisplayFont(13.4f, 0.045f));
        g.drawFittedText(title_, topR.toNearestInt(), juce::Justification::centred, 1);

        g.setColour((ready_ || dragging_) ? ink.withAlpha(0.78f) : colours::textDim);
        g.setFont(makeMonoFont(9.5f, 0.015f));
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
    pressed_ = false;
    repaint();
}

void ExternalDragButton::mouseDown(const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
    {
        showContextMenu(event.getScreenPosition());
        return;
    }
    if (ready_ && event.mods.isLeftButtonDown())
    {
        pressed_ = true;
        repaint();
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
    pressed_ = false;
    repaint();

    if (onDragFinished)
        onDragFinished(ok);
}

void ExternalDragButton::mouseUp(const juce::MouseEvent&)
{
    dragDispatched_ = false;
    pressed_ = false;
    if (dragging_)
        dragging_ = false;
    repaint();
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
