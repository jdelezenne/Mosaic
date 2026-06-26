#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <functional>

namespace Mosaic::UI
{
    enum class ToolBarItemType
    {
        Command,
        Separator,
        Custom,
        Spacer
    };

    enum class ToolBarItemSize
    {
        Small,   // Icon only, compact
        Medium,  // Icon with text below
        Large    // Icon with text side-by-side
    };

    struct ToolBarItem final
    {
        ToolBarItemType type = ToolBarItemType::Command;
        String id;
        String commandId;  // For Command type
        String label;      // Display text (can override command title)
        String icon;       // Icon (can override command icon)
        String tooltip;    // Tooltip text
        String group;      // Logical grouping for separators
        int priority = 0;  // For ordering within groups
        ToolBarItemSize size = ToolBarItemSize::Small;

        /// @brief Custom render function for Custom type
        std::function<void()> customRenderer;

        /// @brief Function to check if item should be visible
        std::function<bool()> visibleWhen;

        /// @brief Function to check if item should be enabled
        std::function<bool()> enabledWhen;
    };

    struct ToolBar final
    {
        String id;
        String title;
        String area;  // "main", "side", "bottom", etc.
        int priority = 0;
        bool visible = true;
        Vector<ToolBarItem> items;

        /// @brief Function to check if toolbar should be visible
        std::function<bool()> visibleWhen;
    };

    /// @brief Registry for managing application toolbars declaratively
    class ToolBarRegistry final
    {
    private:
        HashMap<String, ToolBar> toolbars;

    public:
        /// @brief Register a toolbar with the registry
        void registerToolBar(ToolBar const& toolbar);

        /// @brief Add a toolbar item to an existing toolbar
        void addToolBarItem(String const& toolbarId, ToolBarItem const& item);

        /// @brief Add a command button to a toolbar
        void addCommandButton(String const& toolbarId,
                              String const& itemId,
                              String const& commandId,
                              ToolBarItemSize size = ToolBarItemSize::Small,
                              String const& group = "",
                              int priority = 0);

        /// @brief Add a separator to a toolbar
        void addSeparator(String const& toolbarId,
                          String const& group = "",
                          int priority = 0);

        /// @brief Add a spacer (flexible space) to a toolbar
        void addSpacer(String const& toolbarId,
                       String const& group = "",
                       int priority = 0);

        /// @brief Remove a toolbar item
        void removeToolBarItem(String const& toolbarId, String const& itemId);

        /// @brief Get a toolbar by ID
        ToolBar const* getToolBar(String const& id) const;

        /// @brief Get toolbars in a specific area
        Vector<ToolBar const*> getToolBarsInArea(String const& area) const;

        /// @brief Get all registered toolbars
        Vector<ToolBar const*> getToolBars() const;

        /// @brief Check if a toolbar exists
        bool hasToolBar(String const& id) const;

        /// @brief Set toolbar visibility
        void setToolBarVisible(String const& id, bool visible);

        /// @brief Clear all toolbars
        void clear();

    private:
        /// @brief Sort toolbar items by group and priority
        void sortToolBarItems(Vector<ToolBarItem>& items);
    };
}
