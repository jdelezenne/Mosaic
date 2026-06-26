#include "Mosaic/UI/WindowService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/UI/Codicon/Codicon.hpp"

#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/NotificationPanel.hpp"

#include <algorithm>
#include <chrono>

namespace Mosaic::UI
{
#pragma region Message dialogs

    std::shared_ptr<Thenable<String>> WindowService::showInformationMessage(
        String const& message,
        Vector<String> const& items)
    {
        return createStringMessage(PendingMessage::Information, message, {}, items);
    }

    std::shared_ptr<Thenable<MessageItem const*>> WindowService::showInformationMessage(
        String const& message,
        MessageOptions const& options,
        Vector<MessageItem> const& items)
    {
        return createMessageItemMessage(PendingMessage::Information, message, options, items);
    }

    std::shared_ptr<Thenable<String>> WindowService::showWarningMessage(
        String const& message,
        Vector<String> const& items)
    {
        return createStringMessage(PendingMessage::Warning, message, {}, items);
    }

    std::shared_ptr<Thenable<MessageItem const*>> WindowService::showWarningMessage(
        String const& message,
        MessageOptions const& options,
        Vector<MessageItem> const& items)
    {
        return createMessageItemMessage(PendingMessage::Warning, message, options, items);
    }

    std::shared_ptr<Thenable<String>> WindowService::showErrorMessage(
        String const& message,
        Vector<String> const& items)
    {
        return createStringMessage(PendingMessage::Error, message, {}, items);
    }

    std::shared_ptr<Thenable<MessageItem const*>> WindowService::showErrorMessage(
        String const& message,
        MessageOptions const& options,
        Vector<MessageItem> const& items)
    {
        return createMessageItemMessage(PendingMessage::Error, message, options, items);
    }

    void WindowService::processPendingMessages()
    {
        std::lock_guard<std::mutex> lock(queueMutex);

        if (currentlyShowingMessage || messageQueue.isEmpty())
        {
            return;
        }

        currentMessage = messageQueue.front();
        messageQueue.pop();

        currentlyShowingMessage = true;
        shouldOpenPopup = true;
    }

    void WindowService::renderMessageDialogs()
    {
        if (!currentlyShowingMessage)
        {
            return;
        }

        showMessageDialog(currentMessage);
    }

    void WindowService::showMessageDialog(PendingMessage& pendingMsg)
    {
        String titleText;
        ImVec4 titleColor = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);

        switch (pendingMsg.type)
        {
            case PendingMessage::Error:
                titleText = "$(error) Error";
                titleColor = ImVec4(1.0f, 0.3f, 0.3f, 1.0f);
                break;
            case PendingMessage::Information:
                titleText = "$(info) Information";
                titleColor = ImVec4(0.3f, 0.7f, 1.0f, 1.0f);
                break;
            case PendingMessage::Warning:
                titleText = "$(warning) Warning";
                titleColor = ImVec4(1.0f, 0.8f, 0.3f, 1.0f);
                break;
        }

        // Only open popup once when shouldOpenPopup is true (for modal dialogs only)
        if (shouldOpenPopup && pendingMsg.options.modal)
        {
            ImGui::openPopup(titleText);
            shouldOpenPopup = false;
        }
        else if (shouldOpenPopup && !pendingMsg.options.modal)
        {
            // For modeless, just clear the flag - no popup needed
            shouldOpenPopup = false;
        }

        // Position the dialog properly
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        if (pendingMsg.options.modal)
        {
            // Modal dialogs: always center
            ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        }
        else
        {
            // Modeless dialogs: center only on first appearance, then let user move them
            ImGui::setNextWindowPos(center, ImGui::Cond::FirstUseEver, ImVec2(0.5f, 0.5f));
        }

        // Define consistent minimum dialog width
        static constexpr float DIALOG_MIN_WIDTH = 500.0f;
        float baseMinWidth = DIALOG_MIN_WIDTH;

        // Consider content length for better sizing
        String parsedMessage = UI::Codicon::toText(pendingMsg.message);
        if (!pendingMsg.options.detail.isEmpty())
        {
            String parsedDetail = UI::Codicon::toText(pendingMsg.options.detail);
            // For dialogs with detail text, ensure wider minimum
            if (parsedDetail.getCount() > 50)
            {
                baseMinWidth = std::max(baseMinWidth, 500.0f);
            }
        }

        // For longer main messages, increase base width
        if (parsedMessage.getCount() > 60)
        {
            baseMinWidth = std::max(baseMinWidth, 450.0f);
        }

        // Ensure width can accommodate buttons properly
        size_t buttonCount = 0;
        if (pendingMsg.useMessageItems && !pendingMsg.messageItems.isEmpty())
        {
            buttonCount = pendingMsg.messageItems.getCount();
        }
        else if (!pendingMsg.useMessageItems && !pendingMsg.stringItems.isEmpty())
        {
            buttonCount = pendingMsg.stringItems.getCount();
        }
        else
        {
            buttonCount = 1; // Default OK button
        }

        // Calculate minimum width needed for buttons
        float minButtonWidth = 80.0f;
        float buttonSpacing = 8.0f;
        float buttonsMinWidth = buttonCount * minButtonWidth + (buttonCount - 1) * buttonSpacing + 48.0f; // +48 for padding

        float minDialogWidth = std::max(baseMinWidth, buttonsMinWidth);

        // Set both initial size and constraints to ensure proper sizing
        ImVec2 viewport_size = ImGui::GetMainViewport()->Size;
        float maxWidth = viewport_size.x * 0.7f;  // Maximum 70% of screen width
        float maxHeight = viewport_size.y * 0.8f; // Maximum 80% of screen height
        float minHeight = 120.0f;                 // Minimum height for proper content display

