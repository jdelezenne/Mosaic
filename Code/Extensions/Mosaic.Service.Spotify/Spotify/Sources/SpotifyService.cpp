#include "SpotifyService.hpp"

#include "Mosaic/Core/Array.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/Url.hpp"

#include <random>
#include <sstream>

#include <nlohmann/json.hpp>

namespace Mosaic::Spotify
{
    static constexpr char const* devicesUrl = "https://api.spotify.com/v1/me/player/devices";
    static constexpr char const* transferUrl = "https://api.spotify.com/v1/me/player";

    bool SpotifyService::ensureActiveDevice()
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = devicesUrl, .method = "GET"});

        if (!resp.isSuccess() || !resp.isJson())
        {
            return false;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            String activeId;
            String firstId;

            if (json.contains("devices") && json["devices"].is_array())
            {
                for (auto const& d : json["devices"])
                {
                    String id = d.value("id", "");
                    bool isActive = d.value("is_active", false);
                    bool canPlay = d.value("is_restricted", false) == false;

                    if (firstId.isEmpty() && !id.isEmpty() && canPlay)
                    {
                        firstId = id;
                    }

                    if (isActive && !id.isEmpty() && canPlay)
                    {
                        activeId = id;
                        break;
                    }
                }
            }

            if (!activeId.isEmpty())
            {
                return true;
            }

            if (firstId.isEmpty())
            {
                return false;
            }

            // Transfer playback to first available device
            nlohmann::json body;
            body["device_ids"] = {firstId.stdString()};
            String bodyStr = body.dump();
            auto tr = client.request(Network::HttpRequest{
                .url = transferUrl,
                .method = "PUT",
                .headers = {{"Content-Type", "application/json"}},
                .body = bodyStr,
            });
            return tr.isSuccess();
        }
        catch (...)
        {
            return false;
        }
    }

    Vector<SpotifyService::Device> SpotifyService::getDevices()
    {
        Vector<Device> out;

        if (!ensureAccessToken())
        {
            return out;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = devicesUrl, .method = "GET", .timeoutSeconds = 5, .enableCaching = true, .cacheTtlSeconds = 5});

        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("devices") && json["devices"].is_array())
            {
                for (auto const& d : json["devices"])
                {
                    Device dv{};
                    dv.id = d.value("id", "");
                    dv.name = d.value("name", "");
                    dv.isActive = d.value("is_active", false);
                    dv.isRestricted = d.value("is_restricted", false);
                    dv.volumePercent = d.value("volume_percent", -1);

                    if (!dv.id.isEmpty())
                    {
                        out.append(dv);
                    }
                }
            }
        }
        catch (...)
        {
        }

        return out;
    }

    bool SpotifyService::transferPlayback(String const& deviceId, bool play)
    {
        if (!ensureAccessToken() || deviceId.isEmpty())
        {
            return false;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        nlohmann::json body;
        body["device_ids"] = {deviceId.stdString()};
        body["play"] = play;
        String bodyStr = body.dump();
        auto tr = client.request(Network::HttpRequest{
            .url = transferUrl,
            .method = "PUT",
            .headers = {{"Content-Type", "application/json"}},
            .body = bodyStr,
            .suppressErrors = false,
            .timeoutSeconds = 5,
        });

        return tr.isSuccess();
    }

    // Minimal SHA-256 implementation (public domain style) for PKCE
    struct Sha256Ctx
    {
        uint64 bitlen = 0;
        Array<uint32, 8> state{};
        Array<uint8, 64> buffer{};
        usize bufferLen = 0;
    };

    static constexpr Array<uint32, 64> kSha256K = {
        0x428a2f98,
        0x71374491,
        0xb5c0fbcf,
        0xe9b5dba5,
        0x3956c25b,
        0x59f111f1,
        0x923f82a4,
        0xab1c5ed5,
        0xd807aa98,
        0x12835b01,
        0x243185be,
        0x550c7dc3,
        0x72be5d74,
        0x80deb1fe,
        0x9bdc06a7,
        0xc19bf174,
        0xe49b69c1,
        0xefbe4786,
        0x0fc19dc6,
        0x240ca1cc,
        0x2de92c6f,
        0x4a7484aa,
        0x5cb0a9dc,
        0x76f988da,
        0x983e5152,
        0xa831c66d,
        0xb00327c8,
        0xbf597fc7,
        0xc6e00bf3,
        0xd5a79147,
        0x06ca6351,
        0x14292967,
        0x27b70a85,
        0x2e1b2138,
        0x4d2c6dfc,
        0x53380d13,
        0x650a7354,
        0x766a0abb,
        0x81c2c92e,
        0x92722c85,
        0xa2bfe8a1,
        0xa81a664b,
        0xc24b8b70,
        0xc76c51a3,
        0xd192e819,
        0xd6990624,
        0xf40e3585,
        0x106aa070,
        0x19a4c116,
        0x1e376c08,
        0x2748774c,
        0x34b0bcb5,
        0x391c0cb3,
        0x4ed8aa4a,
        0x5b9cca4f,
        0x682e6ff3,
        0x748f82ee,
        0x78a5636f,
        0x84c87814,
        0x8cc70208,
        0x90befffa,
        0xa4506ceb,
        0xbef9a3f7,
        0xc67178f2,
    };

    static inline uint32 rotr(uint32 x, uint32 n)
    {
        return (x >> n) | (x << (32 - n));
    }

    static inline uint32 ch(uint32 x, uint32 y, uint32 z)
    {
        return (x & y) ^ (~x & z);
    }

    static inline uint32 maj(uint32 x, uint32 y, uint32 z)
    {
        return (x & y) ^ (x & z) ^ (y & z);
    }

    static inline uint32 bsig0(uint32 x)
    {
        return rotr(x, 2) ^ rotr(x, 13) ^ rotr(x, 22);
    }

    static inline uint32 bsig1(uint32 x)
    {
        return rotr(x, 6) ^ rotr(x, 11) ^ rotr(x, 25);
    }

    static inline uint32 ssig0(uint32 x)
    {
        return rotr(x, 7) ^ rotr(x, 18) ^ (x >> 3);
    }

    static inline uint32 ssig1(uint32 x)
    {
        return rotr(x, 17) ^ rotr(x, 19) ^ (x >> 10);
    }

    static void sha256Transform(Sha256Ctx& context, uint8 const block[64])
    {
        uint32 w[64];
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<uint32>(block[i * 4]) << 24) |
                   (static_cast<uint32>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32>(block[i * 4 + 2]) << 8) |
                   (static_cast<uint32>(block[i * 4 + 3]));
        }

        for (int i = 16; i < 64; ++i)
        {
            w[i] = ssig1(w[i - 2]) + w[i - 7] + ssig0(w[i - 15]) + w[i - 16];
        }

        uint32 a = context.state[0];
        uint32 b = context.state[1];
        uint32 c = context.state[2];
        uint32 d = context.state[3];
        uint32 e = context.state[4];
        uint32 f = context.state[5];
        uint32 g = context.state[6];
        uint32 h = context.state[7];

        for (int i = 0; i < 64; ++i)
        {
            uint32 t1 = h + bsig1(e) + ch(e, f, g) + kSha256K[i] + w[i];
            uint32 t2 = bsig0(a) + maj(a, b, c);
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }

        context.state[0] += a;
        context.state[1] += b;
        context.state[2] += c;
        context.state[3] += d;
        context.state[4] += e;
        context.state[5] += f;
        context.state[6] += g;
        context.state[7] += h;
    }

    static void sha256Init(Sha256Ctx& context)
    {
        context.bitlen = 0;
        context.bufferLen = 0;
        context.state = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    }

    static void sha256Update(Sha256Ctx& context, uint8 const* data, usize len)
    {
        for (usize i = 0; i < len; ++i)
        {
            context.buffer[context.bufferLen++] = data[i];

            if (context.bufferLen == 64)
            {
                sha256Transform(context, context.buffer.asPointer());
                context.bitlen += 512;
                context.bufferLen = 0;
            }
        }
    }

    static void sha256Final(Sha256Ctx& context, uint8 out[32])
    {
        context.bitlen += static_cast<uint64>(context.bufferLen) * 8ull;

        // Append 0x80
        context.buffer[context.bufferLen++] = 0x80;
        if (context.bufferLen > 56)
        {
            while (context.bufferLen < 64)
            {
                context.buffer[context.bufferLen++] = 0x00;
            }

            sha256Transform(context, context.buffer.asPointer());
            context.bufferLen = 0;
        }

        while (context.bufferLen < 56)
        {
            context.buffer[context.bufferLen++] = 0x00;
        }

        // Append length (big-endian)
        for (int i = 7; i >= 0; --i)
        {
            context.buffer[context.bufferLen++] = static_cast<uint8>((context.bitlen >> (static_cast<uint64>(i) * 8ull)) & 0xffu);
        }

        sha256Transform(context, context.buffer.asPointer());

        for (int i = 0; i < 32; ++i)
        {
            out[i] = static_cast<uint8>((context.state[i >> 2] >> (24 - ((i & 3) * 8))) & 0xff);
        }
    }

    static Mosaic::String base64UrlEncode(uint8 const* bytes, usize len)
    {
        static char const* b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

        Mosaic::String out;
        usize i = 0;
        while (i + 2 < len)
        {
            uint32 n = (bytes[i] << 16) | (bytes[i + 1] << 8) | bytes[i + 2];
            out += b64[(n >> 18) & 63];
            out += b64[(n >> 12) & 63];
            out += b64[(n >> 6) & 63];
            out += b64[n & 63];
            i += 3;
        }

        if (i + 1 < len)
        {
            uint32 n = (bytes[i] << 16) | (bytes[i + 1] << 8);
            out += b64[(n >> 18) & 63];
            out += b64[(n >> 12) & 63];
            out += b64[(n >> 6) & 63];
            out += '=';
        }
        else if (i < len)
        {
            uint32 n = (bytes[i] << 16);
            out += b64[(n >> 18) & 63];
            out += b64[(n >> 12) & 63];
            out += '=';
            out += '=';
        }

        // Convert to URL-safe, strip '=' padding
        for (auto& c : out)
        {
            if (c == '+')
            {
                c = '-';
            }
            else if (c == '/')
            {
                c = '_';
            }
        }
        while (!out.isEmpty() && out.back() == '=')
        {
            out.popLast();
        }

        return out;
    }

    static Mosaic::String generateCodeVerifier()
    {
        static char const charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~";

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<int> dist(0, static_cast<int>(sizeof(charset) - 2));
        int const length = 64;
        Mosaic::String v;
        v.reserve(length);

        for (int i = 0; i < length; ++i)
        {
            v += charset[dist(gen)];
        }

        return v;
    }

    static Mosaic::String computeCodeChallengeS256(Mosaic::String const& verifier)
    {
        Sha256Ctx context;
        sha256Init(context);
        sha256Update(context, reinterpret_cast<uint8 const*>(verifier.asPointer()), verifier.getCount());

        uint8 out[32];
        sha256Final(context, out);
        return base64UrlEncode(out, sizeof(out));
    }
}

