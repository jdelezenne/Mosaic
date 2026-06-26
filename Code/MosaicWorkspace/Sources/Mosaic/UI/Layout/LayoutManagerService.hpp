#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    /// @brief Represents a saved layout with all necessary state
    struct SavedLayout final
    {
        String name;
        Vector<String> openViewTypes;
        Vector<String> openViewInstanceIds;
        String imguiIniData;
        WindowState windowState;
    };

    /// @brief Service for managing named workspace layouts
    class LayoutManagerService final : public Service
    {
    private:
        bool initialized = false;
        ViewService* viewService = nullptr;
        Vector<SavedLayout> savedLayouts;
        String lastAppliedLayoutName;
        String currentActiveLayoutName; // Currently active layout (used for saving)

    public:
        LayoutManagerService() = default;
        ~LayoutManagerService() = default;

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        /// @brief Save the current layout with the given name
        /// @param name The name for the layout
        /// @return True if the layout was saved successfully
        bool saveLayout(String const& name);

        /// @brief Load a layout by name
        /// @param name The name of the layout to load
        /// @return True if the layout was loaded successfully
        bool loadLayout(String const& name);

        /// @brief Delete a layout by name
        /// @param name The name of the layout to delete
        /// @return True if the layout was deleted successfully
        bool deleteLayout(String const& name);

        /// @brief Rename a layout
        /// @param oldName The current name of the layout
        /// @param newName The new name for the layout
        /// @return True if the layout was renamed successfully
        bool renameLayout(String const& oldName, String const& newName);

        /// @brief Get all saved layout names, sorted alphabetically
        /// @return Vector of layout names
        Vector<String> getLayoutNames() const;

        /// @brief Check if a layout with the given name exists
        /// @param name The layout name to check
        /// @return True if the layout exists
        bool hasLayout(String const& name) const;

        /// @brief Get the name of the last applied layout
        /// @return The name of the last applied layout, or empty string if none
        String const& getLastAppliedLayoutName() const
        {
            return lastAppliedLayoutName;
        }

        /// @brief Set the currently active layout (for saving on changes/app quit)
        /// @param name The name of the layout to make active, or empty for undefined
        void setCurrentActiveLayout(String const& name);

        /// @brief Get the name of the currently active layout
        /// @return The name of the current active layout, or empty if undefined
        String const& getCurrentActiveLayoutName() const
        {
            return currentActiveLayoutName;
        }

        /// @brief Check if the layout system is in "undefined" state (no active layout)
        /// @return True if no layout is currently active
        bool isUndefinedState() const
        {
            return currentActiveLayoutName.isEmpty();
        }

    private:
        /// @brief Load saved layouts from settings
        void loadSavedLayouts();

        /// @brief Save all layouts to settings
        void saveSavedLayouts();

        /// @brief Capture the current state for saving
        SavedLayout captureCurrentLayout(String const& name);

        /// @brief Apply a saved layout to the current workspace
        void applyLayout(const SavedLayout& layout);
    };
}
