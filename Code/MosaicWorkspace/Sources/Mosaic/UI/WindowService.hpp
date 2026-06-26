#pragma once

#include "Mosaic/UI/IWindowService.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Queue.hpp"

#include <chrono>
#include <mutex>

// Forward declarations
namespace Mosaic::UI
{
    class NotificationStatusIndicator;
    class NotificationPanel;
}

namespace Mosaic::UI
{
    /// @brief Window service that handles message dialogs and window operations
    class WindowService final : public IWindowService
    {
    protected:
        /// @brief Remove a status bar message (used internally by disposables)
        void removeStatusBarMessage(String const& text) override;

    private:
        // Callback aliases
        using StringResolveCallback = std::function<void(String const&)>;           // Resolve callback for string results
        using MessageItemResolveCallback = std::function<void(MessageItem const*)>; // Resolve callback for message item results
        using RejectCallback = std::function<void()>;                               // Rejection callback

        struct PendingMessage
        {
            enum Type
            {
                Error,
                Information,
                Warning
            };

            Type type;
            String message;
            MessageOptions options;
            Vector<String> stringItems;
            Vector<MessageItem> messageItems;
            bool useMessageItems;
            std::shared_ptr<Thenable<String>> stringThenable;
            std::shared_ptr<Thenable<MessageItem const*>> messageThenable;
        };

        struct PendingInputBox
        {
            InputBoxOptions options;
            std::shared_ptr<CancellationToken> cancellationToken;
            std::shared_ptr<Thenable<String>> thenable;
            String currentText;
            bool shouldOpenPopup = false;
        };

        struct PendingCustomDialog
        {
            CustomDialogOptions options;
            CustomDialogContentRenderer contentRenderer;
            Vector<CustomDialogButton> buttons;
            std::shared_ptr<Thenable<String>> thenable;
            bool shouldOpenPopup = false;
        };

        struct StatusBarMessage
        {
            String text;
            std::chrono::steady_clock::time_point expiryTime;
            bool hasTimeout;
        };

        bool initialized = false;

        // Message dialog state
        Queue<PendingMessage> messageQueue;
        std::mutex queueMutex;
        bool currentlyShowingMessage = false;
        bool shouldOpenPopup = false;
        PendingMessage currentMessage;

        // Input box state
        Queue<PendingInputBox> inputBoxQueue;
        std::mutex inputBoxQueueMutex;
        bool currentlyShowingInputBox = false;
        bool shouldOpenInputBoxPopup = false;
        PendingInputBox currentInputBox;

        // Custom dialog state
        Queue<PendingCustomDialog> customDialogQueue;
        std::mutex customDialogQueueMutex;
        bool currentlyShowingCustomDialog = false;
        bool shouldOpenCustomDialogPopup = false;
        PendingCustomDialog currentCustomDialog;

        // Status bar state
        Vector<std::shared_ptr<StatusBarItem>> statusBarItems;
        Vector<StatusBarMessage> statusBarMessages;
        std::mutex statusBarMutex;
        int nextStatusBarItemId = 0;
        UI::NotificationStatusIndicator* notificationIndicator = nullptr;
        UI::NotificationPanel* notificationPanel = nullptr;

    public:
        WindowService() = default;

        ~WindowService() override
        {
            finalize();
        }

        // IService implementation
        bool initialize() override
        {
            initialized = true;
            return true;
        }

        void finalize() override
        {
            // Clear all pending dialogs and detach callbacks without invoking them
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                // Current message
                if (currentMessage.useMessageItems)
                {
                    if (currentMessage.messageThenable)
                    {
                        currentMessage.messageThenable.reset();
                    }
                }
                else
                {
                    if (currentMessage.stringThenable)
                    {
                        currentMessage.stringThenable.reset();
                    }
                }
                currentlyShowingMessage = false;
                shouldOpenPopup = false;

                // Queued messages
                while (!messageQueue.isEmpty())
                {
                    PendingMessage msg = std::move(messageQueue.front());
                    messageQueue.pop();

                    if (msg.useMessageItems)
                    {
                        if (msg.messageThenable)
                        {
                            msg.messageThenable.reset();
                        }
                    }
                    else
                    {
                        if (msg.stringThenable)
                        {
                            msg.stringThenable.reset();
                        }
                    }
                }
            }

            {
                std::lock_guard<std::mutex> lock(inputBoxQueueMutex);
                // Current input box
                if (currentInputBox.thenable)
                {
                    currentInputBox.thenable.reset();
                }
                currentlyShowingInputBox = false;
                shouldOpenInputBoxPopup = false;

                // Queued input boxes
                while (!inputBoxQueue.isEmpty())
                {
                    PendingInputBox ib = std::move(inputBoxQueue.front());
                    inputBoxQueue.pop();

                    if (ib.thenable)
                    {
                        ib.thenable.reset();
                    }
                }
            }

            {
                std::lock_guard<std::mutex> lock(customDialogQueueMutex);
                // Current custom dialog
                if (currentCustomDialog.thenable)
                {
                    currentCustomDialog.thenable.reset();
                }
                currentlyShowingCustomDialog = false;
                shouldOpenCustomDialogPopup = false;

                // Queued custom dialogs
                while (!customDialogQueue.isEmpty())
                {
                    PendingCustomDialog cd = std::move(customDialogQueue.front());
                    customDialogQueue.pop();

                    if (cd.thenable)
                    {
                        cd.thenable.reset();
                    }
                }
            }

            // Status bar cleanup
            {
                std::lock_guard<std::mutex> lock(statusBarMutex);
                statusBarItems.removeAll();
                statusBarMessages.removeAll();
                notificationIndicator = nullptr;
                notificationPanel = nullptr;
            }