        // Set initial size hint
        ImGui::setNextWindowSize(ImVec2(minDialogWidth, 0), ImGui::Cond::FirstUseEver);

        // Set constraints to prevent shrinking below minimum or growing too large
        ImGui::setNextWindowSizeConstraints(
            ImVec2(minDialogWidth, minHeight),
            ImVec2(maxWidth, maxHeight));

        bool open = true;
        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoSavedSettings;

        bool isModal = pendingMsg.options.modal;
        bool dialogOpened = false;

        if (isModal)
        {
            dialogOpened = ImGui::beginPopupModal(titleText, &open, windowFlags);
        }
        else
        {
            // Modeless dialogs use regular windows that don't block interaction but are visible
            windowFlags |= ImGui::WindowFlags::NoDocking;
            dialogOpened = ImGui::begin(titleText, &open, windowFlags);
        }

        if (dialogOpened)
        {
            // Title with color and codicon support
            ImGui::pushStyleColor(ImGui::Color::Text, titleColor);
            ImGui::text(titleText);
            ImGui::popStyleColor();
            ImGui::separator();
            ImGui::spacing();

            // Message text (with codicon support)
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::getContentSize().x);
            ImGui::text(pendingMsg.message);
            ImGui::PopTextWrapPos();

            // Detail text if provided (with codicon support)
            if (!pendingMsg.options.detail.isEmpty())
            {
                ImGui::spacing();
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.7f, 0.7f, 0.7f, 1.0f));
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::getContentSize().x);
                ImGui::text(pendingMsg.options.detail);
                ImGui::PopTextWrapPos();
                ImGui::popStyleColor();
            }

            ImGui::spacing();
            ImGui::separator();
            ImGui::spacing();

            // Handle keyboard shortcuts
            bool shouldClose = false;
            bool shouldActivatePrimary = false;

            // If any other modal dialog is open (message/input/custom), do not
            // allow global ESC/Enter handling here for this modeless dialog
            bool otherModalOpen =
                (currentlyShowingMessage && currentMessage.options.modal) ||
                (currentlyShowingInputBox && currentInputBox.options.modal) ||
                // If another custom dialog is modal and this one is modeless, suppress ESC here
                (currentlyShowingCustomDialog && currentCustomDialog.options.modal);

            if (!otherModalOpen)
            {
                if (ImGui::IsKeyPressed(ImGuiKey_Escape))
                {
                    shouldClose = true;
                }
                else if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
                {
                    shouldActivatePrimary = true;
                }
            }

            // Action buttons with proper styling and uniform stretching
            bool hasButtons = false;
            const float buttonSpacing = 8.0f;

            if (pendingMsg.useMessageItems && !pendingMsg.messageItems.isEmpty())
            {
                hasButtons = true;

                // Smart button width calculation
                float availableWidth = ImGui::getContentSize().x;
                float totalSpacing = (pendingMsg.messageItems.getCount() - 1) * buttonSpacing;
                float minButtonWidth = 80.0f;  // Minimum usable button width
                float maxButtonWidth = 130.0f; // Maximum reasonable button width

                // Calculate what the stretched width would be
                float stretchedButtonWidth = (availableWidth - totalSpacing) / pendingMsg.messageItems.getCount();

                float buttonWidth;
                bool centerButtons = false;

                if (stretchedButtonWidth <= maxButtonWidth && stretchedButtonWidth >= minButtonWidth)
                {
                    // Stretched width is reasonable, use it (fill the space)
                    buttonWidth = stretchedButtonWidth;
                }
                else if (stretchedButtonWidth > maxButtonWidth)
                {
                    // Dialog is too wide, use reasonable width and center buttons
                    buttonWidth = maxButtonWidth;
                    centerButtons = true;
                }
                else
                {
                    // Not enough space, use minimum width and center
                    buttonWidth = minButtonWidth;
                    centerButtons = true;
                }

                if (centerButtons)
                {
                    float totalButtonsWidth = buttonWidth * pendingMsg.messageItems.getCount() + totalSpacing;
                    float startX = (availableWidth - totalButtonsWidth) * 0.5f;

                    if (startX > 0)
                    {
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);
                    }
                }

                for (size_t i = 0; i < pendingMsg.messageItems.getCount(); ++i)
                {
                    MessageItem const& item = pendingMsg.messageItems[i];

                    if (i > 0)
                    {
                        ImGui::sameLine(0, buttonSpacing);
                    }

                    // Style primary/default button with accent color
                    bool isPrimary = (i == 0 && !item.isCloseAffordance) ||
                                     (pendingMsg.messageItems.getCount() == 1);

                    if (isPrimary)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));
                    }

                    bool clicked = ImGui::button(item.title, ImVec2(buttonWidth, 0));

                    // Handle keyboard shortcuts
                    if (!clicked)
                    {
                        if (shouldActivatePrimary && isPrimary)
                        {
                            clicked = true;
                        }
                        else if (shouldClose && item.isCloseAffordance)
                        {
                            clicked = true;
                        }
                        // If ESC pressed and no close affordance button, close with first button
                        else if (shouldClose && i == 0 && !std::any_of(pendingMsg.messageItems.begin(), pendingMsg.messageItems.end(), [](const MessageItem& mi)
                                                                       {
                                                                           return mi.isCloseAffordance;
                                                                       }))
                        {
                            clicked = true;
                        }
                    }

                    if (clicked)
                    {
                        if (pendingMsg.messageThenable)
                        {
                            pendingMsg.messageThenable->resolve(&item);
                        }
                        currentlyShowingMessage = false;
                        shouldOpenPopup = false;
                        if (pendingMsg.options.modal)
                        {
                            ImGui::CloseCurrentPopup();
                        }
                    }

                    if (isPrimary)
                    {
                        ImGui::popStyleColor(3);
                    }

                    // Handle close affordance (ESC key)
                    if (item.isCloseAffordance && ImGui::IsKeyPressed(ImGuiKey_Escape))
                    {
                        if (pendingMsg.messageThenable)
                        {
                            pendingMsg.messageThenable->resolve(&item);
                        }
                        currentlyShowingMessage = false;
                        shouldOpenPopup = false;
                        if (pendingMsg.options.modal)
                        {
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }
            }
            else if (!pendingMsg.useMessageItems && !pendingMsg.stringItems.isEmpty())
            {
                hasButtons = true;

                // Smart button width calculation
                float availableWidth = ImGui::getContentSize().x;
                float totalSpacing = (pendingMsg.stringItems.getCount() - 1) * buttonSpacing;
                float minButtonWidth = 80.0f;  // Minimum usable button width
                float maxButtonWidth = 130.0f; // Maximum reasonable button width

                // Calculate what the stretched width would be
                float stretchedButtonWidth = (availableWidth - totalSpacing) / pendingMsg.stringItems.getCount();

                float buttonWidth;
                bool centerButtons = false;

                if (stretchedButtonWidth <= maxButtonWidth && stretchedButtonWidth >= minButtonWidth)
                {
                    // Stretched width is reasonable, use it (fill the space)
                    buttonWidth = stretchedButtonWidth;
                }
                else if (stretchedButtonWidth > maxButtonWidth)
                {
                    // Dialog is too wide, use reasonable width and center buttons
                    buttonWidth = maxButtonWidth;
                    centerButtons = true;
                }
                else
                {
                    // Not enough space, use minimum width and center
                    buttonWidth = minButtonWidth;
                    centerButtons = true;
                }

                if (centerButtons)
                {
                    float totalButtonsWidth = buttonWidth * pendingMsg.stringItems.getCount() + totalSpacing;
                    float startX = (availableWidth - totalButtonsWidth) * 0.5f;

                    if (startX > 0)
                    {
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);
                    }
                }

                for (size_t i = 0; i < pendingMsg.stringItems.getCount(); ++i)
                {
                    String const& item = pendingMsg.stringItems[i];

                    if (i > 0)
                    {
                        ImGui::sameLine(0, buttonSpacing);
                    }

                    // Style primary/default button (first button) with accent color
                    bool isPrimary = (i == 0);

                    if (isPrimary)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));
                    }

                    bool clicked = ImGui::button(item, ImVec2(buttonWidth, 0));

                    // Handle keyboard shortcuts
                    if (!clicked)
                    {
                        if (shouldActivatePrimary && isPrimary)
                        {
                            clicked = true;
                        }
                        else if (shouldClose && i == (pendingMsg.stringItems.getCount() - 1))
                        {
                            // For string items, assume last button is cancel/close
                            clicked = true;
                        }
                        // If ESC pressed and only one button, close with it
                        else if (shouldClose && pendingMsg.stringItems.getCount() == 1)
                        {
                            clicked = true;
                        }
                    }

                    if (clicked)
                    {
                        if (pendingMsg.stringThenable)
                        {
                            pendingMsg.stringThenable->resolve(item);
                        }
                        currentlyShowingMessage = false;
                        shouldOpenPopup = false;
                        if (pendingMsg.options.modal)
                        {
                            ImGui::CloseCurrentPopup();
                        }
                    }

                    if (isPrimary)
                    {
                        ImGui::popStyleColor(3);
                    }
                }
            }

            // Default OK button if no actions provided (centered and styled)
            if (!hasButtons)
            {
                float availableWidth = ImGui::getContentSize().x;
                // Use reasonable width for single OK button (don't stretch unnecessarily)
                float reasonableWidth = 100.0f;
                float buttonWidth = std::min(reasonableWidth, availableWidth * 0.4f);
                float startX = (availableWidth - buttonWidth) * 0.5f;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);

                // Style OK button with accent color
                ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));

                bool clicked = ImGui::button("OK", ImVec2(buttonWidth, 0));

                // Handle keyboard shortcuts for default OK button
                if (!clicked && (shouldActivatePrimary || shouldClose))
                {
                    clicked = true;
                }

                if (clicked)
                {
                    if (pendingMsg.stringThenable)
                    {
                        pendingMsg.stringThenable->resolve("");
                    }
                    else if (pendingMsg.messageThenable)
                    {
                        pendingMsg.messageThenable->resolve(nullptr);
                    }
                    currentlyShowingMessage = false;
                    shouldOpenPopup = false;

                    if (pendingMsg.options.modal)
                    {
                        ImGui::CloseCurrentPopup();
                    }
                }

                ImGui::popStyleColor(3);
            }

            // Fallback: If ESC pressed but no button handled it, close the dialog
            if (shouldClose && hasButtons)
            {
                // ESC key closes dialog with empty/null result
                if (pendingMsg.stringThenable)
                {
                    pendingMsg.stringThenable->resolve("");
                }
                else if (pendingMsg.messageThenable)
                {
                    pendingMsg.messageThenable->resolve(nullptr);
                }
                currentlyShowingMessage = false;
                shouldOpenPopup = false;
                if (pendingMsg.options.modal)
                {
                    ImGui::CloseCurrentPopup();
                }
            }

            // End the dialog appropriately based on modal/modeless
            if (pendingMsg.options.modal)
            {
                ImGui::endPopup();
            }
            else
            {
                ImGui::end();
            }
        }
        else if (!open)
        {
            // Dialog was closed
            if (pendingMsg.stringThenable)
            {
                pendingMsg.stringThenable->resolve("");
            }
            else if (pendingMsg.messageThenable)
            {
                pendingMsg.messageThenable->resolve(nullptr);
            }
            currentlyShowingMessage = false;
            shouldOpenPopup = false;
        }

        if (!currentlyShowingMessage)
        {
            currentMessage = PendingMessage{};
        }
    }

    void WindowService::queueMessage(PendingMessage msg)
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        messageQueue.push(std::move(msg));
    }

