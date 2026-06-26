#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/UI/AsyncImageList.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/FilterDropdownButton.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "Mosaic/UI/ViewOptionsButton.hpp"

#include <atomic>
#include <functional>
#include <map>
#include <thread>

namespace Mosaic
{
    class SettingsService;
    class NotificationService;
    struct ExtensionInfo;
}

namespace Mosaic::UI
{
    enum class GroupByOption
    {
        Alphabetical,
        Category,
        Status,
        Type,
        Author,
    };

    enum class ExtensionType
    {
        BuiltIn,
        Release,
        User,
    };

    enum class ExtensionStatus
    {
        All,
        Enabled,
        Disabled,
    };

    enum class ExtensionTypeFilter
    {
        All,
        BuiltIn,
        Release,
        User,
    };

    class ExtensionsView final : public ToolView
    {
    private:
        ExtensionService* extensionService;
        SettingsService* settingsService = nullptr;
        NotificationService* notificationService = nullptr;

        // UI state
        int selectedIndex = -1;
        float leftPaneWidth = -1.0f;
        UI::SearchBox searchBox;
        String searchText;

        // Grouping state
        GroupByOption currentGroupBy = GroupByOption::Alphabetical;

        // Filter state (replacing old checkboxes)
        ExtensionStatus statusFilter = ExtensionStatus::All;
        ExtensionTypeFilter typeFilter = ExtensionTypeFilter::All;
        String authorFilter; // Empty means "All", otherwise specific author

        // Category filtering state
        mutable Vector<String> allCategories;           // All discovered categories
        mutable std::map<String, bool> categoryFilters; // Category name -> enabled state
        mutable bool categoryCacheDirty = true;

        // View settings management
        struct ViewSettings final
        {
            String searchText;
            GroupByOption currentGroupBy = GroupByOption::Alphabetical;
            ExtensionStatus statusFilter = ExtensionStatus::All;
            ExtensionTypeFilter typeFilter = ExtensionTypeFilter::All;
            String authorFilter; // Empty means "All"
            std::map<String, bool> categoryFilters;
            float leftPaneWidth = -1.0f;
        };

        mutable ViewSettings savedViewSettings;
        mutable bool hasUnsavedChanges = false;

        // Cache of extension textures with pre-calculated data to avoid lookups in render loop
        mutable Vector<ImageUtilities::TextureData> extensionIconCache;
        mutable bool iconCacheDirty = true;

        // Proper async loading: load all images in background, create textures on main thread when ready
        mutable Vector<ImageUtilities::ImageData> backgroundLoadedImages; // Images loaded in background
        mutable Vector<bool> imageLoadComplete;                           // Track which images are loaded (updated by background threads)
        mutable Vector<bool> imageLoadStarted;                            // Track which images have started loading

        // Unified async image loader/renderer for icons
        mutable UI::AsyncImageList asyncImageList;

        // Cache of extensions data to avoid multiple queries per frame
        mutable Vector<ExtensionInfo> cachedAvailableExtensions;
        mutable Vector<ExtensionInfo> cachedLoadedExtensions;
        mutable std::atomic<bool> extensionsCacheDirty = true;

        // Cache of validation results to avoid validating on every render frame
        mutable std::map<String, ExtensionService::ValidationResult> cachedValidationResults;

        // Background loading state
        std::thread loadingThread;
        std::atomic<bool> isLoadingExtensions = false;
        LoadingSpinner loadingSpinner;

        // UI state flags
        mutable bool shouldResetScroll = false;
        mutable std::map<String, bool> groupExpandedState; // Track which groups are expanded

        // Cross-thread invalidation: defer GL texture disposal to render thread
        std::atomic<bool> invalidateIconCacheOnNextFrame = false;

        // Toolbar dropdown buttons (no arrow style)
        UI::DropdownButton groupByDropdownButton;
        UI::DropdownButton filterByDropdownButton;
        FilterDropdownButton categoriesFilterDropdownButton;
        UI::DropdownButton optionsDropdownButton;
        UI::DropdownButton menuDropdownButton;
        UI::ViewOptionsButton viewOptionsButton;

    public:
        ExtensionsView(ExtensionService* service, SettingsService* settings);
        ~ExtensionsView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

        void update() override;
        bool refresh() override;

        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    private:
        // Callback handles
        CallbackHandle availableRefreshedCallbackHandle = INVALID_CALLBACK_HANDLE;

        void renderExtensionRow(Vector<ExtensionInfo> const& available, int extensionIndex, std::function<bool(String const&)> const& isLoaded);
        void renderExtensionDetails(Vector<ExtensionInfo> const& available, int extensionIndex, std::function<bool(String const&)> const& isLoaded);

        void updateIconCache() const;

        // Extensions cache management
        void updateExtensionsCache() const;
        void updateValidationCache() const;

        // Cached validation helpers
        bool hasValidationErrorsCached(String const& extensionId) const;
        ExtensionService::ValidationResult getValidationResultCached(String const& extensionName) const;

        // Helper method to draw extension icon with emoji fallback
        bool drawExtensionIcon(int extensionIndex, float iconSize) const;

        // Selection management
        void clearSelection();
        bool isValidSelection() const;

        // Helper methods for extension filtering and rendering
        Vector<size_t> getFilteredExtensionIndices(Vector<ExtensionInfo> const& available, std::function<bool(String const&)> const& isLoaded) const;
        bool matchesSearchFilter(ExtensionInfo const& ext) const;
        bool isUserExtension(ExtensionInfo const& ext) const;
        ExtensionType getExtensionType(ExtensionInfo const& ext) const;

        // Author management
        Vector<String> getAllAuthors(Vector<ExtensionInfo> const& available) const;

        // Grouping methods
        Vector<size_t> getGroupedAndSortedIndices(Vector<ExtensionInfo> const& available, Vector<size_t> const& filteredIndices, std::function<bool(String const&)> const& isLoaded) const;
        std::map<String, Vector<size_t>> getGroupedIndices(Vector<ExtensionInfo> const& available, Vector<size_t> const& filteredIndices, std::function<bool(String const&)> const& isLoaded) const;
        String getGroupNameForIndex(Vector<ExtensionInfo> const& available, size_t index, std::function<bool(String const&)> const& isLoaded) const;

        // Category filtering methods
        void updateCategoryCache() const;
        bool matchesCategoryFilter(ExtensionInfo const& ext) const;
        void loadCategoryFilterSettings() const;
        void saveCategoryFilterSettings() const;

        // View settings management methods
        void saveViewSettings() const;
        void restoreViewSettings() const;
        void resetViewSettings() const;
        ViewSettings getCurrentViewSettings() const;
        void applyViewSettings(ViewSettings const& settings) const;
        bool checkForUnsavedChanges() const;

        // User extension management
        void importExtensionFromFolder();

        // Extension loading with notifications
        bool loadExtensionWithNotification(String const& extensionName);
        bool unloadExtensionWithNotification(String const& extensionName);

        // Settings management
        void updateExtensionSettings();

        // Well-known categories mapping
        String getCategoryIcon(String const& category) const;
        static std::map<String, String> const& getWellKnownCategories();
    };
}
