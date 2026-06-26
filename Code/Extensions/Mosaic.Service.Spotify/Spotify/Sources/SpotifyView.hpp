#pragma once

#include "SpotifyService.hpp"
#include "SpotifyTypes.hpp"

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <atomic>
#include <future>
#include <mutex>

namespace Mosaic
{
    class SystemService;
}

namespace Mosaic::Spotify
{
    class SpotifyView final : public UI::ToolView
    {
    private:
        SystemService* systemService = nullptr;
        UniquePtr<ImageCache> imageCacheService;

        UniquePtr<SpotifyService> service;
        UniquePtr<Mosaic::Server::HttpServer> callbackServer;

        String authorizeUrl;
        String codeVerifier;
        String authState;

        std::future<bool> pendingExchange;
        String manualCodeInput;
        String profileAvatarPath;
        String currentAvatarUrl;

        Vector<std::future<void>> downloadFutures;

        // Search
        UI::SearchBox searchBox;
        String searchQuery;
        std::chrono::steady_clock::time_point lastSearchEdit{};
        Vector<SpotifyService::Album> searchAlbums;
        Vector<SpotifyService::Artist> searchArtists;
        Vector<SpotifyService::Track> searchTracks;
        bool searchInFlight = false;
        std::future<void> searchFuture;
        String lastIssuedSearchQuery;

        SearchKind searchKind = SearchKind::Artists;

        ViewMode viewMode = ViewMode::NewReleases;

        struct HistoryFrame final
        {
            ViewMode viewMode;
            SearchKind searchKind;
            String context;
        };
        Vector<HistoryFrame> history;

        // Image download cache
        HashMap<String, String> imageCache;
        HashSet<String> imageInFlight;
        std::mutex imageMutex;

        // Entity caches
        HashMap<String, SpotifyService::Artist> artistsCache;
        HashMap<String, SpotifyService::Album> albumsCache;
        HashMap<String, SpotifyService::Playlist> playlistsCache;
        HashMap<String, SpotifyService::Track> tracksCache;

        // New Releases cache
        Vector<SpotifyService::Album> cachedNewReleases;
        std::atomic<bool> newReleasesFetchInFlight{false};
        std::future<void> newReleasesFuture;
        std::chrono::steady_clock::time_point lastNewReleasesFetch{};
        int newReleasesTtlSeconds = SpotifyService::networkThrottleMs;
        bool newReleasesFetchRequested = false;

        // Playlist navigation
        String activePlaylistId;
        String activePlaylistName;
        Vector<SpotifyService::Track> activePlaylistTracks;
        std::atomic<bool> playlistTracksFetchInFlight{false};
        String fetchedPlaylistTracksForId;
        int playlistOffset = 0;
        int playlistPageSize = 50;
        bool playlistHasMore = false;
        bool resetPlaylistScrollPending = false;

        // Artist navigation
        String activeArtistId;
        SpotifyService::Artist activeArtist;
        Vector<SpotifyService::Album> activeArtistAlbums;
        HashSet<String> artistInfoInFlight;
        std::atomic<bool> artistAlbumsFetchInFlight{false};
        String fetchedArtistAlbumsForId;
        HashMap<String, bool> followingArtistCache;
        HashMap<String, std::chrono::steady_clock::time_point> followingArtistCacheTime;
        HashSet<String> followingArtistInFlight;
        mutable std::mutex followingArtistMutex;

        ArtistAlbumsSort artistAlbumsSort = ArtistAlbumsSort::ReleaseDate;
        bool artistAlbumsSortAsc = false;

        ArtistAlbumsTypeFilter artistAlbumsTypeFilter = ArtistAlbumsTypeFilter::All;