#pragma endregion

    std::shared_ptr<Thenable<String>> WindowService::createStringMessage(
        PendingMessage::Type type,
        String const& message,
        MessageOptions const& options,
        Vector<String> const& items)
    {
        auto thenable = std::make_shared<Thenable<String>>();

        PendingMessage pendingMsg;
        pendingMsg.type = type;
        pendingMsg.message = message;
        pendingMsg.options = options;
        pendingMsg.stringItems = items;
        pendingMsg.useMessageItems = false;
        pendingMsg.stringThenable = thenable;

        queueMessage(std::move(pendingMsg));
        return thenable;
    }

    std::shared_ptr<Thenable<MessageItem const*>> WindowService::createMessageItemMessage(
        PendingMessage::Type type,
        String const& message,
        MessageOptions const& options,
        Vector<MessageItem> const& items)
    {
        auto thenable = std::make_shared<Thenable<MessageItem const*>>();

        PendingMessage pendingMsg;
        pendingMsg.type = type;
        pendingMsg.message = message;
        pendingMsg.options = options;
        pendingMsg.messageItems = items;
        pendingMsg.useMessageItems = true;
        pendingMsg.messageThenable = thenable;

        queueMessage(std::move(pendingMsg));
        return thenable;
    }

    std::shared_ptr<Thenable<String>> WindowService::showInputBox(
        InputBoxOptions const& options,
        std::shared_ptr<CancellationToken> token)
    {
        auto thenable = std::make_shared<Thenable<String>>();

        PendingInputBox pendingInput;
        pendingInput.options = options;
        pendingInput.cancellationToken = token;
        pendingInput.thenable = thenable;
        pendingInput.currentText = options.value;
        pendingInput.shouldOpenPopup = true;

        queueInputBox(std::move(pendingInput));
        return thenable;
    }

    std::shared_ptr<Thenable<String>> WindowService::showCustomDialog(
        CustomDialogOptions const& options,
        CustomDialogContentRenderer contentRenderer,
        Vector<CustomDialogButton> const& buttons)
    {
        auto thenable = std::make_shared<Thenable<String>>();

        PendingCustomDialog pendingCustom;
        pendingCustom.options = options;
        pendingCustom.contentRenderer = contentRenderer;
        pendingCustom.buttons = buttons;
        pendingCustom.thenable = thenable;
        pendingCustom.shouldOpenPopup = true;

        queueCustomDialog(std::move(pendingCustom));
        return thenable;
    }

