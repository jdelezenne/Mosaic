#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Services/Service.hpp"

struct ImVec2;

namespace Mosaic
{
    /// @brief Thenable interface for async operations
    template <typename T>
    struct Thenable final
    {
    private:
        std::function<void(T const&)> resolveCallback;
        std::function<void()> rejectCallback;

        bool resolved = false;
        bool rejected = false;

        T value;

    public:
        /// @brief Resolve the thenable with a value
        void resolve(T const& result)
        {
            if (resolved || rejected)
            {
                return;
            }

            resolved = true;

            value = result;
            if (resolveCallback)
            {
                resolveCallback(value);
            }
        }

        /// @brief Reject the thenable
        void reject()
        {
            if (resolved || rejected)
            {
                return;
            }

            rejected = true;

            if (rejectCallback)
            {
                rejectCallback();
            }
        }

        /// @brief Set callback for when thenable resolves
        /// @param callback Function to call with the result
        void onResolve(std::function<void(T const&)> callback)
        {
            resolveCallback = std::move(callback);
            if (resolved)
            {
                if (resolveCallback)
                {
                    resolveCallback(value);
                }
            }
        }

        /// @brief Set callback for when thenable is rejected
        /// @param callback Function to call on rejection
        void onReject(std::function<void()> callback)
        {
            rejectCallback = std::move(callback);
            if (rejected)
            {
                if (rejectCallback)
                {
                    rejectCallback();
                }
            }
        }

        /// @brief Check if thenable has been resolved
        bool isResolved() const
        {
            return resolved;
        }

        /// @brief Check if thenable has been rejected
        bool isRejected() const
        {
            return rejected;
        }

        /// @brief Get the resolved value (only valid if isResolved() is true)
        T const& getValue() const
        {
            return value;
        }
    };

    /// @brief Token that can be used to signal cancellation of operations
    struct CancellationToken final
    {
    private:
        bool cancelled = false;

    public:
        /// @brief Cancel the operation
        void cancel()
        {
            cancelled = true;
        }

        /// @brief Check if cancellation was requested
        bool isCancelled() const
        {
            return cancelled;
        }
    };

    /// @brief Disposable resource that can be disposed to clean up
    class Disposable
    {
    private:
        std::function<void()> disposeCallback;
        bool disposed = false;

    public:
        explicit Disposable(std::function<void()> callback)
            : disposeCallback(std::move(callback))
        {
        }

        ~Disposable() = default;

        /// @brief Dispose the resource
        void dispose()
        {
            if (!disposed && disposeCallback)
            {
                disposeCallback();
                disposed = true;
            }
        }

        bool isDisposed() const
        {
            return disposed;
        }
    };
}

namespace Mosaic::UI
{
    /// @brief Result of input validation
    struct InputValidationResult
    {
        /// @brief Whether the input is valid
        bool isValid = true;

        /// @brief Error message to show when invalid (empty if valid)
        String errorMessage;
    };

    /// @brief Validation callback for input box
    using InputValidationCallback = std::function<InputValidationResult(String const& input)>;

    /// @brief Configuration options for input box dialog
    struct InputBoxOptions
    {
        /// @brief The value to prefill the input box with
        String value;

        /// @brief The text to display underneath the input box
        String prompt;

        /// @brief Placeholder text shown when input is empty
        String placeHolder;

        /// @brief Set to true to show a password character for each typed character
        bool password = false;

        /// @brief Set to true to ignore focus out event
        bool ignoreFocusOut = false;

        /// @brief Title for the input dialog
        String title;

        /// @brief Indicates that this input box should be modal
        bool modal = true;

        /// @brief Optional validation callback for real-time input validation
        InputValidationCallback validation = nullptr;
    };

    /// @brief Represents the alignment of status bar items
    enum class StatusBarAlignment
    {
        Left = 1,
        Right = 2
    };

    /// @brief Status bar item that can show text and handle clicks
    class StatusBarItem
    {
    private:
        String itemId;
        StatusBarAlignment itemAlignment;
        int itemPriority;
        String itemText;
        String itemTooltip;
        std::function<void()> clickHandler;
        bool visible = false;

    public:
        StatusBarItem(String id, StatusBarAlignment alignment, int priority)
            : itemId(std::move(id))
            , itemAlignment(alignment)
            , itemPriority(priority)
        {
        }

        /// @brief Get the identifier of this item
        String const& getId() const
        {
            return itemId;
        }

        /// @brief Get the alignment of this item
        StatusBarAlignment getAlignment() const
        {
            return itemAlignment;
        }

        /// @brief Get the priority of this item (higher values shown more to the left)
        int getPriority() const
        {
            return itemPriority;
        }

        /// @brief Get the text to show for the entry
        String const& getText() const
        {
            return itemText;
        }

        /// @brief Set the text to show for the entry
        void setText(String const& text)
        {
            itemText = text;
        }

        /// @brief Get the tooltip text when hovering over this entry
        String const& getTooltip() const
        {
            return itemTooltip;
        }