        // Album detail
        String activeAlbumId;
        SpotifyService::AlbumDetail activeAlbum;
        Vector<SpotifyService::Track> activeAlbumTracks;
        std::atomic<bool> albumFetchInFlight{false};
        std::atomic<bool> albumTracksFetchInFlight{false};
        std::atomic<bool> albumDetailFetchInFlight{false};
        String fetchedAlbumTracksForId;
        std::future<void> albumFuture;
        String fetchedAlbumDetailForId;
        bool albumSavedKnown = false;
        bool albumSaved = false;
        std::atomic<bool> albumSavedFetchInFlight{false};
        std::future<void> albumSavedFuture;
        std::chrono::steady_clock::time_point lastAlbumSavedCheck{};
        HashSet<String> selectedTrackIds;
        int lastSelectedTrackIndex = -1;

        // Song detail
        String activeTrackId;
        SpotifyService::Track activeTrack;
        String activeSongImageUrl;
        Vector<SpotifyService::LyricLine> activeTrackLyrics;
        std::future<void> lyricsFuture;
        std::atomic<bool> lyricsFetchInFlight{false};
        String fetchedLyricsForTrackId;

        // Playback toolbar state
        bool playbackIsPlaying = false;
        bool playbackShuffle = false;
        String playbackRepeatMode;
        int playbackProgressMs = 0;
        int playbackDurationMs = 0;
        std::chrono::steady_clock::time_point lastPlaybackPoll{};
        std::atomic<bool> playbackFetchInFlight{false};
        std::future<void> playbackFuture;
        String playbackTrackId;
        String playbackTrackName;
        String playbackSongName;
        String playbackAlbumId;
        String playbackAlbumName;
        String playbackArtistNames;
        Vector<SpotifyService::Artist> playbackArtists;
        String playbackImageUrl;
        String playbackExternalUrl;
        int uiVolume = -1;
        std::chrono::steady_clock::time_point lastVolumeSet{};
        std::chrono::steady_clock::time_point lastVolumeServiceSet{};
        bool volumeSliderActive = false;
        std::future<void> volumeSetFuture;

        // Queue panel state
        SpotifyService::PlaybackQueue cachedQueue;
        std::chrono::steady_clock::time_point lastQueueFetch{};
        int queueTtlMs = SpotifyService::networkThrottleMs;

        HashMap<String, String> albumArtUrlCache;
        HashSet<String> albumArtInFlight;
        HashMap<String, String> artistImageUrlCache;

        HashMap<String, bool> savedTrackCache;
        HashSet<String> savedInFlight;
        mutable std::mutex savedMutex;

        struct PaginationState final
        {
            int offset = 0;
            int pageSize = 50;
            bool hasMore = true;
            bool inFlight = false;
        };

        // Persistence
        String lastPersistedSignature;

        String nowPlayingCoverPath;
        String nowPlayingCoverUrl;
        Vector<SpotifyService::Device> devicesCache;
        std::chrono::steady_clock::time_point lastDevicesPoll{};
        std::atomic<bool> devicesFetchInFlight{false};
        std::future<void> devicesFuture;

        // Library state
        LibraryKind libraryKind = LibraryKind::Playlists;
        Vector<SpotifyService::Playlist> cachedPlaylists;
        Vector<SpotifyService::Artist> cachedLibraryArtists;
        Vector<SpotifyService::Album> cachedLibraryAlbums;
        PaginationState libPlaylistsPg;
        PaginationState libAlbumsPg;
        PaginationState libArtistsPg;
        std::chrono::steady_clock::time_point lastLibraryFetch{};
        int libraryTtlSeconds = SpotifyService::networkThrottleMs;
        std::atomic<bool> libraryFetchInFlight{false};
        std::future<void> libraryFuture;

        // Queue async state
        std::atomic<bool> queueFetchInFlight{false};
        std::future<void> queueFuture;

    public:
        SpotifyView();
        ~SpotifyView() override;

        bool initialize() override;
        void update() override;

    protected:
        void renderStatusBar() override;
        void renderToolBar() override;
        void renderContent() override;
        void onKeyPressed(int key, int mods) override;

