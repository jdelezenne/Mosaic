#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <atomic>
#include <future>
#include <map>
#include <thread>

namespace Mosaic
{
    class ExtensionService;
    class SettingsService;

    enum class MarketplaceSortBy
    {
        Name = 0,
        Rating,
        Downloads,
        Updated
    };

    enum class MarketplaceViewFilter
    {
        All = 0,
        Installed,
        Updates
    };

    enum class MarketplaceViewMode
    {
        ExtensionList,
        ExtensionDetail
    };

    class MarketplaceView final : public UI::ToolView
    {
    private:
        MarketplaceService* marketplaceService = nullptr;
        ExtensionService* extensionService = nullptr;
        SettingsService* settingsService = nullptr;

        // UI state
        MarketplaceViewMode currentView = MarketplaceViewMode::ExtensionList;
        int selectedIndex = -1;
        float leftPaneWidth = -1.0f;
        UI::SearchBox searchBox;
        String searchText;

        // Grid layout
        float cardWidth = 320.0f;
        float cardHeight = 180.0f; // Increased from 140 to fit rating + button
        float cardSpacing = 16.0f;
        int columnsCount = 0;

        // Filter and sort state
        MarketplaceSortBy currentSort = MarketplaceSortBy::Name;
        bool sortAscending = true;
        MarketplaceViewFilter quickFilter = MarketplaceViewFilter::All;
        String selectedCategory; // Empty = All categories
        String selectedAuthor;   // Empty = All authors
        String selectedPlatform; // Empty = All platforms
        double minRating = 0.0;
        bool showInstalledOnly = false;

        // Data caching
        mutable Vector<MarketplaceExtension> cachedExtensions;
        mutable Vector<String> cachedCategories;
        mutable Vector<String> cachedAuthors;
        mutable MarketplaceStats cachedStats;
        mutable bool extensionsNeedRefresh = true;
        mutable bool categoriesNeedRefresh = true;
        mutable bool statsNeedRefresh = true;

        // Icon caching for marketplace extensions
        mutable HashMap<String, ImageUtilities::TextureData> extensionIconCache;
        mutable Vector<ImageUtilities::ImageData> backgroundLoadedImages;
        mutable Vector<bool> imageLoadComplete;
        mutable Vector<bool> imageLoadStarted;
        mutable bool iconCacheDirty = true;
        bool invalidateImagesOnNextRefresh = false;
        // Track in-flight icon downloads to avoid duplicates
        HashSet<String> downloadingIconKeys;

        // Async loading state
        LoadingSpinner loadingSpinner;
        std::thread loadingThread;
        std::atomic<bool> isLoadingExtensions = false;
        std::atomic<bool> isLoadingCategories = false;
        std::atomic<bool> isServerConnected = false;

        // Installation tracking
        SortedMap<String, InstallProgress> activeInstalls;
        SortedMap<String, String> installMessages; // extensionId -> status message
        // Progress notification IDs per extensionId for install/update
        SortedMap<String, String> activeInstallNotificationIds;

        // User rating tracking
        HashMap<String, int> userRatings;  // extensionId -> user rating (1-5)
        HashSet<String> submittingRatings; // extensions currently submitting ratings

        // Connection state
        String serverUrl;
        String connectionStatus;
        bool wasServerConnected = false;

        // Publishing state
        bool showPublishDialog = false;
        String selectedExtensionPath;
        std::atomic<bool> isPublishing = false;
        std::atomic<bool> isValidating = false;
        String publishProgress;
        String publishError;
        String publishSuccess;
        bool publishCompleted = false;
        std::future<bool> publishFuture;

        // Callback handles
        CallbackHandle availableRefreshedCallbackHandle = INVALID_CALLBACK_HANDLE;

        // Marketplace metadata for property grid
        struct MarketplaceMetadata
        {
            String name;
            String title;
            String version;
            String description;
            String author;
            String icon;
            Vector<String> categories;
            Vector<String> images;
            Vector<String> platforms;
            Vector<String> tags;
            String parseError; // Error message when parsing fails
            bool isValid = false;
        } selectedExtensionMetadata;

        // Editable form state for creating marketplace.json files
        bool showCreateMarketplaceForm = false;
        struct EditableMarketplaceMetadata
        {
            String name;
            String title;
            String version;
            String description;
            String author;
            String icon;
            String categoriesText;
            String tagsText;
            String platformsText;
            Vector<String> images;
        } editableMetadata;

        // Image preview/cache for attachments UI
        std::unique_ptr<ImageCache> imageCache;

    public:
        MarketplaceView();
        ~MarketplaceView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

        void onKeyPressed(int key, int mods) override;
        bool openContext(String const& context) override;
        bool refresh() override;

        String getViewTypeId() const
        {
            return "tool.marketplace";
        }

    private:
        // Main UI sections

