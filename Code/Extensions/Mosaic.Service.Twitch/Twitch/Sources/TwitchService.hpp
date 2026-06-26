#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <chrono>
#include <future>

namespace Mosaic
{
    class TwitchService final
    {
    public:
        TwitchService();
        ~TwitchService();

        bool initialize();
        void finalize();

        struct AuthDeviceCodeInfo final
        {
            String deviceCode;
            String userCode;
            String verificationUri;
            int expiresInSeconds = 0;
            int pollIntervalSeconds = 5;
        };

        bool startDeviceAuthorization(AuthDeviceCodeInfo& outInfo);
        std::future<bool> pollForTokenAsync(String deviceCode, int intervalSeconds);

        bool isConnected() const;
        String getAccessToken() const;
        String getClientId() const;
        bool ensureAccessToken();
        bool validateToken();
        String getValidationMessage() const
        {
            return validationMessage;
        }
        bool hasFollowScopeGranted() const
        {
            return hasFollowScope;
        }
        void disconnect();

        struct CurrentUser final
        {
            String id;
            String displayName;
            String login;
            String profileImageUrl;
        };

        CurrentUser getCurrentUser();

        struct FollowedChannel final
        {
            String userId;
            String displayName;
            String login;
            bool isLive = false;
        };

        Vector<FollowedChannel> getFollowedChannels();
        struct TopGame final
        {
            String id;
            String name;
            String boxArtUrl;
            int viewerCount = 0;
            Vector<String> tags;
        };
        Vector<TopGame> getTopGames();
        struct TopStream final
        {
            String id;
            String userId;
            String userLogin;
            String userName;
            String userProfileImageUrl;
            String title;
            String thumbnailUrl;
            String gameName;
            int viewerCount = 0;
            Vector<String> tags;
        };
        Vector<TopStream> getTopStreams(String const& gameIdFilter = String());
        void clearCaches();

        // Returns an HLS master playlist URL for a live channel or empty on failure
        String getHlsUrlForChannel(String const& login);

        void setClientId(String const& id);

    private:
        void loadSettings();
        void saveTokens(String const& accessToken,
                        String const& refreshToken,
                        int expiresInSeconds);
        void loadPersistedTokens();

        String fetchCurrentUserId();

    private:
        String accessToken;
        String refreshToken;
        int expiresInSeconds = 0;
        long long accessTokenExpiryEpoch = 0;  // epoch seconds
        String clientId;
        String scopes;

        // Caches
        CurrentUser cachedUser;
        Vector<FollowedChannel> cachedFollowed;
        std::chrono::steady_clock::time_point lastUserFetch{};
        std::chrono::steady_clock::time_point lastFollowFetch{};
        int userTtlSeconds = 300;
        int followsTtlSeconds = 60;
        int topGamesTtlSeconds = 60;

        // Backoff when Helix fails to avoid hammering
        std::chrono::steady_clock::time_point userRetryAfter{};
        std::chrono::steady_clock::time_point followsRetryAfter{};
        std::chrono::steady_clock::time_point topGamesRetryAfter{};
        int failureBackoffSeconds = 15;

        // Token validation cache
        std::chrono::steady_clock::time_point lastValidation{};
        int validationTtlSeconds = 300;
        bool hasFollowScope = false;
        bool clientIdMatches = false;
        String validationMessage;

        // Caches for lists
        Vector<TopGame> cachedTopGames;
        std::chrono::steady_clock::time_point lastTopGamesFetch{};
        Vector<TopStream> cachedTopStreams;
        std::chrono::steady_clock::time_point lastTopStreamsFetch{};
        int topStreamsTtlSeconds = 30;

        // Tag cache
        HashMap<String, String> tagIdToName;
    };
}
