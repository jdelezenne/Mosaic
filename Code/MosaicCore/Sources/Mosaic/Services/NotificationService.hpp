#pragma once

#include "Mosaic/Services/Service.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <functional>
#include <mutex>

namespace Mosaic
{
    enum class NotificationType
    {
        Info,
        Warning,
        Error,
        Progress,
        Success,
    };

    struct NotificationData final
    {
        String id;
        String title;
        String message;
        String iconPath;
        NotificationType type = NotificationType::Info;
        float progress = 0.0f;
        bool hasProgress = false;
        bool isIndeterminate = false;
        bool dismissible = true;
        bool autoHide = false;
        int autoHideDelaySeconds = 5;
        std::chrono::steady_clock::time_point createdTime;
        std::chrono::steady_clock::time_point lastUpdateTime;
        bool isVisible = true;

        /// @brief Custom render function for complex notification content
        using CustomRenderFunction = std::function<bool()>;
        CustomRenderFunction customRender = nullptr;

        /// @brief Cancel callback function for cancellable notifications (e.g., progress tasks)
        using CancelCallback = std::function<void(String const& notificationId)>;
        CancelCallback cancelCallback = nullptr;

        using NotificationActionCallback = std::function<void(String const& notificationId)>;
        struct NotificationAction
        {
            String id;
            String label;
            NotificationActionCallback callback;
            bool isPrimary = false;
            bool dismissOnClick = true;
        };

        Vector<NotificationAction> actions;
    };

    /// @brief Callback function invoked when a notification is dismissed
    using NotificationDismissedCallback = std::function<void(String const& notificationId)>;

    /// @brief Callback function invoked when notifications list changes
    using NotificationsChangedCallback = std::function<void()>;

    class NotificationService final : public Service
    {
    private:
        Vector<std::unique_ptr<NotificationData>> notifications;
        mutable std::mutex notificationsMutex;  // Protects notifications vector
        int nextNotificationId = 1;
        NotificationDismissedCallback dismissedCallback;
        NotificationsChangedCallback changedCallback;
        bool initialized = false;

        // Built-in notification presets
        void setupPresets();
        String getPresetIcon(NotificationType type) const;

    public:
        NotificationService() = default;
        ~NotificationService() = default;

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        // Core notification management
        String addNotification(String const& title, String const& message, NotificationType type = NotificationType::Info);
        String addNotificationWithIcon(String const& title, String const& message, String const& iconPath, NotificationType type = NotificationType::Info);

        // Auto-dismissing notifications (with custom timeout)
        String addTemporaryNotification(String const& title, String const& message, NotificationType type = NotificationType::Info, int autoHideSeconds = 3);
        String addTemporaryNotificationWithIcon(String const& title, String const& message, String const& iconPath, NotificationType type = NotificationType::Info, int autoHideSeconds = 3);
        String addProgressNotification(String const& title, String const& message, float progress = 0.0f);
        String addProgressNotificationWithCancel(String const& title, String const& message, float progress, NotificationData::CancelCallback const& cancelCallback);
        String addIndeterminateProgressNotification(String const& title, String const& message);
        String addIndeterminateProgressNotificationWithCancel(String const& title, String const& message, NotificationData::CancelCallback const& cancelCallback);
        String addCustomNotification(String const& title, NotificationData::CustomRenderFunction const& renderFunction);

        // Actions API
        bool addAction(String const& id,
                       String const& label,
                       NotificationData::NotificationActionCallback const& callback,
                       bool isPrimary = false,
                       bool dismissOnClick = true);
        bool setActions(String const& id,
                        Vector<NotificationData::NotificationAction> const& actions);
        String addNotificationWithActions(String const& title,
                                          String const& message,
                                          Vector<NotificationData::NotificationAction> const& actions,
                                          NotificationType type = NotificationType::Info);

        // Notification updates
        bool updateNotification(String const& id, String const& title, String const& message);
        bool updateProgress(String const& id, float progress);
        bool updateProgressWithMessage(String const& id, float progress, String const& message);
        bool convertToIndeterminateProgress(String const& id);
        bool convertToDeterminateProgress(String const& id, float progress);

        // Notification removal
        bool dismissNotification(String const& id);
        bool cancelNotification(String const& id);  // Dismisses and triggers cancel callback
        void dismissAllNotifications();
        void dismissByType(NotificationType type);

        // Notification queries
        Vector<NotificationData const*> getVisibleNotifications() const;
        NotificationData const* findNotification(String const& id) const;
        size_t getVisibleNotificationCount() const;
        bool hasNotifications() const;

        // Auto-hide management
        void updateAutoHide();
        void cleanupStaleProgressNotifications();  // Clean up progress notifications that haven't been updated recently

        // Callbacks
        void setNotificationDismissedCallback(NotificationDismissedCallback callback)
        {
            dismissedCallback = callback;
        }

        void setNotificationsChangedCallback(NotificationsChangedCallback callback)
        {
            changedCallback = callback;
        }

        // Convenience methods for common scenarios
        String showInfo(String const& message);
        String showWarning(String const& message);
        String showError(String const& message);
        String showSuccess(String const& message);

        // Temporary convenience methods (auto-dismiss)
        String showTemporaryInfo(String const& message, int autoHideSeconds = 3);
        String showTemporaryWarning(String const& message, int autoHideSeconds = 5);
        String showTemporaryError(String const& message, int autoHideSeconds = 8);
        String showTemporarySuccess(String const& message, int autoHideSeconds = 3);

        // Build status notifications (like in the example)
        String showBuildStarted(String const& target);
        String updateBuildProgress(String const& id, float progress);
        String completeBuild(String const& id, bool success);

    private:
        // Internal helpers
        String generateNotificationId();
        void invokeChangedCallback();
        void invokeDismissedCallback(String const& id);
        NotificationData* findNotificationMutable(String const& id);
        NotificationData* findNotificationMutableUnsafe(String const& id);  // Must be called with mutex locked
    };
}