            initialized = false;
        }

        bool isInitialized() const override
        {
            return initialized;
        }

        // Message dialogs

        /// @brief Show an information message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        std::shared_ptr<Thenable<String>> showInformationMessage(
            String const& message,
            Vector<String> const& items = {}) override;

        /// @brief Show an information message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        std::shared_ptr<Thenable<MessageItem const*>> showInformationMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) override;

        /// @brief Show a warning message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        std::shared_ptr<Thenable<String>> showWarningMessage(
            String const& message,
            Vector<String> const& items = {}) override;

        /// @brief Show a warning message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        std::shared_ptr<Thenable<MessageItem const*>> showWarningMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) override;

        /// @brief Show an error message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        std::shared_ptr<Thenable<String>> showErrorMessage(
            String const& message,
            Vector<String> const& items = {}) override;

        /// @brief Show an error message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        std::shared_ptr<Thenable<MessageItem const*>> showErrorMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) override;

        /// @brief Opens an input box to ask the user for input
        /// @param options Configures the behavior of the input box
        /// @param token A token that can be used to signal cancellation
        /// @return A thenable that resolves to a string the user provided or to empty string in case of dismissal
        std::shared_ptr<Thenable<String>> showInputBox(
            InputBoxOptions const& options = {},
            std::shared_ptr<CancellationToken> token = nullptr) override;

        /// @brief Show a custom dialog with lambda-based content rendering
        /// @param options Dialog configuration options
        /// @param contentRenderer Function to render the dialog content
        /// @param buttons Optional custom buttons (if empty, shows default OK button)
        /// @return A thenable that resolves to the button action result or empty string when dismissed
        std::shared_ptr<Thenable<String>> showCustomDialog(
            CustomDialogOptions const& options,
            CustomDialogContentRenderer contentRenderer,
            Vector<CustomDialogButton> const& buttons = {}) override;

        bool isAnyModalOpen() const override
        {
            // Consider modal states for message/input/custom dialogs
            // If any of these are currently showing and marked modal, return true
            // We cannot directly query ImGui popups here without context; rely on our state
            return (currentlyShowingMessage && currentMessage.options.modal) ||
                   (currentlyShowingInputBox && currentInputBox.options.modal) ||
                   (currentlyShowingCustomDialog && currentCustomDialog.options.modal);
        }

        /// @brief Creates a status bar item
        /// @param id The identifier of the item. Must be unique within the extension
        /// @param alignment The alignment of the item
        /// @param priority The priority of the item. Higher values mean the item should be shown more to the left
        /// @return A new status bar item
        std::shared_ptr<StatusBarItem> createStatusBarItem(
            String const& id,
            StatusBarAlignment alignment = StatusBarAlignment::Left,
            int priority = 0) override;

        /// @brief Creates a status bar item without explicit ID
        /// @param alignment The alignment of the item
        /// @param priority The priority of the item. Higher values mean the item should be shown more to the left
        /// @return A new status bar item
        std::shared_ptr<StatusBarItem> createStatusBarItem(
            StatusBarAlignment alignment = StatusBarAlignment::Left,
            int priority = 0) override;

        /// @brief Set a message to the status bar with timeout
        /// @param text The message to show, supports icon substitution as in status bar items
        /// @param hideAfterTimeout Timeout in milliseconds after which the message will be disposed
        /// @return A disposable which hides the status bar message
        std::shared_ptr<Disposable> setStatusBarMessage(
            String const& text,
            int hideAfterTimeout) override;

        /// @brief Set a message to the status bar
        /// @param text The message to show, supports icon substitution as in status bar items
        /// @return A disposable which hides the status bar message
        std::shared_ptr<Disposable> setStatusBarMessage(
            String const& text) override;

        /// @brief Process any pending messages (called from main thread/UI update loop)
        void processPendingMessages();

        /// @brief Render any active message dialogs (called during ImGui render phase)
        void renderMessageDialogs();

        /// @brief Process any pending input boxes (called from main thread/UI update loop)
        void processPendingInputBoxes();

        /// @brief Render any active input box dialogs (called during ImGui render phase)
        void renderInputBoxDialogs();

        /// @brief Process any pending custom dialogs (called from main thread/UI update loop)
        void processPendingCustomDialogs();

        /// @brief Render any active custom dialogs (called during ImGui render phase)
        void renderCustomDialogs();

        /// @brief Render status bar items (called during status bar rendering)
        void renderStatusBarItems();

        /// @brief Set the notification indicator for integrated status bar rendering
        /// @param indicator The notification status indicator to integrate
        /// @param panel The notification panel to toggle when indicator is clicked
        void setNotificationIndicator(UI::NotificationStatusIndicator* indicator, UI::NotificationPanel* panel = nullptr);

    private:
        void showMessageDialog(PendingMessage& pendingMsg);
        void queueMessage(PendingMessage msg);

        std::shared_ptr<Thenable<String>> createStringMessage(
            PendingMessage::Type type,
            String const& message,
            MessageOptions const& options,
            Vector<String> const& items);

        std::shared_ptr<Thenable<MessageItem const*>> createMessageItemMessage(
            PendingMessage::Type type,
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items);

        // Input box helper methods
        void showInputBoxDialog(PendingInputBox& pendingInput);
        void queueInputBox(PendingInputBox inputBox);

        // Custom dialog helper methods
        void showCustomDialog(PendingCustomDialog& pendingCustom);
        void queueCustomDialog(PendingCustomDialog customDialog);

        // Status bar helper methods
        void cleanupExpiredStatusBarMessages();
    };
}