        /// @brief Set the tooltip text when hovering over this entry
        void setTooltip(String const& tooltip)
        {
            itemTooltip = tooltip;
        }

        /// @brief Set command to run on click
        void setCommand(std::function<void()> command)
        {
            clickHandler = std::move(command);
        }

        /// @brief Show the entry in the status bar
        void show()
        {
            visible = true;
        }

        /// @brief Hide the entry in the status bar
        void hide()
        {
            visible = false;
        }

        /// @brief Check if the entry is visible
        bool isVisible() const
        {
            return visible;
        }

        /// @brief Execute the click handler if set
        void executeCommand()
        {
            if (clickHandler)
            {
                clickHandler();
            }
        }
    };

    /// @brief Type alias for callback when status bar message times out
    using StatusBarMessageCallback = std::function<void()>;

    /// @brief Represents an action that is shown with an information, warning, or error message
    struct MessageItem
    {
        /// @brief A short title like 'Retry', 'Open Log' etc.
        String title;

        /// @brief A hint for modal dialogs that the item should be triggered when the user cancels the dialog
        bool isCloseAffordance = false;
    };

    /// @brief Options to configure the behavior of the message
    struct MessageOptions
    {
        /// @brief Human-readable detail message that is rendered less prominent
        String detail;

        /// @brief Indicates that this message should be modal
        bool modal = true;
    };

    /// @brief Options to configure the behavior of custom dialogs
    struct CustomDialogOptions
    {
        /// @brief Title for the custom dialog
        String title;

        /// @brief Indicates that this dialog should be modal
        bool modal = true;

        /// @brief Minimum width for the dialog (defaults to 400px)
        float minWidth = 400.0f;

        /// @brief Minimum height for the dialog (defaults to 200px)
        float minHeight = 200.0f;

        /// @brief Maximum width as fraction of screen width (defaults to 0.8)
        float maxWidthFraction = 0.8f;

        /// @brief Maximum height as fraction of screen height (defaults to 0.8)
        float maxHeightFraction = 0.8f;

        /// @brief Whether dialog should auto-resize to content
        bool autoResize = true;
    };

    /// @brief Result structure for custom dialogs
    template <typename T>
    struct CustomDialogResult
    {
        /// @brief User-defined result value
        T value;

        /// @brief Whether the dialog was cancelled (ESC pressed or X clicked)
        bool cancelled = false;
    };

    /// @brief Content rendering function for custom dialogs
    /// @param contentSize Available content area size
    /// @return True if dialog should close, false to keep open
    using CustomDialogContentRenderer = std::function<bool(ImVec2 const& contentSize)>;

    /// @brief Button definition for custom dialogs
    struct CustomDialogButton
    {
        /// @brief Button text (supports codicon formatting)
        String text;

        /// @brief Whether this is the primary/default button
        bool isPrimary = false;

        /// @brief Whether this button closes the dialog when clicked
        bool isCloseAffordance = false;

        /// @brief Custom action to execute when button is clicked
        /// @return Value to return from dialog, or empty optional to keep dialog open
        std::function<Optional<String>()> action;
    };

    /// @brief Interface for window-related operations like showing messages
    class IWindowService : public Service
    {
    public:
        virtual ~IWindowService() = default;

        // Message dialogs

        /// @brief Show an information message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        virtual std::shared_ptr<Thenable<String>> showInformationMessage(
            String const& message,
            Vector<String> const& items = {}) = 0;

        /// @brief Show an information message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        virtual std::shared_ptr<Thenable<MessageItem const*>> showInformationMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) = 0;

