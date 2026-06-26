#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Network/HttpClient.hpp"

#include <atomic>
#include <functional>
#include <future>

namespace Mosaic
{
    struct NewsArticle final
    {
        String id;
        String title;
        String description;
        String url;
        String imageUrl;
        String sourceName;
        String author;
        String publishedAt;
        std::chrono::system_clock::time_point publishedTime;
    };

    struct NewsData final
    {
        bool isValid = false;
        String status;
        Vector<NewsArticle> articles;
        int totalReturned = 0;
    };

    /// @brief News fetching service with filters
    class NewsService final
    {
    private:
        NewsData currentData;
        bool isLoading = false;
        String baseUrl;
        String apiKey;
        String language;
        String country;
        String category;
        int maxAgeHours = 24;
        int page = 1;
        int pageSize = 50;

        std::future<void> fetchTask;
        std::atomic<bool> shouldStop{false};
        Network::HttpClient httpClient;
        HashMap<String, std::future<bool>> activeImageDownloads;

        std::chrono::steady_clock::time_point nextAllowedRequest = std::chrono::steady_clock::time_point::min();
        std::chrono::steady_clock::time_point lastRequestTime = std::chrono::steady_clock::time_point::min();
        int minRequestIntervalMs = 1200;

        using DataCallback = std::function<void(NewsData const&)>;  // Callback when data updates
        using LoadingCallback = std::function<void(bool)>;          // Callback when loading state changes
        using ErrorCallback = std::function<void(String const&)>;   // Callback when an error occurs

        DataCallback dataCallback;
        LoadingCallback loadingCallback;
        ErrorCallback errorCallback;

    public:
        NewsService();
        ~NewsService();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(NewsService);

        bool initialize();
        void finalize();

        void refresh();
        void loadMore();

        NewsData const& getCurrentData() const
        {
            return currentData;
        }
        bool getIsLoading() const
        {
            return isLoading;
        }

        void setFilters(String const& languageCode,
                        String const& countryCode,
                        String const& categoryName,
                        int maxHours);

        void setApi(String const& base, String const& key);

        void setDataCallback(DataCallback callback);
        void setLoadingCallback(LoadingCallback callback);
        void setErrorCallback(ErrorCallback callback);

    private:
        void fetchAsync();
        NewsData fetchSync();
        NewsData parseResponse(String const& jsonText);

        // Image caching
        String getImageCacheDir() const;
        String buildCachedImagePath(String const& imageUrl) const;

    public:
        String getCachedImagePath(String const& imageUrl) const
        {
            return buildCachedImagePath(imageUrl);
        }
        void ensureImageCachedAsync(String const& imageUrl);
    };
}
