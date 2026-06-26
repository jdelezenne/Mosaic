#include "TwitchService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/Url.hpp"

#include <nlohmann/json.hpp>
#include <thread>

namespace Mosaic
{
    namespace
    {
        char const* const deviceCodeUrl = "https://id.twitch.tv/oauth2/device";
        char const* const tokenUrl = "https://id.twitch.tv/oauth2/token";
        char const* const playbackAccessTokenUrl = "https://gql.twitch.tv/gql";
    }

    TwitchService::TwitchService()
    {
    }

    TwitchService::~TwitchService() = default;

    bool TwitchService::initialize()
    {
        scopes = "user:read:email user:read:follows";

        ExtensionSettings::with([](SettingsService* settings)
                                {
                                    String const base = MOSAIC_EXTENSION_NAME;
                                    settings->registerSetting(ExtensionSettings::computePath(base, "auth/refreshToken"), String());
                                    settings->registerSetting(ExtensionSettings::computePath(base, "auth/accessToken"), String());
                                    settings->registerSetting(ExtensionSettings::computePath(base, "auth/accessTokenExpiry"), static_cast<long long>(0));
                                });
        loadSettings();
        loadPersistedTokens();

        return true;
    }

    void TwitchService::finalize()
    {
    }

    void TwitchService::loadSettings()
    {
        clientId = ExtensionSettings::get<String>("auth/clientId");
    }

    bool TwitchService::startDeviceAuthorization(AuthDeviceCodeInfo& outInfo)
    {
        if (clientId.isEmpty())
        {
            return false;
        }
        disconnect();
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        String const body =
            String("client_id=") + Network::UrlUtilities::urlEncode(clientId) +
            "&scope=" + Network::UrlUtilities::urlEncode(scopes) +
            "&force_verify=true";
        auto response = client.request(Network::HttpRequest{
            .url = deviceCodeUrl,
            .method = "POST",
            .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
            .body = body,
        });
        if (!response.isSuccess() || !response.isJson())
        {
            return false;
        }
        try
        {
            auto json = nlohmann::json::parse(response.body);
            outInfo.deviceCode = json.value("device_code", "");
            outInfo.userCode = json.value("user_code", "");
            outInfo.verificationUri = json.value("verification_uri", "");
            outInfo.expiresInSeconds = json.value("expires_in", 0);
            outInfo.pollIntervalSeconds = json.value("interval", 5);
            return !outInfo.deviceCode.isEmpty() && !outInfo.userCode.isEmpty() && !outInfo.verificationUri.isEmpty();
        }
        catch (...)
        {
            return false;
        }
    }

    std::future<bool> TwitchService::pollForTokenAsync(String deviceCode, int intervalSeconds)
    {
        return std::async(
            std::launch::async,
            [this, deviceCode, intervalSeconds]()
            {
                using namespace std::chrono_literals;
                Network::HttpClient client("");
                client.setDefaultHeader("Accept", "application/json");

                int pollInterval = intervalSeconds > 0 ? intervalSeconds : 5;

                for (;;)
                {
                    String const body =
                        String("client_id=") + Network::UrlUtilities::urlEncode(clientId) +
                        "&device_code=" + Network::UrlUtilities::urlEncode(deviceCode) +
                        "&grant_type=urn:ietf:params:oauth:grant-type:device_code";

                    auto response = client.request(Network::HttpRequest{
                        .url = tokenUrl,
                        .method = "POST",
                        .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
                        .body = body,
                        .suppressErrors = true,
                    });

                    if (!response.isSuccess())
                    {
                        std::this_thread::sleep_for(std::chrono::seconds(pollInterval));
                        continue;
                    }

                    try
                    {
                        auto json = nlohmann::json::parse(response.body);
                        if (json.contains("error"))
                        {
                            String err = json.value("error", "");

                            if (err == "authorization_pending")
                            {
                                std::this_thread::sleep_for(std::chrono::seconds(pollInterval));
                                continue;
                            }
                            if (err == "slow_down")
                            {
                                pollInterval = std::min(pollInterval + 5, 30);
                                std::this_thread::sleep_for(std::chrono::seconds(pollInterval));
                                continue;
                            }
                            // access_denied or expired_token or others
                            return false;
                        }

                        String at = json.value("access_token", "");
                        String rt = json.value("refresh_token", "");
                        int exp = json.value("expires_in", 0);
                        if (at.isEmpty())
                        {
                            std::this_thread::sleep_for(std::chrono::seconds(pollInterval));
                            continue;
                        }
                        saveTokens(at, rt, exp);
                        return true;
                    }
                    catch (...)
                    {
                        std::this_thread::sleep_for(std::chrono::seconds(pollInterval));
                    }
                }
            });
    }