namespace Mosaic::Spotify
{
    namespace
    {
        char const* const authorizeUrl = "https://accounts.spotify.com/authorize";
        char const* const tokenUrl = "https://accounts.spotify.com/api/token";
        char const* const meUrl = "https://api.spotify.com/v1/me";
        char const* const playUrl = "https://api.spotify.com/v1/me/player/play";
        char const* const pauseUrl = "https://api.spotify.com/v1/me/player/pause";
        char const* const nextUrl = "https://api.spotify.com/v1/me/player/next";
        char const* const prevUrl = "https://api.spotify.com/v1/me/player/previous";
        char const* const shuffleUrl = "https://api.spotify.com/v1/me/player/shuffle";
        char const* const repeatUrl = "https://api.spotify.com/v1/me/player/repeat";
        char const* const seekUrl = "https://api.spotify.com/v1/me/player/seek";
        char const* const volumeUrl = "https://api.spotify.com/v1/me/player/volume";
        char const* const queueUrl = "https://api.spotify.com/v1/me/player/queue";
        char const* const categoriesUrl = "https://api.spotify.com/v1/browse/categories?limit=50&market=from_token";

        static String buildSearchAlbumsUrl(String const& q, int offset, int limit)
        {
            String url = "https://api.spotify.com/v1/search?type=album&market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            url += "&q=" + Network::UrlUtilities::urlEncode(q);
            return url;
        }

        static String buildAlbumTracksUrl(String const& id, int offset, int limit)
        {
            String const trimmedId = StringUtilities::trimmed(id);
            String encId = Network::UrlUtilities::urlEncode(trimmedId);

            String url = String("https://api.spotify.com/v1/albums/") + encId + "/tracks?market=from_token";
            int const safeLimit = std::max(1, std::min(50, limit));
            url += "&limit=" + StringUtilities::toString(safeLimit);
            if (offset > 0)
            {
                url += "&offset=" + StringUtilities::toString(offset);
            }

            return url;
        }

        static String buildAlbumTracksUrlNoLimit(String const& id, int offset)
        {
            String const trimmedId = StringUtilities::trimmed(id);
            String encId = Network::UrlUtilities::urlEncode(trimmedId);

            String url = String("https://api.spotify.com/v1/albums/") + encId + "/tracks?market=from_token";
            if (offset > 0)
            {
                url += "&offset=" + StringUtilities::toString(offset);
            }

            return url;
        }

        static String buildSearchArtistsUrl(String const& q, int offset, int limit)
        {
            String url = "https://api.spotify.com/v1/search?type=artist&market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            url += "&q=" + Network::UrlUtilities::urlEncode(q);
            return url;
        }

        static String buildSearchTracksUrl(String const& q, int offset, int limit)
        {
            String url = "https://api.spotify.com/v1/search?type=track&market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            url += "&q=" + Network::UrlUtilities::urlEncode(q);
            return url;
        }

        static String buildAlbumDetailUrl(String const& id)
        {
            return String("https://api.spotify.com/v1/albums/") + id + "?market=from_token";
        }

        static String buildArtistUrl(String const& id)
        {
            return String("https://api.spotify.com/v1/artists/") + id;
        }

        static String buildFollowCheckArtistsUrl(Vector<String> const& ids)
        {
            String url = "https://api.spotify.com/v1/me/following/contains?type=artist&ids=";
            bool first = true;

            for (auto const& id : ids)
            {
                if (!first)
                    url += ",";
                url += id;
                first = false;
            }

            return url;
        }
        static String buildTracksSavedUrl(Vector<String> const& ids)
        {
            String url = "https://api.spotify.com/v1/me/tracks/contains?ids=";
            bool first = true;

            for (auto const& id : ids)
            {
                if (!first)
                {
                    url += ",";
                }

                url += id;
                first = false;
            }

            return url;
        }

        static String buildArtistAlbumsUrl(String const& id, int offset, int limit)
        {
            String url = String("https://api.spotify.com/v1/artists/") + id + "/albums?include_groups=album,single,appears_on,compilation&market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            return url;
        }

        static String buildCategoryPlaylistsUrl(String const& id, int offset, int limit)
        {
            String url = String("https://api.spotify.com/v1/browse/categories/") + id + "/playlists";
            url += "?limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            return url;
        }

        static String buildUserPlaylistsUrl(int offset, int limit)
        {
            String url = "https://api.spotify.com/v1/me/playlists";
            url += "?limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            return url;
        }

        static String buildNewReleasesUrl(int offset, int limit)
        {
            String url = "https://api.spotify.com/v1/browse/new-releases?market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(50, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            return url;
        }

        static String buildColorLyricsUrl(String const& id)
        {
            return String("https://spclient.wg.spotify.com/color-lyrics/v2/track/") + id + "?format=json&market=from_token";
        }

        static String buildPlaylistTracksUrl(String const& id, int offset, int limit)
        {
            String url = String("https://api.spotify.com/v1/playlists/") + id + "/tracks?market=from_token";
            url += "&limit=" + StringUtilities::toString(std::max(1, std::min(100, limit)));
            url += "&offset=" + StringUtilities::toString(std::max(0, offset));
            return url;
        }
    }

