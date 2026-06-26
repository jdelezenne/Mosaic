#pragma once

#include "Mosaic/Commands/CommandService.hpp"

#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ToolBarRegistry.hpp"

#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic::UI
{

    /// @brief Service for rendering and managing application toolbars
    class ToolBarService final
    {
    private:
        std::unique_ptr<ToolBarRegistry> registry;
        CommandService* commandService = nullptr;

    public:
        ToolBarService(CommandService* service);
        ~ToolBarService();

        /// @brief Get the toolbar registry
        ToolBarRegistry* getRegistry() const;

        /// @brief Render toolbars in a specific area
        float renderToolBarsInArea(String const& area, ImVec2 const& position, float availableWidth);

        /// @brief Render a specific toolbar by ID
        float renderToolBar(String const& toolbarId, ImVec2 const& position, float availableWidth);

        /// @brief Render toolbar items
        void renderToolBarItems(Vector<ToolBarItem> const& items);

        /// @brief Render a single toolbar item
        void renderToolBarItem(ToolBarItem const& item);

    private:
        /// @brief Check if toolbar item should be visible
        bool isToolBarItemVisible(ToolBarItem const& item) const;

        /// @brief Check if toolbar item should be enabled
        bool isToolBarItemEnabled(ToolBarItem const& item) const;

        /// @brief Get display label for a toolbar item
        String getToolBarItemLabel(ToolBarItem const& item) const;

        /// @brief Get display icon for a toolbar item
        String getToolBarItemIcon(ToolBarItem const& item) const;

        /// @brief Get tooltip for a toolbar item
        String getToolBarItemTooltip(ToolBarItem const& item) const;

        /// @brief Handle toolbar item activation
        void handleToolBarItemActivation(ToolBarItem const& item);

        /// @brief Calculate button size based on item size setting
        ImVec2 calculateButtonSize(ToolBarItem const& item) const;
    };
}
