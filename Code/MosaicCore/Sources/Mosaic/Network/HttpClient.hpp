#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <future>
#include <mutex>

namespace Mosaic::Network
{
    struct HttpRequest final
    {
        String url;
        String method = "GET";
        String body;
        SortedMap<String, String> headers;
        int timeoutSeconds = 30;
        bool suppressErrors = false;
        bool enableCaching = false;
        int cacheTtlSeconds = 0;
        bool enableDedupe = true;
    };

    struct HttpResponse final
    {
        int statusCode = 0;
        String body;
        SortedMap<String, String> headers;
        String error;

        bool isSuccess() const
        {
            return statusCode >= 200 && statusCode < 300;
        }

        bool isJson() const;
    };

    using HttpCallback = Function<void(const HttpResponse&)>;
    using ProgressCallback = Function<void(usize downloaded, usize total)>;

    class HttpClient final
    {
    private:
        String baseUrl;
        SortedMap<String, String> defaultHeaders;
        int defaultTimeout = 30;
        struct CacheEntry
        {
            int statusCode;
            String body;
            SortedMap<String, String> headers;
            std::chrono::steady_clock::time_point expiry;
        };

        mutable std::mutex cacheMutex;
        HashMap<String, CacheEntry> responseCache;

        mutable std::mutex inFlightMutex;
        HashMap<String, std::shared_future<HttpResponse>> inFlight;

        struct ThrottleEntry final
        {
            HttpResponse lastResponse;
            std::chrono::steady_clock::time_point lastTime{};
            bool hasResponse = false;
        };

        mutable std::mutex throttleMutex;
        HashMap<String, ThrottleEntry> throttleMap;

    public:
        HttpClient() = default;

        explicit HttpClient(String const& baseUrl);

        HttpClient(HttpClient const& other)
            : baseUrl(other.baseUrl)
            , defaultHeaders(other.defaultHeaders)
            , defaultTimeout(other.defaultTimeout)
        {
        }

        HttpClient& operator=(HttpClient const& other)
        {
            if (this != &other)
            {
                baseUrl = other.baseUrl;
                defaultHeaders = other.defaultHeaders;
                defaultTimeout = other.defaultTimeout;
            }

            return *this;
        }

        // Synchronous requests
        HttpResponse getRequest(String const&, SortedMap<String, String> const& parameters = {});
        HttpResponse getRequest(String const&, SortedMap<String, String> const& parameters, bool suppressErrors);
        HttpResponse postRequest(String const&, String const& body, String const& contentType = "application/json");
        HttpResponse postRequest(String const&, String const& body, String const& contentType, bool suppressErrors);
        HttpResponse putRequest(String const&, String const& body, String const& contentType = "application/json");
        HttpResponse putRequest(String const&, String const& body, String const& contentType, bool suppressErrors);
        HttpResponse deleteRequest(String const&);
        HttpResponse deleteRequest(String const&, bool suppressErrors);
        HttpResponse request(HttpRequest const& request);

        // Asynchronous requests
        std::future<HttpResponse> getAsyncRequest(String const&, const SortedMap<String, String>& parameters = {});
        std::future<HttpResponse> getAsyncRequest(String const&, const SortedMap<String, String>& parameters, bool suppressErrors);
        std::future<HttpResponse> postAsyncRequest(String const&, String const& body, String const& contentType = "application/json");
        std::future<HttpResponse> requestAsync(HttpRequest const& request);
        HttpResponse requestThrottled(HttpRequest const& request, int minIntervalMs);
        std::future<HttpResponse> requestThrottledAsync(HttpRequest const& request, int minIntervalMs);

        // File downloads (path is relative to baseUrl, like other HTTP methods)
        bool downloadFile(String const&, String const& outputPath, ProgressCallback callback = nullptr);
        std::future<bool> downloadFileAsync(String const&, String const& outputPath, ProgressCallback callback = nullptr);

        // Configuration
        void setBaseUrl(String const& url);
        void setDefaultHeader(String const& name, String const& value);
        void setDefaultTimeout(int seconds);
        void clearDefaultHeaders();

        // Utilities
        // Deprecated: use UrlUtilities::urlEncode/buildQueryString

    private:
        String buildUrl(String const&, SortedMap<String, String> const& parameters = {}) const;
        HttpResponse performRequest(HttpRequest const& request);
        String makeCacheKey(HttpRequest const& request) const;
        void setupDefaultHeaders(HttpRequest& request) const;
    };
}
