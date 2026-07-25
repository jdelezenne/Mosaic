#include "TwitchView.hpp"
#include "TwitchService.hpp"

#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/VideoDecoder.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/UI/ViewService.hpp"
#include <cmath>
#include <cstring>
#include <fstream>

namespace Mosaic
{
    namespace
    {
        static String truncateToWidth(String const& text, float maxWidth)
        {
            if (text.isEmpty())
            {
                return String();
            }
            ImVec2 full = ImGui::measureText(text);
            if (full.x <= maxWidth)
            {
                return text;
            }

            String const ellipsis = "...";
            ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
            float const available = std::max(0.0f, maxWidth - ellipsisSize.x);
            if (available <= 0.0f)
            {
                return ellipsis;
            }

            int lo = 0;
            int hi = static_cast<int>(text.getCount());
            while (lo < hi)
            {
                int mid = (lo + hi + 1) / 2;
                ImVec2 size = ImGui::measureText(StringView(text).substring(0, static_cast<size_t>(mid)));
                if (size.x <= available)
                {
                    lo = mid;
                }
                else
                {
                    hi = mid - 1;
                }
            }

            if (lo >= static_cast<int>(text.getCount()))
            {
                return text;
            }

            return text.substring(0, lo) + ellipsis;
        }
    }

    TwitchView::TwitchView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    TwitchView::~TwitchView()
    {
    }