#pragma region StatusBar

    std::shared_ptr<StatusBarItem> WindowService::createStatusBarItem(
        String const& id,
        StatusBarAlignment alignment,
        int priority)
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        auto item = std::make_shared<StatusBarItem>(id, alignment, priority);
        statusBarItems.append(item);

        // Sort by priority (higher priority comes first)
        std::sort(statusBarItems.begin(), statusBarItems.end(), [](std::shared_ptr<StatusBarItem> const& a, std::shared_ptr<StatusBarItem> const& b)
                  {
                      if (a->getAlignment() != b->getAlignment())
                      {
                          return a->getAlignment() < b->getAlignment();
                      }
                      return a->getPriority() > b->getPriority();
                  });

        return item;
    }

    std::shared_ptr<StatusBarItem> WindowService::createStatusBarItem(
        StatusBarAlignment alignment,
        int priority)
    {
        String autoId = "statusbar_item_" + StringUtilities::toString(nextStatusBarItemId++);
        return createStatusBarItem(autoId, alignment, priority);
    }

    std::shared_ptr<Disposable> WindowService::setStatusBarMessage(
        String const& text,
        int hideAfterTimeout)
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        StatusBarMessage message;
        message.text = text;
        message.hasTimeout = true;
        message.expiryTime = std::chrono::steady_clock::now() + std::chrono::milliseconds(hideAfterTimeout);

        statusBarMessages.append(message);

        return std::make_shared<Disposable>([this, text]()
                                            {
                                                removeStatusBarMessage(text);
                                            });
    }

    std::shared_ptr<Disposable> WindowService::setStatusBarMessage(
        String const& text)
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        StatusBarMessage message;
        message.text = text;
        message.hasTimeout = false;

        statusBarMessages.append(message);

        return std::make_shared<Disposable>([this, text]()
                                            {
                                                removeStatusBarMessage(text);
                                            });
    }

    void WindowService::removeStatusBarMessage(String const& text)
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        statusBarMessages.removeRange(
            std::remove_if(statusBarMessages.begin(), statusBarMessages.end(), [&text](StatusBarMessage const& msg)
                           {
                               return msg.text == text;
                           }),
            statusBarMessages.end());
    }

    void WindowService::renderStatusBarItems()
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        // Clean up expired messages
        cleanupExpiredStatusBarMessages();

        // Debug logging (only log when we have items to avoid spam)
        static bool hasLoggedBefore = false;
        if (!hasLoggedBefore && (!statusBarMessages.isEmpty() || !statusBarItems.isEmpty()))
        {
            MOSAIC_LOG_DEBUG("WindowService", "Rendering status bar: {} messages, {} items", statusBarMessages.getCount(), statusBarItems.getCount());
            hasLoggedBefore = true;
        }

        // Early return if nothing to render
        if (statusBarMessages.isEmpty() && statusBarItems.isEmpty())
        {
            return;
        }

        // Apply vertical offset to center content in status bar
        float verticalOffset = -3.0f; // Move content up slightly to center it better
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + verticalOffset);

        // Render left-aligned items first
        bool hasLeftItems = false;
        for (auto const& item : statusBarItems)
        {
            if (!item->isVisible() || item->getAlignment() != StatusBarAlignment::Left)
            {
                continue;
            }

            if (hasLeftItems)
            {
                ImGui::sameLine(0.0f, ImGui::getStyle().ItemSpacing.x);
            }

            // Support codicons in button text - use CodiconText to render properly
            String buttonText = item->getText();
            if (buttonText.isEmpty())
            {
                continue; // Skip empty items
            }

            // Use system style colors with transparent default background
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(2.0f, 2.0f)); // Minimal padding

            ImGui::pushID(item->getId());
            bool clicked = ImGui::button(buttonText);
            ImGui::popID();

            ImGui::popStyleVar(1); // Pop FramePadding
            ImGui::popStyleColor(3);

            if (ImGui::isItemHovered() && !item->getTooltip().isEmpty())
            {
                ImGui::setTooltip(item->getTooltip());
            }

            if (clicked)
            {
                item->executeCommand();
            }

            hasLeftItems = true;
        }

        // Render status bar messages after left-aligned items (with codicon support)
        bool hasMessages = false;
        for (StatusBarMessage const& message : statusBarMessages)
        {
            if (hasLeftItems || hasMessages)
            {
                ImGui::sameLine(0.0f, ImGui::getStyle().ItemSpacing.x);
            }
            ImGui::text(message.text);
            hasMessages = true;
        }

        // Render right-aligned items
        Vector<std::shared_ptr<StatusBarItem>> rightItems;
        for (auto const& item : statusBarItems)
        {
            if (item->isVisible() && item->getAlignment() == StatusBarAlignment::Right)
            {
                if (!item->getText().isEmpty())
                {
                    rightItems.append(item);
                }
            }
        }

        // Calculate and render all right-aligned items (including notification indicator)
        Vector<std::function<void()>> rightRenderFunctions;
        float totalRightWidth = 0.0f;

        // Add regular right-aligned status bar items
        for (auto const& item : rightItems)
        {
            // Support codicons - use original text for width calculation
            String buttonText = item->getText();
            float itemWidth;
            if (item->getId() == "account_status")
            {
                itemWidth = ImGui::measureText(buttonText).x;
            }
            else
            {
                itemWidth = ImGui::measureText(buttonText).x + ImGui::getStyle().FramePadding.x * 2;
            }

            totalRightWidth += itemWidth + ImGui::getStyle().ItemSpacing.x;

            String const itemId = item->getId();
            rightRenderFunctions.append(
                [item, buttonText, itemId]()
                {
                    if (itemId == "account_status")
                    {
                        ImGui::text(buttonText);
                        if (ImGui::isItemHovered() && !item->getTooltip().isEmpty())
                        {
                            ImGui::setTooltip(item->getTooltip());
                        }
                    }
                    else
                    {
                        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));
                        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered));
                        ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
                        ImGui::pushID(itemId);
                        bool clicked = ImGui::button(buttonText);
                        ImGui::popID();
                        ImGui::popStyleColor(3);

                        if (ImGui::isItemHovered() && !item->getTooltip().isEmpty())
                        {
                            ImGui::setTooltip(item->getTooltip());
                        }

                        if (clicked)
                        {
                            item->executeCommand();
                        }
                    }
                });
        }
        // Reserve space for notification indicator (rendered by MainWindow)
        if (notificationIndicator)
        {
            constexpr float INDICATOR_WIDTH = 24.0f; // matches MainWindow bell width
            totalRightWidth += INDICATOR_WIDTH + ImGui::getStyle().ItemSpacing.x;
        }

        // Render all right-aligned items
        if (!rightRenderFunctions.isEmpty())
        {
            float availableWidth = ImGui::getContentSize().x;
            if (totalRightWidth < availableWidth)
            {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availableWidth - totalRightWidth);
            }

            for (size_t i = 0; i < rightRenderFunctions.getCount(); ++i)
            {
                if (i > 0)
                {
                    ImGui::sameLine(0.0f, ImGui::getStyle().ItemSpacing.x);
                }
                rightRenderFunctions[i]();
            }
        }
    }

    void WindowService::cleanupExpiredStatusBarMessages()
    {
        auto now = std::chrono::steady_clock::now();

        statusBarMessages.removeRange(
            std::remove_if(statusBarMessages.begin(), statusBarMessages.end(), [&now](StatusBarMessage const& msg)
                           {
                               return msg.hasTimeout && now >= msg.expiryTime;
                           }),
            statusBarMessages.end());
    }

    void WindowService::setNotificationIndicator(UI::NotificationStatusIndicator* indicator, UI::NotificationPanel* panel)
    {
        std::lock_guard<std::mutex> lock(statusBarMutex);

        notificationIndicator = indicator;
        notificationPanel = panel;
    }

