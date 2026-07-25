#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/Core/Deque.hpp"

#include <chrono>

namespace Mosaic::UI
{
    class NotificationPanel final
    {
    private:
        NotificationService* notificationService = nullptr;
        bool isVisible = false;
        ImVec2 panelSize = ImVec2(400, 300);
        ImVec2 panelPosition = ImVec2(0, 0);

        // Toast notification settings
        struct ToastData
        {
            String title;
            String message;
            String notificationId;  // Link to source notification
            NotificationType type = NotificationType::Info;
            std::chrono::steady_clock::time_point startTime;
            float duration = 2.0f;
            bool isActive = false;
            float currentY = 0.0f;
            float targetY = 0.0f;
            bool isAnimating = false;
            std::chrono::steady_clock::time_point animationStartTime;
            float animationStartY = 0.0f;  // Store start position for animation
            bool isDisappearing = false;   // Track if toast is in fade-out phase
            bool isNewToast = true;        // Track if this is a brand new toast (for slide-in animation)
            float computedHeight = 64.0f;  // Dynamic height computed from content
            bool isPersistent = false;
            bool dismissible = false;
        };

        Deque<ToastData> toastQueue;
        int maxVisibleToasts = 3;             // Maximum number of toasts visible at once
        float toastAnimationDuration = 0.3f;  // Duration for slide/position animations

        // Layout settings
        int maxVisibleNotifications = 5;      // Can be made configurable
        float notificationMinHeight = 60.0f;  // Minimum height per notification

        // Toast tracking for progress notifications
        size_t lastNotificationCount = 0;  // Track notification count to detect new additions

        // Auto-scroll control
        bool shouldScrollToBottom = false;  // Force scroll to bottom on next render

        // Notification mute state
        bool isMuted = false;  // When true, toasts are suppressed

        // Selected notification tracking
        String selectedNotificationId;        // ID of currently selected notification
        bool shouldScrollToSelected = false;  // Flag to trigger scroll to selected notification

        // UI helpers
        ImVec4 getTypeColor(NotificationType type) const;
        String getTypeIcon(NotificationType type) const;
        String truncateTextToWidth(String const& text, float availableWidth) const;
        float computeNotificationHeight(Mosaic::NotificationData const& notification, float availableWidth) const;
        float computeToastHeight(ToastData const& toast, float availableWidth) const;

        // Overlay-specific rendering methods
        void renderOverlayHeader();
        void renderNotificationContent();
        void renderSingleNotificationInOverlay(NotificationData const& notification);

        // Notification change handling
        void onNotificationsChanged();

    public:
        NotificationPanel() = default;
        ~NotificationPanel() = default;

        // Non-copyable and non-movable
        MOSAIC_NON_COPYABLE_NON_MOVABLE(NotificationPanel)

        // Initialization
        void setNotificationService(NotificationService* service);

        // Panel state
        void show();
        void hide();
        void toggle();
        bool getVisible() const
        {
            return isVisible;
        }
        bool shouldRender() const
        {
            return isVisible;
        }

        // Panel configuration
        void setSize(ImVec2 const& size)
        {
            panelSize = size;
        }
        void setPosition(ImVec2 const& position)
        {
            panelPosition = position;
        }

        // Render as fixed overlay at bottom-right of main window
        void renderAsOverlay(ImGuiViewport const* viewport);

        // Toast notification rendering
        void renderToast(ImGuiViewport const* viewport);
        void showToastMessage(String const& message, NotificationType type = NotificationType::Info, String const& notificationId = "");
        void showToastMessage(String const& message, float durationSeconds, NotificationType type = NotificationType::Info, String const& notificationId = "");
        void showPersistentToast(String const& message, NotificationType type = NotificationType::Info, String const& notificationId = "");
        void showToast(String const& title, String const& message, float durationSeconds, NotificationType type = NotificationType::Info, String const& notificationId = "", bool persistent = false);
        void removeToastByNotificationId(String const& notificationId);
        void clearAllToasts();
        bool shouldShowToast() const;  // Check if toasts should be shown (not muted)
        void updateToast();

        // Configuration
        void setMaxVisibleNotifications(int count)
        {
            maxVisibleNotifications = count;
        }
        int getMaxVisibleNotifications() const
        {
            return maxVisibleNotifications;
        }

        // Selection and interaction
        void showAndSelectNotification(String const& notificationId);
        void selectNotification(String const& notificationId);
        void clearSelection();
    };

    /// @brief Simple notification icon/badge for embedding in status bars
    class NotificationStatusIndicator final
    {
    private:
        NotificationService* notificationService = nullptr;
        bool showBadge = true;
        bool useCompactMode = false;
        ImVec4 badgeColor = ImVec4(0.2f, 0.4f, 0.8f, 1.0f);

    public:
        NotificationStatusIndicator() = default;
        ~NotificationStatusIndicator() = default;

        // Non-copyable and non-movable
        MOSAIC_NON_COPYABLE_NON_MOVABLE(NotificationStatusIndicator)

        // Configuration
        void setNotificationService(NotificationService* service)
        {
            notificationService = service;
        }
        void setShowBadge(bool show)
        {
            showBadge = show;
        }
        void setCompactMode(bool compact)
        {
            useCompactMode = compact;
        }
        void setBadgeColor(ImVec4 const& color)
        {
            badgeColor = color;
        }

        // Rendering - returns true if clicked
        bool render();
    };
}