    bool TwitchView::initialize()
    {
        service = std::make_unique<TwitchService>();
        service->initialize();
        if (auto* sys = MOSAIC_SERVICE(SystemService))
        {
            imageCache = std::make_unique<ImageCache>(sys);
        }

        // Setup local dockspace with two panels
        enableLocalDockspace(true);

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "browse",
            .title = "Browse",
            .icon = "$(list-tree)",
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderBrowsePanel();
            },
        });

        // Keep Channels separate; Browse panel will switch between Categories/Live/Player

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "channels",
            .title = "  ",
            .icon = "$(organization)",
            .preferredDock = UI::DockPosition::Left,
            .togglable = true,
            .visibleByDefault = false,
            .renderer = [this]()
            {
                renderChannelsPanel();
            },
        });
        return true;
    }

    void TwitchView::update()
    {
        if (playerPlaying)
        {
            auto* vs = MOSAIC_SERVICE(UI::ViewService);
            float dt = (vs != nullptr) ? vs->getDeltaTime() : ImGui::GetIO().DeltaTime;
            updateInlinePlayer(static_cast<float>(dt));
        }

        if (pendingToken.valid())
        {
            auto status = pendingToken.wait_for(std::chrono::milliseconds(0));
            if (status == std::future_status::ready)
            {
                bool ok = pendingToken.get();
                if (ok)
                {
                    deviceInfo.deviceCode.removeAll();
                    deviceInfo.userCode.removeAll();
                    deviceInfo.verificationUri.removeAll();
                    deviceInfo.expiresInSeconds = 0;
                    deviceInfo.pollIntervalSeconds = 5;
                }
            }
        }
    }

    void TwitchView::startDeviceFlow()
    {
        TwitchService::AuthDeviceCodeInfo info;
        if (!service->startDeviceAuthorization(info))
        {
            return;
        }
        deviceInfo.deviceCode = info.deviceCode;
        deviceInfo.userCode = info.userCode;
        deviceInfo.verificationUri = info.verificationUri;
        deviceInfo.expiresInSeconds = info.expiresInSeconds;
        deviceInfo.pollIntervalSeconds = info.pollIntervalSeconds;
        pendingToken = service->pollForTokenAsync(info.deviceCode, info.pollIntervalSeconds);

        // Open the verification page automatically
        if (!deviceInfo.verificationUri.isEmpty())
        {
            if (auto* sys = MOSAIC_SERVICE(SystemService))
            {
                sys->openUrl(deviceInfo.verificationUri);
            }
        }
    }

    void TwitchView::renderToolBar()
    {
        if (service != nullptr && service->isConnected())
        {
            bool showBack = (browseMode == BrowseMode::Player) || (browseMode == BrowseMode::Live && !activeGameId.isEmpty());
            if (showBack)
            {
                if (ImGui::button("$(arrow-left) Back"))
                {
                    if (browseMode == BrowseMode::Player)
                    {
                        browseMode = lastNonPlayerMode;
                    }
                    else if (browseMode == BrowseMode::Live && !activeGameId.isEmpty())
                    {
                        // From category-filtered Live → go back to Categories grid
                        activeGameId.removeAll();
                        browseMode = BrowseMode::Categories;
                        lastNonPlayerMode = BrowseMode::Categories;
                    }
                }
                ImGui::sameLine();
            }
            ImGui::beginDisabled(browseMode == BrowseMode::Categories);
            if (ImGui::button("Categories"))
            {
                browseMode = BrowseMode::Categories;
                lastNonPlayerMode = BrowseMode::Categories;
                activeGameId.removeAll();
            }
            ImGui::endDisabled();
            ImGui::sameLine();
            ImGui::beginDisabled(browseMode == BrowseMode::Live && activeGameId.isEmpty());
            if (ImGui::button("Live"))
            {
                browseMode = BrowseMode::Live;
                lastNonPlayerMode = BrowseMode::Live;
            }
            ImGui::endDisabled();
            // Right-aligned: Views + Client ID + Account
            ImGuiStyle& st = ImGui::getStyle();
            float framePad = st.FramePadding.x, spacing = st.ItemSpacing.x;
            auto user = service->getCurrentUser();
            String label = user.displayName.isEmpty() ? String("Account") : user.displayName;
            float labelW = ImGui::measureText(label).x + framePad * 2.0f + (user.profileImageUrl.isEmpty() ? 0.0f : (18.0f + spacing));
            float viewsW = ImGui::measureText("Views").x + framePad * 2.0f;
            float clientW = ImGui::measureText("ClientId").x + framePad * 2.0f + 200.0f;
            float rightW = viewsW + spacing + clientW + spacing + labelW;
            float rightStart = ImGui::getWindowSize().x - st.WindowPadding.x - rightW;
            ImGui::sameLine();
            ImGui::setCursorPosX(std::max(ImGui::getCursorPosX(), rightStart));

            this->renderLocalViewsButton();
            ImGui::sameLine();

            // Client ID input (persisted via settings already handled in service)
            static String clientIdInput;
            static bool clientInit = false;
            if (!clientInit)
            {
                clientIdInput = service->getClientId();
                clientInit = true;
            }
            ImGui::setNextItemWidth(200.0f);
            ImGui::inputTextWithHint("##twitchClientId", "ClientId", clientIdInput);
            ImGui::sameLine();
            if (ImGui::button("Save"))
            {
                service->setClientId(clientIdInput);
            }

            static UI::DropdownButton accountButton;
            accountButton.render(
                "##TwitchAccountMenu",
                [this, &user, &label]() -> bool
                {
                    if (!user.profileImageUrl.isEmpty() && imageCache != nullptr)
                    {
                        if (ensureAvatarFor(user.profileImageUrl))
                        {
                            if (CachedImage const* imageBuffer = imageCache->getImage(avatarFilePath); imageBuffer && imageBuffer->textureId != 0)
                            {
                                ImGui::image((ImTextureID)(uintptr_t)imageBuffer->textureId, ImVec2(18.0f, 18.0f));
                                ImGui::sameLine();
                            }
                        }
                    }

                    return ImGui::button(label);
                },
                [this]()
                {
                    if (ImGui::button("$(sign-out) Disconnect"))
                    {
                        service->disconnect();
                    }
                });
        }
        else
        {
            if (ImGui::button("$(sign-in) Connect"))
            {
                startDeviceFlow();
            }
        }
    }

    void TwitchView::renderStatusBar()
    {
        if (service != nullptr && service->isConnected())
        {
            ImGui::textDisabled("Connected");
        }
        else if (!deviceInfo.userCode.isEmpty())
        {
            ImGui::textDisabledFormat("Waiting for authorization: {}", deviceInfo.userCode);
        }
        else
        {
            ImGui::textDisabled("Disconnected");
        }
    }

    void TwitchView::renderContent()
    {
        if (service == nullptr || !service->isConnected())
        {
            return;
        }

        this->renderLocalDockspaceAndPanels();
    }

    // Reintroduce renderBrowsePanel to satisfy registration
    void TwitchView::renderBrowsePanel()
    {
        if (browseMode == BrowseMode::Categories)
        {
            renderCategoryPanel();
        }
        else
        {
            renderLivePanel();
        }
    }

    void TwitchView::renderChannelsPanel()
    {
        static String query;
        ImGui::inputTextWithHint("##twitchSearch", "Search followed channels...", query);

        auto channels = service->getFollowedChannels();
        Vector<TwitchService::FollowedChannel> online;
        Vector<TwitchService::FollowedChannel> offline;
        for (auto const& ch : channels)
        {
            bool matches = query.isEmpty() || ch.displayName.findFirst(query) != String::InvalidIndex || ch.login.findFirst(query) != String::InvalidIndex;
            if (!matches)
            {
                continue;
            }

            (ch.isLive ? online : offline).append(ch);
        }

        if (ImGui::collapsingHeader("Online"))
        {
            for (auto const& ch : online)
            {
                ImGui::textFormat("• {} (@{})", ch.displayName, ch.login);
            }

            if (online.isEmpty())
            {
                ImGui::textDisabled("No channels online.");
            }
        }

        if (ImGui::collapsingHeader("Offline"))
        {
            for (auto const& ch : offline)
            {
                ImGui::textFormat("{} (@{})", ch.displayName, ch.login);
            }

            if (offline.isEmpty())
            {
                ImGui::textDisabled("No channels offline.");
            }
        }
    }

    void TwitchView::renderCategoryPanel()
    {
        auto games = service->getTopGames();
        float const cardWidth = 188.0f;
        float const cardHeight = 250.0f;
        float const padding = 10.0f;
        float const avail = ImGui::getContentSize().x;
        int perRow = (int)std::max(1.0f, std::floor((avail + padding) / (cardWidth + padding)));
        int col = 0;

        for (auto const& g : games)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, padding);
            }

            ImGui::beginGroup();
            {
                String imageBufferPath;
                if (!g.boxArtUrl.isEmpty() && imageCache != nullptr)
                {
                    if (ensureBoxArtFor(g.boxArtUrl, (int)cardWidth, (int)cardHeight, imageBufferPath))
                    {
                        CachedImage const* imageBuffer = imageCache->getImage(imageBufferPath);
                        if (imageBuffer != nullptr && imageBuffer->textureId != 0)
                        {
                            ImGui::pushID(g.id);

                            if (ImGui::imageButton("##cat", (ImTextureID)(uintptr_t)imageBuffer->textureId, ImVec2(cardWidth, cardHeight)))
                            {
                                activeGameId = g.id;
                                activeGameName = g.name;
                                browseMode = BrowseMode::Live;
                                lastNonPlayerMode = BrowseMode::Live;
                            }
                            ImGui::popID();
                        }
                        else
                        {
                            ImGui::dummy(ImVec2(cardWidth, cardHeight));
                        }
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(cardWidth, cardHeight));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(cardWidth, cardHeight));
                }
                ImGui::textFormat("{}", g.name);
                ImGui::textDisabledFormat("{} viewers", g.viewerCount);
            }
            ImGui::endGroup();

            col = (col + 1) % perRow;
            if (col == 0)
            {
                // wrap to next line naturally
            }
        }
    }

    void TwitchView::renderLivePanel()
    {
        if (browseMode == BrowseMode::Player)
        {
            float const availW = ImGui::getContentSize().x;
            float const videoH = availW * 9.0f / 16.0f;
            if (playerTextureId != 0)
            {
                ImGui::image((ImTextureID)(uintptr_t)playerTextureId, ImVec2(availW, videoH));
            }
            else
            {
                String previewPath;
                if (!activeStream.thumbnailUrl.isEmpty() && imageCache != nullptr)
                {
                    if (ensureBoxArtFor(activeStream.thumbnailUrl, (int)availW, (int)videoH, previewPath))
                    {
                        if (auto const* imageBuffer = imageCache->getImage(previewPath); (imageBuffer != nullptr) && imageBuffer->textureId != 0)
                        {
                            ImGui::image((ImTextureID)(uintptr_t)imageBuffer->textureId, ImVec2(availW, videoH));
                        }
                        else
                        {
                            ImGui::dummy(ImVec2(availW, videoH));
                        }
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(availW, videoH));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(availW, videoH));
                }
            }

            String const titleOneLine = truncateToWidth(activeStream.title, availW);
            ImGui::text(titleOneLine);
            if (titleOneLine != activeStream.title && ImGui::isItemHovered())
            {
                ImGui::setItemTooltip(activeStream.title);
            }
            ImGui::textDisabledFormat("{} • {} viewers", activeStream.userName, activeStream.viewerCount);

            if (!playerPlaying)
            {
                if (ImGui::button("$(play) Play inline"))
                {
                    startInlinePlayer();
                }
                ImGui::sameLine();
            }
            else
            {
                if (ImGui::button("$(stop) Stop"))
                {
                    stopInlinePlayer();
                }
                ImGui::sameLine();
            }

            if (ImGui::button("$(browser) Open on Twitch"))
            {
                if (auto* sys = MOSAIC_SERVICE(SystemService); sys != nullptr)
                {
                    sys->openUrl(String("https://www.twitch.tv/") + activeStream.userLogin);
                }
            }

            return;
        }

        if (!activeGameId.isEmpty())
        {
            ImGui::textDisabledFormat("Live in {}", activeGameName.isEmpty() ? activeGameId : activeGameName);
            ImGui::separator();
        }
        auto streams = service->getTopStreams(activeGameId);
        float const cardWidth = 300.0f;
        float const cardHeight = 170.0f;
        float const avail = ImGui::getContentSize().x;
        float const spacing = ImGui::getStyle().ItemSpacing.x;
        int perRow = (int)std::max(1.0f, std::floor((avail + spacing) / (cardWidth + spacing)));
        int col = 0;

        for (auto const& s : streams)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacing);
            }

            ImGui::beginGroup();
            {
                // Thumbnail (templated like {width}x{height}) with placeholder
                ImVec2 const thumbSize(cardWidth, cardHeight);
                ImGui::getCursorScreenPos();
                bool drewImage = false;
                String finalPath;
                if (!s.thumbnailUrl.isEmpty() && imageCache != nullptr)
                {
                    if (ensureBoxArtFor(s.thumbnailUrl, (int)cardWidth, (int)cardHeight, finalPath))
                    {
                        if (auto const* imageBuffer = imageCache->getImage(finalPath); (imageBuffer != nullptr) && imageBuffer->textureId != 0)
                        {
                            // Clickable thumbnail -> activate player (unique per stream)
                            ImGui::pushID(s.id);
                            bool clickedThumb = ImGui::imageButton("##thumb", (ImTextureID)(uintptr_t)imageBuffer->textureId, thumbSize);
                            ImGui::popID();

                            if (clickedThumb)
                            {
                                activeStream = s;
                                lastNonPlayerMode = browseMode == BrowseMode::Player ? BrowseMode::Live : browseMode;
                                browseMode = BrowseMode::Player;
                                startInlinePlayer();
                            }
                            drewImage = true;
                        }
                    }
                }
                if (!drewImage)
                {
                    ImGui::dummy(thumbSize);
                }

                // Row with small avatar + text column
                float const avatarSize = 28.0f;
                String avatarPath;
                (void)avatarPath;
                bool haveAvatar = false;
                if (!s.userProfileImageUrl.isEmpty() && imageCache != nullptr)
                {
                    if (ensureAvatarFor(s.userProfileImageUrl))
                    {
                        CachedImage const* av = imageCache->getImage(avatarFilePath);
                        if (av != nullptr && av->textureId != 0)
                        {
                            ImGui::image((ImTextureID)(uintptr_t)av->textureId, ImVec2(avatarSize, avatarSize));
                            ImGui::sameLine();
                            haveAvatar = true;
                        }
                    }
                }
                if (!haveAvatar)
                {
                    ImGui::dummy(ImVec2(avatarSize, avatarSize));
                    ImGui::sameLine();
                }

                float const textArea = cardWidth - avatarSize - ImGui::getStyle().ItemSpacing.x;
                String const titleOneLine = truncateToWidth(s.title, textArea);
                ImGui::text(titleOneLine);
                if (titleOneLine != s.title && ImGui::isItemHovered())
                {
                    ImGui::setItemTooltip(s.title);
                }
                ImGui::textDisabledFormat("{} • {} viewers", s.userName, s.viewerCount);

                // Tags row (wrap inside fixed-width child, unique IDs per stream)
                int shown = 0;
                float const pillHPad = 8.0f, pillVPad = 4.0f, rounding = 8.0f;
                ImGui::pushID(s.id);
                if (ImGui::beginChild("tags", ImVec2(textArea, 0.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse | ImGui::WindowFlags::NoBackground))
                {
                    float lineStartX = ImGui::getCursorPosX();

                    for (size_t i = 0; i < s.tags.getCount(); ++i)
                    {
                        if (shown >= 6)
                        {
                            break;
                        }
                        String const& tag = s.tags[i];
                        ImVec2 textSize = ImGui::measureText(tag);
                        ImVec2 pillSize(textSize.x + pillHPad * 2.0f, textSize.y + pillVPad * 2.0f);

                        float currentOffset = ImGui::getCursorPosX() - lineStartX;
                        bool fits = (shown == 0) || (currentOffset + pillSize.x <= textArea);
                        if (shown > 0)
                        {
                            if (fits)
                            {
                                ImGui::sameLine();
                            }
                            else
                            {
                                ImGui::newLine();
                                lineStartX = ImGui::getCursorPosX();
                            }
                        }

                        ImVec2 pMin = ImGui::getCursorScreenPos();
                        ImGui::pushID(static_cast<int>(i));
                        ImGui::invisibleButton("##", pillSize);
                        ImGui::popID();
                        ImVec2 pMax(pMin.x + pillSize.x, pMin.y + pillSize.y);
                        auto dc = ImGui::getWindowDrawContext();
                        // Outline-only pill (no fill)
                        dc.addRect(pMin, pMax, ImGui::getColorU32(ImGui::Color::Border), rounding);
                        dc.addText(ImVec2(pMin.x + pillHPad, pMin.y + pillVPad), ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::TextDisabled)), tag);
                        shown++;
                    }
                }
                ImGui::endChild();
                ImGui::popID();
            }
            ImGui::endGroup();

            col = (col + 1) % perRow;
        }
    }
}