    void TwitchService::saveTokens(String const& accessTokenValue,
                                   String const& refreshTokenValue,
                                   int expires)
    {
        accessToken = accessTokenValue;
        refreshToken = refreshTokenValue;
        expiresInSeconds = expires;
        accessTokenExpiryEpoch = static_cast<long long>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()) + expiresInSeconds;
        // Persist minimal state in settings for now; later switch to secure store
        ExtensionSettings::set<String>("auth/refreshToken", refreshToken);
        ExtensionSettings::set<String>("auth/accessToken", accessToken);
        ExtensionSettings::set<long long>("auth/accessTokenExpiry", accessTokenExpiryEpoch);
    }

    void TwitchService::loadPersistedTokens()
    {
        String persisted = ExtensionSettings::get<String>("auth/refreshToken");
        if (!persisted.isEmpty())
        {
            refreshToken = persisted;
        }

        accessToken = ExtensionSettings::get<String>("auth/accessToken");
        accessTokenExpiryEpoch = ExtensionSettings::get<long long>("auth/accessTokenExpiry");
    }

    bool TwitchService::isConnected() const
    {
        return !accessToken.isEmpty();
    }

    String TwitchService::getAccessToken() const
    {
        return accessToken;
    }

    String TwitchService::getClientId() const
    {
        return clientId;
    }

    bool TwitchService::ensureAccessToken()
    {
        // If we have an access token and it's not expired, use it
        long long const nowEpoch = static_cast<long long>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
        if (!accessToken.isEmpty() && (accessTokenExpiryEpoch == 0 || nowEpoch < accessTokenExpiryEpoch))
        {
            return true;
        }

        if (refreshToken.isEmpty())
        {
            return false;
        }
        // Try to refresh access token using refresh_token grant
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        String const body =
            String("client_id=") + Network::UrlUtilities::urlEncode(clientId) +
            "&grant_type=refresh_token&refresh_token=" + Network::UrlUtilities::urlEncode(refreshToken);
        auto response = client.request(Network::HttpRequest{
            .url = tokenUrl,
            .method = "POST",
            .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
            .body = body,
            .suppressErrors = true,
        });
        if (!response.isSuccess() || !response.isJson())
        {
            return false;
        }
        try
        {
            auto json = nlohmann::json::parse(response.body);
            accessToken = json.value("access_token", "");
            if (accessToken.isEmpty())
            {
                return false;
            }
            int exp = json.value("expires_in", 0);
            String newRefresh = json.value("refresh_token", refreshToken);
            saveTokens(accessToken, newRefresh, exp);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool TwitchService::validateToken()
    {
        auto now = std::chrono::steady_clock::now();
        if (lastValidation.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastValidation).count() < validationTtlSeconds)
        {
            return hasFollowScope && clientIdMatches;
        }

        hasFollowScope = false;
        clientIdMatches = false;
        validationMessage.removeAll();

        if (!ensureAccessToken())
        {
            validationMessage = "No access token";
            return false;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.getRequest("https://id.twitch.tv/oauth2/validate");
        if (!resp.isSuccess() || !resp.isJson())
        {
            validationMessage = String("validate failed: status=") + StringUtilities::toString(resp.statusCode) +
                                " body='" + resp.body + "' error='" + resp.error + "'";
            lastValidation = now;
            return false;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            String tokenClientId = json.value("client_id", "");
            clientIdMatches = (!clientId.isEmpty() && tokenClientId == clientId);
            if (json.contains("scopes") && json["scopes"].is_array())
            {
                for (auto const& s : json["scopes"])
                {
                    if (s.get<String>() == "user:read:follows")
                    {
                        hasFollowScope = true;
                        break;
                    }
                }
            }

            if (!clientIdMatches || !hasFollowScope)
            {
                validationMessage = String("validate: clientIdMatches=") + (clientIdMatches ? "true" : "false") +
                                    ", hasFollowScope=" + (hasFollowScope ? "true" : "false");
            }
        }
        catch (...)
        {
            validationMessage = "validate parse error";
        }
        lastValidation = now;
        return hasFollowScope && clientIdMatches;
    }

    void TwitchService::disconnect()
    {
        accessToken.removeAll();
        refreshToken.removeAll();
        expiresInSeconds = 0;
        ExtensionSettings::set<String>("auth/refreshToken", String());
        ExtensionSettings::set<String>("auth/accessToken", String());
        ExtensionSettings::set<long long>("auth/accessTokenExpiry", 0);
        clearCaches();
        lastValidation = {};
        hasFollowScope = false;
        clientIdMatches = false;
        validationMessage.removeAll();
    }

    String TwitchService::fetchCurrentUserId()
    {
        if (!ensureAccessToken())
        {
            return "";
        }

        Network::HttpClient client("https://api.twitch.tv/helix");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Client-Id", clientId);
        auto response = client.getRequest("/users");
        if (!response.isSuccess() || !response.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /users failed: status={} body='{}' error='{}'", response.statusCode, response.body, response.error);
            return "";
        }
        try
        {
            auto json = nlohmann::json::parse(response.body);
            if (!json.contains("data") || !json["data"].is_array() || json["data"].empty())
            {
                return "";
            }

            return json["data"][0].value("id", "");
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /users parse error");
            return "";
        }
    }

    TwitchService::CurrentUser TwitchService::getCurrentUser()
    {
        auto now = std::chrono::steady_clock::now();
        if (userRetryAfter.time_since_epoch().count() != 0 && now < userRetryAfter)
        {
            return cachedUser;
        }

        if (lastUserFetch.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastUserFetch).count() < userTtlSeconds &&
            !cachedUser.id.isEmpty())
        {
            return cachedUser;
        }

        CurrentUser user;
        if (!ensureAccessToken())
        {
            return user;
        }
        Network::HttpClient client("https://api.twitch.tv/helix");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Client-Id", clientId);
        auto response = client.getRequest("/users");
        if (!response.isSuccess() || !response.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /users failed: status={} body='{}' error='{}'", response.statusCode, response.body, response.error);
            userRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
            return user;
        }
        try
        {
            auto json = nlohmann::json::parse(response.body);
            if (json.contains("data") && json["data"].is_array() && !json["data"].empty())
            {
                auto const& u = json["data"][0];
                user.id = u.value("id", "");
                user.displayName = u.value("display_name", "");
                user.login = u.value("login", "");
                user.profileImageUrl = u.value("profile_image_url", "");
            }
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /users parse error");
            userRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
        }
        cachedUser = user;
        lastUserFetch = std::chrono::steady_clock::now();
        return cachedUser;
    }

    Vector<TwitchService::FollowedChannel> TwitchService::getFollowedChannels()
    {
        auto now = std::chrono::steady_clock::now();
        if (followsRetryAfter.time_since_epoch().count() != 0 && now < followsRetryAfter)
        {
            return cachedFollowed;
        }

        if (lastFollowFetch.time_since_epoch().count() != 0 && std::chrono::duration_cast<std::chrono::seconds>(now - lastFollowFetch).count() < followsTtlSeconds && !cachedFollowed.isEmpty())
        {
            return cachedFollowed;
        }

        Vector<FollowedChannel> result;
        if (clientId.isEmpty() || !ensureAccessToken())
        {
            return result;
        }

        String const userId = fetchCurrentUserId();
        if (userId.isEmpty())
        {
            return result;
        }

        Network::HttpClient client("https://api.twitch.tv/helix");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Client-Id", clientId);

        // Strict: require validated follow scope
        if (!validateToken() || !hasFollowScope)
        {
            MOSAIC_LOG_WARNING("Twitch", "Cannot fetch follows: {}", validationMessage);
            return result;
        }

        // Get followed channels (per docs): /channels/followed
        auto resp = client.getRequest("/channels/followed", {{"user_id", userId}, {"first", "100"}});
        if (!resp.isSuccess() || !resp.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /channels/followed failed: status={} body='{}' error='{}'", resp.statusCode, resp.body, resp.error);
            followsRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
            return result;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("data") && json["data"].is_array())
            {
                for (auto const& item : json["data"])
                {
                    FollowedChannel ch;
                    ch.userId = item.value("broadcaster_id", "");
                    ch.displayName = item.value("broadcaster_name", "");
                    ch.login = item.value("broadcaster_login", "");
                    result.emplaceLast(std::move(ch));
                }
            }
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "/channels/followed parse error");
            followsRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
        }

        if (result.isEmpty())
        {
            return result;
        }

        // Check live status in batches via streams endpoint
        String idsParam;
        for (auto const& ch : result)
        {
            idsParam += "&user_id=" + Network::UrlUtilities::urlEncode(ch.userId);
        }
        auto liveResp = client.getRequest(String("/streams?") + idsParam.substring(1));
        if (liveResp.isSuccess() && liveResp.isJson())
        {
            try
            {
                auto liveJson = nlohmann::json::parse(liveResp.body);
                if (liveJson.contains("data") && liveJson["data"].is_array())
                {
                    HashSet<String> liveIds;

                    for (auto const& s : liveJson["data"])
                    {
                        liveIds.insert(s.value("user_id", ""));
                    }

                    for (auto& ch : result)
                    {
                        ch.isLive = liveIds.find(ch.userId) != liveIds.end();
                    }
                }
            }
            catch (...)
            {
                MOSAIC_LOG_ERROR("Twitch", "/streams parse error");
            }
        }
        else
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /streams failed: status={} body='{}' error='{}'", liveResp.statusCode, liveResp.body, liveResp.error);
        }

        cachedFollowed = result;
        lastFollowFetch = std::chrono::steady_clock::now();
        return cachedFollowed;
    }

    void TwitchService::clearCaches()
    {
        cachedUser = CurrentUser{};
        cachedFollowed.removeAll();
        cachedTopGames.removeAll();
        cachedTopStreams.removeAll();
        lastUserFetch = {};
        lastFollowFetch = {};
        lastTopGamesFetch = {};
        lastTopStreamsFetch = {};
    }

    Vector<TwitchService::TopGame> TwitchService::getTopGames()
    {
        auto now = std::chrono::steady_clock::now();
        if (topGamesRetryAfter.time_since_epoch().count() != 0 && now < topGamesRetryAfter)
        {
            return cachedTopGames;
        }

        if (lastTopGamesFetch.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastTopGamesFetch).count() < topGamesTtlSeconds &&
            !cachedTopGames.isEmpty())
        {
            return cachedTopGames;
        }

        Vector<TopGame> result;
        if (clientId.isEmpty() || !ensureAccessToken())
        {
            return result;
        }

        Network::HttpClient client("https://api.twitch.tv/helix");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Client-Id", clientId);
        auto resp = client.getRequest("/games/top", {{"first", "30"}});
        if (!resp.isSuccess() || !resp.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /games/top failed: status={} body='{}' error='{}'", resp.statusCode, resp.body, resp.error);
            topGamesRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
            return result;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("data") && json["data"].is_array())
            {
                for (auto const& g : json["data"])
                {
                    TopGame tg;
                    tg.id = g.value("id", "");
                    tg.name = g.value("name", "");
                    tg.boxArtUrl = g.value("box_art_url", "");
                    result.emplaceLast(std::move(tg));
                }
            }
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "/games/top parse error");
            topGamesRetryAfter = now + std::chrono::seconds(failureBackoffSeconds);
        }

        // Optional: approximate viewer counts by aggregating current streams
        if (!result.isEmpty())
        {
            auto streamsResp = client.getRequest("/streams", {{"first", "100"}});
            if (streamsResp.isSuccess() && streamsResp.isJson())
            {
                try
                {
                    auto sjson = nlohmann::json::parse(streamsResp.body);

                    if (sjson.contains("data") && sjson["data"].is_array())
                    {
                        HashMap<String, int> viewersByGame;
                        for (auto const& s : sjson["data"])
                        {
                            String gid = s.value("game_id", "");
                            int vc = s.value("viewer_count", 0);

                            if (!gid.isEmpty())
                            {
                                viewersByGame[gid] += vc;
                            }
                        }
                        for (auto& g : result)
                        {
                            auto it = viewersByGame.find(g.id);
                            g.viewerCount = (it != viewersByGame.end()) ? it->second : 0;
                        }
                    }
                }
                catch (...)
                {
                    MOSAIC_LOG_ERROR("Twitch", "/streams parse error for top games");
                }
            }
        }

        cachedTopGames = result;
        lastTopGamesFetch = std::chrono::steady_clock::now();
        return cachedTopGames;
    }

    Vector<TwitchService::TopStream> TwitchService::getTopStreams(String const& gameIdFilter)
    {
        auto now = std::chrono::steady_clock::now();
        if (lastTopStreamsFetch.time_since_epoch().count() != 0 &&
            std::chrono::duration_cast<std::chrono::seconds>(now - lastTopStreamsFetch).count() < topStreamsTtlSeconds &&
            !cachedTopStreams.isEmpty())
        {
            return cachedTopStreams;
        }

        Vector<TopStream> result;
        if (clientId.isEmpty() || !ensureAccessToken())
        {
            return result;
        }

        Network::HttpClient client("https://api.twitch.tv/helix");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Client-Id", clientId);
        SortedMap<String, String> q{{"first", "30"}};
        if (!gameIdFilter.isEmpty())
        {
            q["game_id"] = gameIdFilter;
        }
        auto resp = client.getRequest("/streams", q);
        if (!resp.isSuccess() || !resp.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GET /streams failed: status={} body='{}' error='{}'", resp.statusCode, resp.body, resp.error);
            return result;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("data") && json["data"].is_array())
            {
                Vector<String> tagIdsToResolve;
                for (auto const& s : json["data"])
                {
                    TopStream ts;
                    ts.id = s.value("id", "");
                    ts.userId = s.value("user_id", "");
                    ts.userLogin = s.value("user_login", "");
                    ts.userName = s.value("user_name", "");
                    ts.gameName = s.value("game_name", "");
                    ts.title = s.value("title", "");
                    ts.thumbnailUrl = s.value("thumbnail_url", "");
                    ts.viewerCount = s.value("viewer_count", 0);

                    if (s.contains("tags") && s["tags"].is_array())
                    {
                        for (auto const& t : s["tags"])
                        {
                            ts.tags.emplaceLast(t.get<String>());
                        }
                    }
                    else if (s.contains("tag_ids") && s["tag_ids"].is_array())
                    {
                        for (auto const& tid : s["tag_ids"])
                        {
                            tagIdsToResolve.emplaceLast(tid.get<String>());
                        }
                    }
                    result.emplaceLast(std::move(ts));
                }

                // Resolve tag_ids to names if needed
                if (!tagIdsToResolve.isEmpty())
                {
                    String q;

                    for (auto const& id : tagIdsToResolve)
                    {
                        if (tagIdToName.find(id) == tagIdToName.end())
                        {
                            q += "&tag_id=" + Network::UrlUtilities::urlEncode(id);
                        }
                    }

                    if (!q.isEmpty())
                    {
                        auto tresp = client.getRequest(String("/tags/streams?") + q.substring(1));
                        if (tresp.isSuccess() && tresp.isJson())
                        {
                            try
                            {
                                auto tjson = nlohmann::json::parse(tresp.body);
                                if (tjson.contains("data") && tjson["data"].is_array())
                                {
                                    for (auto const& t : tjson["data"])
                                    {
                                        tagIdToName.emplace(t.value("tag_id", ""), t.value("localization_names", nlohmann::json{}).value("en-us", t.value("name", "")));
                                    }
                                }
                            }
                            catch (...)
                            {
                                MOSAIC_LOG_ERROR("Twitch", "parse error for /tags/streams response");
                            }
                        }
                    }
                    // Assign names for tag_ids we saw (best-effort)
                    for (auto& ts : result)
                    {
                        if (ts.tags.isEmpty())
                        {
                            // no direct per-stream tag_ids retained; skip for now
                        }
                    }
                }
            }
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "/streams parse error for top streams");
        }

        // Enrich with user profile images (for small thumb)
        if (!result.isEmpty())
        {
            String idsQuery;

            for (auto const& ts : result)
            {
                idsQuery += "&id=" + Network::UrlUtilities::urlEncode(ts.userId);
            }
            auto uresp = client.getRequest(String("/users?") + idsQuery.substring(1));
            if (uresp.isSuccess() && uresp.isJson())
            {
                try
                {
                    auto ujson = nlohmann::json::parse(uresp.body);

                    if (ujson.contains("data") && ujson["data"].is_array())
                    {
                        HashMap<String, String> idToAvatar;
                        for (auto const& u : ujson["data"])
                        {
                            idToAvatar.emplace(u.value("id", ""), u.value("profile_image_url", ""));
                        }
                        for (auto& ts : result)
                        {
                            auto it = idToAvatar.find(ts.userId);

                            if (it != idToAvatar.end())
                            {
                                ts.userProfileImageUrl = it->second;
                            }
                        }
                    }
                }
                catch (...)
                {
                    MOSAIC_LOG_ERROR("Twitch", "/users parse error when enriching top streams");
                }
            }
        }

        cachedTopStreams = result;
        lastTopStreamsFetch = std::chrono::steady_clock::now();
        return cachedTopStreams;
    }

    void TwitchService::setClientId(String const& id)
    {
        clientId = id;
        ExtensionSettings::set<String>("auth/clientId", clientId);
    }

    String TwitchService::getHlsUrlForChannel(String const& login)
    {
        if (login.isEmpty() || clientId.isEmpty())
        {
            return String();
        }

        if (!ensureAccessToken())
        {
            return String();
        }

        // Request a playback access token via GQL
        // Payload mirrors web client behavior for Live manifest
        nlohmann::json gqlReq = nlohmann::json::array();
        gqlReq.push_back({{"operationName", "PlaybackAccessToken"},
                          {"extensions", {{"persistedQuery", {{"version", 1}, {"sha256Hash", "0828119dedb9f2cf24d225d84a3b6a0d1a4cfa9cc8a30f86e0f1cd9a4d53f6f2"}}}}},
                          {"variables", {{"isLive", true}, {"login", login}, {"isVod", false}, {"vodID", ""}, {"playerType", "site"}}}});

        Network::HttpClient client(playbackAccessTokenUrl);
        client.setDefaultHeader("Content-Type", "application/json");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Origin", "https://www.twitch.tv");
        client.setDefaultHeader("Referer", "https://www.twitch.tv/");

        auto setClientIdHeaders = [&](String const& cid)
        {
            client.setDefaultHeader("Client-Id", cid);
            client.setDefaultHeader("Client-ID", cid);
        };

        auto gqlPost = [&]()
        {
            return client.postRequest("", gqlReq.dump());
        };

        auto tryWith = [&](String const& cid, char const* scheme) -> Network::HttpResponse
        {
            setClientIdHeaders(cid);
            if (scheme && *scheme)
            {
                client.setDefaultHeader("Authorization", String(scheme) + " " + accessToken);
            }
            else
            {
                client.setDefaultHeader("Authorization", String());
            }
            MOSAIC_LOG_DEBUG("Twitch", "GQL request: cid='{}' scheme='{}'", cid, scheme ? scheme : "");
            auto r = gqlPost();
            if (!r.isSuccess())
            {
                MOSAIC_LOG_ERROR("Twitch", "GQL failed: status={} body='{}'", r.statusCode, r.body);
            }

            return r;
        };

        String const fallbackCid = "kimne78kx3ncx6brgo4mv6wki5h1ko"; // Twitch web client id
        MOSAIC_LOG_DEBUG("Twitch", "Using Client-Id='{}' (len={}) for GQL", clientId, clientId.getCount());

        Network::HttpResponse resp = tryWith(clientId, "OAuth");
        if (resp.statusCode == 401)
        {
            MOSAIC_LOG_WARNING("Twitch", "GQL 401 with OAuth; retrying with Bearer");
            resp = tryWith(clientId, "Bearer");
        }

        if (resp.statusCode == 400 && resp.body.findFirst("Client-ID") != String::noPosition)
        {
            MOSAIC_LOG_WARNING("Twitch", "GQL 400 invalid Client-ID; retrying with no auth");
            resp = tryWith(clientId, "");
        }

        if ((resp.statusCode == 400 && resp.body.findFirst("Client-ID") != String::noPosition) || resp.statusCode == 401)
        {
            MOSAIC_LOG_WARNING("Twitch", "Retrying with fallback web Client-Id and no auth");
            resp = tryWith(fallbackCid, "");
        }

        if (!resp.isSuccess() || !resp.isJson())
        {
            MOSAIC_LOG_ERROR("Twitch", "GQL token request failed: status={} body='{}' error='{}'", resp.statusCode, resp.body, resp.error);
            return String();
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (!json.is_array() || json.empty())
            {
                MOSAIC_LOG_ERROR("Twitch", "Unexpected GQL response: '{}'", resp.body);
                return String();
            }
            auto const& data = json[0]["data"]["streamPlaybackAccessToken"];
            if (data.is_null())
            {
                MOSAIC_LOG_ERROR("Twitch", "Missing streamPlaybackAccessToken in GQL response: '{}'", resp.body);
                return String();
            }

            String sig = data.value("signature", "");
            String token = data.value("value", "");
            if (sig.isEmpty() || token.isEmpty())
            {
                MOSAIC_LOG_ERROR("Twitch", "Empty sig/token from GQL: sigLen={} tokenLen={}", sig.getCount(), token.getCount());
                return String();
            }

            // Build Usher master playlist URL
            // https://usher.ttvnw.net/api/channel/hls/<login>.m3u8?sig=...&token=...
            SortedMap<String, String> q{
                {"sig", sig},
                {"token", token},
                {"allow_source", "true"},
                {"allow_audio_only", "true"},
                {"fast_bread", "true"},
                {"cdm", "wv"}};
            String query;

            for (auto const& [k, v] : q)
            {
                if (!query.isEmpty())
                {
                    query += '&';
                }
                query += Network::UrlUtilities::urlEncode(k);
                query += '=';
                query += Network::UrlUtilities::urlEncode(v);
            }

            String finalUrl = String("https://usher.ttvnw.net/api/channel/hls/") + login + ".m3u8?" + query;
            MOSAIC_LOG_DEBUG("Twitch", "Usher URL: {}", finalUrl);
            return finalUrl;
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("Twitch", "Failed to parse GQL token response");
            return String();
        }
    }
}
