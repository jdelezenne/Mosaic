#pragma once

#include "KeybindingsPanel.hpp"

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <variant>

namespace Mosaic
{
    class SystemService;
    class SettingsService;
    class ExtensionService;
    class CommandService;
}

namespace Mosaic::UI
{
    class SettingsView final : public ToolView
    {
    private:
        SystemService& systemService;
        SettingsService& settingsService;
        ExtensionService& extensionService;
        CommandService& commandService;

        // Extension unload callback handle
        CallbackHandle extensionUnloadCallbackHandle = INVALID_CALLBACK_HANDLE;

        float leftPaneWidth = -1.0f;

        // Global settings search
        UI::SearchBox globalSearchBox;
        String globalSearchQuery;

        // Toolbar dropdown buttons
        UI::DropdownButton undoDropdownButton;
        UI::DropdownButton resetDropdownButton;

        KeybindingsPanel keybindingsPanel;

        // Settings management state
        mutable bool autoSaveEnabled = true;

        // Unified category selection - supports fully qualified IDs like "Mosaic.UI.Log.display"
        String selectedCategory;

        // Track which extension nodes should be expanded in the tree
        mutable HashSet<String> expandedExtensions;

        // Icon cache for extension images used in the categories tree
        mutable HashMap<String, Mosaic::ImageUtilities::TextureData> extensionIconCache;

        // Undo functionality - track original values for changes
        using SettingValue = std::variant<bool, int, float, String>;
        mutable HashMap<String, SettingValue> originalValues;
        mutable bool hasUnsavedChanges = false;

        // Kit merging support
        struct MergedKitCategory
        {
            String name;
            String description;                                     // Use first non-empty description found
            String iconPath;                                        // Use first non-empty icon found
            int priority = 0;                                       // Use minimum priority found
            bool hidden = false;                                    // Use logical OR of all merged categories' hidden flags
            Vector<std::pair<String, SettingDefinition>> settings;  // settings with their source extension IDs
            String mergedCategoryId;                                // Generated unique ID for merged category
        };

#ifdef DEBUG
        bool showHiddenSettings = false;
#endif

    public:
        SettingsView();
        ~SettingsView() override;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
        void renderToolBar() override;
        void onKeyPressed(int key, int mods) override;
        bool openContext(String const& context) override;

    private:
        void openCategory(String const& categoryId);
        void resetToDefaults();
        void resetCurrentCategory();
        void resetExtensionSettings();

        // Settings file operations
        void saveSettingsToFile();
        void importSettingsFromFile();
        void exportSettingsToFile();
        bool getAutoSaveEnabled() const;
        void setAutoSaveEnabled(bool enabled);
        void onSettingChanged();

        // Undo functionality
        void captureOriginalValues();
        void undoChanges();
        void undoCurrentCategory();
        bool hasChanges() const;

        bool isKeybindingsSelected() const
        {
            return selectedCategory == "keybindings";
        }

        bool isExtensionCategorySelected() const
        {
            return selectedCategory.findFirstOf('.') != String::InvalidIndex;
        }

        // Helper functions for conversion from old system
        String getSelectedExtensionId() const;
        String getSelectedCategoryId() const;

        bool isCategorySelected(String const& extensionName, String const& categoryId) const
        {
            if (extensionName.isEmpty())
            {
                return selectedCategory == categoryId;
            }

            if (categoryId.findFirstOf('.') != String::InvalidIndex)
            {
                return selectedCategory == categoryId;
            }

            String const prefixed = extensionName + "_";
            if (categoryId.startsWith(prefixed))
            {
                String const simpleId = categoryId.substring(prefixed.getCount());
                return selectedCategory == extensionName + "." + simpleId;
            }

            return selectedCategory == extensionName + "." + categoryId;
        }

        String makeSelectedCategoryId(String const& extensionName, String const& rawCategoryId) const;

        // Sections
        void renderKeybindingSettings();
        void renderExtensionSettings(SettingsCategory const& category, String const& extensionName = "");
        bool renderBindingEditor(char const* label, String const& commandId);

        // Setting rendering helpers
        bool renderSettingControl(SettingDefinition const& setting, String const& extensionName, Vector<SettingDefinition> const& allSettings);
        String getSettingPath(String const& extensionName, String const& settingId) const;
        bool shouldShowSetting(SettingDefinition const& setting, String const& extensionName, Vector<SettingDefinition> const& allSettings) const;
        void handleDependentEnumSettings(String const& dependencyName, String const& extensionName, bool dependencyValue, Vector<SettingDefinition> const& allSettings);
        void renderExtensionNode(String const& extensionName, Vector<SettingsCategory> const& categories, String const& displayName);

        // Kit rendering helpers
        void renderKitDebugMode(String const& kitName, Vector<std::pair<String, Vector<SettingsCategory>>> const& kitExtensions, bool hasGlobalSearch);
        void renderKitMergedMode(String const& kitName, Vector<std::pair<String, Vector<SettingsCategory>>> const& kitExtensions, bool hasGlobalSearch);
        bool renderMergedKitSettings(String const& mergedCategoryId);

        // Search/filtering helpers
        bool matchesGlobalSearch(String const& text) const;
        bool categoryMatchesSearch(String const& categoryId) const;
        bool extensionCategoryMatchesSearch(String const& extensionName, String const& categoryId) const;

        // Persistence helpers
        void loadInitialCategorySelection();
        void saveCurrentCategorySelection() const;

        // Extension event handlers
        void onExtensionUnloaded(String const& extensionName);
    };
}