namespace Mosaic
{
    bool TwitchView::ensureBoxArtFor(String const& urlTemplate, int width, int height, String& outPath)
    {
        String url = urlTemplate;
        // Twitch returns templated URLs like ...{width}x{height}
        auto posW = url.findFirst("{width}");
        if (posW != String::InvalidIndex)
        {
            url.replaceAll(posW, std::strlen("{width}"), StringUtilities::toString(width));
        }
        auto posH = url.findFirst("{height}");
        if (posH != String::InvalidIndex)
        {
            url.replaceAll(posH, std::strlen("{height}"), StringUtilities::toString(height));
        }

        auto it = boxArtCache.find(url);
        if (it != boxArtCache.end())
        {
            outPath = it->second;
            return true;
        }

        auto* sys = MOSAIC_SERVICE(SystemService);
        if (sys == nullptr)
        {
            return false;
        }
        Mosaic::Path imagesDir = Mosaic::Path(sys->getAppDataDirectory("Mosaic")) / String(MOSAIC_EXTENSION_NAME) / ".cache";
        FileUtilities::createDirectories(imagesDir);

        std::hash<String> hasher;
        size_t const h = hasher(url);
        String filePath = (imagesDir / (String("box_") + StringUtilities::toString(h) + ".png")).string();

        if (FileUtilities::exists(Mosaic::Path(filePath)))
        {
            outPath = filePath;
            boxArtCache[url] = filePath;
            return true;
        }

        // Avoid blocking the UI thread: kick off async download if not already in progress
        {
            std::lock_guard<std::mutex> lock(boxArtMutex);
            if (boxArtInFlight.find(url) != boxArtInFlight.end())
            {
                return false;
            }
            boxArtInFlight.insert(url);
        }
        downloadFutures.appendMake(std::async(
            std::launch::async, [this, url, filePath]()
            {
                Network::HttpClient client("");
                auto resp = client.getRequest(url);
                if (!resp.isSuccess() || resp.body.isEmpty())
                {
                    std::lock_guard<std::mutex> lock(boxArtMutex);
                    boxArtInFlight.remove(url);
                    return;
                }
                FileUtilities::ensureParentDirectory(Mosaic::Path(filePath));
                std::ofstream out(std::string(filePath), std::ios::binary);
                if (!out.is_open())
                {
                    std::lock_guard<std::mutex> lock(boxArtMutex);
                    boxArtInFlight.remove(url);
                    return;
                }
                out.write(resp.body.asPointer(), static_cast<std::streamsize>(resp.body.getCount()));
                out.close();
                {
                    std::lock_guard<std::mutex> lock(boxArtMutex);
                    boxArtInFlight.remove(url);
                }
            }));
        return false;
    }
    bool TwitchView::ensureAvatarFor(String const& url)
    {
        if (currentAvatarUrl == url && !avatarFilePath.isEmpty())
        {
            return true;
        }

        auto* sys = MOSAIC_SERVICE(SystemService);
        if (sys == nullptr)
        {
            return false;
        }
        Mosaic::Path avatarsDir = Mosaic::Path(sys->getAppDataDirectory("Mosaic")) / String(MOSAIC_EXTENSION_NAME) / ".cache";
        FileUtilities::createDirectories(avatarsDir);

        std::hash<String> hasher;
        size_t const h = hasher(url);
        avatarFilePath = (avatarsDir / (String("avatar_") + StringUtilities::toString(h) + ".png")).string();

        if (FileUtilities::exists(Mosaic::Path(avatarFilePath)))
        {
            currentAvatarUrl = url;
            return true;
        }

        {
            std::lock_guard<std::mutex> lock(avatarMutex);
            if (avatarInFlight.find(url) != avatarInFlight.end())
            {
                return false;
            }
            avatarInFlight.insert(url);
        }
        {
            String dest = avatarFilePath;
            downloadFutures.appendMake(std::async(
                std::launch::async, [this, url, dest]()
                {
                    Network::HttpClient client("");
                    auto resp = client.getRequest(url);

                    if (!resp.isSuccess() || resp.body.isEmpty())
                    {
                        std::lock_guard<std::mutex> lock(avatarMutex);
                        avatarInFlight.remove(url);
                        return;
                    }
                    FileUtilities::ensureParentDirectory(Mosaic::Path(dest));
                    std::ofstream out(std::string(dest), std::ios::binary);

                    if (!out.is_open())
                    {
                        std::lock_guard<std::mutex> lock(avatarMutex);
                        avatarInFlight.remove(url);
                        return;
                    }

                    out.write(resp.body.asPointer(), static_cast<std::streamsize>(resp.body.getCount()));
                    out.close();
                    {
                        std::lock_guard<std::mutex> lock(avatarMutex);
                        avatarInFlight.remove(url);
                    }
                }));
        }
        currentAvatarUrl = url;
        return false;
    }

