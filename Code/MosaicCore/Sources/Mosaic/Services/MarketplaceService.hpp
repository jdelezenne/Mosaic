#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Services/Service.hpp"

#include <atomic>
#include <future>

namespace Mosaic
{

    class SettingsService;

    struct MarketplaceExtension
    {
        String id;
        String name;  // identifier
        String title; // display name
        String version;
        String description;
        String author;
        Vector<String> categories;
        Vector<String> platforms;
        Vector<String> tags;
        Vector<String> images; // Full URLs to images

        // Marketplace-specific data
        double rating = 0.0;
        int ratingCount = 0;
        int downloadCount = 0;
        size_t packageSize = 0;
        String createdAt;
        String updatedAt;
        String iconUrl; // Full URL to icon

        // Installation state
        bool isInstalled = false;
        bool hasUpdate = false;
        String installedVersion;
    };

    struct MarketplaceFilter
    {
        String category;
        String platform;
        String query;
        String author;
        String sortBy = "name";
        bool ascending = true;
        int page = 1;
        int pageSize = 20;
        bool featuredOnly = false;
        double minRating = 0.0;
    };

    struct MarketplaceStats
    {
        int totalExtensions = 0;
        int totalDownloads = 0;
        int totalRatings = 0;
        double averageRating = 0.0;
        int featuredExtensions = 0;
        SortedMap<String, int> categoryCounts;
        SortedMap<String, int> platformCounts;
    };

    struct InstallProgress
    {
        enum class Stage
        {
            Downloading,
            Extracting,
            Installing,
            Finalizing,
            Complete,
            Error
        };

        Stage stage = Stage::Downloading;
        float progress = 0.0f; // 0.0 to 1.0
        String message;
        String errorMessage;
    };

    using InstallProgressCallback = std::function<void(const InstallProgress&)>;
    using InstallCompleteCallback = std::function<void(bool success, String const& errorMessage)>;

    class MarketplaceService : public Service
    {
    private:
        UniquePtr<Network::HttpClient> httpClient;
        SettingsService* settingsService = nullptr;
        ExtensionService* extensionService = nullptr;

        String serverUrl;
        String cacheDirectory;
        String downloadDirectory;

        // Cache
        mutable Vector<MarketplaceExtension> cachedExtensions;
        mutable Vector<String> cachedCategories;
        mutable Optional<MarketplaceStats> cachedStats;
        mutable bool extensionsNeedRefresh = true;
        mutable bool categoriesNeedRefresh = true;
        mutable bool statsNeedRefresh = true;

        // Installation tracking
        SortedMap<String, std::future<bool>> activeInstalls;
        std::atomic<bool> isShuttingDown{false};

        bool initialized = false;

    public:
        MarketplaceService(SettingsService* settings, ExtensionService* extensions);
        ~MarketplaceService();

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        // Configuration

        void setServerUrl(String const& url);
        String getServerUrl() const
        {
            return serverUrl;
        }

        // Connection testing
        bool isServerAvailable();
        String getServerVersion();

        // Extension browsing (sync)
        Vector<MarketplaceExtension> getExtensions(const MarketplaceFilter& filter = {});
        Optional<MarketplaceExtension> getExtension(String const& id);
        Vector<String> getCategories();

        // Extension browsing (async)
        std::future<Vector<MarketplaceExtension>> getExtensionsAsync(const MarketplaceFilter& filter = {});
        std::future<Optional<MarketplaceExtension>> getExtensionAsync(String const& id);

        // Search
        Vector<MarketplaceExtension> searchExtensions(String const& query, const MarketplaceFilter& filter = {});
        std::future<Vector<MarketplaceExtension>> searchExtensionsAsync(String const& query, const MarketplaceFilter& filter = {});

        // Statistics
        MarketplaceStats getStats();
        std::future<MarketplaceStats> getStatsAsync();

        // Ratings
        bool submitRating(String const& extensionId, int rating);
        bool removeLatestRating(String const& extensionId);

        void setAuthUserKey(String const& userKey);

        // Installation
        bool installExtension(String const& id, InstallProgressCallback progressCallback = nullptr, InstallCompleteCallback completeCallback = nullptr);
        bool uninstallExtension(String const& id);
        bool updateExtension(String const& id, InstallProgressCallback progressCallback = nullptr, InstallCompleteCallback completeCallback = nullptr);

        // Install from local package (.mosaicpkg)
        bool installExtensionFromPackage(String const& packagePath, InstallProgressCallback progressCallback = nullptr, InstallCompleteCallback completeCallback = nullptr);

        // Installation status
        bool isInstalling(String const& id) const;
        Vector<String> getActiveInstalls() const;
        void cancelInstallation(String const& id);

        // Cache management
        void refreshExtensions();
        void refreshCategories();
        void refreshStats();
        void clearCache();

        // Update checking
        Vector<MarketplaceExtension> checkForUpdates();
        std::future<Vector<MarketplaceExtension>> checkForUpdatesAsync();

        // Local state management
        void updateLocalState(); // Sync installed state with local extensions
        bool isExtensionInstalled(String const& id) const;
        String getInstalledVersion(String const& id) const;
        bool hasUpdate(String const& id, String const& latestVersion) const;

        // Image management
        void downloadExtensionImage(String const& extensionId, String const& imagePath, std::function<void(bool, String const&)> callback = nullptr);
        String getCachedImagePath(String const& extensionId, String const& imageName) const;
        bool hasImageInCache(String const& extensionId, String const& imageName) const;
        void clearImageCache();                          // Clear all cached images
        void clearImageCache(String const& extensionId); // Clear images for specific extension

    private:
        // HTTP helpers
        Optional<Vector<MarketplaceExtension>> parseExtensionsResponse(String const& json);
        Optional<MarketplaceExtension> parseExtensionResponse(String const& json);
        Optional<Vector<String>> parseCategoriesResponse(String const& json);
        Optional<MarketplaceStats> parseStatsResponse(String const& json);

        // Installation helpers
        String getDownloadUrl(String const& extensionId, String const& platform = "");
        String getDownloadPath(String const& extensionId);
        bool downloadExtension(String const& id, String const& downloadPath, InstallProgressCallback progressCallback);
        bool extractAndInstallExtension(String const& packagePath, String const& extractPath, InstallProgressCallback progressCallback);
        bool validateExtensionPackage(String const& packagePath);
        void cleanupInstallFiles(String const& extensionId);

        // Settings management
        void loadSettings();
        void saveSettings();
        String getDefaultServerUrl() const;
        String getCacheDirectory() const;
        String getDownloadDirectory() const;

        // Platform detection
        String getCurrentPlatform() const;
        bool isPlatformSupported(const Vector<String>& supportedPlatforms) const;

        // Error handling
        void logError(String const& operation, String const& error);
        void logWarning(String const& operation, String const& warning);
    };
}