#pragma endregion

#pragma region InputBox

    void WindowService::renderInputBoxDialogs()
    {
        if (!currentlyShowingInputBox)
        {
            return;
        }

        showInputBoxDialog(currentInputBox);
    }

    void WindowService::showInputBoxDialog(PendingInputBox& pendingInput)
    {
        String title = pendingInput.options.title.isEmpty() ? "Input" : pendingInput.options.title;
        // Using modern ImGui wrapper with automatic codicon support

        // Check for cancellation
        if (pendingInput.cancellationToken && pendingInput.cancellationToken->isCancelled())
        {
            if (pendingInput.thenable)
            {
                pendingInput.thenable->resolve("");
            }

            currentlyShowingInputBox = false;
            shouldOpenInputBoxPopup = false;
            currentInputBox = PendingInputBox{};
            return;
        }

        // Only open popup once when shouldOpenInputBoxPopup is true (for modal dialogs only)
        if (shouldOpenInputBoxPopup && pendingInput.options.modal)
        {
            ImGui::openPopup(title);
            shouldOpenInputBoxPopup = false;
        }
        else if (shouldOpenInputBoxPopup && !pendingInput.options.modal)
        {
            // For modeless, just clear the flag - no popup needed
            shouldOpenInputBoxPopup = false;
        }

        // Position the dialog properly
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        if (pendingInput.options.modal)
        {
            // Modal dialogs: always center
            ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        }
        else
        {
            // Modeless dialogs: center only on first appearance, then let user move them
            ImGui::setNextWindowPos(center, ImGui::Cond::FirstUseEver, ImVec2(0.5f, 0.5f));
        }

        static constexpr float DIALOG_MIN_WIDTH = 500.0f;
        static constexpr float DIALOG_BASE_HEIGHT = 170.0f;      // Base height without validation message
        static constexpr float DIALOG_VALIDATION_HEIGHT = 60.0f; // Extra height for validation message
        float minWidth = DIALOG_MIN_WIDTH;

        // Calculate dynamic height based on prompt text and validation
        float dialogHeight = DIALOG_BASE_HEIGHT;
        if (!pendingInput.options.prompt.isEmpty())
        {
            // Estimate wrapped prompt height using minimum width minus padding
            float wrapWidth = minWidth - 60.0f;
            if (wrapWidth < 100.0f)
            {
                wrapWidth = minWidth; // Fallback
            }
            ImVec2 promptSize = ImGui::measureText(pendingInput.options.prompt, false, wrapWidth);
            dialogHeight += promptSize.y;
        }

        if (pendingInput.options.validation)
        {
            dialogHeight += DIALOG_VALIDATION_HEIGHT; // Add space for potential validation message
        }

        ImGui::setNextWindowSize(ImVec2(minWidth, dialogHeight), ImGui::Cond::Always);

        ImGui::setNextWindowSizeConstraints(
            ImVec2(minWidth, dialogHeight),
            ImVec2(minWidth, dialogHeight));

        bool open = true;
        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoSavedSettings | ImGui::WindowFlags::NoResize;

        bool isModal = pendingInput.options.modal;
        bool dialogOpened = false;

        if (isModal)
        {
            dialogOpened = ImGui::beginPopupModal(title, &open, windowFlags);
        }
        else
        {
            // Modeless dialogs use regular windows that don't block interaction but are visible
            windowFlags |= ImGui::WindowFlags::NoDocking;
            dialogOpened = ImGui::begin(title, &open, windowFlags);
        }

        if (dialogOpened)
        {
            // Title
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.3f, 0.7f, 1.0f, 1.0f));
            ImGui::text(title);
            ImGui::popStyleColor();
            ImGui::separator();
            ImGui::spacing();

            // Prompt text if provided (with automatic codicon support)
            if (!pendingInput.options.prompt.isEmpty())
            {
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::getContentSize().x);
                ImGui::text(pendingInput.options.prompt);
                ImGui::PopTextWrapPos();
                ImGui::spacing();
            }

            // Input field
            ImGui::InputTextFlags inputFlags = ImGui::InputTextFlags::None;
            if (pendingInput.options.password)
            {
                inputFlags |= ImGui::InputTextFlags::Password;
            }

            ImGui::setNextItemWidth(-1.0f);
            if (ImGui::IsWindowAppearing())
            {
                ImGui::SetKeyboardFocusHere();
            }

            StringView const hint = pendingInput.options.placeHolder;
            bool enterPressed = false;
            if (hint.isEmpty())
            {
                ImGui::inputText("##InputBox", pendingInput.currentText, inputFlags);
            }
            else
            {
                ImGui::inputTextWithHint("##InputBox", hint, pendingInput.currentText, inputFlags);
            }

            // Check for Enter key press separately
            enterPressed = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);

            // Validate input if validation callback is provided
            bool isInputValid = true;
            String validationError;
            if (pendingInput.options.validation)
            {
                auto validationResult = pendingInput.options.validation(pendingInput.currentText);
                isInputValid = validationResult.isValid;
                validationError = validationResult.errorMessage;
            }

            // Show validation error if present
            if (!isInputValid && !validationError.isEmpty())
            {
                ImGui::spacing();
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.9f, 0.3f, 0.3f, 1.0f)); // Red error text
                ImGui::textWrapped(validationError);
                ImGui::popStyleColor();
            }

            ImGui::spacing();
            ImGui::separator();
            ImGui::spacing();

            // Handle keyboard shortcuts
            bool shouldClose = false;
            bool shouldAccept = false;

            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                shouldClose = true;
            }
            else if ((enterPressed || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) && isInputValid)
            {
                shouldAccept = true;
            }

            // Buttons
            float availableWidth = ImGui::getContentSize().x;
            float buttonWidth = 80.0f;
            float spacing = 8.0f;
            float totalButtonWidth = buttonWidth * 2 + spacing;
            float startX = (availableWidth - totalButtonWidth) * 0.5f;
            if (startX > 0)
            {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);
            }

            // OK button (primary) - disable if validation fails
            if (!isInputValid)
            {
                // Disabled button style - darker/grayed out
                ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.3f, 0.3f, 0.3f, 1.0f));
            }
            else
            {
                // Normal enabled button style
                ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));
            }

            bool okClicked = false;
            if (isInputValid)
            {
                okClicked = ImGui::button("OK", ImVec2(buttonWidth, 0));
                if (!okClicked && shouldAccept)
                {
                    okClicked = true;
                }
            }
            else
            {
                // Disabled button - no click interaction
                ImGui::button("OK", ImVec2(buttonWidth, 0));
            }

            ImGui::popStyleColor(3);

            ImGui::sameLine(0, spacing);

            // Cancel button
            bool cancelClicked = ImGui::button("Cancel", ImVec2(buttonWidth, 0));
            if (!cancelClicked && shouldClose)
            {
                cancelClicked = true;
            }

            if (okClicked)
            {
                if (pendingInput.thenable)
                {
                    pendingInput.thenable->resolve(pendingInput.currentText);
                }
                currentlyShowingInputBox = false;
                shouldOpenInputBoxPopup = false;
                if (pendingInput.options.modal)
                {
                    ImGui::CloseCurrentPopup();
                }
            }
            else if (cancelClicked)
            {
                if (pendingInput.thenable)
                {
                    pendingInput.thenable->resolve("");
                }
                currentlyShowingInputBox = false;
                shouldOpenInputBoxPopup = false;
                if (pendingInput.options.modal)
                {
                    ImGui::CloseCurrentPopup();
                }
            }

            // End the dialog appropriately based on modal/modeless
            if (pendingInput.options.modal)
            {
                ImGui::endPopup();
            }
            else
            {
                ImGui::end();
            }
        }
        else if (!open)
        {
            // Dialog was closed
            if (pendingInput.thenable)
            {
                pendingInput.thenable->resolve("");
            }
            currentlyShowingInputBox = false;
            shouldOpenInputBoxPopup = false;
        }

        if (!currentlyShowingInputBox)
        {
            currentInputBox = PendingInputBox{};
        }
    }

    void WindowService::processPendingInputBoxes()
    {
        std::lock_guard<std::mutex> lock(inputBoxQueueMutex);

        if (currentlyShowingInputBox || inputBoxQueue.isEmpty())
        {
            return;
        }

        currentInputBox = inputBoxQueue.front();
        inputBoxQueue.pop();

        currentlyShowingInputBox = true;
        shouldOpenInputBoxPopup = true;
    }

    void WindowService::queueInputBox(PendingInputBox inputBox)
    {
        std::lock_guard<std::mutex> lock(inputBoxQueueMutex);
        inputBoxQueue.push(std::move(inputBox));
    }

