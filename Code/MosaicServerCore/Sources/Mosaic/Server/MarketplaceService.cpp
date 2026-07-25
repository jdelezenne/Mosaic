#include "Mosaic/Server/MarketplaceService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Server/PackageManager.hpp"
#include "Mosaic/Server/ServerConfig.hpp"
#include "Mosaic/Server/SqliteDatabase.hpp"

namespace Mosaic::Server
{
    MarketplaceService::MarketplaceService(const ServerConfig* config)
        : config(config)
    {
    }

    MarketplaceService::~MarketplaceService()
    {
        shutdown();
    }

    bool MarketplaceService::initialize(String const& databasePath, PackageManager* packageMgr)
    {
        // Initialize database
        database = std::make_unique<SqliteDatabase>(databasePath);
        if (!database->initialize())
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "Failed to initialize database");
            return false;
        }

        // Store reference to package manager (not owned by this class)
        packageManager = packageMgr;
        if (!packageManager)
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "PackageManager not provided");
            return false;
        }

        MOSAIC_LOG_INFO("MarketplaceService", "Marketplace service initialized");
        return true;
    }

    void MarketplaceService::shutdown()
    {
        // PackageManager is not owned by this service, so don't shutdown/reset it
        packageManager = nullptr;

        if (database)
        {
            database->close();
            database.reset();
        }

        MOSAIC_LOG_INFO("MarketplaceService", "Marketplace service shutdown");
    }

    Vector<DatabaseExtension> MarketplaceService::getExtensions(const ExtensionFilter& filter)
    {
        if (!database)
            return {};

        return database->getExtensions(filter);
    }

    Vector<DatabaseExtension> MarketplaceService::getExtensions()
    {
        ExtensionFilter defaultFilter;
        return getExtensions(defaultFilter);
    }

    Optional<DatabaseExtension> MarketplaceService::getExtension(String const& id)
    {
        if (!database)
            return nilOption;

        return database->getExtension(id);
    }

    Vector<String> MarketplaceService::getCategories()
    {
        if (!database)
            return {};

        return database->getCategories();
    }

    Vector<DatabaseExtension> MarketplaceService::searchExtensions(String const& query, const ExtensionFilter& filter)
    {
        if (!database)
        {
            return {};
        }

        // Simple v1 search: split on '+' and match case-insensitively on title or author
        // Using database->getExtensions and filtering in memory for simplicity
        ExtensionFilter listFilter = filter;
        listFilter.query.removeAll();
        listFilter.page = 1;
        listFilter.pageSize = 10000; // fetch many, then filter in-memory

        auto all = database->getExtensions(listFilter);

        // Prepare terms
        Vector<String> terms;
        {
            String s = query;
            size_t start = 0;
            while (start <= s.getCount())
            {
                size_t pos = s.findFirstOf('+', start);
                String token = (pos == String::InvalidIndex) ? String(s.substring(start)) : String(s.substring(start, pos - start));
                // to lower
                std::transform(token.begin(), token.end(), token.begin(), [](unsigned char c)
                               {
                                   return static_cast<char>(std::tolower(c));
                               });
                if (!token.isEmpty())
                    terms.append(token);
                if (pos == String::InvalidIndex)
                    break;
                start = pos + 1;
            }
        }

        auto containsAny = [&](String const& haystackLower) -> bool
        {
            if (terms.isEmpty())
                return true;

            for (auto const& t : terms)
            {
                if (haystackLower.findFirstOf(t) != String::InvalidIndex)
                    return true;
            }

            return false;
        };

        Vector<DatabaseExtension> out;
        out.reserve(all.getCount());
        for (auto const& e : all)
        {
            String titleLower = e.title;
            std::transform(titleLower.begin(), titleLower.end(), titleLower.begin(), [](unsigned char c)
                           {
                               return static_cast<char>(std::tolower(c));
                           });
            String authorLower = e.author;
            std::transform(authorLower.begin(), authorLower.end(), authorLower.begin(), [](unsigned char c)
                           {
                               return static_cast<char>(std::tolower(c));
                           });

            if (containsAny(titleLower) || containsAny(authorLower))
            {
                out.append(e);
            }
        }

        return out;
    }

    Vector<DatabaseExtension> MarketplaceService::searchExtensions(String const& query)
    {
        ExtensionFilter defaultFilter;
        return searchExtensions(query, defaultFilter);
    }

    Vector<String> MarketplaceService::getSearchSuggestions(String const& partial)
    {
        // TODO: Implement search suggestions
        return {};
    }

    PublishResult MarketplaceService::publishExtension(PublishRequest const& request)
    {
        if (!validatePublishPermission(request.packagePath, request.publisherId))
        {
            return createErrorResult("Invalid publisher or package");
        }

        // Validate package
        if (!packageManager)
        {
            logError("publishExtension", "PackageManager not available");
            return createErrorResult("Package manager not initialized");
        }

        auto validationResult = packageManager->validatePackage(request.packagePath);
        if (!validationResult.isValid)
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "Package validation failed for: {}", request.packagePath);
            MOSAIC_LOG_ERROR("MarketplaceService", "Validation message: {}", validationResult.message);

            for (const auto& error : validationResult.errors)
            {
                MOSAIC_LOG_ERROR("MarketplaceService", "Validation error: {}", error);
            }

            for (const auto& warning : validationResult.warnings)
            {
                MOSAIC_LOG_WARNING("MarketplaceService", "Validation warning: {}", warning);
            }

            // Create detailed error response with troubleshooting info
            String mainMessage = validationResult.message.isEmpty() ? "Package validation failed" : validationResult.message;

            Vector<String> detailedErrors = validationResult.errors;

            // Add detailed troubleshooting information based on error patterns
            bool hasZipError = false;
            bool hasMissingExtensionManifest = false;
            bool hasJsonParseError = false;
            bool hasMissingMarketplaceData = false;
            bool hasCorruptedFile = false;

            for (const auto& error : validationResult.errors)
            {
                String lowerError = error;
                std::transform(lowerError.begin(), lowerError.end(), lowerError.begin(), ::tolower);

                if (lowerError.findFirst("zip") != String::InvalidIndex || lowerError.findFirst("extract") != String::InvalidIndex)
                    hasZipError = true;
                if (lowerError.findFirst("extension.json") != String::InvalidIndex)
                    hasMissingExtensionManifest = true;
                if (lowerError.findFirst("json") != String::InvalidIndex || lowerError.findFirst("parse") != String::InvalidIndex)
                    hasJsonParseError = true;
                if (lowerError.findFirst("marketplace.json") != String::InvalidIndex || lowerError.findFirst("no id found") != String::InvalidIndex)
                    hasMissingMarketplaceData = true;
                if (lowerError.findFirst("corrupted") != String::InvalidIndex || lowerError.findFirst("invalid") != String::InvalidIndex)
                    hasCorruptedFile = true;
            }

            if (hasCorruptedFile || hasZipError)
            {
                detailedErrors.append("🚨 PACKAGE ERROR: File is corrupted or invalid");
                detailedErrors.append("🔧 SOLUTION: Re-create your .json file as a valid ZIP archive");
                detailedErrors.append("📝 TIP: Ensure all files are included and the ZIP is not damaged");
            }

            if (hasJsonParseError)
            {
                detailedErrors.append("🚨 JSON ERROR: Invalid JSON syntax in marketplace.json");
                detailedErrors.append("🔧 SOLUTION: Check for missing commas, trailing commas, or malformed JSON");
                detailedErrors.append("📝 TIP: Validate your JSON using an online JSON validator");
            }

            if (hasMissingMarketplaceData)
            {
                detailedErrors.append("🚨 METADATA ERROR: marketplace.json is missing or invalid");
                detailedErrors.append("🔧 SOLUTION: Ensure marketplace.json contains 'id', 'name', and 'version' fields");
                detailedErrors.append("📝 EXAMPLE: {\"id\": \"my.extension\", \"name\": \"My Extension\", \"version\": \"1.0.0\"}");
            }

            if (hasMissingExtensionManifest)
            {
                detailedErrors.append("🚨 MANIFEST ERROR: extension.json file is missing");
                detailedErrors.append("🔧 SOLUTION: Ensure extension.json is at the root level of your package");
            }

            return createErrorResult(mainMessage, detailedErrors);
        }

        // Log validation warnings if present
        if (!validationResult.warnings.isEmpty())
        {
            MOSAIC_LOG_INFO("MarketplaceService", "Package validation completed with {} warnings", validationResult.warnings.getCount());

            for (const auto& warning : validationResult.warnings)
            {
                MOSAIC_LOG_WARNING("MarketplaceService", "Validation warning: {}", warning);
            }
        }
        else
        {
            MOSAIC_LOG_INFO("MarketplaceService", "Package validation successful: {}", request.packagePath);
        }

        // Extract package information
        auto packageInfo = packageManager->extractPackage(request.packagePath);
        if (!packageInfo)
        {
            return createErrorResult("🚨 EXTRACTION ERROR: Failed to extract package information",
                                     {"🔧 The package structure may be invalid or corrupted",
                                      "📝 Ensure your package contains valid extension.json and marketplace.json files"});
        }

        // Convert to database extension
        DatabaseExtension dbExtension;
        dbExtension.id = packageInfo->id;
        dbExtension.name = packageInfo->name;
        dbExtension.title = packageInfo->title;
        dbExtension.version = packageInfo->version;
        dbExtension.description = packageInfo->description;
        dbExtension.author = packageInfo->author;
        dbExtension.icon = packageInfo->icon;
        dbExtension.categories = packageInfo->categories;
        dbExtension.platforms = packageInfo->platforms;
        dbExtension.tags = packageInfo->tags;
        dbExtension.images = packageInfo->images;

        // Store package files (server will patch extension.json and rebuild full package)
        String storedPackagePath = packageManager->storePackage(request.packagePath, *packageInfo);
        if (storedPackagePath.isEmpty())
        {
            return createErrorResult("Failed to store package files");
        }

        // Insert into database
        if (!database->insertExtension(dbExtension))
        {
            // Clean up stored files on failure
            packageManager->removePackage(dbExtension.id);
            return createErrorResult("Failed to register extension in database");
        }

        // No temporary lean package to clean

        PublishResult result;
        result.success = true;
        result.extensionId = dbExtension.id;
        result.message = "Extension published successfully";

        MOSAIC_LOG_INFO("MarketplaceService", "Extension published: {} ({})", dbExtension.name, dbExtension.id);
        return result;
    }

    PublishResult MarketplaceService::updateExtension(String const& id, PublishRequest const& request)
    {
        // TODO: Implement extension updates with version checks
        return publishExtension(request);
    }

    bool MarketplaceService::deleteExtension(String const& id, String const& publisherId)
    {
        if (!validatePublishPermission(id, publisherId))
        {
            return false;
        }

        // Remove from database
        if (database && database->deleteExtension(id))
        {
            // Remove stored files
            if (packageManager)
            {
                packageManager->removePackage(id);
            }

            MOSAIC_LOG_INFO("MarketplaceService", "Extension deleted: {}", id);
            return true;
        }

        return false;
    }

    String MarketplaceService::getDownloadUrl(String const& id, String const& platform)
    {
        return generateDownloadUrl(id, platform);
    }

    bool MarketplaceService::recordDownload(String const& id, String const& version, String const& platform)
    {
        if (!database)
            return false;

        return database->recordDownload(id, version, platform);
    }

    bool MarketplaceService::recordDownload(String const& id, String const& version, String const& platform, String const& userHash, String const& ipAddress)
    {
        if (!database)
            return false;

        return database->recordDownload(id, version, platform, userHash, ipAddress);
    }

    SortedMap<String, int> MarketplaceService::getDownloadStats(String const& id)
    {
        if (!database)
            return {};

        return database->getDownloadStats(id);
    }

    bool MarketplaceService::submitRating(String const& id, int rating, String const& userHash)
    {
        if (!database || rating < 1 || rating > 5)
            return false;

        ExtensionRating dbRating;
        dbRating.extensionId = id;
        dbRating.rating = rating;
        dbRating.userHash = userHash;

        return database->submitRating(dbRating);
    }

    bool MarketplaceService::removeRating(String const& id, String const& userHash)
    {
        if (!database || id.isEmpty())
            return false;

        return database->removeRating(id, userHash);
    }

    Vector<ExtensionRating> MarketplaceService::getRatings(String const& id, int page, int pageSize)
    {
        if (!database)
            return {};

        return database->getRatings(id, page, pageSize);
    }

    double MarketplaceService::getAverageRating(String const& id)
    {
        if (!database)
            return 0.0;

        return database->calculateAverageRating(id);
    }

    bool MarketplaceService::deleteUserData(String const& userHash)
    {
        if (!database)
            return false;
        return database->deleteUserData(userHash);
    }

    MarketplaceStats MarketplaceService::getStats()
    {
        MarketplaceStats stats;

        if (database)
        {
            // Get basic counts
            ExtensionFilter allFilter;
            allFilter.pageSize = 10000; // Large number to get all
            auto extensions = database->getExtensions(allFilter);

            stats.totalExtensions = static_cast<int>(extensions.getCount());

            for (const auto& ext : extensions)
            {
                stats.totalDownloads += ext.downloadCount;
                stats.totalRatings += ext.ratingCount;

                // isFeatured removed from simplified schema
                if (false) // Always false since we removed featured functionality
                    stats.featuredExtensions++;

                for (const auto& category : ext.categories)
                {
                    stats.categoryCounts[category]++;
                }

                for (const auto& platform : ext.platforms)
                {
                    stats.platformCounts[platform]++;
                }
            }

            if (stats.totalRatings > 0)
            {
                // Calculate overall average (simplified)
                double totalRatingPoints = 0.0;
                for (const auto& ext : extensions)
                {
                    totalRatingPoints += ext.ratingAverage * ext.ratingCount;
                }
                stats.averageRating = totalRatingPoints / stats.totalRatings;
            }
        }

        return stats;
    }

    SortedMap<String, int> MarketplaceService::getCategoryStats()
    {
        auto stats = getStats();
        return stats.categoryCounts;
    }

    SortedMap<String, int> MarketplaceService::getPlatformStats()
    {
        auto stats = getStats();
        return stats.platformCounts;
    }

    PackageManager* MarketplaceService::getPackageManager() const
    {
        return packageManager;
    }

    bool MarketplaceService::setFeatured(String const& id, bool featured)
    {
        // TODO: Implement featured status update
        return false;
    }

    bool MarketplaceService::moderateExtension(String const& id, String const& action, String const& reason)
    {
        // TODO: Implement moderation
        return false;
    }

    Vector<DatabaseExtension> MarketplaceService::getPendingExtensions()
    {
        // TODO: Implement pending extensions (requires approval workflow)
        return {};
    }

    bool MarketplaceService::performMaintenance()
    {
        bool success = true;

        if (database)
        {
            // Simplified schema: no DB maintenance operations
        }

        if (packageManager)
        {
            success &= packageManager->cleanupTempFiles();
            success &= packageManager->cleanupOldPackages();
        }

        return success;
    }

    bool MarketplaceService::rebuildSearchIndex()
    {
        // Simplified schema: no search index; results are computed in-memory
        return true;
    }

    bool MarketplaceService::cleanupOldFiles()
    {
        if (!packageManager)
            return false;

        return packageManager->cleanupOldPackages(30); // 30 days
    }

    // Private helper methods
    bool MarketplaceService::processPackage(String const& packagePath, DatabaseExtension& extension)
    {
        // TODO: Implement package processing
        return true;
    }

    bool MarketplaceService::validatePackage(String const& packagePath)
    {
        if (!packageManager)
            return false;

        auto result = packageManager->validatePackage(packagePath);
        return result.isValid;
    }

    bool MarketplaceService::extractPackageMetadata(String const& packagePath, DatabaseExtension& extension)
    {
        // TODO: Implement metadata extraction
        return true;
    }

    bool MarketplaceService::storePackageFiles(String const& packagePath, const DatabaseExtension& extension)
    {
        // TODO: Implement file storage
        return true;
    }

    bool MarketplaceService::validateExtensionData(const DatabaseExtension& extension)
    {
        if (extension.id.isEmpty() || extension.name.isEmpty() || extension.version.isEmpty())
            return false;

        // Add more validation as needed
        return true;
    }

    bool MarketplaceService::validatePublishPermission(String const& extensionId, String const& publisherId)
    {
        // TODO: Implement proper permission checking
        return !publisherId.isEmpty();
    }

    String MarketplaceService::generateDownloadUrl(String const& extensionId, String const& platform)
    {
        // Simple URL generation - in production would include CDN URLs, signatures, etc.
        return "/api/v1/extensions/" + extensionId + "/download/" + platform;
    }

    String MarketplaceService::generateAssetUrl(String const& extensionId, String const& assetPath)
    {
        return "/api/v1/extensions/" + extensionId + "/assets/" + assetPath;
    }

    PublishResult MarketplaceService::createErrorResult(String const& message, const Vector<String>& errors)
    {
        PublishResult result;
        result.success = false;
        result.message = message;
        result.errors = errors;
        return result;
    }

    void MarketplaceService::logError(String const& operation, String const& error)
    {
        MOSAIC_LOG_ERROR("MarketplaceService", "{}: {}", operation, error);
    }

    void MarketplaceService::logWarning(String const& operation, String const& warning)
    {
        MOSAIC_LOG_WARNING("MarketplaceService", "{}: {}", operation, warning);
    }
}
