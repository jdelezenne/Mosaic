#include "Mosaic/Network/HttpClient.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Network/Url.hpp"

#include <chrono>
#include <iomanip>
#include <mutex>
#include <sstream>

#include <curl/curl.h>

namespace Mosaic::Network
{
    namespace
    {
        // CURL callback for writing response data
        usize writeCallback(void* contents, usize size, usize count, void* userData)
        {
            usize totalSize = size * count;
            auto* str = static_cast<String*>(userData);
            str->append(static_cast<char*>(contents), totalSize);
            return totalSize;
        }

        // CURL callback for writing response headers
        usize headerCallback(char* buffer, usize size, usize count, void* userData)
        {
            usize totalSize = size * count;
            auto* headers = static_cast<SortedMap<String, String>*>(userData);

            String header(buffer, totalSize);

            // Remove trailing CRLF
            while (!header.isEmpty() && (header.back() == '\r' || header.back() == '\n'))
            {
                header.removeLast();
            }

            if (!header.isEmpty())
            {
                auto colonPos = header.firstIndexOf(':');
                if (colonPos.hasValue())
                {
                    String name = header.substring(0, colonPos.getValue());
                    String value = header.substring(colonPos.getValue() + 1);

                    // Trim whitespace
                    StringUtilities::trim(name);
                    StringUtilities::trim(value);

                    (*headers)[name] = value;
                }
            }

            return totalSize;
        }

        // CURL callback for download progress
        int curlProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow, curl_off_t, curl_off_t)
        {
            auto* callback = static_cast<ProgressCallback*>(clientp);
            if (*callback)
            {
                (*callback)(static_cast<usize>(dlnow), static_cast<usize>(dltotal));
            }

            return 0;
        }