    SpotifyService::SpotifyService() = default;
    SpotifyService::~SpotifyService() = default;

    // removed lastError accessors per refactor to Result

    bool SpotifyService::initialize()
    {
        scopes = "user-read-email user-read-private user-library-read user-library-modify user-read-currently-playing user-read-playback-state user-follow-read user-follow-modify user-modify-playback-state";

        ExtensionSettings::with(
            [](SettingsService* settings)
            {
                String const base = MOSAIC_EXTENSION_NAME;
                settings->registerSetting(ExtensionSettings::computePath(base, "auth/refreshToken"), String());
                settings->registerSetting(ExtensionSettings::computePath(base, "auth/accessToken"), String());
                settings->registerSetting(ExtensionSettings::computePath(base, "auth/accessTokenExpiry"), static_cast<long long>(0));
                settings->registerSetting(ExtensionSettings::computePath(base, "auth/clientId"), String());
            });

        loadSettings();
        loadPersistedTokens();

        // Local redirect for desktop app
        redirectUri = "http://127.0.0.1:43917/spotify";
        return true;
    }

    void SpotifyService::finalize()
    {
    }

    void SpotifyService::loadSettings()
    {
        clientId = ExtensionSettings::get<String>("auth/clientId");
    }

    void SpotifyService::saveTokens(
        String const& at,
        String const& rt,
        int expiresIn)
    {
        accessToken = at;
        refreshToken = rt;
        long long now = static_cast<long long>(std::time(nullptr));
        accessTokenExpiryEpoch = now + expiresIn - 30; // skew
        ExtensionSettings::set("auth/accessToken", accessToken);
        ExtensionSettings::set("auth/refreshToken", refreshToken);
        ExtensionSettings::set("auth/accessTokenExpiry", accessTokenExpiryEpoch);
    }

    void SpotifyService::loadPersistedTokens()
    {
        accessToken = ExtensionSettings::get<String>("auth/accessToken");
        refreshToken = ExtensionSettings::get<String>("auth/refreshToken");
        accessTokenExpiryEpoch = ExtensionSettings::get<long long>("auth/accessTokenExpiry");
    }

    bool SpotifyService::ensureAccessToken()
    {
        if (accessToken.isEmpty())
        {
            reauthorizeRequired = true;
            return false;
        }

        long long now = static_cast<long long>(std::time(nullptr));
        if (now < accessTokenExpiryEpoch)
        {
            return true;
        }

        if (refreshToken.isEmpty())
        {
            reauthorizeRequired = true;
            return false;
        }

        auto nowSteady = std::chrono::steady_clock::now();
        bool throttled = (lastRefreshAttempt.time_since_epoch().count() != 0) && ((nowSteady - lastRefreshAttempt) < std::chrono::seconds(refreshRetryDelaySeconds));
        if (throttled)
        {
            return false;
        }
        lastRefreshAttempt = nowSteady;

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        String const body =
            String("grant_type=refresh_token&refresh_token=") + Network::UrlUtilities::urlEncode(refreshToken) +
            "&client_id=" + Network::UrlUtilities::urlEncode(clientId);

        bool ok = false;
        auto response = client.request(Network::HttpRequest{
            .url = tokenUrl,
            .method = "POST",
            .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
            .body = body,
        });

        if (response.isSuccess() && response.isJson())
        {
            try
            {
                auto json = nlohmann::json::parse(response.body);
                String at = json.value("access_token", "");
                int expires = json.value("expires_in", 0);
                if (!at.isEmpty() && expires > 0)
                {
                    saveTokens(at, refreshToken, expires);
                    ok = true;
                }
            }
            catch (...)
            {
            }
        }

        if (!ok)
        {
            reauthorizeRequired = true;
        }
        else
        {
            reauthorizeRequired = false;
        }
        return ok;
    }

    bool SpotifyService::isConnected() const
    {
        if (accessToken.isEmpty())
        {
            return false;
        }
        long long now = static_cast<long long>(std::time(nullptr));
        return now < accessTokenExpiryEpoch;
    }

    bool SpotifyService::needsReauthorization() const
    {
        if (clientId.isEmpty())
        {
            return true;
        }

        if (accessToken.isEmpty())
        {
            return true;
        }
        long long now = static_cast<long long>(std::time(nullptr));
        if (now < accessTokenExpiryEpoch)
        {
            return false;
        }

        if (refreshToken.isEmpty())
        {
            return true;
        }
        return reauthorizeRequired;
    }

    void SpotifyService::disconnect()
    {
        accessToken.removeAll();
        refreshToken.removeAll();
        accessTokenExpiryEpoch = 0;
        ExtensionSettings::set("auth/accessToken", String());
        ExtensionSettings::set("auth/refreshToken", String());
        ExtensionSettings::set("auth/accessTokenExpiry", static_cast<long long>(0));
    }

    void SpotifyService::setClientId(String const& id)
    {
        clientId = id;
        ExtensionSettings::set("auth/clientId", id);
    }

    String SpotifyService::getClientId() const
    {
        return clientId;
    }

    bool SpotifyService::beginAuthorization(AuthorizationRequest& out)
    {
        if (clientId.isEmpty())
        {
            return false;
        }

        // PKCE (S256)
        out.codeVerifier = generateCodeVerifier();
        String codeChallenge = computeCodeChallengeS256(out.codeVerifier);
        out.state = StringUtilities::toString((uintptr)this);

        String url;
        url += authorizeUrl;
        url += "?response_type=code";
        url += "&client_id=" + Network::UrlUtilities::urlEncode(clientId);
        url += "&redirect_uri=" + Network::UrlUtilities::urlEncode(redirectUri);
        url += "&code_challenge_method=S256";
        url += "&code_challenge=" + Network::UrlUtilities::urlEncode(codeChallenge);
        url += "&state=" + Network::UrlUtilities::urlEncode(out.state);
        url += "&scope=" + Network::UrlUtilities::urlEncode(scopes);

        out.authorizeUrl = url;
        return true;
    }

    std::future<bool> SpotifyService::exchangeCodeAsync(String const& code, String const& verifier)
    {
        return std::async(
            std::launch::async,
            [this, code, verifier]() -> bool
            {
                Network::HttpClient client("");
                client.setDefaultHeader("Accept", "application/json");
                String const body =
                    String("grant_type=authorization_code&code=") + Network::UrlUtilities::urlEncode(code) +
                    "&redirect_uri=" + Network::UrlUtilities::urlEncode(redirectUri) +
                    "&client_id=" + Network::UrlUtilities::urlEncode(clientId) +
                    "&code_verifier=" + Network::UrlUtilities::urlEncode(verifier);
                auto response = client.request(Network::HttpRequest{
                    .url = tokenUrl,
                    .method = "POST",
                    .headers = {{"Content-Type", "application/x-www-form-urlencoded"}},
                    .body = body,
                    .suppressErrors = false,
                });

                if (!response.isSuccess() || !response.isJson())
                {
                    return false;
                }

                try
                {
                    auto json = nlohmann::json::parse(response.body);
                    String at = json.value("access_token", "");
                    String rt = json.value("refresh_token", "");
                    int expires = json.value("expires_in", 0);

                    if (!at.isEmpty() && expires > 0)
                    {
                        saveTokens(at, rt, expires);
                        return true;
                    }
                }
                catch (...)
                {
                    return false;
                }

                return false;
            });
    }

