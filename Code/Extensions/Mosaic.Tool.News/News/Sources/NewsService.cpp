#include "NewsService.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Platform/SystemService.hpp"

#include <cctype>
#include <chrono>
#include <filesystem>
#include <iomanip>
#include <map>
#include <sstream>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    namespace
    {
        static String iso8601UtcNowMinusHours(int hoursAgo)
        {
            auto now = std::chrono::system_clock::now();
            auto then = now - std::chrono::hours(hoursAgo);
            auto t = std::chrono::system_clock::to_time_t(then);
            std::tm tm{};
#if defined(_WIN32)
            gmtime_s(&tm, &t);
#else
            gmtime_r(&t, &tm);
#endif
            std::ostringstream oss;
            oss << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
            return oss.str();
        }
    }

    NewsService::NewsService()
    {
    }

    NewsService::~NewsService()
    {
        finalize();
    }

    bool NewsService::initialize()
    {
        baseUrl = ExtensionSettings::get<String>("api/baseUrl");
        apiKey = ExtensionSettings::get<String>("api/key");
        language = ExtensionSettings::get<String>("filters/language");
        country = ExtensionSettings::get<String>("filters/country");
        category = ExtensionSettings::get<String>("filters/category");
        maxAgeHours = ExtensionSettings::get<int>("filters/maxAgeHours");
        httpClient.setBaseUrl(baseUrl);
        page = 1;
        return true;
    }

    void NewsService::finalize()
    {
        if (shouldStop.exchange(true))
        {
            return;
        }

        if (fetchTask.valid())
        {
            fetchTask.wait();
        }
    }

    void NewsService::refresh()
    {
        page = 1;
        fetchAsync();
    }

    void NewsService::loadMore()
    {
        if (isLoading)
        {
            return;
        }
        auto const now = std::chrono::steady_clock::now();
        if (now < nextAllowedRequest)
        {
            return;
        }
        ++page;
        fetchAsync();
    }

    void NewsService::setFilters(String const& languageCode,
                                 String const& countryCode,
                                 String const& categoryName,
                                 int const maxHours)
    {
        language = languageCode;
        country = countryCode;
        category = categoryName;
        maxAgeHours = maxHours;
    }

    void NewsService::setApi(String const& base, String const& key)
    {
        baseUrl = base;
        apiKey = key;
        httpClient.setBaseUrl(baseUrl);
    }

    void NewsService::setDataCallback(DataCallback callback)
    {
        dataCallback = std::move(callback);
    }

    void NewsService::setLoadingCallback(LoadingCallback callback)
    {
        loadingCallback = std::move(callback);
    }

    void NewsService::setErrorCallback(ErrorCallback callback)
    {
        errorCallback = std::move(callback);
    }

    void NewsService::fetchAsync()
    {
        if (isLoading)
        {
            return;
        }

        auto const now = std::chrono::steady_clock::now();
        if (now < nextAllowedRequest)
        {
            return;
        }

        // If API key isn't set, surface a friendly error and skip network call
        if (apiKey.isEmpty())
        {
            if (errorCallback)
            {
                errorCallback("API key not set. Open Settings → News to configure your API key.");
            }
            currentData = {};
            currentData.isValid = false;
            if (dataCallback)
            {
                dataCallback(currentData);
            }
            isLoading = false;
            if (loadingCallback)
            {
                loadingCallback(false);
            }

            return;
        }

        isLoading = true;
        if (loadingCallback)
        {
            loadingCallback(true);
        }

        shouldStop = false;
        int requestedPage = page;
        fetchTask = std::async(
            std::launch::async, [this, requestedPage]()
            {
                NewsData data;
                try
                {
                    data = fetchSync();
                }
                catch (std::exception const& e)
                {
                    MOSAIC_LOG_ERROR("News", "Fetch failed: {}", e.what());

                    if (errorCallback)
                    {
                        errorCallback(e.what());
                    }
                }

                if (!shouldStop)
                {
                    if (requestedPage > 1 && data.isValid)
                    {
                        if (currentData.isValid)
                        {
                            currentData.articles.insert(currentData.articles.end(), data.articles.begin(), data.articles.end());
                            currentData.totalReturned += static_cast<int>(data.articles.getCount());
                            currentData.status = data.status;
                        }
                        else
                        {
                            currentData = std::move(data);
                        }
                    }
                    else
                    {
                        currentData = std::move(data);
                    }

                    if (dataCallback)
                    {
                        dataCallback(currentData);
                    }
                }

                isLoading = false;
                if (loadingCallback)
                {
                    loadingCallback(false);
                }
            });
    }

    NewsData NewsService::fetchSync()
    {
        SortedMap<String, String> params;
        params["max"] = StringUtilities::toString(pageSize);
        params["page"] = StringUtilities::toString(page);
        if (!language.isEmpty())
        {
            params["lang"] = language;
        }

        if (!country.isEmpty())
        {
            params["country"] = country;
        }

        if (!category.isEmpty())
        {
            params["topic"] = category;
        }

        if (maxAgeHours > 0)
        {
            params["from"] = iso8601UtcNowMinusHours(maxAgeHours);
        }

        if (!apiKey.isEmpty())
        {
            params["apikey"] = apiKey;
        }

        MOSAIC_LOG_DEBUG("News", "GET {}/top-headlines", baseUrl);

        lastRequestTime = std::chrono::steady_clock::now();
        auto const response = httpClient.getRequest("top-headlines", params, true);
        if (response.statusCode != 200)
        {
            if (response.statusCode == 429)
            {
                int retryAfterSeconds = 0;
                auto it = response.headers.find("Retry-After");
                if (it == response.headers.end())
                {
                    it = response.headers.find("retry-after");
                }
                if (it != response.headers.end())
                {
                    try
                    {
                        if (auto v = StringUtilities::tryParseInt32(String(it->second)))
                        {
                            retryAfterSeconds = *v;
                        }
                    }
                    catch (...)
                    {
                        retryAfterSeconds = 0;
                    }
                }
                if (retryAfterSeconds <= 0)
                {
                    retryAfterSeconds = 5;
                }
                nextAllowedRequest = std::chrono::steady_clock::now() + std::chrono::seconds(retryAfterSeconds);
                if (errorCallback)
                {
                    errorCallback("Rate limited. Please wait a moment…");
                }
            }
            else if (errorCallback)
            {
                errorCallback(std::format("HTTP {}", response.statusCode));
            }

            NewsData failed;
            failed.isValid = false;
            failed.status = StringUtilities::toString(response.statusCode);
            return failed;
        }

        // Basic client-side pacing between requests
        nextAllowedRequest = std::max(nextAllowedRequest, lastRequestTime + std::chrono::milliseconds(minRequestIntervalMs));
        return parseResponse(response.body);
    }

    NewsData NewsService::parseResponse(String const& jsonText)
    {
        NewsData data;

        try
        {
            auto json = nlohmann::json::parse(jsonText);

            if (json.contains("articles") && json["articles"].is_array())
            {
                for (auto const& a : json["articles"])
                {
                    NewsArticle article;

                    if (a.contains("url"))
                    {
                        article.url = a["url"].get<String>();
                    }

                    if (a.contains("title"))
                    {
                        article.title = a["title"].get<String>();
                    }

                    if (a.contains("description"))
                    {
                        article.description = a["description"].get<String>();
                    }

                    if (a.contains("image"))
                    {
                        article.imageUrl = a["image"].get<String>();
                        if (!article.imageUrl.isEmpty())
                        {
                            ensureImageCachedAsync(article.imageUrl);
                        }
                    }

                    if (a.contains("source") && a["source"].is_object())
                    {
                        auto const& s = a["source"];
                        if (s.contains("name"))
                        {
                            article.sourceName = s["name"].get<String>();
                        }

                        if (s.contains("url") && article.url.isEmpty())
                        {
                            article.url = s["url"].get<String>();
                        }
                    }

                    if (a.contains("author"))
                    {
                        article.author = a["author"].get<String>();
                    }

                    if (a.contains("publishedAt"))
                    {
                        article.publishedAt = a["publishedAt"].get<String>();
                    }

                    article.id = StringUtilities::toString(std::hash<String>{}(article.url + article.title));
                    data.articles.appendMake(std::move(article));
                }
                data.status = "ok";
                data.isValid = true;
            }
            else if (json.contains("status"))
            {
                data.status = json["status"].get<String>();
                data.isValid = false;
            }
            else
            {
                data.status = "invalid";
                data.isValid = false;
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("News", "JSON parse failed: {}", e.what());
            if (errorCallback)
            {
                errorCallback(e.what());
            }
            data.isValid = false;
        }

        return data;
    }

    String NewsService::getImageCacheDir() const
    {
        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            String base = systemService->getAppDataDirectory("Mosaic");
            return base + "/Cache/News";
        }
        return String("Cache/News");
    }

    static String toLowerCopy(String const& s)
    {
        String r = s;
        for (char& c : r)
        {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return r;
    }

    static String guessImageExtensionFromUrl(String const& url)
    {
        String path = url;
        // Strip query/hash
        size_t q = path.findFirstOf('?');
        if (q != String::InvalidIndex)
        {
            path = path.substring(0, q);
        }
        size_t h = path.findFirstOf('#');
        if (h != String::InvalidIndex)
        {
            path = path.substring(0, h);
        }
        size_t dot = path.findLastOf('.');
        if (dot == String::InvalidIndex)
        {
            return String();
        }
        String ext = toLowerCopy(path.substring(dot));
        if (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".gif" || ext == ".webp")
        {
            return ext;
        }
        return String();
    }

    static String hashedFilenameForUrl(String const& url)
    {
        size_t h = std::hash<String>{}(url);
        std::ostringstream oss;
        oss << std::hex << h;
        String name = oss.str();
        String ext = guessImageExtensionFromUrl(url);
        if (!ext.isEmpty())
        {
            name += ext;
        }
        else
        {
            name += ".imageBuffer";
        }
        return name;
    }

    String NewsService::buildCachedImagePath(String const& imageUrl) const
    {
        String const dir = getImageCacheDir();
        String const name = hashedFilenameForUrl(imageUrl);
        return dir + "/" + name;
    }

    void NewsService::ensureImageCachedAsync(String const& imageUrl)
    {
        if (!Network::UrlUtilities::isValid(imageUrl))
        {
            return;
        }

        String const outPath = buildCachedImagePath(imageUrl);

        // If already downloading, skip
        if (activeImageDownloads.find(outPath) != activeImageDownloads.end())
        {
            return;
        }

        // If already exists, skip
        if (FileUtilities::exists(outPath))
        {
            return;
        }

        // Ensure directory exists
        FileUtilities::createDirectories(Mosaic::Path(outPath).parentPath());

        // Launch background download
        activeImageDownloads[outPath] = std::async(
            std::launch::async,
            [imageUrl, outPath]()
            {
                Network::HttpClient client;
                return client.downloadFile(imageUrl, outPath);
            });
    }
}