    // Inline player helpers
    void TwitchView::startInlinePlayer()
    {
        stopInlinePlayer();
        String const url = service ? service->getHlsUrlForChannel(activeStream.userLogin) : String();
        if (url.isEmpty())
        {
            return;
        }
        auto* dataService = MOSAIC_SERVICE(Data::DataService);
        if (dataService == nullptr)
        {
            return;
        }
        Data::DecoderInfo const* info = dataService->getDecoder(String("decoder.video.ffmpeg"));
        if (info == nullptr || info->create == nullptr)
        {
            return;
        }

        Data::DataSource src;
        src.location.kind = Data::ResourceKind::Url;
        src.location.value = Data::UrlLocation{url};

        auto baseDecoder = info->create();
        if (!baseDecoder)
        {
            return;
        }
        if (baseDecoder->initialize(src).isError() || baseDecoder->decode().isError())
        {
            return;
        }
        playerDecoder = std::dynamic_pointer_cast<VideoDecoder>(baseDecoder);
        if (!playerDecoder)
        {
            return;
        }
        if (auto const* video = static_cast<Data::Video const*>(baseDecoder->getData()))
        {
            playerInfo = *video;
        }
        playerLoaded = (playerInfo.width > 0 && playerInfo.height > 0);
        playerPlayheadSec = 0.0;
        // Prime first frame so the image shows immediately
        Data::VideoFrame first;
        if (playerDecoder->readNextVideoFrame(first))
        {
            uploadPlayerFrameTexture(first.image);
            playerPlayheadSec = first.ptsSec;
        }
        playerPlaying = playerLoaded;
    }