    void SpotifyService::startUserFetchIfNeeded()
    {
        std::lock_guard<std::mutex> lock(userMutex);

        auto now = std::chrono::steady_clock::now();
        bool expired = (lastUserFetch.time_since_epoch().count() == 0) || (now - lastUserFetch) > std::chrono::seconds(userTtlSeconds);
        if (userFetchInFlight || !expired)
        {
            return;
        }

        if (!ensureAccessToken())
        {
            return;
        }

        userFetchInFlight = true;
        userFuture = std::async(
            std::launch::async,
            [this]()
            {
                Network::HttpClient client("");
                client.setDefaultHeader("Accept", "application/json");
                client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
                auto response = client.request(Network::HttpRequest{
                    .url = meUrl,
                    .method = "GET",
                    .enableCaching = true,
                    .cacheTtlSeconds = 300,
                });

                SpotifyService::Profile p{};

                if (response.isSuccess() && response.isJson())
                {
                    try
                    {
                        auto json = nlohmann::json::parse(response.body);
                        p.id = json.value("id", "");
                        p.displayName = json.value("display_name", "");
                        p.product = json.value("product", "");

                        if (json.contains("images") && json["images"].is_array() && !json["images"].empty())
                        {
                            auto const& Spotify0 = json["images"][0];

                            if (Spotify0.contains("url") && Spotify0["url"].is_string())
                            {
                                p.imageUrl = Spotify0["url"].get<String>();
                            }
                        }
                    }
                    catch (...)
                    {
                    }
                }

                std::lock_guard<std::mutex> lock2(userMutex);
                cachedUser = p;
                lastUserFetch = std::chrono::steady_clock::now();
                userFetchInFlight = false;
            });
    }

    void SpotifyService::startCategoriesFetchIfNeeded()
    {
        std::lock_guard<std::mutex> lock(categoriesMutex);

        auto now = std::chrono::steady_clock::now();
        bool expired = (lastCategoriesFetch.time_since_epoch().count() == 0) || (now - lastCategoriesFetch) > std::chrono::seconds(categoriesTtlSeconds);
        if (categoriesFetchInFlight || !expired)
        {
            return;
        }

        if (!ensureAccessToken())
        {
            return;
        }

        categoriesFetchInFlight = true;
        categoriesFuture = std::async(
            std::launch::async,
            [this]()
            {
                Network::HttpClient client("");
                client.setDefaultHeader("Accept", "application/json");
                client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
                auto response = client.request(Network::HttpRequest{
                    .url = categoriesUrl,
                    .method = "GET",
                    .enableCaching = true,
                    .cacheTtlSeconds = 600,
                });

                Vector<SpotifyService::Category> cats;
                if (response.isSuccess() && response.isJson())
                {
                    try
                    {
                        auto json = nlohmann::json::parse(response.body);
                        if (json.contains("categories") && json["categories"].contains("items"))
                        {
                            for (auto const& it : json["categories"]["items"])
                            {
                                Category c{};
                                c.id = it.value("id", "");
                                c.name = it.value("name", "");
                                if (it.contains("icons") && it["icons"].is_array() && !it["icons"].empty())
                                {
                                    auto const& ic = it["icons"][0];
                                    if (ic.contains("url") && ic["url"].is_string())
                                    {
                                        c.iconUrl = ic["url"].get<String>();
                                    }
                                }
                                if (!c.id.isEmpty())
                                {
                                    cats.append(c);
                                }
                            }
                        }
                    }
                    catch (...)
                    {
                    }
                }

                std::lock_guard<std::mutex> lock2(categoriesMutex);
                cachedCategories = std::move(cats);
                lastCategoriesFetch = std::chrono::steady_clock::now();
                categoriesFetchInFlight = false;
            });
    }

    Vector<SpotifyService::Category> SpotifyService::getCategories()
    {
        startCategoriesFetchIfNeeded();
        std::lock_guard<std::mutex> lock(categoriesMutex);
        return cachedCategories;
    }

    bool SpotifyService::areCategoriesLoading() const
    {
        std::lock_guard<std::mutex> lock(categoriesMutex);
        return categoriesFetchInFlight;
    }

    Vector<SpotifyService::Album> SpotifyService::searchAlbums(String const& query, int offset, int limit)
    {
        Vector<Album> out;

        if (StringUtilities::trimmed(query).isEmpty())
        {
            return out;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return out;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildSearchAlbumsUrl(query, offset, limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 60});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("albums") && json["albums"].contains("items"))
            {
                for (auto const& it : json["albums"]["items"])
                {
                    Album a{};

                    a.id = it.value("id", "");
                    a.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        // Prefer the first (largest)
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                        {
                            a.imageUrl = im["url"].get<String>();
                        }
                    }

                    if (it.contains("artists") && it["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : it["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                {
                                    names += ", ";
                                }
                                names += n;
                            }
                        }
                        a.artistNames = names;
                    }

