#include "Mosaic/Services/NotificationService.hpp"

#include "Mosaic/Core/Logging.hpp"

#include <algorithm>
#include <mutex>

namespace Mosaic
{
    bool NotificationService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Initializing notification service");

        setupPresets();

        initialized = true;
        MOSAIC_LOG_DEBUG("NotificationService", "Notification service initialized successfully");
        return true;
    }

    void NotificationService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Finalizing notification service");

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.removeAll();
        }

        // Clear callbacks outside of lock (no need to invoke them during shutdown)
        dismissedCallback = nullptr;
        changedCallback = nullptr;

        initialized = false;
    }

    String NotificationService::addNotification(String const& title, String const& message, NotificationType type)
    {
        String iconPath = getPresetIcon(type);
        return addNotificationWithIcon(title, message, iconPath, type);
    }

    String NotificationService::addNotificationWithIcon(String const& title, String const& message, String const& iconPath, NotificationType type)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = iconPath;
        notification->type = type;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->hasProgress = false;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added notification: {} - {}", title, message);
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addTemporaryNotification(String const& title, String const& message, NotificationType type, int autoHideSeconds)
    {
        String iconPath = getPresetIcon(type);
        return addTemporaryNotificationWithIcon(title, message, iconPath, type, autoHideSeconds);
    }

    String NotificationService::addTemporaryNotificationWithIcon(String const& title, String const& message, String const& iconPath, NotificationType type, int autoHideSeconds)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = iconPath;
        notification->type = type;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->lastUpdateTime = notification->createdTime;
        notification->hasProgress = false;
        notification->autoHide = true;
        notification->autoHideDelaySeconds = autoHideSeconds;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added temporary notification: {} - {} (auto-hide in {}s)", title, message, autoHideSeconds);
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addProgressNotification(String const& title, String const& message, float progress)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = getPresetIcon(NotificationType::Progress);
        notification->type = NotificationType::Progress;
        notification->progress = std::clamp(progress, 0.0f, 1.0f);
        notification->hasProgress = true;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->lastUpdateTime = notification->createdTime; // Initialize to creation time
        notification->autoHide = false;
        notification->dismissible = true;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added progress notification: {} - {}%", title, static_cast<int>(progress * 100));
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addProgressNotificationWithCancel(String const& title, String const& message, float progress, NotificationData::CancelCallback const& cancelCallback)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = getPresetIcon(NotificationType::Progress);
        notification->type = NotificationType::Progress;
        notification->progress = std::clamp(progress, 0.0f, 1.0f);
        notification->hasProgress = true;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->lastUpdateTime = notification->createdTime; // Initialize to creation time
        notification->autoHide = false;
        notification->dismissible = true;
        notification->cancelCallback = cancelCallback;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added cancellable progress notification: {} - {}%", title, static_cast<int>(progress * 100));
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addIndeterminateProgressNotification(String const& title, String const& message)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = getPresetIcon(NotificationType::Progress);
        notification->type = NotificationType::Progress;
        notification->progress = 0.0f; // Not used for indeterminate
        notification->hasProgress = true;
        notification->isIndeterminate = true;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->lastUpdateTime = notification->createdTime; // Initialize to creation time
        notification->autoHide = false;
        notification->dismissible = true;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added indeterminate progress notification: {}", title);
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addIndeterminateProgressNotificationWithCancel(String const& title, String const& message, NotificationData::CancelCallback const& cancelCallback)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = getPresetIcon(NotificationType::Progress);
        notification->type = NotificationType::Progress;
        notification->progress = 0.0f; // Not used for indeterminate
        notification->hasProgress = true;
        notification->isIndeterminate = true;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->lastUpdateTime = notification->createdTime; // Initialize to creation time
        notification->autoHide = false;
        notification->dismissible = true;
        notification->cancelCallback = cancelCallback;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added cancellable indeterminate progress notification: {}", title);
        invokeChangedCallback();

        return id;
    }

    String NotificationService::addCustomNotification(String const& title, NotificationData::CustomRenderFunction const& renderFunction)
    {
        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->type = NotificationType::Info;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->customRender = renderFunction;
        notification->autoHide = false;

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        MOSAIC_LOG_DEBUG("NotificationService", "Added custom notification: {}", title);
        invokeChangedCallback();

        return id;
    }

    bool NotificationService::addAction(String const& id,
                                        String const& label,
                                        NotificationData::NotificationActionCallback const& callback,
                                        bool isPrimary,
                                        bool dismissOnClick)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                return false;
            }

            NotificationData::NotificationAction action;
            action.id = id + ":action:" + StringUtilities::toString(notification->actions.getCount());
            action.label = label;
            action.callback = callback;
            action.isPrimary = isPrimary;
            action.dismissOnClick = dismissOnClick;
            notification->actions.append(std::move(action));
        }

        invokeChangedCallback();
        return true;
    }

    bool NotificationService::setActions(String const& id,
                                         Vector<NotificationData::NotificationAction> const& actions)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                return false;
            }

            notification->actions = actions;
        }

        invokeChangedCallback();
        return true;
    }

    String NotificationService::addNotificationWithActions(String const& title,
                                                           String const& message,
                                                           Vector<NotificationData::NotificationAction> const& actions,
                                                           NotificationType type)
    {
        String iconPath = getPresetIcon(type);

        auto notification = std::make_unique<NotificationData>();
        notification->id = generateNotificationId();
        notification->title = title;
        notification->message = message;
        notification->iconPath = iconPath;
        notification->type = type;
        notification->createdTime = std::chrono::steady_clock::now();
        notification->hasProgress = false;
        notification->actions = actions;
        notification->autoHide = false; // Actionable notifications should not auto-hide

        String id = notification->id;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);
            notifications.append(std::move(notification));
        }

        invokeChangedCallback();
        return id;
    }

    bool NotificationService::updateNotification(String const& id, String const& title, String const& message)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to update non-existent notification: {}", id);
                return false;
            }

            notification->title = title;
            notification->message = message;
            notification->lastUpdateTime = std::chrono::steady_clock::now(); // Mark as recently updated
        }

        // Invoke callback outside of lock to prevent deadlocks
        invokeChangedCallback();
        return true;
    }

    bool NotificationService::updateProgress(String const& id, float progress)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to update progress of non-existent notification: {}", id);
                return false;
            }

            notification->progress = std::clamp(progress, 0.0f, 1.0f);
            notification->hasProgress = true;
            notification->isIndeterminate = false;                           // Setting specific progress converts to determinate
            notification->lastUpdateTime = std::chrono::steady_clock::now(); // Mark as recently updated

            // Auto-remove progress notifications when they reach 100%
            if (notification->progress >= 1.0f && notification->type == NotificationType::Progress)
            {
                // Convert to success notification and set auto-hide
                notification->type = NotificationType::Success;
                notification->hasProgress = false;
                notification->autoHide = true;
                notification->autoHideDelaySeconds = 3;

                MOSAIC_LOG_DEBUG("NotificationService", "Progress notification completed, converting to success: {}", id);
            }
        }

        // Invoke callback outside of lock to prevent deadlocks
        invokeChangedCallback();
        return true;
    }

    bool NotificationService::updateProgressWithMessage(String const& id, float progress, String const& message)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to update progress of non-existent notification: {}", id);
                return false;
            }

            notification->progress = std::clamp(progress, 0.0f, 1.0f);
            notification->hasProgress = true;
            notification->isIndeterminate = false;                           // Setting specific progress converts to determinate
            notification->lastUpdateTime = std::chrono::steady_clock::now(); // Mark as recently updated
            notification->message = message;

            // Auto-remove progress notifications when they reach 100%
            if (notification->progress >= 1.0f && notification->type == NotificationType::Progress)
            {
                // Convert to success notification and set auto-hide
                notification->type = NotificationType::Success;
                notification->hasProgress = false;
                notification->autoHide = true;
                notification->autoHideDelaySeconds = 3;

                MOSAIC_LOG_DEBUG("NotificationService", "Progress notification completed, converting to success: {}", id);
            }
        }

        // Invoke callback outside of lock to prevent deadlocks
        invokeChangedCallback();
        return true;
    }

    bool NotificationService::convertToIndeterminateProgress(String const& id)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to convert non-existent notification to indeterminate: {}", id);
                return false;
            }

            if (!notification->hasProgress)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to convert non-progress notification to indeterminate: {}", id);
                return false;
            }

            notification->isIndeterminate = true;
            notification->progress = 0.0f; // Reset progress value

            MOSAIC_LOG_DEBUG("NotificationService", "Converted notification to indeterminate progress: {}", id);
        }

        // Invoke callback outside of lock to prevent deadlocks
        invokeChangedCallback();
        return true;
    }

    bool NotificationService::convertToDeterminateProgress(String const& id, float progress)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            NotificationData* notification = findNotificationMutableUnsafe(id);
            if (!notification)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to convert non-existent notification to determinate: {}", id);
                return false;
            }

            if (!notification->hasProgress)
            {
                MOSAIC_LOG_WARNING("NotificationService", "Attempted to convert non-progress notification to determinate: {}", id);
                return false;
            }

            notification->isIndeterminate = false;
            notification->progress = std::clamp(progress, 0.0f, 1.0f);

            MOSAIC_LOG_DEBUG("NotificationService", "Converted notification to determinate progress: {} - {}%", id, static_cast<int>(progress * 100));
        }

        // Invoke callback outside of lock to prevent deadlocks
        invokeChangedCallback();
        return true;
    }

    bool NotificationService::dismissNotification(String const& id)
    {
        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            auto iter = std::find_if(notifications.begin(), notifications.end(), [&id](std::unique_ptr<NotificationData> const& notification)
                                     {
                                         return notification->id == id;
                                     });

            if (iter == notifications.end())
            {
                return false;
            }

            MOSAIC_LOG_DEBUG("NotificationService", "Dismissing notification: {}", id);

            notifications.removeAt(iter);
        }

        // Invoke callbacks outside of lock to prevent deadlocks
        invokeDismissedCallback(id);
        invokeChangedCallback();

        return true;
    }

    bool NotificationService::cancelNotification(String const& id)
    {
        NotificationData::CancelCallback cancelCallback;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            auto iter = std::find_if(notifications.begin(), notifications.end(), [&id](std::unique_ptr<NotificationData> const& notification)
                                     {
                                         return notification->id == id;
                                     });

            if (iter == notifications.end())
            {
                return false;
            }

            MOSAIC_LOG_DEBUG("NotificationService", "Cancelling notification: {}", id);

            // Store cancel callback before modifying
            cancelCallback = (*iter)->cancelCallback;

            // Convert to cancelled state and set auto-hide (like completed progress notifications)
            (*iter)->type = NotificationType::Warning;
            (*iter)->title = "Task Cancelled";
            (*iter)->message = "Operation was cancelled by user";
            (*iter)->hasProgress = false;
            (*iter)->autoHide = true;
            (*iter)->autoHideDelaySeconds = 2; // Shorter delay for cancelled notifications
            (*iter)->cancelCallback = nullptr; // Clear callback to prevent re-triggering
        }

        // Trigger cancel callback outside of lock to avoid deadlock
        if (cancelCallback)
        {
            cancelCallback(id);
        }

        invokeChangedCallback();

        return true;
    }

    void NotificationService::dismissAllNotifications()
    {
        bool hadNotifications = false;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            if (notifications.isEmpty())
            {
                return;
            }

            MOSAIC_LOG_DEBUG("NotificationService", "Dismissing all notifications ({})", notifications.getCount());

            hadNotifications = true;
            notifications.removeAll();
        }

        // Invoke callback outside of lock to prevent deadlocks
        if (hadNotifications)
        {
            invokeChangedCallback();
        }
    }

    void NotificationService::dismissByType(NotificationType type)
    {
        bool removedAny = false;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            auto iter = std::remove_if(notifications.begin(), notifications.end(), [type](std::unique_ptr<NotificationData> const& notification)
                                       {
                                           return notification->type == type;
                                       });

            if (iter != notifications.end())
            {
                size_t removedCount = std::distance(iter, notifications.end());
                MOSAIC_LOG_DEBUG("NotificationService", "Dismissing {} notifications of specified type", removedCount);

                notifications.removeRange(iter, notifications.end());
                removedAny = true;
            }
        }

        // Invoke callback outside of lock to prevent deadlocks
        if (removedAny)
        {
            invokeChangedCallback();
        }
    }

    Vector<NotificationData const*> NotificationService::getVisibleNotifications() const
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);

        Vector<NotificationData const*> visible;
        visible.reserve(notifications.getCount());

        for (auto const& notification : notifications)
        {
            if (notification->isVisible)
            {
                visible.append(notification.get());
            }
        }

        return visible;
    }

    NotificationData const* NotificationService::findNotification(String const& id) const
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);

        auto iter = std::find_if(notifications.begin(), notifications.end(), [&id](std::unique_ptr<NotificationData> const& notification)
                                 {
                                     return notification->id == id;
                                 });

        return (iter != notifications.end()) ? iter->get() : nullptr;
    }

    size_t NotificationService::getVisibleNotificationCount() const
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);

        return std::count_if(notifications.begin(), notifications.end(), [](std::unique_ptr<NotificationData> const& notification)
                             {
                                 return notification->isVisible;
                             });
    }

    bool NotificationService::hasNotifications() const
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        return !notifications.isEmpty();
    }

    void NotificationService::updateAutoHide()
    {
        auto now = std::chrono::steady_clock::now();
        Vector<String> toRemove;

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            for (auto const& notification : notifications)
            {
                if (notification->autoHide && notification->isVisible)
                {
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - notification->createdTime);

                    if (elapsed.count() >= notification->autoHideDelaySeconds)
                    {
                        toRemove.append(notification->id);
                    }
                }
            }
        }

        // Dismiss notifications outside of lock to prevent deadlocks
        for (String const& id : toRemove)
        {
            dismissNotification(id);
        }
    }

    void NotificationService::cleanupStaleProgressNotifications()
    {
        auto now = std::chrono::steady_clock::now();
        Vector<String> toRemove;
        constexpr float staleTimeoutSeconds = 3.0f; // Consider progress stale if not updated for 3 seconds

        {
            std::lock_guard<std::mutex> lock(notificationsMutex);

            for (auto const& notification : notifications)
            {
                // Only check progress notifications that are not auto-hiding
                if (notification->hasProgress && !notification->autoHide)
                {
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - notification->lastUpdateTime);

                    if (elapsed.count() >= staleTimeoutSeconds)
                    {
                        toRemove.append(notification->id);
                        MOSAIC_LOG_DEBUG("NotificationService", "Detected stale progress notification: {} ({}s without update)", notification->title, elapsed.count());
                    }
                }
            }
        }

        // Dismiss stale notifications outside of lock to prevent deadlocks
        for (String const& id : toRemove)
        {
            dismissNotification(id);
        }
    }

    String NotificationService::showInfo(String const& message)
    {
        return addNotification("Information", message, NotificationType::Info);
    }

    String NotificationService::showWarning(String const& message)
    {
        return addNotification("Warning", message, NotificationType::Warning);
    }

    String NotificationService::showError(String const& message)
    {
        return addNotification("Error", message, NotificationType::Error);
    }

    String NotificationService::showSuccess(String const& message)
    {
        return addNotification("Success", message, NotificationType::Success);
    }

    String NotificationService::showTemporaryInfo(String const& message, int autoHideSeconds)
    {
        return addTemporaryNotification("Information", message, NotificationType::Info, autoHideSeconds);
    }

    String NotificationService::showTemporaryWarning(String const& message, int autoHideSeconds)
    {
        return addTemporaryNotification("Warning", message, NotificationType::Warning, autoHideSeconds);
    }

    String NotificationService::showTemporaryError(String const& message, int autoHideSeconds)
    {
        return addTemporaryNotification("Error", message, NotificationType::Error, autoHideSeconds);
    }

    String NotificationService::showTemporarySuccess(String const& message, int autoHideSeconds)
    {
        return addTemporaryNotification("Success", message, NotificationType::Success, autoHideSeconds);
    }

    String NotificationService::showBuildStarted(String const& target)
    {
        return addProgressNotification("Building", "Building: " + target + ": 0%", 0.0f);
    }

    String NotificationService::updateBuildProgress(String const& id, float progress)
    {
        int percent = static_cast<int>(progress * 100);
        String message = "Building: MosaicDesktop: " + StringUtilities::toString(percent) + "%";
        return updateProgressWithMessage(id, progress, message) ? id : "";
    }

    String NotificationService::completeBuild(String const& id, bool success)
    {
        NotificationData* notification = findNotificationMutable(id);
        if (!notification)
        {
            return "";
        }

        if (success)
        {
            notification->type = NotificationType::Success;
            notification->title = "Build Completed";
            notification->message = "Build completed successfully";
            notification->iconPath = getPresetIcon(NotificationType::Success);
            notification->hasProgress = false;
            notification->autoHide = true;
            notification->autoHideDelaySeconds = 3;
        }
        else
        {
            notification->type = NotificationType::Error;
            notification->title = "Build Failed";
            notification->message = "Build failed with errors";
            notification->iconPath = getPresetIcon(NotificationType::Error);
            notification->hasProgress = false;
            notification->autoHide = false;
        }

        invokeChangedCallback();
        return id;
    }

    String NotificationService::generateNotificationId()
    {
        return "notification_" + StringUtilities::toString(nextNotificationId++);
    }

    void NotificationService::invokeChangedCallback()
    {
        if (changedCallback)
        {
            changedCallback();
        }
    }

    void NotificationService::invokeDismissedCallback(String const& id)
    {
        if (dismissedCallback)
        {
            dismissedCallback(id);
        }
    }

    NotificationData* NotificationService::findNotificationMutable(String const& id)
    {
        std::lock_guard<std::mutex> lock(notificationsMutex);
        return findNotificationMutableUnsafe(id);
    }

    NotificationData* NotificationService::findNotificationMutableUnsafe(String const& id)
    {
        auto iter = std::find_if(notifications.begin(), notifications.end(), [&id](std::unique_ptr<NotificationData> const& notification)
                                 {
                                     return notification->id == id;
                                 });

        return (iter != notifications.end()) ? iter->get() : nullptr;
    }

    void NotificationService::setupPresets()
    {
        // Preset icons will be defined in the UI layer
        // This method can be extended to set up default configurations
    }

    String NotificationService::getPresetIcon(NotificationType type) const
    {
        switch (type)
        {
            case NotificationType::Info:
                return "info";
            case NotificationType::Warning:
                return "warning";
            case NotificationType::Error:
                return "error";
            case NotificationType::Progress:
                return "progress";
            case NotificationType::Success:
                return "success";
            default:
                return "info";
        }
    }
}