#pragma endregion

#pragma region Custom Dialogs

    void WindowService::processPendingCustomDialogs()
    {
        std::lock_guard<std::mutex> lock(customDialogQueueMutex);

        if (currentlyShowingCustomDialog || customDialogQueue.isEmpty())
        {
            return;
        }

        currentCustomDialog = customDialogQueue.front();
        customDialogQueue.pop();

        currentlyShowingCustomDialog = true;
        shouldOpenCustomDialogPopup = true;
    }

    void WindowService::renderCustomDialogs()
    {
        if (!currentlyShowingCustomDialog)
        {
            return;
        }

        showCustomDialog(currentCustomDialog);
    }

    void WindowService::showCustomDialog(PendingCustomDialog& pendingCustom)
    {
        String title = pendingCustom.options.title.isEmpty() ? "Custom Dialog" : pendingCustom.options.title;
        // Using modern ImGui wrapper with automatic codicon support

        // Only open popup once when shouldOpenCustomDialogPopup is true (for modal dialogs only)
        if (shouldOpenCustomDialogPopup && pendingCustom.options.modal)
        {
            ImGui::openPopup(title);
            shouldOpenCustomDialogPopup = false;
        }
        else if (shouldOpenCustomDialogPopup && !pendingCustom.options.modal)
        {
            // For modeless, just clear the flag - no popup needed
            shouldOpenCustomDialogPopup = false;
        }

        // Position the dialog properly
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        if (pendingCustom.options.modal)
        {
            // Modal dialogs: always center
            ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        }
        else
        {
            // Modeless dialogs: center only on first appearance, then let user move them
            ImGui::setNextWindowPos(center, ImGui::Cond::FirstUseEver, ImVec2(0.5f, 0.5f));
        }

        // Set size constraints
        ImVec2 viewport_size = ImGui::GetMainViewport()->Size;
        float maxWidth = viewport_size.x * pendingCustom.options.maxWidthFraction;
        float maxHeight = viewport_size.y * pendingCustom.options.maxHeightFraction;

        // Set initial size hint each time the window appears
        ImGui::setNextWindowSize(ImVec2(pendingCustom.options.minWidth, pendingCustom.options.minHeight), ImGui::Cond::Appearing);

        // Set constraints
        ImGui::setNextWindowSizeConstraints(
            ImVec2(pendingCustom.options.minWidth, pendingCustom.options.minHeight),
            ImVec2(maxWidth, maxHeight));

        bool open = true;
        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoSavedSettings;
        if (pendingCustom.options.autoResize)
        {
            windowFlags |= ImGui::WindowFlags::AlwaysAutoResize;
        }

        bool isModal = pendingCustom.options.modal;
        bool dialogOpened = false;

        if (isModal)
        {
            dialogOpened = ImGui::beginPopupModal(title, &open, windowFlags);
        }
        else
        {
            // Modeless dialogs use regular windows that don't block interaction but are visible
            windowFlags |= ImGui::WindowFlags::NoDocking;
            dialogOpened = ImGui::begin(title, &open, windowFlags);
        }

        if (dialogOpened)
        {
            // Get available content area size
            ImVec2 contentSize = ImGui::getContentSize();

            // Reserve space for buttons if we have any
            bool hasButtons = !pendingCustom.buttons.isEmpty();
            if (hasButtons)
            {
                // Reserve space for separator, spacing, and button area
                float buttonAreaHeight = ImGui::GetFrameHeight() + ImGui::getStyle().ItemSpacing.y * 3;
                contentSize.y -= buttonAreaHeight;
            }

            // Render custom content via lambda
            bool shouldClose = false;
            if (pendingCustom.contentRenderer)
            {
                shouldClose = pendingCustom.contentRenderer(contentSize);
            }

            // Handle keyboard shortcuts
            bool shouldActivatePrimary = false;
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                shouldClose = true;
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
            {
                shouldActivatePrimary = true;
            }

            // Button area
            if (hasButtons)
            {
                ImGui::spacing();
                ImGui::separator();
                ImGui::spacing();

                // Button layout logic (similar to existing dialog buttons)
                const float buttonSpacing = 8.0f;
                float availableWidth = ImGui::getContentSize().x;
                float totalSpacing = (pendingCustom.buttons.getCount() - 1) * buttonSpacing;
                float minButtonWidth = 80.0f;
                float maxButtonWidth = 130.0f;

                float stretchedButtonWidth = (availableWidth - totalSpacing) / pendingCustom.buttons.getCount();
                float buttonWidth;
                bool centerButtons = false;

                if (stretchedButtonWidth <= maxButtonWidth && stretchedButtonWidth >= minButtonWidth)
                {
                    buttonWidth = stretchedButtonWidth;
                }
                else if (stretchedButtonWidth > maxButtonWidth)
                {
                    buttonWidth = maxButtonWidth;
                    centerButtons = true;
                }
                else
                {
                    buttonWidth = minButtonWidth;
                    centerButtons = true;
                }

                if (centerButtons)
                {
                    float totalButtonsWidth = buttonWidth * pendingCustom.buttons.getCount() + totalSpacing;
                    float startX = (availableWidth - totalButtonsWidth) * 0.5f;

                    if (startX > 0)
                    {
                        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);
                    }
                }

                for (size_t i = 0; i < pendingCustom.buttons.getCount(); ++i)
                {
                    CustomDialogButton const& button = pendingCustom.buttons[i];

                    if (i > 0)
                    {
                        ImGui::sameLine(0, buttonSpacing);
                    }

                    // Style primary button
                    if (button.isPrimary)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                        ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));
                    }

                    bool clicked = ImGui::button(button.text, ImVec2(buttonWidth, 0));

                    // Handle keyboard shortcuts
                    if (!clicked)
                    {
                        if (shouldActivatePrimary && button.isPrimary)
                        {
                            clicked = true;
                        }
                        else if (shouldClose && button.isCloseAffordance)
                        {
                            clicked = true;
                        }
                    }

                    if (clicked)
                    {
                        String result = "";
                        if (button.action)
                        {
                            auto actionResult = button.action();

                            if (actionResult.hasValue())
                            {
                                result = actionResult.getValue();
                                if (pendingCustom.thenable)
                                {
                                    pendingCustom.thenable->resolve(result);
                                }
                                currentlyShowingCustomDialog = false;
                                shouldOpenCustomDialogPopup = false;
                                if (pendingCustom.options.modal)
                                {
                                    ImGui::CloseCurrentPopup();
                                }
                            }
                        }
                        else
                        {
                            // Default behavior: close dialog with button text as result
                            result = button.text;

                            if (pendingCustom.thenable)
                            {
                                pendingCustom.thenable->resolve(result);
                            }
                            currentlyShowingCustomDialog = false;
                            shouldOpenCustomDialogPopup = false;

                            if (pendingCustom.options.modal)
                            {
                                ImGui::CloseCurrentPopup();
                            }
                        }
                    }

                    if (button.isPrimary)
                    {
                        ImGui::popStyleColor(3);
                    }
                }
            }
            else
            {
                // Default OK button if no custom buttons provided
                ImGui::spacing();
                ImGui::separator();
                ImGui::spacing();

                float availableWidth = ImGui::getContentSize().x;
                float buttonWidth = std::min(100.0f, availableWidth * 0.4f);
                float startX = (availableWidth - buttonWidth) * 0.5f;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + startX);

                ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.26f, 0.59f, 0.98f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.36f, 0.69f, 1.0f, 1.0f));
                ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.16f, 0.49f, 0.88f, 1.0f));

                bool clicked = ImGui::button("OK", ImVec2(buttonWidth, 0));

                if (!clicked && (shouldActivatePrimary || shouldClose))
                {
                    clicked = true;
                }

                if (clicked)
                {
                    if (pendingCustom.thenable)
                    {
                        pendingCustom.thenable->resolve("OK");
                    }
                    currentlyShowingCustomDialog = false;
                    shouldOpenCustomDialogPopup = false;

                    if (pendingCustom.options.modal)
                    {
                        ImGui::CloseCurrentPopup();
                    }
                }

                ImGui::popStyleColor(3);
            }

            // Handle direct close request from content renderer
            if (shouldClose)
            {
                if (pendingCustom.thenable)
                {
                    pendingCustom.thenable->resolve("");
                }
                currentlyShowingCustomDialog = false;
                shouldOpenCustomDialogPopup = false;
                if (pendingCustom.options.modal)
                {
                    ImGui::CloseCurrentPopup();
                }
            }

            // Handle close via window titlebar X (open flag toggled to false by ImGui)
            if (!open)
            {
                if (pendingCustom.thenable)
                {
                    pendingCustom.thenable->resolve("");
                }
                currentlyShowingCustomDialog = false;
                shouldOpenCustomDialogPopup = false;
            }

            // End the dialog appropriately based on modal/modeless
            if (pendingCustom.options.modal)
            {
                ImGui::endPopup();
            }
            else
            {
                ImGui::end();
            }
        }
        else
        {
            if (!open)
            {
                if (pendingCustom.thenable)
                {
                    pendingCustom.thenable->resolve("");
                }
                currentlyShowingCustomDialog = false;
                shouldOpenCustomDialogPopup = false;
            }
        }

        if (!currentlyShowingCustomDialog)
        {
            currentCustomDialog = PendingCustomDialog{};
        }
    }

    void WindowService::queueCustomDialog(PendingCustomDialog customDialog)
    {
        std::lock_guard<std::mutex> lock(customDialogQueueMutex);
        customDialogQueue.push(std::move(customDialog));
    }

#pragma endregion

}
