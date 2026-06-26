#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Core/Deque.hpp"

#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/SettingsPath.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <thread>

using json = nlohmann::json;

namespace Mosaic
{
    MarketplaceService::MarketplaceService(SettingsService* settings, ExtensionService* extensions)
        : httpClient(std::make_unique<Network::HttpClient>())
        , settingsService(settings)
        , extensionService(extensions)
        , extensionsNeedRefresh(true)
        , categoriesNeedRefresh(true)
        , statsNeedRefresh(true)
    {
    }

    MarketplaceService::~MarketplaceService()
    {
        finalize();
    }

    bool MarketplaceService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        loadSettings();

        MOSAIC_LOG_DEBUG("MarketplaceService", "Cache directory: {}", cacheDirectory);
        MOSAIC_LOG_DEBUG("MarketplaceService", "Download directory: {}", downloadDirectory);

        if (!serverUrl.isEmpty())
        {
            httpClient->setBaseUrl(serverUrl);
        }

        // Create cache and download directories
        if (!cacheDirectory.isEmpty())
        {
            if (!FileUtilities::createDirectories(cacheDirectory))
            {
                logError("initialize", "Failed to create cache directory: " + cacheDirectory);
                return false;
            }

            MOSAIC_LOG_DEBUG("MarketplaceService", "Created cache directory: {}", cacheDirectory);
        }

        if (!downloadDirectory.isEmpty())
        {
            if (!FileUtilities::createDirectories(downloadDirectory))
            {
                logError("initialize", "Failed to create download directory: " + downloadDirectory);
                return false;
            }

            MOSAIC_LOG_DEBUG("MarketplaceService", "Created download directory: {}", downloadDirectory);
        }