                    if (!a.id.isEmpty())
                    {
                        out.append(a);
                    }
                }
            }
        }
        catch (...)
        {
        }

        return out;
    }

    Result<Vector<SpotifyService::Track>, String> SpotifyService::getAlbumTracks(String const& albumId, int offset, int limit)
    {
        if (albumId.isEmpty())
        {
            return makeError(String("Missing album id"));
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return makeError(String("Not connected to Spotify"));
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildAlbumTracksUrl(albumId, offset, limit);
        MOSAIC_LOG_INFO("SpotifyService", "GET album tracks: id='{}' offset={} limit={} url='{}'", albumId, offset, limit, url);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 60});
        if (!resp.isJson())
        {
            MOSAIC_LOG_ERROR("SpotifyService", "Album tracks request failed: status={} error='{}'", resp.statusCode, resp.error);
            return makeError(String("Request failed"));
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (!resp.isSuccess())
            {
                if (json.contains("error"))
                {
                    String msg;

                    if (json["error"].is_object())
                    {
                        msg = json["error"].value("message", "Request failed");
                    }
                    else if (json["error"].is_string())
                    {
                        msg = json["error"].get<String>();
                    }

                    if (!msg.isEmpty())
                    {
                        MOSAIC_LOG_ERROR("SpotifyService", "Album tracks error: {} (status={})", msg, resp.statusCode);
                        if (StringUtilities::containsIgnoreCase(msg, "Invalid limit"))
                        {
                            String retryUrl = buildAlbumTracksUrlNoLimit(albumId, offset);
                            MOSAIC_LOG_INFO("SpotifyService", "Retrying album tracks without limit: '{}'", retryUrl);
                            auto retryResp = client.request(Network::HttpRequest{.url = retryUrl, .method = "GET"});

                            if (retryResp.isJson())
                            {
                                try
                                {
                                    auto j2 = nlohmann::json::parse(retryResp.body);
                                    if (retryResp.isSuccess() && j2.contains("items") && j2["items"].is_array())
                                    {
                                        Vector<Track> tracks;
                                        for (auto const& jsonTrack : j2["items"])
                                        {
                                            Track track{};
                                            track.id = jsonTrack.value("id", "");
                                            track.name = jsonTrack.value("name", "");
                                            track.durationMs = jsonTrack.value("duration_ms", 0);
                                            track.trackNumber = jsonTrack.value("track_number", 0);

                                            if (jsonTrack.contains("artists") && jsonTrack["artists"].is_array())
                                            {
                                                String artistNames;
                                                for (auto const& jsonArtist : jsonTrack["artists"])
                                                {
                                                    String artistName = jsonArtist.value("name", "");
                                                    if (!artistName.isEmpty())
                                                    {
                                                        if (!artistNames.isEmpty())
                                                        {
                                                            artistNames += ", ";
                                                        }

                                                        artistNames += artistName;
                                                    }
                                                }

                                                track.artistNames = artistNames;
                                            }

                                            if (jsonTrack.contains("album") && jsonTrack["album"].is_object())
                                            {
                                                track.albumId = jsonTrack["album"].value("id", albumId);
                                                track.albumName = jsonTrack["album"].value("name", "");
                                            }

                                            if (!track.id.isEmpty())
                                            {
                                                tracks.append(track);
                                            }
                                        }

                                        return tracks;
                                    }
                                }
                                catch (...)
                                {
                                }
                            }
                        }

                        return makeError(msg);
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("SpotifyService", "Album tracks error: HTTP {} without JSON error", resp.statusCode);
                    return makeError(String("Request failed"));
                }

                return makeError(String("Request failed"));
            }

            Vector<Track> out;
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& t : json["items"])
                {
                    Track tr{};
                    tr.id = t.value("id", "");
                    tr.name = t.value("name", "");
                    tr.durationMs = t.value("duration_ms", 0);
                    tr.trackNumber = t.value("track_number", 0);

                    if (t.contains("external_urls") && t["external_urls"].contains("spotify"))
                    {
                        tr.externalUrl = t["external_urls"]["spotify"].get<String>();
                    }

                    if (t.contains("artists") && t["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : t["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        tr.artistNames = names;
                    }

                    if (t.contains("album") && t["album"].is_object())
                    {
                        tr.albumId = t["album"].value("id", albumId);
                        tr.albumName = t["album"].value("name", "");
                    }

                    if (!tr.id.isEmpty())
                        out.append(tr);
                }
            }

            return out;
        }
        catch (...)
        {
            MOSAIC_LOG_ERROR("SpotifyService", "Album tracks parse error");
            return makeError(String("Failed to parse response"));
        }
    }

    Vector<SpotifyService::Artist> SpotifyService::searchArtists(String const& query, int offset, int limit)
    {
        Vector<Artist> out;

        if (StringUtilities::trimmed(query).isEmpty())
        {
            return out;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return out;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildSearchArtistsUrl(query, offset, limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 60});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("artists") && json["artists"].contains("items"))
            {
                for (auto const& it : json["artists"]["items"])
                {
                    Artist a{};
                    a.id = it.value("id", "");
                    a.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                        {
                            a.imageUrl = im["url"].get<String>();
                        }
                    }

                    if (!a.id.isEmpty())
                    {
                        out.append(a);
                    }
                }
            }
        }
        catch (...)
        {
        }

        return out;
    }

    Vector<SpotifyService::Track> SpotifyService::searchTracks(String const& query, int offset, int limit)
    {
        Vector<SpotifyService::Track> out;

        if (StringUtilities::trimmed(query).isEmpty())
        {
            return out;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return out;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildSearchTracksUrl(query, offset, limit);
        auto resp = client.requestThrottled(Network::HttpRequest{.url = url, .method = "GET"}, networkThrottleMs);
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("tracks") && json["tracks"].contains("items"))
            {
                for (auto const& t : json["tracks"]["items"])
                {
                    Track tr{};
                    tr.id = t.value("id", "");
                    tr.name = t.value("name", "");
                    tr.durationMs = t.value("duration_ms", 0);
                    // preview_url may be null; skip fetching
                    if (t.contains("artists") && t["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : t["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        tr.artistNames = names;
                    }

                    if (t.contains("album") && t["album"].is_object())
                    {
                        tr.albumId = t["album"].value("id", "");
                        tr.albumName = t["album"].value("name", "");
                    }

                    if (!tr.id.isEmpty())
                    {
                        out.append(tr);
                    }
                }
            }
        }
        catch (...)
        {
        }

        return out;
    }

    SpotifyService::Artist SpotifyService::getArtist(String const& artistId)
    {
        Artist a{};

        if (artistId.isEmpty())
        {
            return a;
        }

        {
            std::lock_guard<std::mutex> lock(artistCacheMutex);
            auto it = cachedArtists.find(artistId);
            if (it != cachedArtists.end())
            {
                return it->second;
            }
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return a;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildArtistUrl(artistId);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 600});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return a;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            a.id = json.value("id", artistId);
            a.name = json.value("name", "");
            if (json.contains("genres") && json["genres"].is_array())
            {
                for (auto const& g : json["genres"])
                {
                    if (g.is_string())
                    {
                        a.genres.append(g.get<String>());
                    }
                }
            }

            a.href = json.value("href", "");
            if (json.contains("followers") && json["followers"].is_object())
            {
                a.followersTotal = json["followers"].value("total", -1);
            }

            a.popularity = json.value("popularity", -1);
            if (json.contains("images") && json["images"].is_array() && !json["images"].empty())
            {
                auto const& im = json["images"][0];
                if (im.contains("url") && im["url"].is_string())
                {
                    a.imageUrl = im["url"].get<String>();
                }
            }

            if (json.contains("external_urls") && json["external_urls"].contains("spotify"))
            {
                a.externalUrl = json["external_urls"]["spotify"].get<String>();
            }

            {
                std::lock_guard<std::mutex> lock(artistCacheMutex);
                cachedArtists[a.id] = a;
            }
        }
        catch (...)
        {
        }

        return a;
    }

    bool SpotifyService::isFollowingArtists(Vector<String> const& artistIds, bool bypassThrottle)
    {
        if (artistIds.isEmpty())
        {
            return false;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return false;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildFollowCheckArtistsUrl(artistIds);
        Network::HttpRequest req{.url = url, .method = "GET"};
        auto resp = bypassThrottle ? client.request(req) : client.requestThrottled(req, networkThrottleMs);
        if (!resp.isSuccess() || !resp.isJson())
        {
            return false;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.is_array() && !json.empty())
            {
                return json[0].is_boolean() ? json[0].get<bool>() : false;
            }
        }
        catch (...)
        {
        }

        return false;
    }

    Vector<bool> SpotifyService::areTracksSaved(Vector<String> const& trackIds)
    {
        Vector<bool> out;

        if (trackIds.isEmpty())
        {
            return out;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return out;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildTracksSavedUrl(trackIds);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.is_array())
            {
                for (auto const& v : json)
                {
                    out.append(v.is_boolean() ? v.get<bool>() : false);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    bool SpotifyService::saveTrack(String const& trackId)
    {
        if (trackId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Content-Type", "application/json");
        String url = String("https://api.spotify.com/v1/me/tracks");
        nlohmann::json body;
        body["ids"] = {trackId.stdString()};
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .body = String(body.dump().c_str())});
        return resp.isSuccess();
    }

    bool SpotifyService::removeSavedTrack(String const& trackId)
    {
        if (trackId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/tracks?ids=") + trackId;
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "DELETE", .headers = {{"Content-Length", "0"}}});
        return resp.isSuccess();
    }

    bool SpotifyService::saveAlbum(String const& albumId)
    {
        if (albumId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        client.setDefaultHeader("Content-Type", "application/json");
        String url = String("https://api.spotify.com/v1/me/albums");
        nlohmann::json body;
        body["ids"] = {albumId.stdString()};
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .body = String(body.dump().c_str())});
        return resp.isSuccess();
    }

    bool SpotifyService::removeSavedAlbum(String const& albumId)
    {
        if (albumId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/albums?ids=") + albumId;
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "DELETE", .headers = {{"Content-Length", "0"}}});
        return resp.isSuccess();
    }

    bool SpotifyService::followArtist(String const& artistId)
    {
        if (artistId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/following?type=artist&ids=") + artistId;
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .headers = {{"Content-Length", "0"}}});
        return resp.isSuccess();
    }

    bool SpotifyService::unfollowArtist(String const& artistId)
    {
        if (artistId.isEmpty() || !ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/following?type=artist&ids=") + artistId;
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "DELETE", .headers = {{"Content-Length", "0"}}});
        return resp.isSuccess();
    }

    Vector<bool> SpotifyService::areAlbumsSaved(Vector<String> const& albumIds)
    {
        Vector<bool> out;
        if (albumIds.isEmpty())
        {
            return out;
        }
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return out;
        }
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        // Build comma-separated ids
        String url = "https://api.spotify.com/v1/me/albums/contains?ids=";
        bool first = true;
        for (auto const& id : albumIds)
        {
            if (!first)
            {
                url += ",";
            }
            url += id;
            first = false;
        }
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.is_array())
            {
                for (auto const& v : json)
                {
                    out.append(v.is_boolean() ? v.get<bool>() : false);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::Album> SpotifyService::getArtistAlbums(String const& artistId, int offset, int limit)
    {
        Vector<Album> out;
        if (artistId.isEmpty())
            return out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
            return out;
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildArtistAlbumsUrl(artistId, offset, limit);
        MOSAIC_LOG_INFO("SpotifyService", "GET artist albums: id='{}' offset={} limit={} url='{}'", artistId, offset, limit, url);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 300});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& it : json["items"])
                {
                    Album a{};
                    a.id = it.value("id", "");
                    a.name = it.value("name", "");
                    a.imageUrl = it.contains("images") && it["images"].is_array() && !it["images"].empty() && it["images"][0].contains("url") && it["images"][0]["url"].is_string() ? it["images"][0]["url"].get<String>() : String();

                    if (it.contains("album_type") && it["album_type"].is_string())
                    {
                        a.albumType = it["album_type"].get<String>();
                    }

                    if (it.contains("release_date") && it["release_date"].is_string())
                    {
                        a.releaseDate = it["release_date"].get<String>();
                    }

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            a.imageUrl = im["url"].get<String>();
                    }

                    if (it.contains("artists") && it["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : it["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        a.artistNames = names;
                    }

                    if (!a.id.isEmpty())
                        out.append(a);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    SpotifyService::AlbumDetail SpotifyService::getAlbumDetail(String const& albumId)
    {
        AlbumDetail d{};
        if (albumId.isEmpty())
        {
            return d;
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
        {
            return d;
        }

        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildAlbumDetailUrl(albumId);
        auto resp = client.getRequest(url);
        if (!resp.isSuccess() || !resp.isJson())
        {
            return d;
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            d.id = json.value("id", albumId);
            d.name = json.value("name", "");
            d.releaseDate = json.value("release_date", "");
            d.totalTracks = json.value("total_tracks", 0);
            d.albumType = json.value("album_type", "");

            if (json.contains("external_urls") && json["external_urls"].contains("spotify"))
            {
                d.externalUrl = json["external_urls"]["spotify"].get<String>();
            }

            if (json.contains("images") && json["images"].is_array() && !json["images"].empty())
            {
                auto const& im = json["images"][0];
                if (im.contains("url") && im["url"].is_string())
                    d.imageUrl = im["url"].get<String>();
            }

            if (json.contains("artists") && json["artists"].is_array())
            {
                String names;
                for (auto const& ar : json["artists"])
                {
                    String n = ar.value("name", "");

                    if (!n.isEmpty())
                    {
                        if (!names.isEmpty())
                            names += ", ";
                        names += n;
                    }
                    Artist a{};
                    a.id = ar.value("id", "");
                    a.name = ar.value("name", "");

                    if (ar.contains("external_urls") && ar["external_urls"].contains("spotify"))
                    {
                        a.externalUrl = ar["external_urls"]["spotify"].get<String>();
                    }

                    if (!a.id.isEmpty())
                        d.artists.append(a);
                }
                d.artistNames = names;
            }
        }
        catch (...)
        {
        }
        return d;
    }

    Vector<SpotifyService::Playlist> SpotifyService::getCategoryPlaylists(String const& categoryId, int offset, int limit)
    {
        Vector<Playlist> out;
        if (categoryId.isEmpty())
            return out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
            return out;
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildCategoryPlaylistsUrl(categoryId, offset, limit);
        MOSAIC_LOG_INFO("SpotifyService", "GET category playlists: id='{}' offset={} limit={} url='{}'", categoryId, offset, limit, url);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 300});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("playlists") && json["playlists"].contains("items"))
            {
                for (auto const& it : json["playlists"]["items"])
                {
                    Playlist p{};
                    p.id = it.value("id", "");
                    p.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            p.imageUrl = im["url"].get<String>();
                    }

                    if (it.contains("owner") && it["owner"].is_object())
                    {
                        p.ownerName = it["owner"].value("display_name", "");
                    }

                    if (it.contains("external_urls") && it["external_urls"].contains("spotify"))
                    {
                        p.externalUrl = it["external_urls"]["spotify"].get<String>();
                    }

                    if (!p.id.isEmpty())
                        out.append(p);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::Playlist> SpotifyService::getUserPlaylists(int offset, int limit)
    {
        Vector<Playlist> out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
            return out;
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildUserPlaylistsUrl(offset, limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& it : json["items"])
                {
                    Playlist p{};
                    p.id = it.value("id", "");
                    p.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            p.imageUrl = im["url"].get<String>();
                    }

                    if (it.contains("owner") && it["owner"].is_object())
                    {
                        p.ownerName = it["owner"].value("display_name", "");
                    }

                    if (it.contains("tracks") && it["tracks"].is_object())
                    {
                        p.total = it["tracks"].value("total", -1);
                    }

                    if (!p.id.isEmpty())
                        out.append(p);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    bool SpotifyService::addTrackToQueue(String const& trackId, String const& deviceId)
    {
        if (trackId.isEmpty())
        {
            return false;
        }

        if (!ensureAccessToken())
        {
            return false;
        }
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String(queueUrl) + "?uri=spotify:track:" + Network::UrlUtilities::urlEncode(trackId);
        if (!deviceId.isEmpty())
        {
            url += String("&device_id=") + Network::UrlUtilities::urlEncode(deviceId);
        }
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "POST", .headers = {{"Content-Length", "0"}, {"Expect", ""}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    bool SpotifyService::playTrack(String const& trackId)
    {
        if (trackId.isEmpty())
        {
            return false;
        }

        if (!ensureAccessToken())
        {
            return false;
        }
        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String body = String("{\"uris\":[\"spotify:track:") + trackId + "\"]}";

        auto resp = client.request(Network::HttpRequest{
            .url = playUrl,
            .method = "PUT",
            .headers = {{"Content-Type", "application/json"}},
            .body = body,
            .suppressErrors = false,
            .timeoutSeconds = 5,
        });

        if (!resp.isSuccess())
        {
            String msg;
            if (resp.isJson())
            {
                try
                {
                    auto json = nlohmann::json::parse(resp.body);

                    if (json.contains("error") && json["error"].contains("message"))
                        msg = json["error"]["message"].get<String>();
                }
                catch (...)
                {
                }
            }

            if (msg.isEmpty())
                msg = resp.error;
            MOSAIC_LOG_ERROR("SpotifyService", "playTrack failed: status={} error='{}'", resp.statusCode, msg);
        }

        return resp.isSuccess();
    }

    bool SpotifyService::playAlbum(String const& albumId, int offset)
    {
        if (albumId.isEmpty())
        {
            return false;
        }

        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        nlohmann::json body;
        body["context_uri"] = String("spotify:album:") + albumId;

        if (offset > 0)
        {
            body["offset"] = {{"position", offset}};
        }

        String bodyStr = body.dump();
        auto resp = client.request(Network::HttpRequest{
            .url = playUrl,
            .method = "PUT",
            .headers = {{"Content-Type", "application/json"}},
            .body = bodyStr,
            .suppressErrors = false,
            .timeoutSeconds = 5,
        });

        return resp.isSuccess();
    }

    bool SpotifyService::resumePlayback()
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = playUrl, .method = "PUT", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});

        if (!resp.isSuccess())
        {
            String msg;
            if (resp.isJson())
            {
                try
                {
                    auto json = nlohmann::json::parse(resp.body);

                    if (json.contains("error") && json["error"].contains("message"))
                        msg = json["error"]["message"].get<String>();
                }
                catch (...)
                {
                }
            }

            if (msg.isEmpty())
                msg = resp.error;
            MOSAIC_LOG_ERROR("SpotifyService", "resumePlayback failed: status={} error='{}'", resp.statusCode, msg);
        }

        return resp.isSuccess();
    }

    bool SpotifyService::pausePlayback()
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = pauseUrl, .method = "PUT", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});

        if (!resp.isSuccess())
        {
            String msg;
            if (resp.isJson())
            {
                try
                {
                    auto json = nlohmann::json::parse(resp.body);

                    if (json.contains("error") && json["error"].contains("message"))
                        msg = json["error"]["message"].get<String>();
                }
                catch (...)
                {
                }
            }

            if (msg.isEmpty())
                msg = resp.error;
            MOSAIC_LOG_ERROR("SpotifyService", "pausePlayback failed: status={} error='{}'", resp.statusCode, msg);
        }
        return resp.isSuccess();
    }

    bool SpotifyService::nextTrack()
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = nextUrl, .method = "POST", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    bool SpotifyService::previousTrack()
    {
        if (!ensureAccessToken())
        {
            return false;
        }
        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = prevUrl, .method = "POST", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    bool SpotifyService::setShuffle(bool enabled)
    {
        if (!ensureAccessToken())
        {
            return false;
        }
        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String(shuffleUrl) + "?state=" + (enabled ? "true" : "false");
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    bool SpotifyService::setRepeat(String const& mode)
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String(repeatUrl) + "?state=" + Network::UrlUtilities::urlEncode(mode);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    bool SpotifyService::seekPlayback(int positionMs)
    {
        if (!ensureAccessToken())
        {
            return false;
        }

        (void)ensureActiveDevice();
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String(seekUrl) + "?position_ms=" + StringUtilities::toString(std::max(0, positionMs));
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .headers = {{"Content-Length", "0"}}, .suppressErrors = false, .timeoutSeconds = 5});
        return resp.isSuccess();
    }

    Result<SpotifyService::PlaybackState, String> SpotifyService::getPlaybackState()
    {
        if (!ensureAccessToken())
        {
            return makeError<PlaybackState>("Not connected");
        }

        auto now = std::chrono::steady_clock::now();
        bool fresh = (lastPlaybackFetch.time_since_epoch().count() != 0) && ((now - lastPlaybackFetch) < std::chrono::milliseconds(playbackTtlMs));
        if (fresh)
        {
            return Result<PlaybackState, String>(cachedPlaybackState);
        }

        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = "https://api.spotify.com/v1/me/player", .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return makeError<PlaybackState>("Request failed");
        }

        try
        {
            auto json = nlohmann::json::parse(resp.body);
            PlaybackState st{};
            st.isPlaying = json.value("is_playing", false);
            st.progressMs = json.value("progress_ms", 0);
            if (json.contains("item") && json["item"].is_object())
            {
                st.durationMs = json["item"].value("duration_ms", 0);
                st.trackId = json["item"].value("id", "");
                st.trackName = json["item"].value("name", "");
                // Collect artists
                if (json["item"].contains("artists") && json["item"]["artists"].is_array())
                {
                    String names;

                    for (auto const& ar : json["item"]["artists"])
                    {
                        String n = ar.value("name", "");
                        if (!n.isEmpty())
                        {
                            if (!names.isEmpty())
                                names += ", ";
                            names += n;
                        }

                        if (ar.contains("id") && ar["id"].is_string())
                        {
                            Artist a{};
                            a.id = ar["id"].get<String>();
                            a.name = n;
                            st.artists.append(a);
                        }
                    }
                    st.trackArtistNames = names;
                }
                // Image (from album)
                if (json["item"].contains("album") && json["item"]["album"].is_object())
                {
                    auto const& al = json["item"]["album"];
                    st.albumName = al.value("name", "");
                    st.albumId = al.value("id", "");

                    if (al.contains("images") && al["images"].is_array() && !al["images"].empty())
                    {
                        auto const& im = al["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            st.trackImageUrl = im["url"].get<String>();
                    }
                }
                if (json["item"].contains("external_urls") && json["item"].at("external_urls").contains("spotify"))
                {
                    st.trackExternalUrl = json["item"].at("external_urls").at("spotify").get<String>();
                }
            }
            st.shuffle = json.value("shuffle_state", false);
            st.repeatMode = json.value("repeat_state", "off");
            if (json.contains("device") && json["device"].is_object())
            {
                st.deviceName = json["device"].value("name", "");
                st.volumePercent = json["device"].value("volume_percent", -1);
            }
            cachedPlaybackState = st;
            lastPlaybackFetch = std::chrono::steady_clock::now();
            return Result<PlaybackState, String>(cachedPlaybackState);
        }
        catch (...)
        {
            return makeError<PlaybackState>("Parse error");
        }
    }

    bool SpotifyService::tryGetCachedPlaybackState(PlaybackState& out) const
    {
        auto now = std::chrono::steady_clock::now();
        bool fresh = (lastPlaybackFetch.time_since_epoch().count() != 0) && ((now - lastPlaybackFetch) < std::chrono::milliseconds(playbackTtlMs));
        if (fresh)
        {
            out = cachedPlaybackState;
            return true;
        }
        return false;
    }

    SpotifyService::PlaybackQueue SpotifyService::getPlaybackQueue()
    {
        PlaybackQueue out{};
        if (!ensureAccessToken())
            return out;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        auto resp = client.request(Network::HttpRequest{.url = queueUrl, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            auto parseTrack = [](nlohmann::json const& t) -> Track
            {
                Track tr{};
                if (!t.is_object())
                    return tr;
                tr.id = t.value("id", "");
                tr.name = t.value("name", "");
                tr.durationMs = t.value("duration_ms", 0);
                if (t.contains("artists") && t["artists"].is_array())
                {
                    String names;

                    for (auto const& ar : t["artists"])
                    {
                        String n = ar.value("name", "");
                        if (!n.isEmpty())
                        {
                            if (!names.isEmpty())
                                names += ", ";
                            names += n;
                        }
                    }
                    tr.artistNames = names;
                }
                if (t.contains("album") && t["album"].is_object())
                {
                    tr.albumId = t["album"].value("id", "");
                    tr.albumName = t["album"].value("name", "");
                }
                return tr;
            };
            if (json.contains("currently_playing"))
            {
                out.current = parseTrack(json["currently_playing"]);
                out.hasCurrent = !out.current.id.isEmpty();
            }

            if (json.contains("queue") && json["queue"].is_array())
            {
                for (auto const& q : json["queue"])
                {
                    Track tr = parseTrack(q);

                    if (!tr.id.isEmpty())
                        out.next.append(tr);
                }
            }

            if (out.hasCurrent && !out.current.id.isEmpty() && !out.next.isEmpty())
            {
                Vector<Track> filtered;
                for (auto const& tr : out.next)
                {
                    if (tr.id != out.current.id)
                        filtered.append(tr);
                }
                out.next = std::move(filtered);
            }
        }
        catch (...)
        {
        }
        return out;
    }

    bool SpotifyService::setVolume(int percent)
    {
        int clamped = std::max(0, std::min(100, percent));
        if (!ensureAccessToken())
            return false;
        Network::HttpClient client("");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String(volumeUrl) + "?volume_percent=" + StringUtilities::toString(clamped);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "PUT", .headers = {{"Content-Length", "0"}}});
        return resp.isSuccess();
    }

    Vector<SpotifyService::Album> SpotifyService::getNewReleases(int offset, int limit)
    {
        Vector<Album> out;
        if (!ensureAccessToken())
            return out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildNewReleasesUrl(offset, limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET", .enableCaching = true, .cacheTtlSeconds = 300});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("albums") && json["albums"].contains("items") && json["albums"]["items"].is_array())
            {
                for (auto const& it : json["albums"]["items"])
                {
                    Album a{};
                    a.id = it.value("id", "");
                    a.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            a.imageUrl = im["url"].get<String>();
                    }

                    if (it.contains("artists") && it["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : it["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        a.artistNames = names;
                    }

                    if (!a.id.isEmpty())
                        out.append(a);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::Track> SpotifyService::getPlaylistTracks(String const& playlistId, int offset, int limit)
    {
        Vector<Track> out;
        if (playlistId.isEmpty())
            return out;
        if (!ensureAccessToken())
            return out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = buildPlaylistTracksUrl(playlistId, offset, limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& it : json["items"])
                {
                    if (!it.contains("track") || !it["track"].is_object())
                        continue;
                    auto const& t = it["track"];
                    Track tr{};
                    tr.id = t.value("id", "");
                    tr.name = t.value("name", "");
                    tr.durationMs = t.value("duration_ms", 0);
                    tr.trackNumber = t.value("track_number", 0);
                    // album info
                    if (t.contains("album") && t["album"].is_object())
                    {
                        tr.albumId = t["album"].value("id", "");
                        tr.albumName = t["album"].value("name", "");
                    }
                    // artists
                    if (t.contains("artists") && t["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : t["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        tr.artistNames = names;
                    }
                    // external url
                    if (t.contains("external_urls") && t["external_urls"].contains("spotify"))
                    {
                        tr.externalUrl = t["external_urls"]["spotify"].get<String>();
                    }

                    if (!tr.id.isEmpty())
                        out.append(tr);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::LyricLine> SpotifyService::getTrackLyricsByInfo(String const& trackName,
                                                                           String const& artistNames,
                                                                           int durationMs)
    {
        Vector<LyricLine> out;
        if (trackName.isEmpty() || artistNames.isEmpty())
        {
            return out;
        }
        int durationSec = std::max(0, durationMs / 1000);
        String url = String("https://lrclib.net/api/search?track_name=") +
                     Network::UrlUtilities::urlEncode(trackName) +
                     "&artist_name=" + Network::UrlUtilities::urlEncode(artistNames) +
                     "&duration=" + StringUtilities::toString(durationSec);

        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
        {
            return out;
        }
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (!json.is_array() || json.empty())
            {
                return out;
            }
            auto const& hit = json[0];
            String synced;
            if (hit.contains("syncedLyrics") && hit["syncedLyrics"].is_string())
            {
                synced = hit["syncedLyrics"].get<String>();
            }

            String plain;
            if (hit.contains("plainLyrics") && hit["plainLyrics"].is_string())
            {
                plain = hit["plainLyrics"].get<String>();
            }

            if (!synced.isEmpty())
            {
                std::istringstream iss(synced.stdString());
                std::string line;
                while (std::getline(iss, line))
                {
                    size_t lb = line.find('[');
                    size_t rb = line.find(']');

                    if (lb == std::string::npos || rb == std::string::npos || rb <= lb + 1)
                    {
                        continue;
                    }
                    std::string tag = line.substr(lb + 1, rb - lb - 1);
                    int mm = 0, ss = 0, cs = 0;
                    char c1 = ':', c2 = '.';
                    std::istringstream ts(tag);
                    ts >> mm >> c1 >> ss >> c2 >> cs;
                    std::string text = line.substr(rb + 1);
                    LyricLine l{};
                    l.startTimeMs = mm * 60000 + ss * 1000 + cs * 10;
                    l.words = String(text.c_str());

                    if (!l.words.isEmpty())
                    {
                        out.append(l);
                    }
                }
            }
            else if (!plain.isEmpty())
            {
                std::istringstream iss(plain.stdString());
                std::string text;
                int t = 0;
                while (std::getline(iss, text))
                {
                    LyricLine l{};
                    l.startTimeMs = t;
                    l.words = String(text.c_str());

                    if (!l.words.isEmpty())
                    {
                        out.append(l);
                    }
                    t += 3000;
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    SpotifyService::Profile SpotifyService::getCurrentUser()
    {
        startUserFetchIfNeeded();
        std::lock_guard<std::mutex> lock(userMutex);
        return cachedUser;
    }

    Vector<SpotifyService::Track> SpotifyService::getSavedTracks(int offset, int limit)
    {
        Vector<Track> out;
        if (!ensureAccessToken())
            return out;
        if (limit < 1)
            limit = 1;
        if (limit > 50)
            limit = 50;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/tracks?offset=") + StringUtilities::toString(offset) + String("&limit=") + StringUtilities::toString(limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& it : json["items"])
                {
                    if (!it.contains("track") || !it["track"].is_object())
                        continue;
                    auto const& t = it["track"];
                    Track tr{};

                    if (it.contains("added_at") && it["added_at"].is_string())
                    {
                        tr.addedAt = it["added_at"].get<String>();
                    }
                    tr.id = t.value("id", "");
                    tr.name = t.value("name", "");
                    tr.durationMs = t.value("duration_ms", 0);
                    tr.trackNumber = t.value("track_number", 0);

                    if (t.contains("album") && t["album"].is_object())
                    {
                        tr.albumId = t["album"].value("id", "");
                        tr.albumName = t["album"].value("name", "");
                    }

                    if (t.contains("artists") && t["artists"].is_array())
                    {
                        String names;
                        for (auto const& ar : t["artists"])
                        {
                            String n = ar.value("name", "");

                            if (!n.isEmpty())
                            {
                                if (!names.isEmpty())
                                    names += ", ";
                                names += n;
                            }
                        }
                        tr.artistNames = names;
                    }

                    if (t.contains("external_urls") && t["external_urls"].contains("spotify"))
                    {
                        tr.externalUrl = t["external_urls"]["spotify"].get<String>();
                    }

                    if (!tr.id.isEmpty())
                        out.append(tr);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::Album> SpotifyService::getSavedAlbums(int offset, int limit)
    {
        Vector<Album> out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
            return out;
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/albums?offset=") + StringUtilities::toString(offset) + String("&limit=") + StringUtilities::toString(limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("items") && json["items"].is_array())
            {
                for (auto const& it : json["items"])
                {
                    if (!it.contains("album"))
                        continue;
                    auto const& al = it["album"];
                    Album a{};
                    a.id = al.value("id", "");
                    a.name = al.value("name", "");
                    a.albumType = al.value("album_type", "");
                    a.releaseDate = al.value("release_date", "");

                    if (al.contains("images") && al["images"].is_array() && !al["images"].empty())
                    {
                        auto const& im = al["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            a.imageUrl = im["url"].get<String>();
                    }

                    if (al.contains("artists") && al["artists"].is_array())
                    {
                        String names;
                        bool first = true;
                        for (auto const& ar : al["artists"])
                        {
                            String n = ar.value("name", "");

                            if (n.isEmpty())
                                continue;

                            if (!first)
                                names += ", ";
                            names += n;
                            first = false;
                        }
                        a.artistNames = names;
                    }

                    if (!a.id.isEmpty())
                        out.append(a);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    Vector<SpotifyService::Artist> SpotifyService::getFollowedArtists(int offset, int limit)
    {
        Vector<Artist> out;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        if (!ensureAccessToken())
            return out;
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/me/following?type=artist&limit=") + StringUtilities::toString(limit);
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return out;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("artists") && json["artists"].contains("items") && json["artists"]["items"].is_array())
            {
                for (auto const& it : json["artists"]["items"])
                {
                    Artist a{};
                    a.id = it.value("id", "");
                    a.name = it.value("name", "");

                    if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
                    {
                        auto const& im = it["images"][0];
                        if (im.contains("url") && im["url"].is_string())
                            a.imageUrl = im["url"].get<String>();
                    }

                    if (it.contains("external_urls") && it["external_urls"].contains("spotify"))
                    {
                        a.externalUrl = it["external_urls"]["spotify"].get<String>();
                    }

                    if (!a.id.isEmpty())
                        out.append(a);
                }
            }
        }
        catch (...)
        {
        }
        return out;
    }

    SpotifyService::Playlist SpotifyService::getPlaylist(String const& playlistId)
    {
        Playlist p{};
        if (playlistId.isEmpty())
            return p;
        if (!ensureAccessToken())
            return p;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        String url = String("https://api.spotify.com/v1/playlists/") + playlistId;
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return p;
        try
        {
            auto it = nlohmann::json::parse(resp.body);
            p.id = it.value("id", "");
            p.name = it.value("name", "");
            if (it.contains("images") && it["images"].is_array() && !it["images"].empty())
            {
                auto const& im = it["images"][0];
                if (im.contains("url") && im["url"].is_string())
                    p.imageUrl = im["url"].get<String>();
            }

            if (it.contains("owner") && it["owner"].is_object())
            {
                p.ownerName = it["owner"].value("display_name", "");
            }

            if (it.contains("tracks") && it["tracks"].is_object())
            {
                p.total = it["tracks"].value("total", -1);
            }
        }
        catch (...)
        {
        }
        return p;
    }

    int SpotifyService::getSavedTracksTotal()
    {
        if (!ensureAccessToken())
            return -1;
        Network::HttpClient client("");
        client.setDefaultHeader("Accept", "application/json");
        client.setDefaultHeader("Authorization", String("Bearer ") + accessToken);
        // Ask for 1 item to get the paging total cheaply
        String url = String("https://api.spotify.com/v1/me/tracks?offset=0&limit=1");
        auto resp = client.request(Network::HttpRequest{.url = url, .method = "GET"});
        if (!resp.isSuccess() || !resp.isJson())
            return -1;
        try
        {
            auto json = nlohmann::json::parse(resp.body);
            if (json.contains("total") && json["total"].is_number_integer())
            {
                return json["total"].get<int>();
            }
        }
        catch (...)
        {
        }
        return -1;
    }
}