        /// @brief Show a warning message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        virtual std::shared_ptr<Thenable<String>> showWarningMessage(
            String const& message,
            Vector<String> const& items = {}) = 0;

        /// @brief Show a warning message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        virtual std::shared_ptr<Thenable<MessageItem const*>> showWarningMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) = 0;

        /// @brief Show an error message with optional action items
        /// @param message The message to show
        /// @param items A set of items that will be rendered as actions in the message
        /// @return A thenable that resolves to the selected item or empty string when dismissed
        virtual std::shared_ptr<Thenable<String>> showErrorMessage(
            String const& message,
            Vector<String> const& items = {}) = 0;

        /// @brief Show an error message with options and MessageItem actions
        /// @param message The message to show
        /// @param options Configures the behaviour of the message
        /// @param items A set of MessageItem objects that will be rendered as actions
        /// @return A thenable that resolves to the selected item or nullptr when dismissed
        virtual std::shared_ptr<Thenable<MessageItem const*>> showErrorMessage(
            String const& message,
            MessageOptions const& options,
            Vector<MessageItem> const& items) = 0;

        // Input box management

        /// @brief Opens an input box to ask the user for input
        /// @param options Configures the behavior of the input box
        /// @param token A token that can be used to signal cancellation
        /// @return A thenable that resolves to a string the user provided or to empty string in case of dismissal
        virtual std::shared_ptr<Thenable<String>> showInputBox(
            InputBoxOptions const& options = {},
            std::shared_ptr<CancellationToken> token = nullptr) = 0;

        // Status bar management

        /// @brief Creates a status bar item
        /// @param id The identifier of the item. Must be unique within the extension
        /// @param alignment The alignment of the item
        /// @param priority The priority of the item. Higher values mean the item should be shown more to the left
        /// @return A new status bar item
        virtual std::shared_ptr<StatusBarItem> createStatusBarItem(
            String const& id,
            StatusBarAlignment alignment = StatusBarAlignment::Left,
            int priority = 0) = 0;

        /// @brief Creates a status bar item without explicit ID
        /// @param alignment The alignment of the item
        /// @param priority The priority of the item. Higher values mean the item should be shown more to the left
        /// @return A new status bar item
        virtual std::shared_ptr<StatusBarItem> createStatusBarItem(
            StatusBarAlignment alignment = StatusBarAlignment::Left,
            int priority = 0) = 0;

        /// @brief Set a message to the status bar with timeout
        /// @param text The message to show, supports icon substitution as in status bar items
        /// @param hideAfterTimeout Timeout in milliseconds after which the message will be disposed
        /// @return A disposable which hides the status bar message
        virtual std::shared_ptr<Disposable> setStatusBarMessage(
            String const& text,
            int hideAfterTimeout) = 0;

        /// @brief Set a message to the status bar with completion thenable
        /// @param text The message to show, supports icon substitution as in status bar items
        /// @param hideWhenDone Thenable on which completion (resolve or reject) the message will be disposed
        /// @return A disposable which hides the status bar message
        template <typename T>
        std::shared_ptr<Disposable> setStatusBarMessage(
            String const& text,
            std::shared_ptr<Thenable<T>> hideWhenDone)
        {
            // First add the message so it is visible immediately
            auto disposable = setStatusBarMessage(text);

            if (hideWhenDone)
            {
                hideWhenDone->onResolve([disposable](T const&)
                                        {
                                            disposable->dispose();
                                        });
                hideWhenDone->onReject([disposable]()
                                       {
                                           disposable->dispose();
                                       });
            }

            return disposable;
        }

        /// @brief Set a message to the status bar
        /// @param text The message to show, supports icon substitution as in status bar items
        /// @return A disposable which hides the status bar message
        virtual std::shared_ptr<Disposable> setStatusBarMessage(
            String const& text) = 0;

        // Custom dialogs

        /// @brief Show a custom dialog with lambda-based content rendering
        /// @param options Dialog configuration options
        /// @param contentRenderer Function to render the dialog content
        /// @param buttons Optional custom buttons (if empty, shows default OK button)
        /// @return A thenable that resolves to the button action result or empty string when dismissed
        virtual std::shared_ptr<Thenable<String>> showCustomDialog(
            CustomDialogOptions const& options,
            CustomDialogContentRenderer contentRenderer,
            Vector<CustomDialogButton> const& buttons = {}) = 0;

        /// @brief Returns true if any modal dialog (message/input/custom) is currently open
        virtual bool isAnyModalOpen() const = 0;

        /// @brief Show a custom dialog with typed result
        /// @param options Dialog configuration options
        /// @param contentRenderer Function to render the dialog content
        /// @param buttons Custom buttons with typed results
        /// @return A thenable that resolves to the dialog result
        template <typename T>
        std::shared_ptr<Thenable<CustomDialogResult<T>>> showCustomDialog(
            CustomDialogOptions const& options,
            CustomDialogContentRenderer contentRenderer,
            Vector<CustomDialogButton> const& buttons,
            T const& defaultValue)
        {
            // Implementation will be in derived class
            // This template method provides type-safe wrapper around string-based implementation
            auto stringThenable = showCustomDialog(options, contentRenderer, buttons);
            auto typedThenable = std::make_shared<Thenable<CustomDialogResult<T>>>();

            stringThenable->onResolve([typedThenable, defaultValue](String const& result)
                                      {
                                          CustomDialogResult<T> dialogResult;
                                          if (result.isEmpty())
                                          {
                                              dialogResult.cancelled = true;
                                              dialogResult.value = defaultValue;
                                          }
                                          else
                                          {
                                              dialogResult.cancelled = false;
                                              // For now, store the string result - derived implementations can specialize this
                                              dialogResult.value = defaultValue; // User can provide custom conversion logic
                                          }
                                          typedThenable->resolve(dialogResult);
                                      });

            stringThenable->onReject([typedThenable, defaultValue]()
                                     {
                                         CustomDialogResult<T> dialogResult;
                                         dialogResult.cancelled = true;
                                         dialogResult.value = defaultValue;
                                         typedThenable->resolve(dialogResult);
                                     });

            return typedThenable;
        }

    protected:
        /// @brief Remove a status bar message (used internally by disposables)
        virtual void removeStatusBarMessage(String const& text) = 0;
    };
}
