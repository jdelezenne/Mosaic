#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic::Server
{

    class PackageManager;
    class ServerConfig;
    class SqliteDatabase;
    struct DatabaseExtension;
    struct ExtensionFilter;
    struct ExtensionRating;

    struct PublishRequest
    {
        String packagePath;
        String extensionId;
        String version;
        String publisherId; // API key or user ID
        bool forcUpdate = false;
        SortedMap<String, String> metadata; // Additional publishing metadata
    };

    struct PublishResult
    {
        bool success = false;
        String extensionId;
        String message;
        Vector<String> errors;
        Vector<String> warnings;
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

    class MarketplaceService
    {
    private:
        std::unique_ptr<SqliteDatabase> database;
        PackageManager* packageManager = nullptr; // Non-owning pointer
        const ServerConfig* config = nullptr;

    public:
        explicit MarketplaceService(const ServerConfig* config);
        ~MarketplaceService();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(MarketplaceService)

        // Initialization
        bool initialize(String const& databasePath, PackageManager* packageManager);
        void shutdown();

        // Extension discovery
        Vector<DatabaseExtension> getExtensions(const ExtensionFilter& filter);
        Vector<DatabaseExtension> getExtensions(); // Default overload
        Optional<DatabaseExtension> getExtension(String const& id);
        Vector<String> getCategories();

        // Search
        Vector<DatabaseExtension> searchExtensions(String const& query,
                                                   const ExtensionFilter& filter);
        Vector<DatabaseExtension> searchExtensions(String const& query); // Default overload
        Vector<String> getSearchSuggestions(String const& partial);

        // Publishing
        PublishResult publishExtension(PublishRequest const& request);
        PublishResult updateExtension(String const& id, PublishRequest const& request);
        bool deleteExtension(String const& id, String const& publisherId);

        // Download management
        String getDownloadUrl(String const& id, String const& platform);
        bool recordDownload(String const& id, String const& version, String const& platform);
        bool recordDownload(String const& id, String const& version, String const& platform, String const& userHash, String const& ipAddress);
        SortedMap<String, int> getDownloadStats(String const& id);

        // Ratings
        bool submitRating(String const& id, int rating, String const& userHash);
        bool removeRating(String const& id, String const& userHash);
        Vector<ExtensionRating> getRatings(String const& id, int page = 1, int pageSize = 20);
        double getAverageRating(String const& id);

        bool deleteUserData(String const& userHash);

        // Statistics
        MarketplaceStats getStats();
        SortedMap<String, int> getCategoryStats();
        SortedMap<String, int> getPlatformStats();

        // Package manager access
        PackageManager* getPackageManager() const;
        void setPackageManager(PackageManager* manager);

        // Moderation
        bool setFeatured(String const& id, bool featured);
        bool moderateExtension(String const& id, String const& action, String const& reason);
        Vector<DatabaseExtension> getPendingExtensions();

        // Maintenance
        bool performMaintenance();
        bool rebuildSearchIndex();
        bool cleanupOldFiles();

    private:
        // Package processing
        bool processPackage(String const& packagePath, DatabaseExtension& extension);
        bool validatePackage(String const& packagePath);
        bool extractPackageMetadata(String const& packagePath, DatabaseExtension& extension);
        bool storePackageFiles(String const& packagePath, const DatabaseExtension& extension);

        // Validation
        bool validateExtensionData(const DatabaseExtension& extension);
        bool validatePublishPermission(String const& extensionId, String const& publisherId);

        // URL generation
        String generateDownloadUrl(String const& extensionId, String const& platform);
        String generateAssetUrl(String const& extensionId, String const& assetPath);

        // Error handling
        PublishResult createErrorResult(String const& message, const Vector<String>& errors = {});
        void logError(String const& operation, String const& error);
        void logWarning(String const& operation, String const& warning);
    };
}
