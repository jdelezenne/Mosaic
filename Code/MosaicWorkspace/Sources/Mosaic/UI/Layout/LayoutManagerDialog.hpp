#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/Layout/LayoutManagerService.hpp"

namespace Mosaic::UI
{
    /// @brief Dialog for managing workspace layouts
    class LayoutManagerDialog
    {
    private:
        LayoutManagerService* layoutManagerService = nullptr;
        IWindowService* windowService = nullptr;
        bool isOpen = false;
        Vector<String> layoutNames;
        int selectedLayoutIndex = -1;
        String selectedLayoutName;

        // Action flags
        bool pendingRefresh = true;
        bool pendingNewLayout = false;
        bool pendingRename = false;
        bool pendingDelete = false;

    public:
        LayoutManagerDialog() = default;
        ~LayoutManagerDialog() = default;

        /// @brief Initialize the dialog with required services
        /// @param layoutMgr Pointer to the LayoutManagerService
        /// @param windowSvc Pointer to the WindowService for InputBox functionality
        void initialize(LayoutManagerService* layoutMgr, IWindowService* windowSvc);

        /// @brief Show the layout management dialog
        void show();

        /// @brief Check if the dialog is currently open
        /// @return True if the dialog is open
        bool getIsOpen() const
        {
            return isOpen;
        }

    private:
        /// @brief Refresh the list of layouts
        void refreshLayoutList();

        /// @brief Render the dialog content
        /// @param contentSize Available content size for rendering
        /// @return True if the dialog should close
        bool renderContent(ImVec2 contentSize);

        /// @brief Handle the creation of a new layout
        void handleNewLayout();

        /// @brief Handle renaming the selected layout
        void handleRename();

        /// @brief Handle deleting the selected layout
        void handleDelete();

        /// @brief Apply the selected layout
        void applyLayout();

        /// @brief Make the selected layout active
        void makeActiveLayout();

        /// @brief Save current layout to the selected layout (overwrite)
        void saveCurrentLayoutToSelected();

        /// @brief Check if any layout is selected
        /// @return True if a layout is selected
        bool hasSelection() const
        {
            return selectedLayoutIndex >= 0 && selectedLayoutIndex < static_cast<int>(layoutNames.getCount());
        }

        /// @brief Update the selected layout name based on the current index
        void updateSelectedLayoutName();
    };
}
