#include "Mosaic/UI/NotificationPanel.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/SortedSet.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    void NotificationPanel::setNotificationService(NotificationService* service)
    {
        notificationService = service;

        if (notificationService)
        {
            notificationService->setNotificationsChangedCallback(
                [this]()
                {
                    onNotificationsChanged();
                });
        }
    }

    float NotificationPanel::computeNotificationHeight(NotificationData const& notification, float availableWidth) const
    {
        float height = notificationMinHeight;

        float const topPadding = 8.0f;
        float const bottomPadding = 10.0f;
        float const spacing = 4.0f;

        float contentLeftPadding = 12.0f; // after icon
        String iconText = getTypeIcon(notification.type);
        ImVec2 iconSize = ImGui::measureText(iconText);
        float contentLeft = iconSize.x + contentLeftPadding + 12.0f; // icon + spacing
        float contentWidth = std::max(0.0f, availableWidth - contentLeft - 20.0f);

        if (!notification.title.isEmpty())
        {
            ImVec2 wrappedSize = ImGui::measureText(notification.title, true, contentWidth);
            height = std::max(height, topPadding + wrappedSize.y + spacing);
        }

        if (!notification.message.isEmpty())
        {
            ImVec2 wrappedSize = ImGui::measureText(notification.message, true, contentWidth);
            height = std::max(height, topPadding + wrappedSize.y + spacing + 18.0f);
        }

        if (notification.hasProgress)
        {
            height += 18.0f;
        }

        if (!notification.actions.isEmpty())
        {
            height += 26.0f;
        }

        height += bottomPadding;
        return std::max(height, notificationMinHeight);
    }

    float NotificationPanel::computeToastHeight(ToastData const& toast, float availableWidth) const
    {
        float const minHeight = 64.0f;
        float const paddingY = 24.0f;
        float contentHeight = 0.0f;

        if (!toast.title.isEmpty())
        {
            ImVec2 titleSize = ImGui::measureText(toast.title, true, availableWidth);
            contentHeight += titleSize.y + 2.0f;
        }

        if (!toast.message.isEmpty())
        {
            ImVec2 wrappedSize = ImGui::measureText(toast.message, true, availableWidth);
            contentHeight += wrappedSize.y;
        }

        bool hasActions = false;
        if (!toast.notificationId.isEmpty() && notificationService)
        {
            NotificationData const* n = notificationService->findNotification(toast.notificationId);
            hasActions = (n && !n->actions.isEmpty());
        }

        if (hasActions)
        {
            ImGuiStyle const& style = ImGui::getStyle();
            float const buttonRowHeight = ImGui::GetFrameHeight();
            float const extraBottom = 8.0f;
            contentHeight += buttonRowHeight + style.ItemSpacing.y + extraBottom;
        }

        return std::max(minHeight, contentHeight + paddingY);
    }

    void NotificationPanel::show()
    {
        isVisible = true;
    }

    void NotificationPanel::hide()
    {
        isVisible = false;
    }

    void NotificationPanel::toggle()
    {
        isVisible = !isVisible;
    }

    ImVec4 NotificationPanel::getTypeColor(NotificationType type) const
    {
        switch (type)
        {
            case NotificationType::Info:
                return ImVec4(0.2f, 0.4f, 0.8f, 1.0f);
                
            case NotificationType::Warning:
                return ImVec4(0.9f, 0.7f, 0.2f, 1.0f);
                
            case NotificationType::Error:
                return ImVec4(0.8f, 0.2f, 0.2f, 1.0f);
                
            case NotificationType::Success:
                return ImVec4(0.2f, 0.7f, 0.3f, 1.0f);
                
            case NotificationType::Progress:
                return ImVec4(0.4f, 0.6f, 0.8f, 1.0f);
                
            default:
                MOSAIC_UNREACHABLE("UI");
                return ImVec4(0.5f, 0.5f, 0.5f, 1.0f);
        }
    }

    String NotificationPanel::getTypeIcon(NotificationType type) const
    {
        switch (type)
        {
            case NotificationType::Info:
                return "🔔";
                
            case NotificationType::Warning:
                return "⚠️";
                
            case NotificationType::Error:
                return "❌";
                
            case NotificationType::Success:
                return "✅";
                
            case NotificationType::Progress:
                return "⏳";
                
            default:
                MOSAIC_UNREACHABLE("UI");
                return "•";
        }
    }

    String NotificationPanel::truncateTextToWidth(String const& text, float availableWidth) const
    {
        if (text.isEmpty() || availableWidth <= 0.0f)
        {
            return text;
        }

        // Check if full text fits
        ImVec2 fullTextSize = ImGui::measureText(text);
        if (fullTextSize.x <= availableWidth)
        {
            return text;
        }

        // Calculate space needed for "..."
        ImVec2 ellipsisSize = ImGui::measureText("...");
        float availableForText = availableWidth - ellipsisSize.x;

        // Be less aggressive - if we have very little space, try to fit at least a few characters
        if (availableForText <= ellipsisSize.x * 0.5f)
        {
            // Try to fit at least 1-2 characters if possible
            ImVec2 singleCharSize = ImGui::measureText("A");
            if (availableWidth >= singleCharSize.x + ellipsisSize.x && !text.isEmpty())
            {
                // Find how many characters we can fit
                size_t charCount = 1;
                while (charCount < text.getCount())
                {
                    String testText = text.substring(0, charCount + 1);
                    ImVec2 testSize = ImGui::measureText(testText);

                    if (testSize.x + ellipsisSize.x > availableWidth)
                    {
                        break;
                    }
                    charCount++;
                }

                if (charCount > 0)
                {
                    return text.substring(0, charCount) + "...";
                }
            }

            return "...";
        }

        // Binary search for the maximum characters that fit
        size_t left = 0;
        size_t right = text.getCount();
        size_t bestFit = 0;

        while (left <= right && left < text.getCount())
        {
            size_t mid = (left + right) / 2;
            String testText = text.substring(0, mid);
            ImVec2 testSize = ImGui::measureText(testText);

            if (testSize.x <= availableForText)
            {
                bestFit = mid;
                left = mid + 1;
            }
            else
            {
                if (mid == 0)
                    break;
                right = mid - 1;
            }
        }

        if (bestFit == 0)
        {
            // Last resort: try to fit at least one character
            if (!text.isEmpty())
            {
                ImVec2 firstCharSize = ImGui::measureText(text.substring(0, 1));
                if (firstCharSize.x + ellipsisSize.x <= availableWidth)
                {
                    return text.substring(0, 1) + "...";
                }
            }

            return "...";
        }

        // Try to find a good word boundary near the cut point
        size_t cutPoint = bestFit;
        if (cutPoint < text.getCount() && cutPoint > 0)
        {
            // Look back for a space or punctuation to break at a word boundary
            size_t searchStart = std::max(static_cast<size_t>(0), cutPoint > 10 ? cutPoint - 10 : 0);

            for (size_t i = cutPoint; i > searchStart; --i)
            {
                if (text[i] == ' ' || text[i] == ',' || text[i] == '.' || text[i] == ';' || text[i] == ':')
                {
                    cutPoint = i;
                    break;
                }
            }
        }

        return text.substring(0, cutPoint) + "...";
    }

    bool NotificationStatusIndicator::render()
    {
        if (!notificationService)
        {
            return false;
        }

        size_t count = notificationService->getVisibleNotificationCount();
        bool hasNotifications = count > 0;

        if (!hasNotifications && !useCompactMode)
        {
            return false; // Don't render anything if no notifications
        }

        ImGui::pushID(static_cast<void*>(this));
        bool clicked = false;

        if (useCompactMode)
        {
            // Compact mode: square icon button that matches status bar height
            // Calculate square size based on status bar height (24px) with minimal padding
            constexpr float STATUS_BAR_HEIGHT = 24.0f;
            constexpr float ICON_SIZE = STATUS_BAR_HEIGHT - 4.0f; // Leave 2px padding on top/bottom

            // Style button to be perfectly square with minimal frame padding
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));           // Transparent background
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(1, 1, 1, 0.1f)); // Light hover effect
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(1, 1, 1, 0.2f));  // Active press effect
            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(2.0f, 2.0f));    // Minimal padding for square appearance

            if (hasNotifications)
            {
                ImGui::pushStyleColor(ImGui::Color::Text, badgeColor);
            }
            else
            {
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.5f, 0.5f, 0.5f, 0.7f));
            }

            String bellLabel = UI::Codicon::Bell;
            bellLabel += "##NotificationBell";
            clicked = ImGui::button(bellLabel, ImVec2(ICON_SIZE, ICON_SIZE));

            ImGui::popStyleVar(1);   // Pop FramePadding
            ImGui::popStyleColor(4); // Pop text color + 3 button colors

            if (hasNotifications && showBadge)
            {
                // Draw badge with count (position inside button bounds to avoid clipping)
                ImVec2 buttonMin = ImGui::GetItemRectMin();
                ImVec2 buttonMax = ImGui::GetItemRectMax();
                ImVec2 badgeCenter = ImVec2(buttonMax.x - 5.0f, buttonMin.y + 5.0f);

                String countText = StringUtilities::toString(count);

                // Scale down font for smaller badge text
                float originalScale = ImGui::GetFont()->Scale;
                ImGui::GetFont()->Scale *= 0.7f;
                ImGui::PushFont(ImGui::GetFont());

                ImVec2 textSize = ImGui::measureText(countText);
                float badgeRadius = std::max(textSize.x, textSize.y) * 0.45f + 2.5f;
                float maxRadius = (ICON_SIZE * 0.5f) - 1.0f;
                if (badgeRadius > maxRadius)
                    badgeRadius = maxRadius;

                ImGui::PopFont();
                ImGui::GetFont()->Scale = originalScale;

                ImU32 badgeColorU32 = ImGui::getColorU32(badgeColor);
                ImGui::GetWindowDrawList()->AddCircleFilled(badgeCenter, badgeRadius, badgeColorU32);

                // Use smaller font for badge text
                ImGui::GetFont()->Scale *= 0.7f;
                ImGui::PushFont(ImGui::GetFont());

                ImGui::GetWindowDrawList()->AddText(
                    ImVec2(badgeCenter.x - textSize.x * 0.5f, badgeCenter.y - textSize.y * 0.5f),
                    ImGui::getColorU32(ImVec4(1.0f, 1.0f, 1.0f, 1.0f)),
                    countText.asPointer());

                ImGui::PopFont();
                ImGui::GetFont()->Scale = originalScale;
            }
        }
        else
        {
            // Full mode: button with text
            String buttonText = hasNotifications ? "🔔 " + StringUtilities::toString(count) : "🔔";

            if (hasNotifications)
            {
                ImGui::pushStyleColor(ImGui::Color::Button, badgeColor);
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(badgeColor.x * 1.2f, badgeColor.y * 1.2f, badgeColor.z * 1.2f, badgeColor.w));
                String labelWithId = buttonText + "##NotificationBell";
                clicked = ImGui::button(labelWithId);
                ImGui::popStyleColor(2);
            }
        }

        ImGui::popID();
        return clicked;
    }

    void NotificationPanel::renderAsOverlay(ImGuiViewport const* viewport)
    {
        if (!notificationService)
        {
            return;
        }

        // Calculate panel dimensions based on notifications and their dynamic heights
        auto notifications = notificationService->getVisibleNotifications();
        bool hasNotifications = !notifications.isEmpty();

        float const overlayWidth = 400.0f;
        float const headerHeight = 50.0f;
        float const maxHeight = 500.0f; // Maximum height before scrolling

        float dynamicHeight = headerHeight; // Just header when no notifications
        if (hasNotifications)
        {
            float totalContentHeight = 0.0f;
            size_t visibleCount = std::min(notifications.getCount(), static_cast<size_t>(maxVisibleNotifications));
            float availableContentWidth = overlayWidth - 24.0f;

            for (size_t i = 0; i < visibleCount; ++i)
            {
                totalContentHeight += computeNotificationHeight(*notifications[i], availableContentWidth);
            }

            dynamicHeight = headerHeight + std::min(totalContentHeight, maxHeight);
        }

        ImVec2 const overlaySize(overlayWidth, dynamicHeight);
        float const marginFromRightEdge = 4.0f; // Very close to right edge
        float const marginFromBottom = 30.0f;   // Above status bar

        // Position aligned to bottom-right, above status bar
        ImVec2 const overlayPos(
            viewport->Pos.x + viewport->Size.x - overlaySize.x - marginFromRightEdge,
            viewport->Pos.y + viewport->Size.y - overlaySize.y - marginFromBottom);

        // Set next window properties
        ImGui::setNextWindowPos(overlayPos);
        ImGui::setNextWindowSize(overlaySize);

        // Window flags for fixed overlay
        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoTitleBar |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoCollapse |
                                         ImGui::WindowFlags::NoSavedSettings |
                                         ImGui::WindowFlags::NoDocking;

        // Style the popup with smaller rounded edges
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 6.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));
        ImGui::pushStyleColor(ImGui::Color::WindowBg, ImVec4(0.1f, 0.1f, 0.1f, 0.95f));

        if (ImGui::begin("##NotificationOverlay", nullptr, flags))
        {
            // Custom header
            renderOverlayHeader();

            // Only show content area if we have notifications
            if (hasNotifications)
            {
                // Calculate exact height for content area
                float availableHeight = ImGui::getContentSize().y;
                float totalContentHeight = 0.0f;
                for (auto const* n : notifications)
                {
                    totalContentHeight += computeNotificationHeight(*n, ImGui::getContentSize().x);
                }

                // For single notification, don't use scrolling child - render directly
                if (notifications.getCount() == 1)
                {
                    ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(0.0f, 0.0f));
                    renderNotificationContent();
                    ImGui::popStyleVar();
                }
                else
                {
                    // Create scrollable child window for multiple notifications
                    ImGui::WindowFlags childFlags = ImGui::WindowFlags::None;

                    if (totalContentHeight <= availableHeight)
                    {
                        childFlags |= ImGui::WindowFlags::NoScrollbar;
                    }

                    ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));
                    ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(0.0f, 0.0f));

                    if (ImGui::beginChild("NotificationScrollArea", ImVec2(0, availableHeight), ImGui::ChildFlags::None, childFlags))
                    {
                        renderNotificationContent();
                    }
                    ImGui::endChild();

                    ImGui::popStyleVar(2);
                }
            }
            else
            {
                // When no notifications, add minimal dummy to satisfy ImGui boundary requirements
                // after SetCursorScreenPos() call in renderOverlayHeader()
                ImGui::dummy(ImVec2(0.0f, 0.0f));
            }
        }
        ImGui::end();

        ImGui::popStyleColor();
        ImGui::popStyleVar(2);
    }

    void NotificationPanel::renderOverlayHeader()
    {
        // Draw header background
        ImVec2 headerMin = ImGui::GetCursorScreenPos();
        float const headerHeight = 50.0f;
        ImVec2 headerMax = ImVec2(headerMin.x + ImGui::getContentSize().x, headerMin.y + headerHeight);
        ImU32 headerBgColor = ImGui::getColorU32(ImVec4(0.15f, 0.15f, 0.15f, 1.0f));
        ImGui::GetWindowDrawList()->AddRectFilled(headerMin, headerMax, headerBgColor, 6.0f, ImDrawFlags_RoundCornersTop);

        // Calculate text vertical centering
        ImVec2 textSize = ImGui::measureText("Notifications");
        float const leftMargin = 16.0f;
        float const verticalCenter = headerMin.y + (headerHeight - textSize.y) * 0.5f;

        // Position title text vertically centered with left margin
        ImGui::setCursorScreenPos(ImVec2(headerMin.x + leftMargin, verticalCenter));
        ImGui::text("Notifications");

        // Get notification count - smaller number, positioned right after the title
        size_t notificationCount = notificationService ? notificationService->getVisibleNotificationCount() : 0;
        if (notificationCount > 0)
        {
            // Position count text right after the title text
            float countMargin = 8.0f;
            ImVec2 countPos = ImVec2(headerMin.x + leftMargin + textSize.x + countMargin, verticalCenter);

            // Make number smaller
            float originalScale = ImGui::GetFont()->Scale;
            ImGui::GetFont()->Scale *= 0.8f;
            ImGui::PushFont(ImGui::GetFont());

            ImVec2 countTextSize = ImGui::measureText("(999)"); // Estimate for alignment
            ImGui::setCursorScreenPos(ImVec2(countPos.x, verticalCenter + (textSize.y - countTextSize.y) * 0.5f));
            ImGui::textDisabledFormat("({})", notificationCount);

            ImGui::PopFont();
            ImGui::GetFont()->Scale = originalScale;
        }

        // Position buttons on the right side, vertically centered
        float const buttonSize = 24.0f;
        float const buttonSpacing = 6.0f;
        float const totalButtonWidth = (buttonSize * 3) + (buttonSpacing * 2); // 3 icon buttons
        float const rightMargin = 16.0f;

        // Calculate button vertical center position
        float buttonVerticalCenter = headerMin.y + (headerHeight - buttonSize) * 0.5f;
        float buttonStartX = headerMax.x - totalButtonWidth - rightMargin;

        // Style buttons with no background
        ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));           // Transparent
        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(1, 1, 1, 0.1f)); // Light overlay on hover
        ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(1, 1, 1, 0.2f));  // Slightly more overlay when pressed

        // Clear button
        ImGui::setCursorScreenPos(ImVec2(buttonStartX, buttonVerticalCenter));
        if (ImGui::button("🗑️", ImVec2(buttonSize, buttonSize)) && notificationService)
        {
            notificationService->dismissAllNotifications();
            clearAllToasts(); // Also clear all toasts when clearing all notifications
            hide();           // Close the panel after clearing
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Clear all notifications");
        }

        // Mute button
        ImGui::setCursorScreenPos(ImVec2(buttonStartX + buttonSize + buttonSpacing, buttonVerticalCenter));
        String muteIcon = isMuted ? "🔇" : "🔕";
        if (ImGui::button(muteIcon, ImVec2(buttonSize, buttonSize)))
        {
            isMuted = !isMuted;
            hide(); // Close the panel when muting/unmuting
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip(isMuted ? "Unmute notifications" : "Mute notifications");
        }

        // Close button
        ImGui::setCursorScreenPos(ImVec2(buttonStartX + (buttonSize + buttonSpacing) * 2, buttonVerticalCenter));
        if (ImGui::button("🔽", ImVec2(buttonSize, buttonSize)))
        {
            hide();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Close panel");
        }

        ImGui::popStyleColor(3);

        // Position cursor at end of header for content to start immediately
        ImGui::setCursorScreenPos(ImVec2(headerMin.x, headerMax.y));
    }

    void NotificationPanel::renderNotificationContent()
    {
        if (!notificationService)
        {
            return;
        }

        auto notifications = notificationService->getVisibleNotifications();

        // Create a scrollable child window for the notification items
        float const availableHeight = ImGui::getContentSize().y;
        ImGui::beginChild("NotificationItems", ImVec2(0, availableHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::None);

        // Render each notification in the scrollable area
        for (size_t i = 0; i < notifications.getCount(); ++i)
        {
            auto const* notification = notifications[i];

            ImGui::pushID(static_cast<int>(i));

            // If this is the selected notification and we should scroll to iter, do so
            if (shouldScrollToSelected && notification->id == selectedNotificationId)
            {
                ImGui::SetScrollHereY(0.5f); // Center the notification in the view
            }

            renderSingleNotificationInOverlay(*notification);
            ImGui::popID();

            // No spacing between notifications for tight layout
        }

        // Auto-scroll to bottom when new notifications are added or if already at bottom
        if (shouldScrollToBottom || (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f))
        {
            ImGui::SetScrollHereY(1.0f);
        }

        // Reset the flags after processing
        shouldScrollToBottom = false;
        shouldScrollToSelected = false; // Reset scroll flag but keep selection

        ImGui::endChild();
    }

    void NotificationPanel::renderSingleNotificationInOverlay(NotificationData const& notification)
    {
        // Get full available width and position
        ImVec2 const cursorPos = ImGui::GetCursorScreenPos();
        float const availableWidth = ImGui::getContentSize().x;

        // Container for the full notification area (dynamic height)
        ImVec2 const containerMin = cursorPos;
        float const computedNotifHeight = computeNotificationHeight(notification, availableWidth);
        ImVec2 const containerMax = ImVec2(containerMin.x + availableWidth, containerMin.y + computedNotifHeight);

        // Check for hover
        bool isHovered = ImGui::isMouseHoveringRect(containerMin, containerMax);

        // Draw background with hover effect - covers full width
        ImVec4 bgColorBase = ImVec4(0.12f, 0.12f, 0.12f, 0.9f);
        ImVec4 bgColorHover = ImVec4(0.18f, 0.18f, 0.18f, 0.95f);
        ImVec4 bgColor = isHovered ? bgColorHover : bgColorBase;
        ImU32 bgColorU32 = ImGui::getColorU32(bgColor);
        ImGui::GetWindowDrawList()->AddRectFilled(containerMin, containerMax, bgColorU32, 4.0f);

        // Check if this notification is selected
        bool isSelected = (notification.id == selectedNotificationId);

        // Handle click on notification to select iter
        if (isHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left))
        {
            selectNotification(notification.id);
        }

        // Add border - selected notification gets priority over hover
        if (isSelected)
        {
            // Thin blue border for selected notification
            ImU32 selectedBorderColor = ImGui::getColorU32(ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
            ImGui::GetWindowDrawList()->AddRect(containerMin, containerMax, selectedBorderColor, 4.0f, 0, 1.5f);
        }
        else if (isHovered)
        {
            // Subtle border on hover
            ImU32 borderColor = ImGui::getColorU32(ImVec4(0.4f, 0.4f, 0.4f, 0.6f));
            ImGui::GetWindowDrawList()->AddRect(containerMin, containerMax, borderColor, 4.0f, 0, 1.0f);
        }

        // Set up layout with padding
        float const leftPadding = 12.0f;
        float const rightPadding = 12.0f;
        float const topPadding = 8.0f;

        // Close button at top right (if dismissible and cancellable for progress notifications)
        bool showCloseButton = notification.dismissible;

        // For progress notifications, only show close button if they have a cancel callback
        if (notification.hasProgress && notification.type == NotificationType::Progress)
        {
            showCloseButton = showCloseButton && (notification.cancelCallback != nullptr);
        }

        if (showCloseButton)
        {
            // Calculate button size based on emoji text size with small padding
            ImVec2 emojiSize = ImGui::measureText("❌");
            float const buttonPadding = 2.0f;
            ImVec2 closeButtonSize = ImVec2(emojiSize.x + buttonPadding * 2, emojiSize.y + buttonPadding * 2);
            ImVec2 closeButtonPos = ImVec2(containerMax.x - closeButtonSize.x - rightPadding, containerMin.y + topPadding);

            ImGui::setCursorScreenPos(closeButtonPos);
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(1, 0, 0, 0.3f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(1, 0, 0, 0.5f));

            if (ImGui::button("❌", closeButtonSize) && notificationService)
            {
                // Use cancelNotification for progress notifications to trigger cancel callback
                if (notification.hasProgress && notification.type == NotificationType::Progress)
                {
                    notificationService->cancelNotification(notification.id);
                    // No toast message needed - notification will show "Task Cancelled" and auto-hide
                }
                else
                {
                    notificationService->dismissNotification(notification.id);
                }
            }

            ImGui::popStyleColor(3);
        }

        // Icon positioning
        ImVec2 iconPos = ImVec2(containerMin.x + leftPadding, containerMin.y + topPadding);
        ImGui::setCursorScreenPos(iconPos);

        ImVec4 typeColor = getTypeColor(notification.type);
        String iconText = getTypeIcon(notification.type);

        ImGui::pushStyleColor(ImGui::Color::Text, typeColor);
        ImGui::text(iconText);
        ImGui::popStyleColor();

        // Calculate icon width for content positioning
        ImVec2 iconSize = ImGui::measureText(iconText);

        // Content area positioning - always reserve space for close button for consistent layout
        float contentLeft = iconPos.x + iconSize.x + 12.0f; // Icon + spacing

        // Always calculate space for close button to maintain consistent layout
        ImVec2 emojiSize = ImGui::measureText("❌");
        float const buttonPadding = 2.0f;
        float closeButtonWidth = emojiSize.x + buttonPadding * 2;
        float contentRight = containerMax.x - closeButtonWidth - rightPadding;

        float contentWidth = contentRight - contentLeft;

        ImVec2 contentPos = ImVec2(contentLeft, containerMin.y + topPadding);
        ImGui::setCursorScreenPos(contentPos);

        // Title
        if (!notification.title.isEmpty())
        {
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

            // Calculate how many lines the title would take if wrapped
            float lineHeight = ImGui::GetTextLineHeight();
            ImVec2 wrappedSize = ImGui::measureText(notification.title, true, contentWidth);
            int wrappedLines = static_cast<int>(std::ceil(wrappedSize.y / lineHeight));

            // Allow up to 2 lines for title wrapping
            int maxTitleLines = 2;
            bool shouldWrap = wrappedLines <= maxTitleLines;
            bool needsTooltip = false;

            if (shouldWrap)
            {
                // Use text wrapping for titles that fit within reasonable line count
                ImGui::PushTextWrapPos(contentLeft + contentWidth);
                ImGui::textWrapped(notification.title);
                ImGui::PopTextWrapPos();
                // Only show tooltip if text actually spans multiple lines
                needsTooltip = (wrappedLines > 1);
            }
            else
            {
                // Fall back to truncation for very long titles
                String truncatedTitle = truncateTextToWidth(notification.title, contentWidth);
                ImGui::text(truncatedTitle);
                // Show tooltip only if text was actually truncated
                needsTooltip = (truncatedTitle != notification.title);
            }

            // Show tooltip only if text was actually truncated or wrapped to multiple lines
            if (needsTooltip && ImGui::isItemHovered())
            {
                ImGui::beginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f); // Wrap tooltip at reasonable width
                ImGui::text(notification.title);
                ImGui::PopTextWrapPos();
                ImGui::endTooltip();
            }

            ImGui::popStyleColor();
        }

        // Message below title
        if (!notification.message.isEmpty())
        {
            if (!notification.title.isEmpty())
            {
                ImGui::setCursorScreenPos(ImVec2(contentLeft, ImGui::GetCursorScreenPos().y + 2.0f));
            }

            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.8f, 0.8f, 0.8f, 1.0f));

            // Calculate available height for message
            float currentY = ImGui::GetCursorScreenPos().y;
            float bottomY = containerMax.y;
            if (notification.hasProgress)
            {
                bottomY -= 24.0f; // Reserve space for progress bar
            }
            bottomY -= topPadding; // Bottom padding

            float availableHeight = bottomY - currentY;
            float lineHeight = ImGui::GetTextLineHeight();
            int maxLines = static_cast<int>(availableHeight / lineHeight);

            if (maxLines < 1)
            {
                maxLines = 1; // Always show at least one line
            }

            // Check if message needs truncation
            ImGui::PushTextWrapPos(contentLeft + contentWidth);
            ImVec2 messageSize = ImGui::measureText(notification.message, true, contentWidth);
            ImGui::PopTextWrapPos();

            int actualLines = static_cast<int>(std::ceil(messageSize.y / lineHeight));
            bool needsTruncation = actualLines > maxLines;

            String displayMessage = notification.message;
            if (needsTruncation)
            {
                // More accurate approach: binary search for maximum text that fits within available lines
                size_t left = 0;
                size_t right = notification.message.getCount();
                size_t bestFit = notification.message.getCount();

                while (left <= right && left < notification.message.getCount())
                {
                    size_t mid = (left + right) / 2;
                    String testText = notification.message.substring(0, mid) + "...";

                    // Test if this text fits within the available space
                    ImGui::PushTextWrapPos(contentLeft + contentWidth);
                    ImVec2 testSize = ImGui::measureText(testText, true, contentWidth);
                    ImGui::PopTextWrapPos();

                    if (testSize.y <= availableHeight)
                    {
                        bestFit = mid;
                        left = mid + 1;
                    }
                    else
                    {
                        if (mid == 0)
                            break;
                        right = mid - 1;
                    }
                }

                if (bestFit < notification.message.getCount())
                {
                    // Find a good word boundary near the cut point
                    size_t breakPoint = bestFit;
                    size_t searchStart = bestFit > 20 ? bestFit - 20 : 0;

                    // Look backwards for word boundary
                    for (size_t i = bestFit; i > searchStart; --i)
                    {
                        if (i > 0 && (notification.message[i] == ' ' || notification.message[i] == '\n' ||
                                      notification.message[i] == ',' || notification.message[i] == '.' ||
                                      notification.message[i] == ';' || notification.message[i] == ':'))
                        {
                            breakPoint = i;
                            break;
                        }
                    }

                    // If we couldn't find a good word boundary, use the character boundary
                    // but ensure we show at least 50% of what we calculated could fit
                    if (breakPoint < bestFit * 0.5f)
                    {
                        breakPoint = bestFit;
                    }

                    // Ensure we always show at least some text (minimum 10 characters or end of message)
                    if (breakPoint < 10 && notification.message.getCount() > 10)
                    {
                        breakPoint = 10;
                    }

                    displayMessage = notification.message.substring(0, breakPoint) + "...";
                }
            }

            // Render message with wrapping (codicon text support)
            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + contentWidth);
            ImGui::text(displayMessage);
            ImGui::PopTextWrapPos();

            // Show tooltip if text was truncated
            if (needsTruncation && ImGui::isItemHovered())
            {
                ImGui::beginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::GetFontSize() * 35.0f);
                ImGui::text(notification.message);
                ImGui::PopTextWrapPos();
                ImGui::endTooltip();
            }

            ImGui::popStyleColor();
        }

        // Render action buttons if any
        if (!notification.actions.isEmpty())
        {
            float const buttonHeight = 22.0f;
            float const buttonSpacing = 6.0f;

            float buttonsY = notification.hasProgress ? (containerMax.y - buttonHeight - 22.0f) : (containerMax.y - buttonHeight - 8.0f);
            float x = contentRight;

            bool actionClicked = false;
            NotificationData::NotificationActionCallback pendingCallback;
            String targetNotificationId = notification.id;

            for (auto iter = notification.actions.rbegin(); iter != notification.actions.rend(); ++iter)
            {
                String labelCopy = iter->label;
                ImVec2 labelSize = ImGui::measureText(labelCopy);
                float const horizontalPadding = 10.0f;
                ImVec2 size = ImVec2(labelSize.x + horizontalPadding * 2.0f, buttonHeight);
                x -= size.x;

                ImGui::setCursorScreenPos(ImVec2(x, buttonsY));

                if (iter->isPrimary)
                {
                    ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.2f, 0.6f, 1.0f, 0.8f));
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.15f, 0.5f, 0.9f, 1.0f));
                }

                String buttonId = labelCopy + "##" + iter->id;
                bool clicked = ImGui::button(buttonId, size);

                if (iter->isPrimary)
                {
                    ImGui::popStyleColor(3);
                }

                if (clicked)
                {
                    actionClicked = true;
                    pendingCallback = iter->callback;
                    // Stop iterating to avoid using invalidated iterators if state changes
                    break;
                }

                x -= buttonSpacing;
            }

            if (actionClicked)
            {
                if (pendingCallback)
                {
                    pendingCallback(targetNotificationId);
                }
                if (notificationService)
                {
                    notificationService->dismissNotification(targetNotificationId);
                }
                removeToastByNotificationId(targetNotificationId);
            }
        }

        // Progress bar for progress notifications
        if (notification.hasProgress)
        {
            ImVec2 progressPos = ImVec2(contentLeft, containerMax.y - 16.0f);
            ImGui::setCursorScreenPos(progressPos);

            if (notification.isIndeterminate)
            {
                // Indeterminate progress - show animated sliding bar
                float progressBarWidth = contentWidth; // Use full width since no text label needed
                float progressBarHeight = 8.0f;

                // Create animated sliding effect
                auto now = std::chrono::steady_clock::now();
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - notification.createdTime).count();
                float animationTime = (elapsed % 2000) / 2000.0f; // 2 second cycle

                // Create sliding wave effect
                float wavePosition = animationTime;
                float waveWidth = 0.3f; // 30% of the bar width

                // Draw background
                ImVec2 progressMin = ImGui::GetCursorScreenPos();
                ImVec2 progressMax = ImVec2(progressMin.x + progressBarWidth, progressMin.y + progressBarHeight);
                ImU32 bgColor = ImGui::getColorU32(ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
                ImGui::GetWindowDrawList()->AddRectFilled(progressMin, progressMax, bgColor, 2.0f);

                // Draw animated wave
                float waveStart = wavePosition * (1.0f + waveWidth) - waveWidth;
                float waveEnd = waveStart + waveWidth;

                if (waveEnd > 0.0f && waveStart < 1.0f)
                {
                    float clampedStart = std::max(0.0f, waveStart);
                    float clampedEnd = std::min(1.0f, waveEnd);

                    ImVec2 waveMin = ImVec2(progressMin.x + clampedStart * progressBarWidth, progressMin.y);
                    ImVec2 waveMax = ImVec2(progressMin.x + clampedEnd * progressBarWidth, progressMax.y);

                    ImU32 waveColor = ImGui::getColorU32(ImVec4(0.4f, 0.6f, 0.8f, 0.8f));
                    ImGui::GetWindowDrawList()->AddRectFilled(waveMin, waveMax, waveColor, 2.0f);
                }

                // Move cursor past the progress bar
                ImGui::dummy(ImVec2(progressBarWidth, progressBarHeight));
            }
            else
            {
                // Determinate progress - show normal progress bar with percentage
                String percentText = StringUtilities::toString(static_cast<int>(notification.progress * 100)) + "%";
                ImVec2 percentSize = ImGui::measureText(percentText);
                float percentSpacing = 12.0f; // Increased margin
                float progressBarWidth = contentWidth - percentSize.x - percentSpacing;

                // Render progress bar without overlay text
                ImGui::ProgressBar(notification.progress, ImVec2(progressBarWidth, 8.0f), "");

                // Render percentage text to the right, properly centered
                ImGui::sameLine();
                float progressBarHeight = 8.0f;
                float textHeight = percentSize.y;
                float verticalOffset = (progressBarHeight - textHeight) * 0.5f - 3.5f; // Move up more

                // Add more horizontal spacing and move text up
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8.0f); // Move right more
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() + verticalOffset);
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.7f, 0.7f, 0.7f, 1.0f));
                ImGui::text(percentText);
                ImGui::popStyleColor();
            }
        }

        // Custom content
        if (notification.customRender)
        {
            notification.customRender();
        }

        // Context menu on right-click
        if (isHovered && ImGui::isMouseClicked(ImGui::MouseButton::Right))
        {
            ImGui::openPopup("NotificationContextMenu");
        }

        if (ImGui::beginPopup("NotificationContextMenu"))
        {
            // Copy notification text
            if (ImGui::menuItem("📋 Copy"))
            {
                // Build text to copy: Title + Message
                String textToCopy = notification.title;
                if (!notification.message.isEmpty())
                {
                    if (!textToCopy.isEmpty())
                    {
                        textToCopy += "\n";
                    }
                    textToCopy += notification.message;
                }

                if (!textToCopy.isEmpty())
                {
                    auto& systemService = getService<SystemService>();
                    systemService.copyToClipboard(textToCopy);
                }
            }

            ImGui::endPopup();
        }

        // Ensure window boundaries are properly extended after manual positioning
        ImGui::setCursorScreenPos(ImVec2(containerMin.x, containerMax.y));
        ImGui::dummy(ImVec2(availableWidth, 0.0f));
    }

    void NotificationPanel::showToastMessage(String const& message, NotificationType type, String const& notificationId)
    {
        showToast("", message, 2.0f, type, notificationId, false);
    }

    void NotificationPanel::showToastMessage(String const& message, float durationSeconds, NotificationType type, String const& notificationId)
    {
        showToast("", message, durationSeconds, type, notificationId, false);
    }

    void NotificationPanel::showPersistentToast(String const& message, NotificationType type, String const& notificationId)
    {
        showToast("", message, std::numeric_limits<float>::infinity(), type, notificationId, true);
    }

    void NotificationPanel::showToast(String const& title, String const& message, float durationSeconds, NotificationType type, String const& notificationId, bool persistent)
    {
        ToastData toast;
        toast.title = title;
        toast.message = message;
        toast.notificationId = notificationId;
        toast.type = type;
        toast.duration = durationSeconds;
        toast.isPersistent = persistent;
        toast.dismissible = persistent;
        toastQueue.append(toast);
    }

    void NotificationPanel::removeToastByNotificationId(String const& notificationId)
    {
        if (notificationId.isEmpty())
        {
            return; // Don't remove toasts without notification IDs (manual toasts)
        }

        for (auto it = toastQueue.begin(); it != toastQueue.end();)
        {
            if (it->notificationId == notificationId)
            {
                auto nextIt = it;
                ++nextIt;
                // erase single element by range [it, nextIt)
                toastQueue.stdDeque().erase(it, nextIt);
                it = nextIt;
            }
            else
            {
                ++it;
            }
        }
    }

    void NotificationPanel::clearAllToasts()
    {
        toastQueue.removeAll();
    }

    bool NotificationPanel::shouldShowToast() const
    {
        return !isMuted;
    }

    void NotificationPanel::updateToast()
    {
        if (toastQueue.isEmpty())
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        float const toastHeight = 64.0f;
        float const toastSpacing = 8.0f;
        float const fadeOutDuration = 0.4f; // Duration of fade-out phase

        // First pass: Activate toasts up to the visible limit
        int activeCount = 0;
        for (auto& toast : toastQueue)
        {
            if (activeCount >= maxVisibleToasts)
            {
                break; // Don't activate more than the visible limit
            }

            if (!toast.isActive)
            {
                // Activate this toast
                toast.isActive = true;
                toast.startTime = now;
                toast.targetY = activeCount * (toastHeight + toastSpacing);
                toast.currentY = toast.targetY; // Start at target position
                toast.isAnimating = false;
                toast.isDisappearing = false;
            }

            if (toast.isActive && !toast.isDisappearing)
            {
                activeCount++; // Only count non-disappearing toasts for positioning
            }
        }

        activeCount = 0;

        // Now update positions for all active toasts
        int visibleIndex = 0;
        for (auto& toast : toastQueue)
        {
            if (!toast.isActive)
            {
                break; // Only process active toasts
            }

            if (toast.isDisappearing)
            {
                // Disappearing toasts don't move, but we still need to update their animations
                if (toast.isAnimating)
                {
                    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - toast.animationStartTime).count() / 1000.0f;

                    if (elapsed >= toastAnimationDuration)
                    {
                        toast.currentY = toast.targetY;
                        toast.isAnimating = false;
                    }
                    else
                    {
                        float progress = elapsed / toastAnimationDuration;
                        progress = 1.0f - (1.0f - progress) * (1.0f - progress);
                        toast.currentY = toast.animationStartY + (toast.targetY - toast.animationStartY) * progress;
                    }
                }
                continue; // Don't update position for disappearing toasts
            }

            float newTargetY = visibleIndex * (toastHeight + toastSpacing);

            // Check if position needs to change
            if (std::abs(toast.targetY - newTargetY) > 0.1f) // Use small epsilon for float comparison
            {
                bool isMovingUp = newTargetY < toast.targetY; // Moving to a smaller Y means moving up
                toast.targetY = newTargetY;

                if (!toast.isAnimating)
                {
                    // Start new animation from current position
                    toast.isAnimating = true;
                    toast.animationStartTime = now;
                    toast.animationStartY = toast.currentY;
                }
                else
                {
                    // Already animating, update the animation with new target
                    // Keep the current position as starting point for smooth transition
                    toast.animationStartTime = now;
                    toast.animationStartY = toast.currentY;
                }

                // FULLY RESET TIMER when sliding up - with staggered timing
                if (isMovingUp)
                {
                    // Stagger timer resets for natural top-to-bottom expiration order:
                    // - Position 0 (top) expires FIRST, so gets LESS remaining time
                    // - Position 1 expires SECOND, so gets MORE remaining time than position 0
                    // Higher positions get progressively MORE time so they expire later
                    float timeAdvantage = (2 - visibleIndex) * 0.2f; // Position 0 gets least time, higher positions get more
                    auto staggeredTime = now - std::chrono::milliseconds(static_cast<int>(timeAdvantage * 1000));
                    toast.startTime = staggeredTime;
                    toast.isDisappearing = false; // Make sure iter's not marked as disappearing
                }
                toast.isNewToast = false; // Not a new toast, just repositioned - no horizontal slide
            }

            // Update animation for non-disappearing toasts
            if (toast.isAnimating)
            {
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - toast.animationStartTime).count() / 1000.0f;
                if (elapsed >= toastAnimationDuration)
                {
                    // Animation complete
                    toast.currentY = toast.targetY;
                    toast.isAnimating = false;
                }
                else
                {
                    // Smooth animation (ease-out)
                    float progress = elapsed / toastAnimationDuration;
                    progress = 1.0f - (1.0f - progress) * (1.0f - progress); // Ease-out quadratic

                    // Animate from stored start position to target position
                    toast.currentY = toast.animationStartY + (toast.targetY - toast.animationStartY) * progress;
                }
            }

            visibleIndex++;
        }

        // Third pass: Mark toasts as disappearing AFTER position updates
        for (auto& toast : toastQueue)
        {
            if (toast.isActive && !toast.isDisappearing)
            {
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - toast.startTime).count() / 1000.0f;
                bool hasActions = false;
                if (!toast.notificationId.isEmpty() && notificationService)
                {
                    auto const* n = notificationService->findNotification(toast.notificationId);
                    hasActions = (n && !n->actions.isEmpty());
                }
                if (!hasActions && !std::isinf(toast.duration) && elapsed > toast.duration - fadeOutDuration)
                {
                    toast.isDisappearing = true; // Lock in disappearing state - no more movement
                    toast.isAnimating = false;   // Stop any ongoing animation
                }
            }
        }

        // Fourth pass: Remove expired toasts
        while (!toastQueue.isEmpty())
        {
            ToastData& frontToast = toastQueue.front();
            if (frontToast.isActive)
            {
                auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - frontToast.startTime).count() / 1000.0f;
                if (!std::isinf(frontToast.duration) && elapsed >= frontToast.duration)
                {
                    bool hasActions = false;

                    if (!frontToast.notificationId.isEmpty() && notificationService)
                    {
                        auto const* n = notificationService->findNotification(frontToast.notificationId);
                        hasActions = (n && !n->actions.isEmpty());
                    }

                    if (hasActions)
                    {
                        break;
                    }
                    toastQueue.popFront(); // Remove expired toast
                    // This will trigger position updates in the next frame
                }
                else
                {
                    break; // Front toast is still active
                }
            }
            else
            {
                break; // Front toast is not active yet
            }
        }
    }

    void NotificationPanel::onNotificationsChanged()
    {
        if (!notificationService)
        {
            return;
        }

        auto notifications = notificationService->getVisibleNotifications();
        size_t currentCount = notifications.getCount();

        // Build set of current notification IDs for cleanup logic
        SortedSet<String> currentNotificationIds;
        for (auto const* notification : notifications)
        {
            currentNotificationIds.insert(notification->id);
        }

        // Remove toasts for notifications that are no longer present
        Vector<String> toastsToRemove;
        for (auto const& toast : toastQueue)
        {
            if (!toast.notificationId.isEmpty() &&
                currentNotificationIds.find(toast.notificationId) == currentNotificationIds.end())
            {
                toastsToRemove.append(toast.notificationId);
            }
        }

        for (auto const& notificationId : toastsToRemove)
        {
            removeToastByNotificationId(notificationId);
        }

        // Only show toast for NEW notifications (when count increases), not updates
        bool hasNewNotification = currentCount > lastNotificationCount;
        lastNotificationCount = currentCount;

        // Auto-scroll to bottom when new notifications are added (even if panel is open)
        if (hasNewNotification)
        {
            shouldScrollToBottom = true;
        }

        // If panel is closed and we have a NEW notification and toasts are enabled, show toast for the most recent one
        if (!isVisible && hasNewNotification && !notifications.isEmpty() && shouldShowToast())
        {
            // Show toast for the most recent notification (last in the list)
            auto const* mostRecent = notifications.back();
            if (!mostRecent->actions.isEmpty())
            {
                showToast(mostRecent->title, mostRecent->message, std::numeric_limits<float>::infinity(), mostRecent->type, mostRecent->id, true);
                auto& systemService = getService<SystemService>();
                systemService.requestUserAttention(false);
            }
            else
            {
                showToast(mostRecent->title, mostRecent->message, 2.0f, mostRecent->type, mostRecent->id, false);
            }
        }
    }

    void NotificationPanel::renderToast(ImGuiViewport const* viewport)
    {
        if (toastQueue.isEmpty())
        {
            return;
        }

        // Toast dimensions and layout (match notification item width)
        ImVec2 const toastSize(400.0f, 64.0f);
        float const marginFromEdge = 20.0f;
        float const marginFromTop = 60.0f; // Below menu bar

        // Calculate base position (top-right of screen)
        ImVec2 const basePos(
            viewport->Pos.x + viewport->Size.x - toastSize.x - marginFromEdge,
            viewport->Pos.y + marginFromTop);

        // Render all active toasts
        int stackIndex = 0;
        for (auto const& toast : toastQueue)
        {
            if (!toast.isActive)
            {
                continue; // Skip inactive toasts
            }

            // Use animated position for smooth transitions
            ImVec2 toastPos = ImVec2(
                basePos.x,
                basePos.y + toast.currentY);

            // Calculate fade and slide effect based on time
            auto now = std::chrono::steady_clock::now();
            float elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - toast.startTime).count() / 1000.0f;
            bool hasActions = false;
            if (!toast.notificationId.isEmpty() && notificationService)
            {
                NotificationData const* n = notificationService->findNotification(toast.notificationId);
                hasActions = (n && !n->actions.isEmpty());
            }
            float alpha = 1.0f;
            float slideOffset = 0.0f;

            if (toast.isNewToast)
            {
                // New toast: slide in from right and fade in during first 0.3 seconds
                if (elapsed < 0.3f)
                {
                    float progress = elapsed / 0.3f;
                    alpha = progress;
                    slideOffset = (1.0f - progress) * 50.0f; // Slide from 50px to the right
                }
                else
                {
                    // Mark as no longer new after slide-in completes
                    const_cast<ToastData&>(toast).isNewToast = false;

                    // Check if we should fade out
                    if (!hasActions && elapsed > toast.duration - 0.4f)
                    {
                        float progress = (toast.duration - elapsed) / 0.4f;
                        alpha = progress;
                        slideOffset = (1.0f - progress) * 30.0f; // Slide out to the right
                    }
                }
            }
            else
            {
                // Repositioned toast: just fade in/out, no horizontal sliding
                if (elapsed < 0.3f)
                {
                    float progress = elapsed / 0.3f;
                    alpha = progress; // Fade in only
                }
                else if (!hasActions && elapsed > toast.duration - 0.4f)
                {
                    float progress = (toast.duration - elapsed) / 0.4f;
                    alpha = progress; // Fade out only
                }
            }

            alpha = std::clamp(alpha, 0.0f, 1.0f);

            // Apply slide offset to position
            ImVec2 finalPos = ImVec2(toastPos.x + slideOffset, toastPos.y);

            // Set toast window properties
            ImGui::setNextWindowPos(finalPos);
            // Compute dynamic height for toast based on text
            float computedToastHeight = computeToastHeight(toast, toastSize.x - 60.0f);
            ImGui::setNextWindowSize(ImVec2(toastSize.x, computedToastHeight));

            ImGui::WindowFlags const flags = ImGui::WindowFlags::NoTitleBar |
                                             ImGui::WindowFlags::NoResize |
                                             ImGui::WindowFlags::NoMove |
                                             ImGui::WindowFlags::NoCollapse |
                                             ImGui::WindowFlags::NoSavedSettings |
                                             ImGui::WindowFlags::NoDocking |
                                             ImGui::WindowFlags::NoScrollbar |
                                             ImGui::WindowFlags::NoScrollWithMouse |
                                             ImGui::WindowFlags::NoFocusOnAppearing |
                                             ImGui::WindowFlags::NoNavFocus;

            // Style the toast to look like a system notification
            ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 10.0f);
            ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(16.0f, 12.0f));
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(12.0f, 6.0f));
            ImGui::pushStyleVar(ImGui::StyleVar::WindowBorderSize, 1.0f);

            // macOS-like dark notification background
            ImGui::pushStyleColor(ImGui::Color::WindowBg, ImVec4(0.12f, 0.12f, 0.12f, 0.95f * alpha));
            ImGui::pushStyleColor(ImGui::Color::Border, ImVec4(0.3f, 0.3f, 0.3f, 0.5f * alpha));

            // Create unique window ID for each toast
            String windowId = "##NotificationToast" + StringUtilities::toString(stackIndex);
            if (ImGui::begin(windowId, nullptr, flags))
            {
                // Dismiss button (top-right) for persistent toasts
                if (toast.isPersistent && toast.dismissible)
                {
                    ImVec2 restoreCursor = ImGui::GetCursorScreenPos();
                    ImVec2 winPos = ImGui::GetWindowPos();
                    ImVec2 winSize = ImGui::GetWindowSize();
                    float const buttonSize = 22.0f;
                    float const margin = 6.0f;
                    ImVec2 btnPos = ImVec2(winPos.x + winSize.x - buttonSize - margin, winPos.y + margin);
                    ImGui::setCursorScreenPos(btnPos);

                    if (ImGui::button("✖", ImVec2(buttonSize, buttonSize)))
                    {
                        if (!toast.notificationId.isEmpty())
                        {
                            removeToastByNotificationId(toast.notificationId);

                            if (notificationService)
                            {
                                notificationService->dismissNotification(toast.notificationId);
                            }
                        }
                        else
                        {
                            for (auto it2 = toastQueue.begin(); it2 != toastQueue.end(); ++it2)
                            {
                                if (it2->isActive && it2->message == toast.message)
                                {
                                    auto nextIt = it2;
                                    ++nextIt;
                                    toastQueue.stdDeque().erase(it2, nextIt);
                                    break;
                                }
                            }
                        }
                    }
                    ImGui::setCursorScreenPos(restoreCursor);
                }

                // Icon on the left using centralized icon system
                ImVec4 iconColor = getTypeColor(toast.type);
                iconColor.w *= alpha; // Apply fade alpha to icon color
                ImGui::pushStyleColor(ImGui::Color::Text, iconColor);
                String icon = getTypeIcon(toast.type);
                ImGui::text(icon);
                ImGui::popStyleColor();

                ImGui::sameLine();

                // Message content styled similar to notifications (title + description)
                ImGui::beginGroup();
                {
                    // Calculate available width for text (toast width - icon - padding)
                    float availableWidth = toastSize.x - 60.0f;
                    bool toastHasActions = false;
                    float actionBlockHeight = 0.0f;

                    if (!toast.notificationId.isEmpty() && notificationService)
                    {
                        auto const* nForHeight = notificationService->findNotification(toast.notificationId);
                        if (nForHeight != nullptr)
                        {
                            toastHasActions = !nForHeight->actions.isEmpty();

                            if (toastHasActions)
                            {
                                actionBlockHeight = ImGui::GetFrameHeight() + ImGui::getStyle().ItemSpacing.y + 8.0f;
                            }
                        }
                    }

                    if (!toast.title.isEmpty())
                    {
                        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, alpha));
                        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + availableWidth);
                        ImGui::textWrapped(toast.title);
                        ImGui::PopTextWrapPos();
                        ImGui::popStyleColor();
                    }

                    ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.95f, 0.95f, 0.95f, alpha));
                    ImGui::PushFont(nullptr); // Use default font for clean look

                    float availableHeight = computedToastHeight - 24.0f - actionBlockHeight; // Reserve space for buttons
                    float lineHeight = ImGui::GetTextLineHeight();
                    int maxLines = static_cast<int>(availableHeight / lineHeight);

                    if (maxLines < 1)
                        maxLines = 1;

                    // Check if message needs truncation for height
                    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + availableWidth);
                    ImVec2 messageSize = ImGui::measureText(toast.message, true, availableWidth);
                    ImGui::PopTextWrapPos();

                    int actualLines = static_cast<int>(std::ceil(messageSize.y / lineHeight));
                    bool needsTruncation = actualLines > maxLines;

                    String displayMessage = toast.message;

                    if (needsTruncation)
                    {
                        // More accurate approach: binary search for maximum text that fits within available lines
                        size_t left = 0;
                        size_t right = toast.message.getCount();
                        size_t bestFit = toast.message.getCount();

                        while (left <= right && left < toast.message.getCount())
                        {
                            size_t mid = (left + right) / 2;
                            String testText = toast.message.substring(0, mid) + "...";

                            // Test if this text fits within the available space
                            ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + availableWidth);
                            ImVec2 testSize = ImGui::measureText(testText, true, availableWidth);
                            ImGui::PopTextWrapPos();

                            if (testSize.y <= availableHeight)
                            {
                                bestFit = mid;
                                left = mid + 1;
                            }
                            else
                            {
                                if (mid == 0)
                                    break;
                                right = mid - 1;
                            }
                        }

                        if (bestFit < toast.message.getCount())
                        {
                            // Find a good word boundary near the cut point
                            size_t breakPoint = bestFit;
                            size_t searchStart = bestFit > 20 ? bestFit - 20 : 0;

                            // Look backwards for word boundary
                            for (size_t i = bestFit; i > searchStart; --i)
                            {
                                if (i > 0 && (toast.message[i] == ' ' || toast.message[i] == '\n' ||
                                              toast.message[i] == ',' || toast.message[i] == '.' ||
                                              toast.message[i] == ';' || toast.message[i] == ':'))
                                {
                                    breakPoint = i;
                                    break;
                                }
                            }

                            // If we couldn't find a good word boundary, use the character boundary
                            // but ensure we show at least 50% of what we calculated could fit
                            if (breakPoint < bestFit * 0.5f)
                            {
                                breakPoint = bestFit;
                            }

                            // Ensure we always show at least some text (minimum 10 characters or end of message)
                            if (breakPoint < 10 && toast.message.getCount() > 10)
                            {
                                breakPoint = 10;
                            }

                            displayMessage = toast.message.substring(0, breakPoint) + "...";
                        }
                    }

                    // Word wrap the message (codicon text support)
                    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + availableWidth);
                    ImGui::text(displayMessage);
                    ImGui::PopTextWrapPos();

                    // Show tooltip if text was truncated
                    if (needsTruncation && ImGui::isItemHovered())
                    {
                        ImGui::beginTooltip();
                        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + ImGui::GetFontSize() * 35.0f);
                        ImGui::text(toast.message);
                        ImGui::PopTextWrapPos();
                        ImGui::endTooltip();
                    }

                    ImGui::PopFont();
                    ImGui::popStyleColor();
                }
                ImGui::endGroup();

                // Action buttons (if source notification has actions)
                if (!toast.notificationId.isEmpty() && notificationService)
                {
                    NotificationData const* n = notificationService->findNotification(toast.notificationId);

                    if (n && !n->actions.isEmpty())
                    {
                        ImGui::dummy(ImVec2(0.0f, 8.0f));
                        float const buttonHeight = 22.0f;
                        float const buttonSpacing = 6.0f;

                        bool actionClicked = false;
                        NotificationData::NotificationActionCallback pendingCallback;
                        String targetNotificationId = n->id;

                        for (auto iter = n->actions.rbegin(); iter != n->actions.rend(); ++iter)
                        {
                            String labelCopy = iter->label;
                            ImVec2 labelSize = ImGui::measureText(labelCopy);
                            float const horizontalPadding = 10.0f;
                            ImVec2 size = ImVec2(labelSize.x + horizontalPadding * 2.0f, buttonHeight);

                            if (iter->isPrimary)
                            {
                                ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.2f, 0.6f, 1.0f, 0.8f));
                                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.2f, 0.6f, 1.0f, 1.0f));
                                ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.15f, 0.5f, 0.9f, 1.0f));
                            }

                            String buttonId = labelCopy + "##ToastAction" + iter->id;
                            bool clicked = ImGui::button(buttonId, size);

                            if (iter->isPrimary)
                            {
                                ImGui::popStyleColor(3);
                            }

                            ImGui::sameLine(0.0f, buttonSpacing);

                            if (clicked)
                            {
                                actionClicked = true;
                                pendingCallback = iter->callback;
                                break;
                            }
                        }

                        if (actionClicked)
                        {
                            if (pendingCallback)
                            {
                                pendingCallback(targetNotificationId);
                            }
                            removeToastByNotificationId(targetNotificationId);

                            if (notificationService)
                            {
                                notificationService->dismissNotification(targetNotificationId);
                            }
                        }
                        ImGui::dummy(ImVec2(0.0f, 6.0f));
                    }
                }

                // Add a bit of bottom spacing when actions are present
                if (!toast.notificationId.isEmpty() && notificationService)
                {
                    NotificationData const* n = notificationService->findNotification(toast.notificationId);

                    if (n && !n->actions.isEmpty())
                    {
                        ImGui::dummy(ImVec2(0.0f, 4.0f));
                    }
                }

                // Handle click on toast to open notification panel and select the notification
                if (!toast.notificationId.isEmpty() && ImGui::isWindowHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    showAndSelectNotification(toast.notificationId);
                }
            }
            ImGui::end();

            ImGui::popStyleColor(2);
            ImGui::popStyleVar(4);

            stackIndex++;
        }
    }

    void NotificationPanel::showAndSelectNotification(String const& notificationId)
    {
        // Set the notification to select and scroll to
        selectedNotificationId = notificationId;
        shouldScrollToSelected = true;

        // Show the panel
        show();
    }

    void NotificationPanel::selectNotification(String const& notificationId)
    {
        selectedNotificationId = notificationId;
    }

    void NotificationPanel::clearSelection()
    {
        selectedNotificationId.removeAll();
    }
}