        // Content rendering
        void renderExtensionList();
        void renderExtensionGrid();
        void renderExtensionDetails();
        void renderExtensionCard(const MarketplaceExtension& extension, int index);
        void renderRatingStars(double rating, int count);
        bool renderInteractiveRatingStars(const MarketplaceExtension& extension);
        void renderDownloadStats(int downloadCount);
        void renderExtensionScreenshots(const MarketplaceExtension& extension);

        // Detail view components
        void renderDetailHeader(const MarketplaceExtension& extension);
        void renderDetailTabs(const MarketplaceExtension& extension);
        void renderOverviewTab(const MarketplaceExtension& extension);
        void renderImageGallery(const MarketplaceExtension& extension);
        void renderVersionHistoryTab(const MarketplaceExtension& extension);
        void renderRatingsTab(const MarketplaceExtension& extension);
        void renderReturnButton();

        // Data management
        void refreshExtensions();
        void refreshCategories();
        void refreshStats();
        void scheduleRefresh(bool invalidateImages = true)
        {
            invalidateImagesOnNextRefresh = invalidateImages;
            extensionsNeedRefresh = true;
        }
        void checkServerConnection();
        void updateCachedData();
        void updateIconCache() const;

        // Filtering and sorting
        Vector<size_t> getFilteredAndSortedIndices() const;
        bool matchesCurrentFilters(const MarketplaceExtension& extension) const;
        bool matchesSearchFilter(const MarketplaceExtension& extension) const;
        void sortExtensions(Vector<size_t>& indices) const;

        // Icon handling
        bool drawExtensionIcon(const MarketplaceExtension& extension, float iconSize) const;
        String getIconUrl(const MarketplaceExtension& extension) const;
        void startIconDownload(String const& extensionId, String const& iconPath);

        // Installation management
        void installExtension(String const& extensionId);
        void uninstallExtension(String const& extensionId);
        void updateExtension(String const& extensionId);
        void cancelInstallation(String const& extensionId);
        void onInstallProgress(String const& extensionId, const InstallProgress& progress);
        void onInstallComplete(String const& extensionId, bool success, String const& error);

        // Rating management
        void submitUserRating(String const& extensionId, int rating);
        void removeUserRating(String const& extensionId);

        // Filter management
        void filterByAuthor(String const& author);

        // UI helpers
        void renderQuickFilters();
        void renderSortOptions();
        void renderCategoryFilter();
        void renderSearchAndFilters();
        void renderStatsOverview();
        void renderServerSettings();

        // Categories and authors
        void loadAvailableCategories();
        void loadAvailableAuthors();
        String getCategoryIcon(String const& category) const;

        // Settings management
        void loadSettings();
        void saveSettings();
        void resetFilters();

        // Async operations
        void startBackgroundRefresh();
        void backgroundLoadImages();

        // Connection management
        void connectToServer(String const& url);
        void disconnectFromServer();
        bool isConnectedToServer() const;

        // Publishing functionality
        void renderPublishDialog();
        void openExtensionFolderDialog();
        bool validateExtensionFolder(String const& folderPath);
        bool validateManifestFiles(String const& folderPath, String& errorMsg);
        bool createPackageFile(String const& folderPath, String const& outputPath);
        void publishExtensionAsync(String const& packagePath);
        void onPublishComplete(bool success, String const& message);

        // Metadata parsing and display
        void parseExtensionMetadata(String const& folderPath);
        void renderMetadataPropertyGrid();
        void renderCreateMarketplaceForm();
        bool saveMarketplaceMetadata(String const& folderPath);
        void resetEditableMetadata();
        void loadDataFromExtensionJson();
        Vector<String> parseCommaSeparatedString(String const& text);
        bool hasValidEditableMetadata();
        void ensureImagesMaterializedInExtensionFolder(Vector<String>& imagesList, String const& folderPath);

        // Validation helpers
        bool validateFileExists(String const& filePath) const;
        bool validateIconIsSquare(String const& iconPath, String& errorMsg) const;
        void renderValidationIcon(bool isRequired, bool exists) const;

        // Error handling
        String parseServerErrorResponse(String const& response);

        // Error display helpers
        struct ParsedError
        {
            String header;
            Vector<String> errors;
        };
        ParsedError parseErrorMessage(String const& errorMessage);
        void renderErrorDisplay(const ParsedError& parsedError);

        // Helper methods
        String formatFileSize(size_t bytes) const;
        String formatDate(String const& isoDate) const;
        String formatDownloadCount(int count) const;
        StringView downloadWord(int count) const;
        StringView getSortByName(MarketplaceSortBy sort) const;
        void logError(String const& operation, String const& error);
        void showNotification(String const& message, bool isError = false);
        void openMarketplaceSettings();

        // Pending deep-link selection
        String pendingOpenByName;
    };
}