    private:
        String buildContextKey() const
        {
            switch (viewMode)
            {
                case ViewMode::SearchResults:
                    return searchQuery;
                case ViewMode::Artist:
                    return activeArtistId;
                case ViewMode::Album:
                    return activeAlbumId;
                case ViewMode::Track:
                    return activeTrackId;
                case ViewMode::Playlist:
                    return activePlaylistId;
                default:
                    return String();
            }
        }

        String computeStateSignature() const
        {
            String sig;
            sig += StringUtilities::toString((int)viewMode) + "|";
            sig += StringUtilities::toString((int)searchKind) + "|";
            sig += buildContextKey();
            return sig;
        }
        void persistCurrentView();
        void restoreLastView();

        void pushHistory()
        {
            String ctx;
            switch (viewMode)
            {
                case ViewMode::SearchResults:
                    ctx = searchQuery;
                    break;
                case ViewMode::Artist:
                    ctx = activeArtistId;
                    break;
                case ViewMode::Album:
                    ctx = activeAlbumId;
                    break;
                case ViewMode::Track:
                    ctx = activeTrackId;
                    break;
                case ViewMode::Playlist:
                    ctx = activePlaylistId;
                    break;
                default:
                    ctx.removeAll();
                    break;
            }
            HistoryFrame f{viewMode, searchKind, ctx};
            history.pushBack(std::move(f));
        }

        bool hasHistory() const
        {
            return !history.isEmpty();
        }

        void renderMainPanel();
        void renderNowPlayingPanel();
        void renderNewReleasesView();
        void renderPlaylistView();
        void renderArtistView();
        void renderAlbumView();
        void renderTrackView();
        void renderSearchAlbumsView();
        void renderSearchArtistsView();
        void renderSearchTracksView();
        void renderQueuePanel();
        bool ensureAlbumArtUrl(String const& albumId, String& outUrl);
        bool ensureArtistImageUrl(String const& artistId, String& outUrl);
        void ensureSavedForAlbumTracks();
        void ensureSavedForTrack(String const& trackId);
        bool tryGetSavedTrackCached(String const& trackId, bool& outSaved) const;
        void renderLibraryPanel();

        /// @brief Callback type invoked on card interactions
        using CardClickHandler = std::function<void()>;

        /// @brief Draw a standard media card (image + title + optional subtitle) with optional interactions
        /// @param id Stable id used for widget scoping
        /// @param imageUrl Image URL to display in the card
        /// @param cardWidth Card width in pixels
        /// @param cardHeight Card height in pixels
        /// @param title Primary line of text
        /// @param subtitle Secondary line of text (disabled style); empty to omit
        /// @param imageClickable If true, image area is a button that triggers onImageClick
        /// @param missingClickable If true and image is missing, invisible button captures clicks; otherwise a dummy is shown
        /// @param titleIsLink If true, title is rendered as a link label and triggers onTitleClick when clicked
        /// @param bottomPad Extra vertical padding under text to align grid rows
        /// @param onImageClick Callback invoked when image (or invisible button) is clicked
        /// @param onTitleClick Callback invoked when title link is clicked
        void drawCard(
            String const& id,
            String const& imageUrl,
            float cardWidth,
            float cardHeight,
            String const& title,
            String const& subtitle,
            bool imageClickable,
            bool missingClickable,
            bool titleIsLink,
            float bottomPad,
            CardClickHandler const& onImageClick,
            CardClickHandler const& onTitleClick);

        bool drawNowPlayingStyleSlider(
            StringView id,
            float width,
            float barHeight,
            float thumbRadius,
            float& fraction,
            bool& hovered,
            bool& active);

        void forcePlaybackRefresh();
        void startAuthorization();
        bool ensureProfileAvatarFor(String const& url);
        bool ensureImageFor(String const& url, int width, int height, String& outPath);
        bool jumpToQueuedTrack(String const& trackId);

        // Centralized navigation helpers
        void navigateToArtist(String const& artistId);
        void navigateToArtistByName(String const& artistName);
        void navigateToAlbum(String const& albumId);
        void navigateToTrack(SpotifyService::Track const& track);
        void navigateToPlaylist(String const& playlistId, String const& playlistName);
    };
}
