#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "TwitchService.hpp"

#include <future>
#include <mutex>

namespace Mosaic
{
    class TwitchService;
    class VideoDecoder;

    class TwitchView final : public UI::ToolView
    {
    private:
        std::unique_ptr<TwitchService> service;
        enum class BrowseMode
        {
            Categories,
            Live,
            Player,
        };
        struct AuthDeviceCodeInfo
        {
            String deviceCode;
            String userCode;
            String verificationUri;
            int expiresInSeconds = 0;
            int pollIntervalSeconds = 5;
        };
        AuthDeviceCodeInfo deviceInfo;
        std::future<bool> pendingToken;

        std::unique_ptr<ImageCache> imageCache;
        String currentAvatarUrl;
        String avatarFilePath;
        HashMap<String, String> boxArtCache;
        HashMap<String, String> avatarCache;
        HashSet<String> boxArtInFlight;
        HashSet<String> avatarInFlight;
        std::mutex boxArtMutex;
        std::mutex avatarMutex;
        Vector<std::future<void>> downloadFutures;

        bool ensureAvatarFor(String const& url);
        bool ensureBoxArtFor(String const& urlTemplate, int width, int height, String& outPath);
        bool ensureAvatarThumb(String const& url, int size, String& outPath);

        // Live player state
        BrowseMode browseMode = BrowseMode::Categories;
        BrowseMode lastNonPlayerMode = BrowseMode::Live;
        TwitchService::TopStream activeStream{};
        String activeGameId; // when browsing inside a category
        String activeGameName;

        // Inline player state
        std::shared_ptr<VideoDecoder> playerDecoder;
        Data::Video playerInfo{};
        bool playerLoaded = false;
        bool playerPlaying = false;
        double playerPlayheadSec = 0.0;
        unsigned int playerTextureId = 0;

    public:
        TwitchView();
        ~TwitchView() override;

        bool initialize() override;
        void update() override;

    private:
        void startDeviceFlow();

    protected:
        void renderStatusBar() override;
        void renderToolBar() override;
        void renderContent() override;

    private:
        void renderChannelsPanel();
        void renderCategoryPanel();
        void renderLivePanel();
        void renderBrowsePanel();

        void startInlinePlayer();
        void stopInlinePlayer();
        void updateInlinePlayer(float dt);
        void uploadPlayerFrameTexture(Mosaic::Data::Image const& imageBuffer);
        void destroyPlayerTexture();
    };
}