        // CURL callback for writing file data
        usize writeFileCallback(void* contents, usize size, usize count, void* userData)
        {
            auto* file = static_cast<std::FILE*>(userData);
            return std::fwrite(contents, size, count, file);
        }
    }

    bool HttpResponse::isJson() const
    {
        auto it = headers.find("content-type");
        if (it == headers.end())
        {
            it = headers.find("Content-Type");
        }

        return it != headers.end() && it->second.contains("application/json");
    }

    HttpClient::HttpClient(String const& baseUrl)
        : baseUrl(baseUrl)
    {
        // Initialize default headers
        setDefaultHeader("User-Agent", "Mosaic/1.0");
        setDefaultHeader("Accept", "application/json, */*");
    }

    HttpResponse HttpClient::getRequest(String const& path, SortedMap<String, String> const& parameters)
    {
        HttpRequest request;
        request.url = buildUrl(path, parameters);
        request.method = "GET";
        return performRequest(request);
    }

    HttpResponse HttpClient::getRequest(String const& path, SortedMap<String, String> const& parameters, bool suppressErrors)
    {
        HttpRequest request;
        request.url = buildUrl(path, parameters);
        request.method = "GET";
        request.suppressErrors = suppressErrors;
        return performRequest(request);
    }

    HttpResponse HttpClient::postRequest(String const& path, String const& body, String const& contentType)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "POST";
        request.body = body;
        request.headers["Content-Type"] = contentType;
        return performRequest(request);
    }

    HttpResponse HttpClient::postRequest(String const& path, String const& body, String const& contentType, bool suppressErrors)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "POST";
        request.body = body;
        request.headers["Content-Type"] = contentType;
        request.suppressErrors = suppressErrors;
        return performRequest(request);
    }

    HttpResponse HttpClient::putRequest(String const& path, String const& body, String const& contentType)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "PUT";
        request.body = body;
        request.headers["Content-Type"] = contentType;
        return performRequest(request);
    }

    HttpResponse HttpClient::putRequest(String const& path, String const& body, String const& contentType, bool suppressErrors)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "PUT";
        request.body = body;
        request.headers["Content-Type"] = contentType;
        request.suppressErrors = suppressErrors;
        return performRequest(request);
    }

    HttpResponse HttpClient::deleteRequest(String const& path)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "DELETE";
        return performRequest(request);
    }

    HttpResponse HttpClient::deleteRequest(String const& path, bool suppressErrors)
    {
        HttpRequest request;
        request.url = buildUrl(path);
        request.method = "DELETE";
        request.suppressErrors = suppressErrors;
        return performRequest(request);
    }

    HttpResponse HttpClient::request(HttpRequest const& request)
    {
        return performRequest(request);
    }

    std::future<HttpResponse> HttpClient::getAsyncRequest(String const& path, const SortedMap<String, String>& parameters)
    {
        return std::async(
            std::launch::async,
            [self = *this, path, parameters]() mutable
            {
                return self.getRequest(path, parameters);
            });
    }

    std::future<HttpResponse> HttpClient::getAsyncRequest(String const& path, const SortedMap<String, String>& parameters, bool suppressErrors)
    {
        return std::async(
            std::launch::async,
            [self = *this, path, parameters, suppressErrors]() mutable
            {
                return self.getRequest(path, parameters, suppressErrors);
            });
    }

    std::future<HttpResponse> HttpClient::postAsyncRequest(String const& path, String const& body, String const& contentType)
    {
        return std::async(
            std::launch::async,
            [self = *this, path, body, contentType]() mutable
            {
                return self.postRequest(path, body, contentType);
            });
    }

    std::future<HttpResponse> HttpClient::requestAsync(HttpRequest const& request)
    {
        return std::async(
            std::launch::async,
            [self = *this, request]() mutable
            {
                return self.performRequest(request);
            });
    }

    bool HttpClient::downloadFile(String const& path, String const& outputPath, ProgressCallback callback)
    {
        // Build full URL like other HTTP methods do (consistent with get(), post(), etc.)
        String fullUrl = buildUrl(path);

        MOSAIC_LOG_DEBUG("HttpClient", "Downloading file from: {} to: {}", fullUrl, outputPath);

        CURL* curl = curl_easy_init();
        if (!curl)
        {
            MOSAIC_LOG_DEBUG("HttpClient", "Failed to initialize CURL for file download");
            return false;
        }

        // Create output directory if needed
        FileUtilities::ensureParentDirectory(Mosaic::Path(outputPath));

        std::FILE* file = std::fopen(outputPath.asPointer(), "wb");
        if (!file)
        {
            MOSAIC_LOG_DEBUG("HttpClient", "Failed to open output file: {}", outputPath);
            curl_easy_cleanup(curl);
            return false;
        }

        bool success = false;

        // Set CURL options
        curl_easy_setopt(curl, CURLOPT_URL, fullUrl.asMutablePointer());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeFileCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, file);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(defaultTimeout));

        if (callback)
        {
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curlProgressCallback);
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &callback);
        }

        // Attach default headers
        struct curl_slist* headers = nullptr;
        for (const auto& [name, value] : defaultHeaders)
        {
            String header = name + ": " + value;
            headers = curl_slist_append(headers, header.asPointer());
        }

        if (headers)
        {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        }

        // Perform the request
        CURLcode res = curl_easy_perform(curl);
        if (res == CURLE_OK)
        {
            long response_code;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
            success = (response_code >= 200 && response_code < 300);
        }
        else
        {
            MOSAIC_LOG_DEBUG("HttpClient", "CURL error: {}", curl_easy_strerror(res));
        }

        std::fclose(file);
        if (headers)
        {
            curl_slist_free_all(headers);
        }
        curl_easy_cleanup(curl);

        if (!success)
        {
            FileUtilities::remove(Mosaic::Path(outputPath));
        }

        return success;
    }

    std::future<bool> HttpClient::downloadFileAsync(String const& path, String const& outputPath, ProgressCallback callback)
    {
        return std::async(
            std::launch::async,
            [self = *this, path, outputPath, callback]() mutable
            {
                return self.downloadFile(path, outputPath, callback);
            });
    }

    void HttpClient::setBaseUrl(String const& url)
    {
        baseUrl = url;
    }

    void HttpClient::setDefaultHeader(String const& name, String const& value)
    {
        defaultHeaders[name] = value;
    }

    void HttpClient::setDefaultTimeout(int seconds)
    {
        defaultTimeout = seconds;
    }

    void HttpClient::clearDefaultHeaders()
    {
        defaultHeaders.removeAll();
    }

    // Deprecated helpers moved to UrlUtilities

    String HttpClient::buildUrl(String const& path, SortedMap<String, String> const& parameters) const
    {
        String url = baseUrl;

        if (!url.isEmpty() && url.back() == '/' && path.startsWith('/'))
        {
            url.removeLast();
        }
        else if (!url.isEmpty() && url.back() != '/' && !path.startsWith('/'))
        {
            url += "/";
        }

        url += path;

        if (parameters.getCount() != 0)
        {
            url += "?" + Network::UrlUtilities::buildQueryString(parameters);
        }

        return url;
    }

    String HttpClient::makeCacheKey(HttpRequest const& request) const
    {
        String key = request.method + "|" + request.url + "|" + StringUtilities::toString(request.timeoutSeconds);

        if (!request.body.isEmpty())
        {
            key += "|" + StringUtilities::toString(request.body.getCount());
        }

        return key;
    }

    HttpResponse HttpClient::performRequest(HttpRequest const& request)
    {
        HttpResponse response;

        // Caching (GET only)
        if (request.enableCaching && request.method == "GET" && request.cacheTtlSeconds > 0)
        {
            String key = makeCacheKey(request);
            {
                std::lock_guard<std::mutex> lock(cacheMutex);
                auto iter = responseCache.find(key);
                if (iter != responseCache.end() && std::chrono::steady_clock::now() < iter->second.expiry)
                {
                    response.statusCode = iter->second.statusCode;
                    response.body = iter->second.body;
                    response.headers = iter->second.headers;
                    return response;
                }
            }

            if (request.enableDedupe)
            {
                std::shared_future<HttpResponse> future;
                {
                    std::lock_guard<std::mutex> lock(inFlightMutex);
                    auto iter = inFlight.find(key);

                    if (iter != inFlight.end())
                    {
                        future = iter->second;
                    }
                    else
                    {
                        auto task = std::async(
                            std::launch::async, [this, request]()
                            {
                                return this->performRequest(HttpRequest{request.url, request.method, request.body, request.headers, request.timeoutSeconds, /*suppressErrors*/ request.suppressErrors, /*enableCaching*/ false, /*cacheTtlSeconds*/ 0, /*enableDedupe*/ false});
                            });
                        future = task.share();
                        inFlight[key] = future;
                    }
                }
                if (future.valid())
                {
                    HttpResponse r = future.get();
                    {
                        std::lock_guard<std::mutex> lock(inFlightMutex);
                        inFlight.remove(key);
                    }

                    if (r.isSuccess())
                    {
                        std::lock_guard<std::mutex> lock(cacheMutex);
                        responseCache[key] = CacheEntry{r.statusCode, r.body, r.headers, std::chrono::steady_clock::now() + std::chrono::seconds(request.cacheTtlSeconds)};
                    }

                    return r;
                }
            }
        }

        CURL* curl = curl_easy_init();
        if (curl == nullptr)
        {
            response.error = "Failed to initialize CURL";
            return response;
        }

        // Prepare the request
        HttpRequest req = request;
        setupDefaultHeaders(req);

        // Set basic CURL options
        MOSAIC_LOG_DEBUG("HttpClient", "CURL request URL: '{}'", req.url);

        curl_easy_setopt(curl, CURLOPT_URL, req.url.asPointer());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, headerCallback);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response.headers);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(req.timeoutSeconds));
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, static_cast<long>(std::min(req.timeoutSeconds, 5))); // fast-fail connects
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, static_cast<long>(req.timeoutSeconds));
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L); // prevent SIGPIPE in multi-thread
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_EXPECT_100_TIMEOUT_MS, 0L); // disable 100-continue wait
        curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_2TLS);

        // Set HTTP method
        if (req.method == "POST")
        {
            curl_easy_setopt(curl, CURLOPT_POST, 1L);

            if (!req.body.isEmpty())
            {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req.body.asPointer());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, req.body.getCount());
            }
            else
            {
                static const char empty[] = "";
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, empty);
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0L);
            }
        }
        else if (req.method == "PUT")
        {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");

            if (!req.body.isEmpty())
            {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req.body.asPointer());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, req.body.getCount());
            }
            else
            {
                static const char empty[] = "";
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, empty);
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0L);
            }
        }
        else if (req.method == "DELETE")
        {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
        }

        // Set headers
        struct curl_slist* headers = nullptr;
        for (const auto& [name, value] : req.headers)
        {
            String header = name + ": " + value;
            headers = curl_slist_append(headers, header.asPointer());
        }

        // Always disable Expect: 100-continue to avoid server-side stalls on empty bodies
        headers = curl_slist_append(headers, "Expect:");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        // Perform the request
        CURLcode result = curl_easy_perform(curl);
        if (result != CURLE_OK)
        {
            response.error = curl_easy_strerror(result);
            if (!req.suppressErrors)
            {
                MOSAIC_LOG_DEBUG("HttpClient", "CURL error: {}", response.error);
            }
        }
        else
        {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.statusCode);
        }

        // Cleanup
        if (headers != nullptr)
        {
            curl_slist_free_all(headers);
        }

        curl_easy_cleanup(curl);

        // Store in cache
        if (request.enableCaching && request.method == "GET" && request.cacheTtlSeconds > 0 && response.isSuccess())
        {
            String key = makeCacheKey(request);
            std::lock_guard<std::mutex> lock(cacheMutex);
            responseCache[key] = CacheEntry{response.statusCode, response.body, response.headers, std::chrono::steady_clock::now() + std::chrono::seconds(request.cacheTtlSeconds)};
        }

        return response;
    }

    HttpResponse HttpClient::requestThrottled(HttpRequest const& request, int minIntervalMs)
    {
        String key = makeCacheKey(request);
        auto now = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> lock(throttleMutex);
            auto iter = throttleMap.find(key);

            if (iter != throttleMap.end() && iter->second.hasResponse)
            {
                auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - iter->second.lastTime).count();
                if (delta >= 0 && delta < minIntervalMs)
                {
                    return iter->second.lastResponse;
                }
            }
        }

        HttpResponse response = performRequest(request);
        {
            std::lock_guard<std::mutex> lock(throttleMutex);
            ThrottleEntry entry;
            entry.lastResponse = response;
            entry.lastTime = now;
            entry.hasResponse = true;
            throttleMap[key] = entry;
        }

        return response;
    }

    std::future<HttpResponse> HttpClient::requestThrottledAsync(HttpRequest const& request, int minIntervalMs)
    {
        return std::async(
            std::launch::async,
            [self = *this, request, minIntervalMs]() mutable
            {
                return self.requestThrottled(request, minIntervalMs);
            });
    }

    void HttpClient::setupDefaultHeaders(HttpRequest& request) const
    {
        // Add default headers that aren't already set
        for (const auto& [name, value] : defaultHeaders)
        {
            if (request.headers.find(name) == request.headers.end())
            {
                request.headers[name] = value;
            }
        }

        // Set timeout from default if not specified
        if (request.timeoutSeconds <= 0)
        {
            request.timeoutSeconds = defaultTimeout;
        }
    }
}