    void TwitchView::stopInlinePlayer()
    {
        playerPlaying = false;
        playerLoaded = false;
        playerDecoder.reset();
        destroyPlayerTexture();
    }

    void TwitchView::updateInlinePlayer(float dt)
    {
        (void)dt;
        if (!playerPlaying || !playerDecoder)
        {
            return;
        }
        Data::VideoFrame vf;
        if (playerDecoder->readNextVideoFrame(vf))
        {
            playerPlayheadSec = vf.ptsSec;
            uploadPlayerFrameTexture(vf.image);
        }
    }

    void TwitchView::uploadPlayerFrameTexture(Mosaic::Data::Image const& imageBuffer)
    {
        if (imageBuffer.frames.isEmpty())
        {
            return;
        }
        Mosaic::Data::ImageBuffer const& frame = imageBuffer.frames.front().image;
        if (frame.pixels.isEmpty() || frame.width <= 0 || frame.height <= 0)
        {
            return;
        }

        if (playerTextureId == 0)
        {
            glGenTextures(1, &playerTextureId);
            glBindTexture(GL_TEXTURE_2D, playerTextureId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        }
        else
        {
            glBindTexture(GL_TEXTURE_2D, playerTextureId);
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frame.width, frame.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, frame.pixels.asPointer());
    }

    void TwitchView::destroyPlayerTexture()
    {
        if (playerTextureId != 0)
        {
            glDeleteTextures(1, &playerTextureId);
            playerTextureId = 0;
        }
    }
}