        initialized = true;
        MOSAIC_LOG_INFO("MarketplaceService", "Initialized with server URL: {}", serverUrl);
        return true;
    }

    void MarketplaceService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        isShuttingDown.store(true);

        try
        {
            for (auto& [id, future] : activeInstalls)
            {
                if (future.valid())
                {
                    future.wait();
                }
            }
        }
        catch (...)
        {
        }

        activeInstalls.removeAll();

        saveSettings();

        initialized = false;
        MOSAIC_LOG_INFO("MarketplaceService", "Marketplace service finalized");
    }

    void MarketplaceService::setServerUrl(String const& url)
    {
        serverUrl = url;
        httpClient->setBaseUrl(url);

        // Clear cache when server changes
        clearCache();

        if (settingsService)
        {
            settingsService->registerSetting("marketplace/serverUrl", getDefaultServerUrl());
            settingsService->set("marketplace/serverUrl", url);
        }
    }

    bool MarketplaceService::isServerAvailable()
    {
        if (serverUrl.isEmpty())
        {
            return false;
        }

        try
        {
            auto response = httpClient->getRequest("/api/v1/health");
            return response.isSuccess();
        }
        catch (const std::exception& e)
        {
            logError("isServerAvailable", e.what());
            return false;
        }
    }

    String MarketplaceService::getServerVersion()
    {
        try
        {
            auto response = httpClient->getRequest("/api/v1/version");
            if (response.isSuccess() && response.isJson())
            {
                auto j = json::parse(response.body);
                return j.value("version", "unknown");
            }
        }
        catch (const std::exception& e)
        {
            logError("getServerVersion", e.what());
        }

        return "unknown";
    }

    Vector<MarketplaceExtension> MarketplaceService::getExtensions(const MarketplaceFilter& filter)
    {
        try
        {
            SortedMap<String, String> parameters;
            if (!filter.category.isEmpty())
                parameters["category"] = filter.category;
            if (!filter.platform.isEmpty())
                parameters["platform"] = filter.platform;
            if (!filter.author.isEmpty())
                parameters["author"] = filter.author;
            if (!filter.sortBy.isEmpty())
                parameters["sort"] = filter.sortBy;
            parameters["asc"] = filter.ascending ? "true" : "false";
            parameters["page"] = StringUtilities::toString(filter.page);
            parameters["pageSize"] = StringUtilities::toString(filter.pageSize);
            if (filter.featuredOnly)
                parameters["featured"] = "true";
            if (filter.minRating > 0)
                parameters["minRating"] = StringUtilities::toString(filter.minRating);

            auto response = httpClient->getRequest("/api/v1/extensions", parameters);
            if (response.isSuccess() && response.isJson())
            {
                auto extensions = parseExtensionsResponse(response.body);
                if (extensions)
                {
                    updateLocalState();

                    for (auto& ext : *extensions)
                    {
                        ext.isInstalled = isExtensionInstalled(ext.id);
                        if (ext.isInstalled)
                        {
                            ext.installedVersion = getInstalledVersion(ext.id);
                            ext.hasUpdate = hasUpdate(ext.id, ext.version);
                        }
                    }

                    return *extensions;
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("getExtensions", e.what());
        }

        return {};
    }

    Optional<MarketplaceExtension> MarketplaceService::getExtension(String const& id)
    {
        try
        {
            auto response = httpClient->getRequest("/api/v1/extensions/" + id);
            if (response.isSuccess() && response.isJson())
            {
                auto extension = parseExtensionResponse(response.body);
                if (extension)
                {
                    updateLocalState();
                    extension->isInstalled = isExtensionInstalled(extension->id);

                    if (extension->isInstalled)
                    {
                        extension->installedVersion = getInstalledVersion(extension->id);
                        extension->hasUpdate = hasUpdate(extension->id, extension->version);
                    }
                }
                return extension;
            }
        }
        catch (const std::exception& e)
        {
            logError("getExtension", e.what());
        }

        return std::nullopt;
    }

    Vector<String> MarketplaceService::getCategories()
    {
        if (!categoriesNeedRefresh && !cachedCategories.isEmpty())
            return cachedCategories;

        try
        {
            auto response = httpClient->getRequest("/api/v1/categories");
            if (response.isSuccess() && response.isJson())
            {
                auto categories = parseCategoriesResponse(response.body);
                if (categories)
                {
                    cachedCategories = *categories;
                    categoriesNeedRefresh = false;
                    return cachedCategories;
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("getCategories", e.what());
        }

        return {};
    }

    Vector<MarketplaceExtension> MarketplaceService::searchExtensions(String const& query, const MarketplaceFilter& filter)
    {
        try
        {
            SortedMap<String, String> parameters;
            parameters["q"] = query;
            if (!filter.category.isEmpty())
                parameters["category"] = filter.category;
            if (!filter.platform.isEmpty())
                parameters["platform"] = filter.platform;
            if (!filter.author.isEmpty())
                parameters["author"] = filter.author;
            if (!filter.sortBy.isEmpty())
                parameters["sort"] = filter.sortBy;
            parameters["asc"] = filter.ascending ? "true" : "false";
            parameters["page"] = StringUtilities::toString(filter.page);
            parameters["pageSize"] = StringUtilities::toString(filter.pageSize);

            auto response = httpClient->getRequest("/api/v1/search", parameters);
            if (response.isSuccess() && response.isJson())
            {
                auto extensions = parseExtensionsResponse(response.body);
                if (extensions)
                {
                    updateLocalState();

                    for (auto& ext : *extensions)
                    {
                        ext.isInstalled = isExtensionInstalled(ext.id);
                        if (ext.isInstalled)
                        {
                            ext.installedVersion = getInstalledVersion(ext.id);
                            ext.hasUpdate = hasUpdate(ext.id, ext.version);
                        }
                    }

                    return *extensions;
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("searchExtensions", e.what());
        }

        return {};
    }

    MarketplaceStats MarketplaceService::getStats()
    {
        if (!statsNeedRefresh && cachedStats)
            return *cachedStats;

        try
        {
            auto response = httpClient->getRequest("/api/v1/stats");
            if (response.isSuccess() && response.isJson())
            {
                auto stats = parseStatsResponse(response.body);
                if (stats)
                {
                    cachedStats = stats;
                    statsNeedRefresh = false;
                    return *stats;
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("getStats", e.what());
        }

        return {};
    }

    bool MarketplaceService::submitRating(String const& extensionId, int rating)
    {
        if (!httpClient || extensionId.isEmpty() || rating < 1 || rating > 5)
            return false;

        try
        {
            // Create JSON payload
            nlohmann::json payload;
            payload["rating"] = rating;

            auto response = httpClient->postRequest(
                "/api/v1/extensions/" + extensionId + "/rating",
                payload.dump(),
                "application/json");

            if (response.isSuccess())
            {
                // Rating submitted successfully
                // Force refresh of extension data to get updated ratings
                extensionsNeedRefresh = true;
                return true;
            }
        }
        catch (const std::exception& e)
        {
            logError("submitRating", e.what());
        }

        return false;
    }

    bool MarketplaceService::removeLatestRating(String const& extensionId)
    {
        if (!httpClient || extensionId.isEmpty())
            return false;

        try
        {
            auto response = httpClient->deleteRequest(
                "/api/v1/extensions/" + extensionId + "/rating");

            if (response.isSuccess())
            {
                // Rating removed successfully
                // Force refresh of extension data to get updated ratings
                extensionsNeedRefresh = true;
                return true;
            }
        }
        catch (const std::exception& e)
        {
            logError("removeLatestRating", e.what());
        }

        return false;
    }

    void MarketplaceService::setAuthUserKey(String const& userKey)
    {
        if (!httpClient)
        {
            return;
        }

        if (userKey.isEmpty())
        {
            // Clear header if signing out
            httpClient->clearDefaultHeaders();
            if (!serverUrl.isEmpty())
            {
                httpClient->setBaseUrl(serverUrl);
            }

            return;
        }

        httpClient->setDefaultHeader("X-User-Key", userKey);
    }

    // Async versions
    std::future<Vector<MarketplaceExtension>> MarketplaceService::getExtensionsAsync(const MarketplaceFilter& filter)
    {
        return std::async(
            std::launch::async, [this, filter]()
            {
                return getExtensions(filter);
            });
    }

    std::future<Optional<MarketplaceExtension>> MarketplaceService::getExtensionAsync(String const& id)
    {
        return std::async(
            std::launch::async, [this, id]()
            {
                return getExtension(id);
            });
    }

    std::future<Vector<MarketplaceExtension>> MarketplaceService::searchExtensionsAsync(String const& query, const MarketplaceFilter& filter)
    {
        return std::async(
            std::launch::async, [this, query, filter]()
            {
                return searchExtensions(query, filter);
            });
    }

    // Installation methods (simplified implementations)
    bool MarketplaceService::installExtension(String const& id, InstallProgressCallback progressCallback, InstallCompleteCallback completeCallback)
    {
        if (isInstalling(id))
        {
            if (completeCallback)
            {
                completeCallback(false, "Installation already in progress");
            }

            return false;
        }

        // Start installation in background
        auto future = std::async(
            std::launch::async, [this, id, progressCallback, completeCallback]()
            {
                bool success = false;
                String errorMessage;

                try
                {
                    // Work on local copies so we can release captured targets early
                    InstallProgressCallback progressFn = progressCallback;
                    InstallCompleteCallback completeFn = completeCallback;

                    if (progressFn && !isShuttingDown.load())
                    {
                        InstallProgress p;
                        p.stage = InstallProgress::Stage::Downloading;
                        p.progress = 0.0f;
                        p.message = "Downloading extension...";
                        progressFn(p);
                    }

                    String downloadPath = getDownloadPath(id);

                    if (!downloadExtension(id, downloadPath, isShuttingDown.load() ? nullptr : progressFn))
                    {
                        errorMessage = "Failed to download extension";
                        if (completeFn && !isShuttingDown.load())
                        {
                            completeFn(false, errorMessage);
                        }
                        // Release targets before exit
                        progressFn = nullptr;
                        completeFn = nullptr;
                        return false;
                    }

                    // Discover extension ID from package to determine if iter will shadow an existing loaded extension
                    String extractPath = downloadPath + "_extracted";

                    if (progressFn && !isShuttingDown.load())
                    {
                        InstallProgress p;
                        p.stage = InstallProgress::Stage::Extracting;
                        p.progress = 0.2f;
                        p.message = "Preparing for installation...";
                        progressFn(p);
                    }

                    FileUtilities::createDirectories(Path(extractPath));
                    String tempUnzipCmd = "cd \"" + extractPath + "\" && unzip -o \"" + downloadPath + "\" > /dev/null 2>&1";
                    int unzipResult = std::system(tempUnzipCmd.asPointer());

                    if (unzipResult != 0)
                    {
                        errorMessage = "Failed to extract package for inspection";
                        if (completeCallback && !isShuttingDown.load())
                        {
                            completeCallback(false, errorMessage);
                        }

                        return false;
                    }

                    String discoveredId;
                    // Try marketplace.json first
                    try
                    {
                        String marketplaceManifestPath = extractPath + "/marketplace.json";
                        if (FileUtilities::exists(Path(marketplaceManifestPath)))
                        {
                            std::ifstream mktFile(marketplaceManifestPath.stdString());
                            String mktContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());
                            auto mktJson = json::parse(mktContent);

                            if (mktJson.contains("name") && mktJson["name"].is_string())
                            {
                                discoveredId = mktJson["name"].get<String>();
                            }
                        }
                    }
                    catch (...)
                    {
                    }

                    if (progressFn && !isShuttingDown.load())
                    {
                        InstallProgress p;
                        p.stage = InstallProgress::Stage::Installing;
                        p.progress = 0.6f;
                        p.message = "Installing...";
                        progressFn(p);
                    }

                    // Perform actual install
                    success = extractAndInstallExtension(downloadPath, extractPath, isShuttingDown.load() ? nullptr : progressFn);

                    if (!success)
                    {
                        errorMessage = "Failed to install extension";
                        if (completeFn && !isShuttingDown.load())
                        {
                            completeFn(false, errorMessage);
                        }
                        progressFn = nullptr;
                        completeFn = nullptr;
                        return false;
                    }

                    if (progressFn && !isShuttingDown.load())
                    {
                        InstallProgress p;
                        p.stage = InstallProgress::Stage::Finalizing;
                        p.progress = 0.9f;
                        p.message = "Finalizing installation...";
                        progressFn(p);
                    }

                    // Cleanup temp files
                    cleanupInstallFiles(id);

                    if (!isShuttingDown.load())
                    {
                        updateLocalState();
                    }

                    success = true;

                    if (completeFn && !isShuttingDown.load())
                    {
                        completeFn(success, errorMessage);
                    }
                    progressFn = nullptr;
                    completeFn = nullptr;
                    return success;
                }
                catch (const std::exception& e)
                {
                    errorMessage = e.what();
                    // Release any captured targets before returning
                    InstallCompleteCallback completeLocal = completeCallback;

                    if (completeLocal && !isShuttingDown.load())
                        completeLocal(false, errorMessage);
                    return false;
                }
            });

        activeInstalls[id] = std::move(future);
        return true;
    }

    bool MarketplaceService::isInstalling(String const& id) const
    {
        auto iter = activeInstalls.find(id);
        if (iter == activeInstalls.end())
            return false;

        // Check if the future is ready
        return iter->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
    }

    Vector<String> MarketplaceService::getActiveInstalls() const
    {
        Vector<String> ids;
        ids.reserve(activeInstalls.getCount());
        for (auto const& kv : activeInstalls)
        {
            if (kv.second.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            {
                ids.append(kv.first);
            }
        }
        return ids;
    }

    void MarketplaceService::cancelInstallation(String const& id)
    {
        // No cooperative cancellation for background future yet.
        // Remove tracking so UI stops showing iter; operation will complete in background.
        auto iter = activeInstalls.find(id);
        if (iter != activeInstalls.end())
        {
            activeInstalls.remove(iter);
            MOSAIC_LOG_WARNING("MarketplaceService", "Cancel requested for installation '{}', but cancellation is not supported. Hiding from UI.", id);
        }
    }

    void MarketplaceService::refreshExtensions()
    {
        extensionsNeedRefresh = true;
        cachedExtensions.removeAll();
    }

    void MarketplaceService::refreshCategories()
    {
        categoriesNeedRefresh = true;
        cachedCategories.removeAll();
    }

    void MarketplaceService::refreshStats()
    {
        statsNeedRefresh = true;
        cachedStats.reset();
    }

    void MarketplaceService::clearCache()
    {
        refreshExtensions();
        refreshCategories();
        refreshStats();
    }

    void MarketplaceService::updateLocalState()
    {
        // This would sync with the local ExtensionService to check which extensions are installed
        // Implementation depends on the ExtensionService interface
    }

    bool MarketplaceService::isExtensionInstalled(String const& id) const
    {
        if (!extensionService)
            return false;

        // Only consider user-installed extensions
        auto userExtensions = extensionService->getUserExtensions();
        return std::any_of(userExtensions.begin(), userExtensions.end(), [&id](ExtensionInfo const& ext)
                           {
                               return ext.name == id;
                           });
    }

    String MarketplaceService::getInstalledVersion(String const& id) const
    {
        if (!extensionService)
            return "";

        auto userExtensions = extensionService->getUserExtensions();
        auto iter = std::find_if(userExtensions.begin(), userExtensions.end(), [&id](ExtensionInfo const& ext)
                                 {
                                     return ext.name == id;
                                 });

        return iter != userExtensions.end() ? iter->version : "";
    }

    bool MarketplaceService::hasUpdate(String const& id, String const& latestVersion) const
    {
        String installedVersion = getInstalledVersion(id);
        if (installedVersion.isEmpty())
            return false;

        // Simple version comparison - in reality, would use semantic versioning
        return installedVersion != latestVersion;
    }

    // Private helper methods
    Optional<Vector<MarketplaceExtension>> MarketplaceService::parseExtensionsResponse(String const& jsonStr)
    {
        try
        {
            auto j = json::parse(jsonStr);

            Vector<MarketplaceExtension> extensions;

            // Handle both direct array and wrapped response
            json dataArray;
            if (j.contains("data") && j["data"].is_array())
            {
                dataArray = j["data"];
            }
            else if (j.is_array())
            {
                dataArray = j;
            }
            else
            {
                return std::nullopt;
            }

            for (const auto& item : dataArray)
            {
                MarketplaceExtension ext;
                ext.name = item.value("name", "");
                ext.title = item.value("title", ext.name);
                // Local client-only id mirrors name
                ext.id = ext.name;
                ext.version = item.value("version", "");
                ext.description = item.value("description", "");
                ext.author = item.value("author", "");
                ext.rating = item.value("rating", 0.0);
                ext.ratingCount = item.value("ratingCount", 0);
                ext.downloadCount = item.value("downloadCount", 0);
                ext.packageSize = item.value("packageSize", 0);
                ext.createdAt = item.value("createdAt", "");
                ext.updatedAt = item.value("updatedAt", "");

                // Handle icon URL - always store as relative API path for HttpClient
                String relativeIconPath = item.value("icon", "");
                if (!relativeIconPath.isEmpty())
                {
                    if (auto index = relativeIconPath.firstIndex("/"); index.hasValue() && index.getValue() == 0)
                    {
                        // Already a proper API path like "/api/v1/images/ext/icon.png"
                        ext.iconUrl = relativeIconPath;
                    }
                    else
                    {
                        // Legacy format - convert to relative API path (HttpClient will add baseUrl)
                        ext.iconUrl = "/" + relativeIconPath;
                    }
                }
                else
                {
                    ext.iconUrl = "";
                }

                if (item.contains("categories") && item["categories"].is_array())
                {
                    for (const auto& cat : item["categories"])
                    {
                        ext.categories.append(cat);
                    }
                }

                if (item.contains("platforms") && item["platforms"].is_array())
                {
                    for (const auto& platform : item["platforms"])
                    {
                        ext.platforms.append(platform);
                    }
                }

                if (item.contains("tags") && item["tags"].is_array())
                {
                    for (const auto& tag : item["tags"])
                    {
                        ext.tags.append(tag);
                    }
                }

                // Handle image URLs - always store as relative API paths for HttpClient
                if (item.contains("images") && item["images"].is_array())
                {
                    for (const auto& relativeImagePath : item["images"])
                    {
                        String imagePath = relativeImagePath.get<String>();
                        if (auto index = imagePath.firstIndex("/"); index == 0)
                        {
                            // Already a proper API path like "/api/v1/images/ext/file.png"
                            ext.images.append(imagePath);
                        }
                        else
                        {
                            // Legacy format - convert to relative API path (HttpClient will add baseUrl)
                            ext.images.append("/" + imagePath);
                        }
                    }
                }

                extensions.append(ext);
            }

            return extensions;
        }
        catch (const std::exception& e)
        {
            logError("parseExtensionsResponse", e.what());
            return std::nullopt;
        }
    }

    Optional<MarketplaceExtension> MarketplaceService::parseExtensionResponse(String const& jsonStr)
    {
        try
        {
            auto j = json::parse(jsonStr);

            // Handle wrapped response
            json data = j.contains("data") ? j["data"] : j;

            MarketplaceExtension ext;
            ext.name = data.value("name", "");
            ext.title = data.value("title", ext.name);
            // Local client-only id mirrors name
            ext.id = ext.name;
            ext.version = data.value("version", "");
            ext.description = data.value("description", "");
            ext.author = data.value("author", "");
            ext.rating = data.value("rating", 0.0);
            ext.ratingCount = data.value("ratingCount", 0);
            ext.downloadCount = data.value("downloadCount", 0);
            ext.packageSize = data.value("packageSize", 0);
            ext.createdAt = data.value("createdAt", "");
            ext.updatedAt = data.value("updatedAt", "");

            // Handle icon URL - always store as relative API path for HttpClient
            String relativeIconPath = data.value("icon", "");
            if (!relativeIconPath.isEmpty())
            {
                if (auto index = relativeIconPath.firstIndex("/"); index == 0)
                {
                    // Already a proper API path like "/api/v1/images/ext/icon.png"
                    ext.iconUrl = relativeIconPath;
                }
                else
                {
                    // Legacy format - convert to relative API path (HttpClient will add baseUrl)
                    ext.iconUrl = "/" + relativeIconPath;
                }
            }
            else
            {
                ext.iconUrl = "";
            }

            // Parse arrays
            if (data.contains("categories") && data["categories"].is_array())
            {
                for (const auto& cat : data["categories"])
                {
                    ext.categories.append(cat);
                }
            }

            if (data.contains("platforms") && data["platforms"].is_array())
            {
                for (const auto& platform : data["platforms"])
                {
                    ext.platforms.append(platform);
                }
            }

            if (data.contains("tags") && data["tags"].is_array())
            {
                for (const auto& tag : data["tags"])
                {
                    ext.tags.append(tag);
                }
            }

            // Handle image URLs - always store as relative API paths for HttpClient
            if (data.contains("images") && data["images"].is_array())
            {
                for (const auto& relativeImagePath : data["images"])
                {
                    String imagePath = relativeImagePath.get<String>();

                    if (auto index = imagePath.firstIndex("/"); index == 0)
                    {
                        // Already a proper API path like "/api/v1/images/ext/file.png"
                        ext.images.append(imagePath);
                    }
                    else
                    {
                        // Legacy format - convert to relative API path (HttpClient will add baseUrl)
                        ext.images.append("/" + imagePath);
                    }
                }
            }

            return ext;
        }
        catch (const std::exception& e)
        {
            logError("parseExtensionResponse", e.what());
            return std::nullopt;
        }
    }

    Optional<Vector<String>> MarketplaceService::parseCategoriesResponse(String const& jsonStr)
    {
        try
        {
            auto j = json::parse(jsonStr);

            Vector<String> categories;

            json dataArray = j.contains("data") ? j["data"] : j;
            if (dataArray.is_array())
            {
                for (const auto& item : dataArray)
                {
                    categories.append(item);
                }
            }

            return categories;
        }
        catch (const std::exception& e)
        {
            logError("parseCategoriesResponse", e.what());
            return std::nullopt;
        }
    }

    Optional<MarketplaceStats> MarketplaceService::parseStatsResponse(String const& jsonStr)
    {
        try
        {
            auto j = json::parse(jsonStr);

            json data = j.contains("data") ? j["data"] : j;

            MarketplaceStats stats;
            stats.totalExtensions = data.value("totalExtensions", 0);
            stats.totalDownloads = data.value("totalDownloads", 0);
            stats.totalRatings = data.value("totalRatings", 0);
            stats.averageRating = data.value("averageRating", 0.0);
            stats.featuredExtensions = data.value("featuredExtensions", 0);

            if (data.contains("categoryCounts") && data["categoryCounts"].is_object())
            {
                for (const auto& [key, value] : data["categoryCounts"].items())
                {
                    stats.categoryCounts[key] = value;
                }
            }

            if (data.contains("platformCounts") && data["platformCounts"].is_object())
            {
                for (const auto& [key, value] : data["platformCounts"].items())
                {
                    stats.platformCounts[key] = value;
                }
            }

            return stats;
        }
        catch (const std::exception& e)
        {
            logError("parseStatsResponse", e.what());
            return std::nullopt;
        }
    }

    // Settings and configuration
    void MarketplaceService::loadSettings()
    {
        // Always set defaults first
        serverUrl = getDefaultServerUrl();
        cacheDirectory = getCacheDirectory();
        downloadDirectory = getDownloadDirectory();

        if (!settingsService)
        {
            MOSAIC_LOG_DEBUG("MarketplaceService", "No settings service - using defaults: serverUrl={}, cacheDirectory={}, downloadDirectory={}", serverUrl, cacheDirectory, downloadDirectory);
            return;
        }

        // Register settings with defaults
        settingsService->registerSetting("marketplace/serverUrl", getDefaultServerUrl());
        settingsService->registerSetting("marketplace/cacheDirectory", getCacheDirectory());
        settingsService->registerSetting("marketplace/downloadDirectory", getDownloadDirectory());

        // Load values and use them only if not empty
        String settingsServerUrl = settingsService->get<String>("marketplace/serverUrl");
        String settingsCacheDir = settingsService->get<String>("marketplace/cacheDirectory");
        String settingsDownloadDir = settingsService->get<String>("marketplace/downloadDirectory");

        if (!settingsServerUrl.isEmpty())
        {
            serverUrl = settingsServerUrl;
        }

        if (!settingsCacheDir.isEmpty())
        {
            cacheDirectory = settingsCacheDir;
        }

        if (!settingsDownloadDir.isEmpty())
        {
            downloadDirectory = settingsDownloadDir;
        }

        // Final validation - ensure no empty directories
        if (cacheDirectory.isEmpty())
        {
            cacheDirectory = getCacheDirectory();
            MOSAIC_LOG_WARNING("MarketplaceService", "Cache directory still empty, using fallback: {}", cacheDirectory);
        }

        if (downloadDirectory.isEmpty())
        {
            downloadDirectory = getDownloadDirectory();
            MOSAIC_LOG_WARNING("MarketplaceService", "Download directory still empty, using fallback: {}", downloadDirectory);
        }

        MOSAIC_LOG_DEBUG("MarketplaceService", "Final settings: serverUrl='{}', cacheDirectory='{}', downloadDirectory='{}'", serverUrl, cacheDirectory, downloadDirectory);
    }

    void MarketplaceService::saveSettings()
    {
        if (!settingsService)
            return;

        settingsService->set("marketplace/serverUrl", serverUrl);
        settingsService->set("marketplace/cacheDirectory", cacheDirectory);
        settingsService->set("marketplace/downloadDirectory", downloadDirectory);
        settingsService->save();
    }

    String MarketplaceService::getDefaultServerUrl() const
    {
        return "http://127.0.0.1:8080";
    }

    String MarketplaceService::getCacheDirectory() const
    {
        return DirectoryUtilities::getAppDataSubdirectory(".marketplace-cache");
    }

    String MarketplaceService::getDownloadDirectory() const
    {
        return DirectoryUtilities::getAppDataSubdirectory(".marketplace-downloads");
    }

    String MarketplaceService::getCurrentPlatform() const
    {
#ifdef MOSAIC_PLATFORM_MACOS
        return "macOS";
#elif defined(MOSAIC_PLATFORM_WINDOWS)
        return "Windows";
#elif defined(MOSAIC_PLATFORM_LINUX)
        return "Linux";
#else
        return ""; // Return empty string to signal detection failure
#endif
    }

    // Stub implementations for installation methods
    String MarketplaceService::getDownloadUrl(String const& extensionId, String const& platform)
    {
        String platformParam = platform.isEmpty() ? getCurrentPlatform() : platform;

        if (platformParam.isEmpty())
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "Cannot determine platform for download URL. Platform detection failed.");
            return "";
        }

        return "/api/v1/extensions/" + extensionId + "/download/" + platformParam;
    }

    String MarketplaceService::getDownloadPath(String const& extensionId)
    {
        // Ensure download directory is set
        String dir = downloadDirectory;
        if (dir.isEmpty())
        {
            dir = getDownloadDirectory();
        }

        String path = dir + "/" + extensionId + ".mosaicpkg";
        MOSAIC_LOG_DEBUG("MarketplaceService", "Generated download path for {}: '{}' (downloadDirectory: '{}')", extensionId, path, dir);
        return path;
    }

    bool MarketplaceService::downloadExtension(String const& id, String const& downloadPath, InstallProgressCallback progressCallback)
    {
        try
        {
            String downloadUrl = getDownloadUrl(id);

            // Check if platform detection failed
            if (downloadUrl.isEmpty())
            {
                logError("downloadExtension", "Cannot download - platform detection failed");
                return false;
            }

            Network::ProgressCallback netProgressCallback = nullptr;
            if (progressCallback)
            {
                netProgressCallback = [progressCallback](size_t downloaded, size_t total)
                {
                    InstallProgress progress;
                    progress.stage = InstallProgress::Stage::Downloading;
                    progress.progress = total > 0 ? static_cast<float>(downloaded) / static_cast<float>(total) : 0.0f;
                    progress.message = "Downloading... " + StringUtilities::toString(downloaded / 1024) + " KB";
                    progressCallback(progress);
                };
            }

            return httpClient->downloadFile(downloadUrl, downloadPath, netProgressCallback);
        }
        catch (const std::exception& e)
        {
            logError("downloadExtension", e.what());
            return false;
        }
    }

    bool MarketplaceService::extractAndInstallExtension(String const& packagePath, String const& extractPath, InstallProgressCallback progressCallback)
    {
        try
        {
            if (progressCallback)
            {
                InstallProgress progress;
                progress.stage = InstallProgress::Stage::Extracting;
                progress.progress = 0.2f;
                progress.message = "Preparing for installation...";
                progressCallback(progress);
            }

            // Get the user extensions directory from ExtensionService
            if (!extensionService)
            {
                logError("extractAndInstallExtension", "ExtensionService not available");
                return false;
            }

            String userExtensionsDir = extensionService->getUserExtensionsDirectory();
            if (userExtensionsDir.isEmpty())
            {
                logError("extractAndInstallExtension", "Could not determine user extensions directory");
                return false;
            }

            // Create user extensions directory if iter doesn't exist
            FileUtilities::createDirectories(Path(userExtensionsDir));

            if (progressCallback)
            {
                InstallProgress progress;
                progress.stage = InstallProgress::Stage::Extracting;
                progress.progress = 0.4f;
                progress.message = "Extracting package to temporary location...";
                progressCallback(progress);
            }

            // First, extract to temporary location to read the manifest and get the extension ID
            String tempExtractPath = extractPath;
            FileUtilities::createDirectories(Path(tempExtractPath));

            String unzipCommand = "cd \"" + tempExtractPath + "\" && unzip -o \"" + packagePath + "\" > /dev/null 2>&1";
            int result = std::system(unzipCommand.asPointer());

            if (result != 0)
            {
                logError("extractAndInstallExtension", "Failed to extract package to temp location: " + packagePath + " to: " + tempExtractPath);
                return false;
            }

            // Determine extension install directory name
            // Prefer marketplace.json name if available, fallback to extension.json id/name
            String extensionId;

            // Try marketplace.json first
            String marketplaceManifestPath = tempExtractPath + "/marketplace.json";
            if (FileUtilities::exists(Path(marketplaceManifestPath)))
            {
                try
                {
                    std::ifstream mktFile(marketplaceManifestPath.stdString());
                    String mktContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());
                    auto mktJson = json::parse(mktContent);

                    if (mktJson.contains("name") && mktJson["name"].is_string())
                    {
                        extensionId = mktJson["name"].get<String>();
                    }
                }
                catch (const std::exception&)
                {
                }
            }

            // Fallback to extension.json
            if (extensionId.isEmpty())
            {
                String manifestPath = tempExtractPath + "/extension.json";
                if (!FileUtilities::exists(Path(manifestPath)))
                {
                    logError("extractAndInstallExtension", "extension.json not found in extracted package: " + manifestPath);
                    return false;
                }

                try
                {
                    std::ifstream manifestFile(manifestPath.stdString());
                    String manifestContent((std::istreambuf_iterator<char>(manifestFile)), std::istreambuf_iterator<char>());
                    auto extJson = json::parse(manifestContent);

                    if (extJson.contains("id") && extJson["id"].is_string())
                    {
                        extensionId = extJson["id"].get<String>();
                    }
                    else if (extJson.contains("name") && extJson["name"].is_string())
                    {
                        extensionId = extJson["name"].get<String>();
                    }
                }
                catch (const std::exception&)
                {
                    logError("extractAndInstallExtension", "Failed to parse extension.json");
                    return false;
                }
            }

            if (extensionId.isEmpty())
            {
                logError("extractAndInstallExtension", "Could not determine extension ID from manifests");
                return false;
            }

            if (progressCallback)
            {
                InstallProgress progress;
                progress.stage = InstallProgress::Stage::Installing;
                progress.progress = 0.7f;
                progress.message = "Installing extension " + extensionId + "...";
                progressCallback(progress);
            }

            // Create extension-specific directory in user extensions
            String extensionTargetDir = userExtensionsDir + "/" + extensionId;

            // Remove existing extension if iter exists
            if (FileUtilities::exists(Path(extensionTargetDir)))
            {
                FileUtilities::removeAll(Path(extensionTargetDir));
            }

            // Move the extracted files to the target directory
            FileUtilities::createDirectories(Path(extensionTargetDir));

            // Copy all files from temp extract to target directory
            FileUtilities::copyDirectoryRecursively(Path(tempExtractPath), Path(extensionTargetDir), true);

            // Clean up temp extraction
            FileUtilities::removeAll(Path(tempExtractPath));

            MOSAIC_LOG_INFO("MarketplaceService", "Successfully installed extension {} to: {}", extensionId, extensionTargetDir);

            if (progressCallback)
            {
                InstallProgress progress;
                progress.stage = InstallProgress::Stage::Installing;
                progress.progress = 0.9f;
                progress.message = "Refreshing extensions...";
                progressCallback(progress);
            }

            // Refresh extensions to pick up the newly installed extension
            extensionService->refreshAvailableExtensions();

            if (progressCallback)
            {
                InstallProgress progress;
                progress.stage = InstallProgress::Stage::Complete;
                progress.progress = 1.0f;
                progress.message = "Installation complete";
                progressCallback(progress);
            }

            return true;
        }
        catch (const std::exception& e)
        {
            logError("extractAndInstallExtension", e.what());
            return false;
        }
    }

    bool MarketplaceService::validateExtensionPackage(String const& packagePath)
    {
        // Basic validation - check file exists and has reasonable size
        try
        {
            return FileUtilities::exists(Path(packagePath)) && FileUtilities::fileSize(Path(packagePath)) > 0;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    void MarketplaceService::cleanupInstallFiles(String const& extensionId)
    {
        try
        {
            String downloadPath = getDownloadPath(extensionId);
            FileUtilities::remove(Path(downloadPath));
            FileUtilities::removeAll(Path(downloadPath + "_extracted"));
        }
        catch (const std::exception& e)
        {
            logWarning("cleanupInstallFiles", e.what());
        }
    }

    // Image management implementations
    void MarketplaceService::downloadExtensionImage(String const& extensionId, String const& imagePath, std::function<void(bool, String const&)> callback)
    {
        if (serverUrl.isEmpty() || !httpClient)
        {
            if (callback)
            {
                callback(false, "Server not configured");
            }

            return;
        }

        // Extract filename from imagePath (e.g., "images/ext123/icon.png" -> "icon.png")
        auto lastSlash = imagePath.lastIndexOf('/');
        String filename = (lastSlash.hasValue()) ? imagePath.substring(lastSlash.getValue() + 1) : imagePath;

        // Check if already cached
        if (hasImageInCache(extensionId, filename))
        {
            if (callback)
                callback(true, getCachedImagePath(extensionId, filename));
            return;
        }

        // Create cache directory for this extension
        String imageCacheDir = getCacheDirectory() + "/images/" + extensionId;
        try
        {
            FileUtilities::createDirectories(Path(imageCacheDir));
        }
        catch (const std::exception& e)
        {
            if (callback)
            {
                callback(false, "Failed to create cache directory: " + String(e.what()));
            }

            return;
        }

        // Download image asynchronously
        std::thread(
            [this, extensionId, imagePath, filename, imageCacheDir, callback]()
            {
                try
                {
                    // imagePath should now be a relative API path like "/api/v1/images/ext/file.png"
                    // HttpClient will combine this with baseUrl automatically
                    String imageUrl = imagePath;

                    String localPath = imageCacheDir + "/" + filename;

                    MOSAIC_LOG_INFO("MarketplaceService", "Downloading image: {} -> {}", imageUrl, localPath);
                    MOSAIC_LOG_INFO("MarketplaceService", "Debug: extensionId={}, imagePath={}, filename={}", extensionId, imagePath, filename);

                    auto response = httpClient->getRequest(imageUrl);

                    if (response.isSuccess() && response.statusCode == 200 && !response.body.isEmpty())
                    {
                        // Write image to file
                        std::ofstream file(localPath.stdString(), std::ios::binary);
                        if (file.is_open())
                        {
                            file.write(response.body.asPointer(), response.body.getCount());
                            file.close();

                            MOSAIC_LOG_INFO("MarketplaceService", "Image downloaded successfully: {}", localPath);

                            if (callback)
                                callback(true, localPath);
                        }
                        else
                        {
                            MOSAIC_LOG_ERROR("MarketplaceService", "Failed to write image file: {}", localPath);

                            if (callback)
                                callback(false, "Failed to write image file");
                        }
                    }
                    else
                    {
                        String error = "HTTP " + StringUtilities::toString(response.statusCode);
                        MOSAIC_LOG_ERROR("MarketplaceService", "Failed to download image: {}", error);
                        if (callback)
                            callback(false, error);
                    }
                }
                catch (const std::exception& e)
                {
                    MOSAIC_LOG_ERROR("MarketplaceService", "Exception downloading image: {}", e.what());

                    if (callback)
                        callback(false, e.what());
                }
            })
            .detach();
    }

    String MarketplaceService::getCachedImagePath(String const& extensionId, String const& imageName) const
    {
        return getCacheDirectory() + "/images/" + extensionId + "/" + imageName;
    }

    bool MarketplaceService::hasImageInCache(String const& extensionId, String const& imageName) const
    {
        String imagePath = getCachedImagePath(extensionId, imageName);
        try
        {
            return FileUtilities::exists(Path(imagePath)) && FileUtilities::fileSize(Path(imagePath)) > 0;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    void MarketplaceService::clearImageCache()
    {
        String imageCacheDir = getCacheDirectory() + "/images";
        try
        {
            if (FileUtilities::exists(Path(imageCacheDir)))
            {
                FileUtilities::removeAll(Path(imageCacheDir));
                MOSAIC_LOG_INFO("MarketplaceService", "Cleared all image cache: {}", imageCacheDir);
            }
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "Failed to clear image cache: {}", e.what());
        }
    }

    void MarketplaceService::clearImageCache(String const& extensionId)
    {
        String extensionCacheDir = getCacheDirectory() + "/images/" + extensionId;
        try
        {
            if (FileUtilities::exists(Path(extensionCacheDir)))
            {
                FileUtilities::removeAll(Path(extensionCacheDir));
                MOSAIC_LOG_INFO("MarketplaceService", "Cleared image cache for extension {}: {}", extensionId, extensionCacheDir);
            }
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceService", "Failed to clear image cache for extension {}: {}", extensionId, e.what());
        }
    }

    bool MarketplaceService::uninstallExtension(String const& id)
    {
        MOSAIC_LOG_INFO("MarketplaceService", "Starting uninstall for extension: {}", id);

        if (!extensionService)
        {
            logError("uninstallExtension", "Extension service not available");
            return false;
        }

        try
        {
            // If not installed, nothing to do
            if (!isExtensionInstalled(id))
            {
                logWarning("uninstallExtension", "Extension not installed: " + id);
                return false;
            }

            // Snapshot currently enabled extensions
            Vector<String> enabledNames = extensionService->getEnabledExtensionNames();
            HashSet<String> enabledSet(enabledNames.begin(), enabledNames.end());
            [[maybe_unused]] bool wasTargetEnabled = enabledSet.find(id) != enabledSet.end();

            // Build closure of active dependents (enabled only)
            HashSet<String> affected;
            Deque<String> queue;
            affected.insert(id);
            queue.pushBack(id);
            while (!queue.isEmpty())
            {
                String current = queue.front();
                queue.popFront();
                Vector<String> dependents = extensionService->getActiveDependents(current);
                for (String const& dep : dependents)
                {
                    if (enabledSet.find(dep) == enabledSet.end())
                    {
                        continue;
                    }

                    if (affected.insert(dep).second)
                    {
                        queue.pushBack(dep);
                    }
                }
            }

            // Compute topological order among enabled set for unload/reload ordering
            HashMap<String, int> indegree;
            HashMap<String, Vector<String>> graph; // dep -> [dependents]
            for (String const& name : enabledNames)
            {
                indegree[name] = 0;
            }
            for (String const& name : enabledNames)
            {
                ExtensionInfo* info = extensionService->getExtensionByName(name);
                if (info == nullptr)
                {
                    continue;
                }
                for (String const& dep : info->dependencies)
                {
                    if (enabledSet.find(dep) == enabledSet.end())
                    {
                        continue;
                    }
                    graph[dep].append(name);
                    indegree[name] += 1;
                }
            }

            Deque<String> q;

            for (auto const& kv : indegree)
            {
                if (kv.second == 0)
                {
                    q.pushBack(kv.first);
                }
            }
            Vector<String> topo;
            while (!q.isEmpty())
            {
                String u = q.front();
                q.popFront();
                topo.append(u);
                auto iter = graph.find(u);
                if (iter != graph.end())
                {
                    for (String const& v : iter->second)
                    {
                        auto idit = indegree.find(v);
                        if (idit != indegree.end())
                        {
                            idit->second -= 1;

                            if (idit->second == 0)
                            {
                                q.pushBack(v);
                            }
                        }
                    }
                }
            }

            // Unload dependents then target
            Vector<String> unloadList;

            for (auto iter = topo.rbegin(); iter != topo.rend(); ++iter)
            {
                if (affected.find(*iter) != affected.end())
                {
                    unloadList.append(*iter);
                }
            }
            for (String const& name : unloadList)
            {
                extensionService->requestDeferredUnload(name);
            }

            // Remove the user extension and refresh available extensions
            bool removeSuccess = extensionService->removeUserExtension(id);
            if (!removeSuccess)
            {
                logError("uninstallExtension", "Failed to uninstall extension: " + id);
                return false;
            }

            // Refresh discovery (redundant with remove but safe)
            extensionService->refreshAvailableExtensions();

            // Reload previously-enabled affected extensions in forward topological order
            Vector<String> reloadList;

            for (String const& name : topo)
            {
                if (affected.find(name) != affected.end() && enabledSet.find(name) != enabledSet.end())
                {
                    reloadList.append(name);
                }
            }
            for (String const& name : reloadList)
            {
                extensionService->requestDeferredLoad(name);
            }

            MOSAIC_LOG_INFO("MarketplaceService", "Extension uninstalled successfully: {}", id);

            // Update local state to reflect the uninstall
            updateLocalState();
            extensionsNeedRefresh = true;

            return true;
        }
        catch (const std::exception& e)
        {
            logError("uninstallExtension", "Exception during uninstall: " + String(e.what()));
            return false;
        }
    }

    bool MarketplaceService::updateExtension(String const& id, InstallProgressCallback progressCallback, InstallCompleteCallback completeCallback)
    {
        if (isInstalling(id))
        {
            if (completeCallback)
            {
                completeCallback(false, "Installation already in progress");
            }

            return false;
        }

        if (!extensionService)
        {
            if (completeCallback)
            {
                completeCallback(false, "Extension service not available");
            }

            return false;
        }

        auto progressCbPtr = std::make_shared<InstallProgressCallback>(progressCallback);
        auto completeCbPtr = std::make_shared<InstallCompleteCallback>(completeCallback);

        auto future = std::async(
            std::launch::async, [this, id, progressCbPtr, completeCbPtr]()
            {
                bool success = false;
                String errorMessage;

                try
                {
                    // Snapshot currently enabled extensions
                    Vector<String> enabledNames = extensionService->getEnabledExtensionNames();
                    HashSet<String> enabledSet(enabledNames.begin(), enabledNames.end());
                    [[maybe_unused]] bool wasTargetEnabled = enabledSet.find(id) != enabledSet.end();

                    // Build closure of active dependents (excluding built-ins)
                    HashSet<String> affected;
                    Deque<String> queue;
                    affected.insert(id);
                    queue.pushBack(id);

                    while (!queue.isEmpty())
                    {
                        String current = queue.front();
                        queue.popFront();

                        Vector<String> dependents = extensionService->getActiveDependents(current);
                        for (String const& dep : dependents)
                        {
                            // Only consider currently enabled (loaded) non-builtin extensions
                            if (enabledSet.find(dep) == enabledSet.end())
                            {
                                continue;
                            }

                            if (affected.insert(dep).second)
                            {
                                queue.pushBack(dep);
                            }
                        }
                    }

                    // Compute topological order for enabled set to derive unload/reload order
                    // Build adjacency and indegree among enabled set
                    HashMap<String, int> indegree;
                    HashMap<String, Vector<String>> graph; // dep -> [dependents]

                    for (String const& name : enabledNames)
                    {
                        indegree[name] = 0;
                    }

                    for (String const& name : enabledNames)
                    {
                        ExtensionInfo* info = extensionService->getExtensionByName(name);
                        if (info == nullptr)
                        {
                            continue;
                        }
                        for (String const& dep : info->dependencies)
                        {
                            if (enabledSet.find(dep) == enabledSet.end())
                            {
                                continue;
                            }

                            graph[dep].append(name);
                            indegree[name] += 1;
                        }
                    }

                    // Kahn's algorithm
                    Deque<String> q;

                    for (auto const& kv : indegree)
                    {
                        if (kv.second == 0)
                        {
                            q.pushBack(kv.first);
                        }
                    }

                    Vector<String> topo;
                    while (!q.isEmpty())
                    {
                        String u = q.front();
                        q.popFront();
                        topo.append(u);
                        auto iter = graph.find(u);
                        if (iter != graph.end())
                        {
                            for (String const& v : iter->second)
                            {
                                auto idit = indegree.find(v);
                                if (idit != indegree.end())
                                {
                                    idit->second -= 1;
                                    if (idit->second == 0)
                                    {
                                        q.pushBack(v);
                                    }
                                }
                            }
                        }
                    }

                    // Derive unload list: reverse topological order filtered by affected
                    Vector<String> unloadList;

                    for (auto iter = topo.rbegin(); iter != topo.rend(); ++iter)
                    {
                        if (affected.find(*iter) != affected.end())
                        {
                            unloadList.append(*iter);
                        }
                    }

                    // Stage: Finalizing (pre-unload)
                    if (progressCbPtr && *progressCbPtr)
                    {
                        InstallProgress progress;
                        progress.stage = InstallProgress::Stage::Finalizing;
                        progress.progress = 0.05f;
                        progress.message = "Preparing to update (unloading dependents)...";
                        (*progressCbPtr)(progress);
                    }

                    // Unload dependents first, then target (per unloadList order)
                    for (String const& name : unloadList)
                    {
                        extensionService->requestDeferredUnload(name);
                    }

                    // Download and install the new version
                    if (progressCbPtr && *progressCbPtr)
                    {
                        InstallProgress progress;
                        progress.stage = InstallProgress::Stage::Downloading;
                        progress.progress = 0.1f;
                        progress.message = "Downloading update...";
                        (*progressCbPtr)(progress);
                    }

                    String downloadPath = getDownloadPath(id);

                    if (!downloadExtension(id, downloadPath, (progressCbPtr ? *progressCbPtr : InstallProgressCallback{})))
                    {
                        errorMessage = "Failed to download extension";
                        if (completeCbPtr && *completeCbPtr)
                        {
                            (*completeCbPtr)(false, errorMessage);
                        }

                        return false;
                    }

                    if (progressCbPtr && *progressCbPtr)
                    {
                        InstallProgress progress;
                        progress.stage = InstallProgress::Stage::Installing;
                        progress.progress = 0.6f;
                        progress.message = "Installing update...";
                        (*progressCbPtr)(progress);
                    }

                    String extractPath = downloadPath + "_extracted";

                    if (!extractAndInstallExtension(downloadPath, extractPath, (progressCbPtr ? *progressCbPtr : InstallProgressCallback{})))
                    {
                        errorMessage = "Failed to install extension";
                        if (completeCbPtr && *completeCbPtr)
                        {
                            (*completeCbPtr)(false, errorMessage);
                        }

                        return false;
                    }

                    cleanupInstallFiles(id);

                    // Refresh discovery
                    extensionService->refreshAvailableExtensions();

                    // Compute reload order: forward topological filtered by previously-enabled affected ones
                    Vector<String> reloadList;

                    for (String const& name : topo)
                    {
                        if (affected.find(name) != affected.end() && enabledSet.find(name) != enabledSet.end())
                        {
                            reloadList.append(name);
                        }
                    }

                    // Stage: Finalizing (reload)
                    if (progressCbPtr && *progressCbPtr)
                    {
                        InstallProgress progress;
                        progress.stage = InstallProgress::Stage::Finalizing;
                        progress.progress = 0.9f;
                        progress.message = "Reloading updated extensions...";
                        (*progressCbPtr)(progress);
                    }

                    for (String const& name : reloadList)
                    {
                        extensionService->requestDeferredLoad(name);
                    }

                    if (progressCbPtr && *progressCbPtr)
                    {
                        InstallProgress progress;
                        progress.stage = InstallProgress::Stage::Complete;
                        progress.progress = 1.0f;
                        progress.message = "Update complete";
                        (*progressCbPtr)(progress);
                    }

                    success = true;
                }
                catch (std::exception const& e)
                {
                    errorMessage = e.what();
                }

                if (completeCbPtr && *completeCbPtr)
                {
                    (*completeCbPtr)(success, errorMessage);
                }
                return success;
            });

        activeInstalls[id] = std::move(future);
        return true;
    }

    void MarketplaceService::logError(String const& operation, String const& error)
    {
        MOSAIC_LOG_ERROR("MarketplaceService", "{}: {}", operation, error);
    }

    void MarketplaceService::logWarning(String const& operation, String const& warning)
    {
        MOSAIC_LOG_WARNING("MarketplaceService", "{}: {}", operation, warning);
    }

    bool MarketplaceService::installExtensionFromPackage(String const& packagePath, InstallProgressCallback progressCallback, InstallCompleteCallback completeCallback)
    {
        if (packagePath.isEmpty())
        {
            if (completeCallback)
            {
                completeCallback(false, "Empty package path");
            }

            return false;
        }

        try
        {
            // Validate local package
            if (!validateExtensionPackage(packagePath))
            {
                if (completeCallback)
                {
                    completeCallback(false, "Invalid package file");
                }

                return false;
            }

            // Create a temp extract path next to the package
            Path pkg(packagePath);
            String extractPath = (pkg.parentPath() / (pkg.stem() + "_extracted")).string();

            bool ok = extractAndInstallExtension(packagePath, extractPath, progressCallback);

            if (completeCallback)
            {
                completeCallback(ok, ok ? String() : String("Failed to install package"));
            }

            return ok;
        }
        catch (const std::exception& e)
        {
            logError("installExtensionFromPackage", e.what());
            if (completeCallback)
                completeCallback(false, e.what());
            return false;
        }
    }
}
