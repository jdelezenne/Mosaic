#pragma once

#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Core/HashMap.hpp"

#include <chrono>
#include <future>
#include <mutex>

namespace Mosaic::Spotify
{
    class SpotifyService final
    {
    public:
        static constexpr int networkThrottleMs = 5000;

        SpotifyService();
        ~SpotifyService();

        bool initialize();
        void finalize();

        bool isConnected() const;
        bool needsReauthorization() const;
        void disconnect();

        void setClientId(String const& id);
        String getClientId() const;

        struct Profile final
        {
            String id;
            String displayName;
            String imageUrl;
            String product;
        };
        Profile getCurrentUser();

        struct Category final
        {
            String id;
            String name;
            String iconUrl;
        };
        Vector<Category> getCategories();
        bool areCategoriesLoading() const;

        struct Album final
        {
            String id;
            String name;
            String imageUrl;
            String artistNames;
            String albumType;
            String releaseDate;
        };
        struct Playlist final
        {
            String id;
            String name;
            String imageUrl;
            String ownerName;
            String externalUrl;
            int total = -1;
        };
        struct Track final
        {
            String id;
            String name;
            int durationMs = 0;
            int trackNumber = 0;
            String previewUrl;
            String artistNames;
            String albumId;
            String albumName;
            String externalUrl;
            String addedAt;
        };
        struct Artist;
        struct AlbumDetail final
        {
            String id;
            String name;
            String imageUrl;
            String artistNames;
            String releaseDate;
            int totalTracks = 0;
            String albumType;
            String externalUrl;
            Vector<Artist> artists;
        };
        Vector<Album> searchAlbums(String const& query, int offset = 0, int limit = 24);
        struct Artist final
        {
            String id;
            String name;
            String imageUrl;
            String externalUrl;
            Vector<String> genres;
            String href;
            int followersTotal = -1;
            int popularity = -1;
        };
        Vector<Artist> searchArtists(String const& query, int offset = 0, int limit = 24);
        Vector<Track> searchTracks(String const& query, int offset = 0, int limit = 24);
        Artist getArtist(String const& artistId);
        bool isFollowingArtists(Vector<String> const& artistIds, bool bypassThrottle = false);
        Vector<bool> areTracksSaved(Vector<String> const& trackIds);
        Vector<bool> areAlbumsSaved(Vector<String> const& albumIds);
        Vector<Album> getArtistAlbums(String const& artistId, int offset = 0, int limit = 24);
        Result<Vector<Track>, String> getAlbumTracks(String const& albumId, int offset = 0, int limit = 50);
        AlbumDetail getAlbumDetail(String const& albumId);
        Vector<Playlist> getCategoryPlaylists(String const& categoryId, int offset = 0, int limit = 24);
        Vector<Album> getNewReleases(int offset = 0, int limit = 24);
        Vector<Playlist> getUserPlaylists(int offset = 0, int limit = 50);
        Playlist getPlaylist(String const& playlistId);
        Vector<Track> getSavedTracks(int offset = 0, int limit = 20);
        int getSavedTracksTotal();
        Vector<Album> getSavedAlbums(int offset = 0, int limit = 50);
        Vector<Artist> getFollowedArtists(int offset = 0, int limit = 50);

        // Playback controls
        bool playTrack(String const& trackId);
        bool playAlbum(String const& albumId, int offset = 0);
        bool resumePlayback();
        bool pausePlayback();
        bool nextTrack();
        bool previousTrack();
        bool setShuffle(bool enabled);
        bool setRepeat(String const& mode);  // off|track|context
        bool seekPlayback(int positionMs);
        Vector<Track> getPlaylistTracks(String const& playlistId, int offset = 0, int limit = 100);
        bool addTrackToQueue(String const& trackId, String const& deviceId = String());
        bool setVolume(int percent);
        bool ensureActiveDevice();
        // Library/follow toggles
        bool saveTrack(String const& trackId);
        bool removeSavedTrack(String const& trackId);
        bool saveAlbum(String const& albumId);
        bool removeSavedAlbum(String const& albumId);
        bool followArtist(String const& artistId);
        bool unfollowArtist(String const& artistId);
        struct Device final
        {
            String id;
            String name;
            bool isActive = false;
            bool isRestricted = false;
            int volumePercent = -1;
        };
        Vector<Device> getDevices();
        bool transferPlayback(String const& deviceId, bool play = true);

        struct PlaybackState final
        {
            bool isPlaying = false;
            int progressMs = 0;
            int durationMs = 0;
            bool shuffle = false;
            String repeatMode;  // off|track|context
            String deviceName;
            String trackId;
            String trackName;
            String trackExternalUrl;
            String trackArtistNames;
            String trackImageUrl;
            int volumePercent = -1;
            String albumId;
            String albumName;
            Vector<Artist> artists;  // current track artists with ids
        };
        Result<PlaybackState, String> getPlaybackState();
        bool tryGetCachedPlaybackState(PlaybackState& out) const;

        struct PlaybackQueue final
        {
            Track current;
            bool hasCurrent = false;
            Vector<Track> next;
        };
        PlaybackQueue getPlaybackQueue();

        // Begin auth using Authorization Code with PKCE (local callback)
        struct AuthorizationRequest final
        {
            String authorizeUrl;
            String codeVerifier;
            String state;
        };
        bool beginAuthorization(AuthorizationRequest& out);
        std::future<bool> exchangeCodeAsync(String const& code, String const& verifier);

        struct LyricLine final
        {
            int startTimeMs = 0;
            String words;
        };
        Vector<LyricLine> getTrackLyricsByInfo(String const& trackName,
                                               String const& artistNames,
                                               int durationMs);

    private:
        void loadSettings();
        void saveTokens(String const& accessToken,
                        String const& refreshToken,
                        int expiresInSeconds);
        void loadPersistedTokens();

        bool ensureAccessToken();
        void startUserFetchIfNeeded();
        void startCategoriesFetchIfNeeded();

    private:
        String accessToken;
        String refreshToken;
        long long accessTokenExpiryEpoch = 0;
        std::chrono::steady_clock::time_point lastRefreshAttempt{};
        int refreshRetryDelaySeconds = 5;
        bool reauthorizeRequired = false;
        String clientId;
        String redirectUri;
        String scopes;
        Profile cachedUser;
        std::chrono::steady_clock::time_point lastUserFetch{};
        int userTtlSeconds = 300;
        bool userFetchInFlight = false;
        std::mutex userMutex;
        std::future<void> userFuture;

        Vector<Category> cachedCategories;
        std::chrono::steady_clock::time_point lastCategoriesFetch{};
        int categoriesTtlSeconds = 600;
        bool categoriesFetchInFlight = false;
        mutable std::mutex categoriesMutex;
        std::future<void> categoriesFuture;

        // Simple search caches
        String lastAlbumSearchQuery;
        Vector<Album> lastAlbumSearchResults;

        // Playback cache
        PlaybackState cachedPlaybackState;
        std::chrono::steady_clock::time_point lastPlaybackFetch{};
        int playbackTtlMs = networkThrottleMs;

        // Artist details cache
        mutable std::mutex artistCacheMutex;
        HashMap<String, Artist> cachedArtists;
    };
}
