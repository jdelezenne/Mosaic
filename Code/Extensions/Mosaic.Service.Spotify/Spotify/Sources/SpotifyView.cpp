#include "SpotifyView.hpp"
#include "SpotifyService.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/UI/ThemeManager.hpp"

#include <fstream>

namespace Mosaic::Spotify
{
    namespace
    {
        constexpr int kNowPlayingCoverMaxPx = 360; // max cover size; beyond this, center instead of stretching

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

            // If even the ellipsis would overflow, show first visible character
            if (ellipsisSize.x >= maxWidth)
            {
                return text.substring(0, 1);
            }

            // Binary search longest prefix such that prefix + ellipsis fits
            int low = 1; // ensure at least one char
            int high = static_cast<int>(text.getCount());

            while (low < high)
            {
                int mid = (low + high + 1) / 2;
                String candidate = text.substring(0, mid) + ellipsis;
                ImVec2 size = ImGui::measureText(candidate);
                if (size.x <= maxWidth)
                {
                    low = mid;
                }
                else
                {
                    high = mid - 1;
                }
            }

            return text.substring(0, low) + ellipsis;
        }

        static bool renderLinkLabel(String const& label)
        {
            ImGui::text(label);

            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                ImDrawList* draw = ImGui::GetWindowDrawList();
                ImVec2 min = ImGui::GetItemRectMin();
                ImVec2 max = ImGui::GetItemRectMax();
                draw->AddLine(ImVec2(min.x, max.y), ImVec2(max.x, max.y), ImGui::getStyleColorU32(ImGui::Color::ButtonHovered));
            }

            return ImGui::isItemClicked();
        }

        static String truncateOrPrefix(String const& text, float width, int hardPrefix)
        {
            String t = truncateToWidth(text, width);
            if (t.getCount() <= 1)
            {
                t = text.substring(0, std::min<int>(text.getCount(), hardPrefix));
            }

            return t;
        }

        static bool renderRoundHoverButton(String const& label, ImVec2 const& size, bool active = false)
        {
            ImVec2 pos = ImGui::getCursorScreenPos();
            bool clicked = ImGui::invisibleButton(label + "##rbtn", size);
            bool hovered = ImGui::isItemHovered() || ImGui::isItemActive();

            ImGui::DrawContext draw = ImGui::getWindowDrawContext();
            ImVec2 min = pos;
            ImVec2 max = ImVec2(pos.x + size.x, pos.y + size.y);
            float rounding = size.y * 0.5f;

            if (hovered)
            {
                ImVec4 hoveredColor = ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered);
                if (active)
                {
                    hoveredColor = Theme::Accent();
                }
                draw.addRectFilled(min, max, ImGui::getColorU32(hoveredColor), rounding);
            }

            ImVec2 textSize = ImGui::measureText(label);
            ImVec2 textPos = ImVec2(min.x + (size.x - textSize.x) * 0.5f, min.y + (size.y - textSize.y) * 0.5f);
            bool isHeart = label.contains("$(heart");
            ImU32 textCol = ImGui::getColorU32(hovered && isHeart ? ImVec4(1.0f, 0.2f, 0.2f, 1.0f) : ImGui::getStyleColorVec4(ImGui::Color::Text));
            draw.addText(textPos, textCol, label);
            return clicked;
        }

        static void renderHeartIcon(bool isActive, bool showWhenInactive, float scale = 1.0f)
        {
            if (!isActive && !showWhenInactive)
            {
                return;
            }

            String icon = isActive ? String("$(heart-filled)") : String("$(heart)");

            // Measure at target scale
            float const prevScale = 1.0f; // restore to 1.0f consistently
            if (scale != 1.0f)
            {
                ImGui::setWindowFontScale(scale);
            }
            ImVec2 const ts = ImGui::measureText(icon);
            ImVec2 const pos = ImGui::getCursorScreenPos();
            float const pad = 8.0f;
            ImVec2 const box(ts.x + pad * 2.0f, ts.y + pad * 2.0f);
            bool hovered = ImGui::invisibleButton("##heart", box);
            (void)hovered;
            ImGui::setCursorScreenPos(pos);

            bool isHover = ImGui::isItemHovered();
            if (isHover)
            {
                // Draw hover-only background to mimic button style
                ImDrawList* draw = ImGui::GetWindowDrawList();
                ImVec2 min = pos;
                ImVec2 max = ImVec2(pos.x + box.x, pos.y + box.y);
                float rounding = box.y * 0.5f;
                draw->AddRectFilled(min, max, ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered)), rounding);
            }

            // Center the icon within the box
            ImVec2 const centeredPos = ImVec2(pos.x + (box.x - ts.x) * 0.5f, pos.y + (box.y - ts.y) * 0.5f);
            ImGui::setCursorScreenPos(centeredPos);
            if (isHover)
            {
                ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 0.2f, 0.2f, 1.0f));
            }
            ImGui::text(icon);
            if (isHover)
            {
                ImGui::popStyleColor();
            }

            if (scale != 1.0f)
            {
                ImGui::setWindowFontScale(prevScale);
            }
        }
    }

    SpotifyView::SpotifyView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    SpotifyView::~SpotifyView()
    {
        if (pendingExchange.valid())
        {
            pendingExchange.wait();
        }

        if (albumFuture.valid())
        {
            albumFuture.wait();
        }

        if (newReleasesFuture.valid())
        {
            newReleasesFuture.wait();
        }

        if (searchFuture.valid())
        {
            searchFuture.wait();
        }

        if (lyricsFuture.valid())
        {
            lyricsFuture.wait();
        }

        if (devicesFuture.valid())
        {
            devicesFuture.wait();
        }

        if (queueFuture.valid())
        {
            queueFuture.wait();
        }

        if (volumeSetFuture.valid())
        {
            volumeSetFuture.wait();
        }

        if (albumSavedFuture.valid())
        {
            albumSavedFuture.wait();
        }
        for (auto& f : downloadFutures)
        {
            if (f.valid())
            {
                f.wait();
            }
        }
    }

    bool SpotifyView::initialize()
    {
        systemService = MOSAIC_SERVICE(SystemService);
        imageCacheService = std::make_unique<ImageCache>(systemService);

        service = std::make_unique<SpotifyService>();
        service->initialize();

        registerSearchBox(&searchBox);

        viewMode = ViewMode::NewReleases;

        enableLocalDockspace(true);

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "browse",
            .title = "Browse",
            .icon = "",
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderMainPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "nowPlaying",
            .title = "Now Playing",
            .icon = "$(music)",
            .preferredDock = UI::DockPosition::Left,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderNowPlayingPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "library",
            .title = "Library",
            .icon = "$(library)",
            .preferredDock = UI::DockPosition::Left,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderLibraryPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "queue",
            .title = "Queue",
            .icon = "$(list-ordered)",
            .preferredDock = UI::DockPosition::Left,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderQueuePanel();
            },
        });

        ExtensionSettings::with(
            [](SettingsService* settings)
            {
                String const base = MOSAIC_EXTENSION_NAME;
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/viewMode"), 0);
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/searchKind"), 0);
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/searchQuery"), String());
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/artistId"), String());
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/albumId"), String());
                settings->registerSetting(ExtensionSettings::computePath(base, "view/state/trackId"), String());
            });

        // Start a small local callback server
        callbackServer = std::make_unique<Mosaic::Server::HttpServer>("127.0.0.1", 43917, 8, 1);
        callbackServer->get(
            "/spotify",
            [this](Mosaic::Server::HttpRequest const& request) -> Mosaic::Server::HttpResponse
            {
                Mosaic::Server::HttpResponse response;
                String code = request.getQueryParam("code");
                String state = request.getQueryParam("state");

                if (code.isEmpty())
                {
                    response.statusCode = 400;
                    response.contentType = "text/html";
                    response.body = "<html><body><h3>Missing code</h3></body></html>";
                    return response;
                }

                if (!authState.isEmpty() && state != authState)
                {
                    response.statusCode = 400;
                    response.contentType = "text/html";
                    response.body = "<html><body><h3>State mismatch</h3></body></html>";
                    return response;
                }

                pendingExchange = service->exchangeCodeAsync(code, codeVerifier);
                response.statusCode = 200;
                response.contentType = "text/html";
                response.body = "<html><body><h3>Spotify connected</h3>You can close this window.</body></html>";
                return response;
            });

        if (!callbackServer->start())
        {
            callbackServer.reset();
            return false;
        }

        restoreLastView();
        return true;
    }

    void SpotifyView::renderMainPanel()
    {
        switch (viewMode)
        {
            case ViewMode::Album:
                renderAlbumView();
                return;

            case ViewMode::Artist:
                renderArtistView();
                return;

            case ViewMode::Track:
                renderTrackView();
                return;

            case ViewMode::Playlist:
                renderPlaylistView();
                return;

            case ViewMode::SearchResults:
                if (searchKind == SearchKind::Albums)
                {
                    renderSearchAlbumsView();
                }
                else if (searchKind == SearchKind::Artists)
                {
                    renderSearchArtistsView();
                }
                else
                {
                    renderSearchTracksView();
                }
                return;

            case ViewMode::NewReleases:
                renderNewReleasesView();
                return;

            default:
                renderNewReleasesView();
                return;
        }
    }

    void SpotifyView::renderAlbumView()
    {
        if (activeAlbumId.isEmpty())
        {
            return;
        }

        if ((activeAlbum.imageUrl.isEmpty() || activeAlbum.name.isEmpty()) && !albumDetailFetchInFlight && activeAlbumId != fetchedAlbumDetailForId)
        {
            albumDetailFetchInFlight = true;
            albumFuture = std::async(
                std::launch::async,
                [this]()
                {
                    auto detail = service->getAlbumDetail(activeAlbumId);

                    if (!detail.id.isEmpty())
                    {
                        activeAlbum = detail;
                    }
                    fetchedAlbumDetailForId = activeAlbumId;
                    albumDetailFetchInFlight = false;
                });
        }

        if (activeAlbumTracks.isEmpty() && !albumTracksFetchInFlight && activeAlbumId != fetchedAlbumTracksForId)
        {
            albumTracksFetchInFlight = true;
            albumFuture = std::async(
                std::launch::async,
                [this]()
                {
                    auto result = service->getAlbumTracks(activeAlbumId, 0, 50);

                    if (result.hasValue())
                    {
                        activeAlbumTracks = std::move(result.getValue());
                    }

                    fetchedAlbumTracksForId = activeAlbumId;
                    albumTracksFetchInFlight = false;
                });
        }
        // Show loading states without blocking the whole view
        bool anyLoading = albumDetailFetchInFlight || albumTracksFetchInFlight;

        // Album header (cover + meta)
        if (!activeAlbum.id.isEmpty())
        {
            float const cover = 160.0f;
            ImGui::beginGroup();
            {
                String imagePath;
                if (!activeAlbum.imageUrl.isEmpty() && ensureImageFor(activeAlbum.imageUrl, (int)cover, (int)cover, imagePath))
                {
                    if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cover, cover));
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(cover, cover));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(cover, cover));
                }
            }
            ImGui::endGroup();
            ImGui::sameLine();

            ImGui::beginGroup();
            {
                ImGui::setWindowFontScale(1.4f);
                ImGui::text(activeAlbum.name.isEmpty() ? String("Album") : activeAlbum.name);

                ImGui::setWindowFontScale(1.0f);
                if (!activeAlbum.artistNames.isEmpty())
                {
                    if (!activeAlbum.artists.isEmpty())
                    {
                        int idx = 0;
                        for (auto const& artist : activeAlbum.artists)
                        {
                            if (idx > 0)
                            {
                                ImGui::sameLine(0.0f, 4.0f);
                                ImGui::textDisabled(",");
                                ImGui::sameLine(0.0f, 4.0f);
                            }

                            if (artist.imageUrl.isEmpty() && artistInfoInFlight.getCount(artist.id) == 0)
                            {
                                artistInfoInFlight.insert(artist.id);
                                downloadFutures.appendMake(std::async(
                                    std::launch::async,
                                    [this, id = artist.id]()
                                    {
                                        auto full = service->getArtist(id);
                                        for (auto& a : activeAlbum.artists)
                                        {
                                            if (a.id == id)
                                            {
                                                a.imageUrl = full.imageUrl;
                                                break;
                                            }
                                        }
                                        artistInfoInFlight.remove(id);
                                    }));
                            }

                            if (!artist.imageUrl.isEmpty() && imageCacheService != nullptr)
                            {
                                String imagePath;
                                if (ensureImageFor(artist.imageUrl, 24, 24, imagePath))
                                {
                                    if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                                    {
                                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(18.0f, 18.0f));
                                        ImGui::sameLine(0.0f, 6.0f);
                                    }
                                }
                            }

                            ImGui::pushID(artist.id);

                            if (renderLinkLabel(artist.name))
                            {
                                navigateToArtist(artist.id);
                            }
                            ImGui::popID();
                            ++idx;
                        }
                    }
                    else
                    {
                        ImGui::textDisabled(activeAlbum.artistNames);
                    }
                }

                if (!activeAlbum.releaseDate.isEmpty())
                {
                    ImGui::textDisabled(activeAlbum.releaseDate);
                }

                if (activeAlbum.totalTracks > 0)
                {
                    ImGui::textDisabled(StringUtilities::toString(activeAlbum.totalTracks) + " tracks");
                }

                // Saved (heart) indicator for album with throttle
                auto now = std::chrono::steady_clock::now();
                bool expired = (lastAlbumSavedCheck.time_since_epoch().count() == 0) || ((now - lastAlbumSavedCheck) > std::chrono::milliseconds(SpotifyService::networkThrottleMs));
                if (!albumSavedFetchInFlight && expired && !activeAlbum.id.isEmpty())
                {
                    albumSavedFetchInFlight = true;
                    lastAlbumSavedCheck = now;
                    albumSavedFuture = std::async(
                        std::launch::async,
                        [this]()
                        {
                            Vector<String> ids;
                            ids.append(activeAlbum.id);
                            Vector<bool> res = service->areAlbumsSaved(ids);
                            albumSaved = (!res.isEmpty() && res[0]);
                            albumSavedKnown = true;
                            albumSavedFetchInFlight = false;
                        });
                }

                // Controls row: Play, Shuffle, then Heart aligned to button center
                {
                    ImVec2 btnSize(36.0f, 36.0f);
                    bool clickedPlay = renderRoundHoverButton("$(play)", btnSize, false);

                    if (clickedPlay)
                    {
                        std::thread([this]()
                                    {
                                        if (!activeAlbumId.isEmpty())
                                        {
                                            service->playAlbum(activeAlbumId, 0);
                                        }
                                    })
                            .detach();
                    }

                    ImGui::sameLine(0.0f, 8.0f);
                    bool nextShuffle = !playbackShuffle;
                    // Show current shuffle state via color
                    bool clickedShuffle = renderRoundHoverButton("$(versions)", btnSize, playbackShuffle);

                    if (clickedShuffle)
                    {
                        playbackShuffle = nextShuffle;
                        std::thread([this, nextShuffle]()
                                    {
                                        service->setShuffle(nextShuffle);
                                        forcePlaybackRefresh();
                                    })
                            .detach();
                    }

                    ImGui::sameLine(0.0f, 8.0f);
                    // Heart button: toggle album save
                    bool albumActive = (albumSavedKnown && albumSaved);

                    if (renderRoundHoverButton(albumActive ? "$(heart-filled)" : "$(heart)", btnSize, albumActive))
                    {
                        std::thread([this, albumActive]()
                                    {
                                        bool ok = false;
                                        bool newState = !albumActive;
                                        if (albumActive)
                                        {
                                            ok = service->removeSavedAlbum(activeAlbum.id);
                                            newState = false;
                                        }
                                        else
                                        {
                                            ok = service->saveAlbum(activeAlbum.id);
                                            newState = true;
                                        }
                                        if (ok)
                                        {
                                            albumSaved = newState;
                                            albumSavedKnown = true;
                                        }
                                        else
                                        {
                                            // Trigger refresh on failure
                                            albumSavedKnown = false;
                                        }
                                    })
                            .detach();
                    }
                }
            }

            ImGui::endGroup();
        }

        if (activeAlbumTracks.isEmpty())
        {
            ImGui::textDisabled(anyLoading ? "Loading tracks..." : "No tracks available.");
            if (anyLoading)
                return;
        }

        ImGui::pushStyleVar(ImGui::StyleVar::CellPadding, ImVec2(ImGui::getStyle().CellPadding.x, 2.0f));

        auto const tableFlags = ImGui::TableFlags::SizingFixedFit |
                                ImGui::TableFlags::RowBg |
                                ImGui::TableFlags::Resizable |
                                ImGui::TableFlags::ScrollY |
                                ImGui::TableFlags::BordersInnerV;

        if (ImGui::beginTable("AlbumTracksTable", 5, tableFlags))
        {
            ImGui::tableSetupScrollFreeze(0, 1);
            ImGui::tableSetupColumn("", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("#", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("Title", ImGui::TableColumnFlags::WidthStretch | ImGui::TableColumnFlags::NoHide);
            ImGui::tableSetupColumn("", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("🕒 Duration", ImGui::TableColumnFlags::WidthFixed, 80.0f);

            ImGui::tableHeadersRow();

            float const baseTextH = ImGui::getTextLineHeight();
            float const cellPadY = ImGui::getStyle().CellPadding.y;
            float const contentH = std::max(baseTextH, 18.0f);
            float const rowHeight = std::max(contentH + cellPadY * 2.0f, 32.0f);

            for (int i = 0; i < (int)activeAlbumTracks.getCount(); ++i)
            {
                auto const& track = activeAlbumTracks[(usize)i];
                ImGui::tableNextRow(ImGui::TableRowFlags::None, rowHeight);

                ImGui::pushID((track.id + String("/") + StringUtilities::toString(i)).asPointer());

                ImGui::tableSetColumnIndex(0);
                float rowStartY = ImGui::getCursorPosY();
                bool isSelected = (selectedTrackIds.find(track.id) != selectedTrackIds.end());

                ImGui::SetNextItemAllowOverlap();
                if (ImGui::selectable("##row", isSelected, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap, ImVec2(0.0f, rowHeight)))
                {
                    bool shift = ImGui::GetIO().KeyShift;
                    bool ctrlOrCmd = ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeySuper;

                    if (shift && lastSelectedTrackIndex >= 0)
                    {
                        int a = std::min(lastSelectedTrackIndex, i);
                        int b = std::max(lastSelectedTrackIndex, i);
                        selectedTrackIds.removeAll();

                        for (int j = a; j <= b; ++j)
                        {
                            selectedTrackIds.insert(activeAlbumTracks[(usize)j].id);
                        }
                    }
                    else if (ctrlOrCmd)
                    {
                        if (isSelected)
                        {
                            selectedTrackIds.remove(track.id);
                        }
                        else
                        {
                            selectedTrackIds.insert(track.id);
                        }

                        lastSelectedTrackIndex = i;
                    }
                    else
                    {
                        selectedTrackIds.removeAll();
                        selectedTrackIds.insert(track.id);
                        lastSelectedTrackIndex = i;
                    }
                }

                // Double-click anywhere on the row to play
                if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    std::thread([this, id = track.id, albumId = (!activeAlbumId.isEmpty() ? activeAlbumId : track.albumId), offset = std::max(0, track.trackNumber - 1)]()
                                {
                                    if (service == nullptr)
                                    {
                                        return;
                                    }
                                    if (!albumId.isEmpty())
                                    {
                                        service->playAlbum(albumId, offset);
                                    }
                                    else
                                    {
                                        service->playTrack(id);
                                    }
                                })
                        .detach();
                }

                // Render content cells (vertically centered within the selectable row)
                float const textH = ImGui::getTextLineHeight();
                float const yCenterText = rowStartY + (rowHeight - textH) * 0.5f;

                bool hoveredRow = ImGui::isItemHovered();
                bool const isCurrent = (!playbackTrackId.isEmpty() && playbackTrackId == track.id);

                ImGui::tableSetColumnIndex(0);
                ImGui::setCursorPosY(yCenterText);
                if (hoveredRow)
                {
                    float colW = ImGui::GetColumnWidth();
                    String const iconLabel = (isCurrent && playbackIsPlaying) ? String("$(debug-pause)") : String("$(play)");
                    ImVec2 iconSize = ImGui::measureText(iconLabel);
                    float startX = ImGui::getCursorPosX();
                    float offset = 0.5f * (colW - iconSize.x);

                    if (offset > 0.0f)
                    {
                        ImGui::setCursorPosX(startX + offset);
                    }
                    ImGui::text(iconLabel);
                    bool clickedPlay = ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left);

                    if (clickedPlay)
                    {
                        std::thread([this, isCurrent, id = track.id, albumId = (!activeAlbumId.isEmpty() ? activeAlbumId : track.albumId), offset = std::max(0, track.trackNumber - 1)]()
                                    {
                                        if (service != nullptr)
                                        {
                                            if (isCurrent && playbackIsPlaying)
                                            {
                                                service->pausePlayback();
                                            }
                                            else
                                            {
                                                if (!albumId.isEmpty())
                                                {
                                                    service->playAlbum(albumId, offset);
                                                }
                                                else
                                                {
                                                    service->playTrack(id);
                                                }
                                            }
                                        }
                                    })
                            .detach();
                    }
                }

                ImGui::tableSetColumnIndex(1);
                ImGui::setCursorPosY(yCenterText);
                ImGui::textFormat("{}", track.trackNumber);

                ImGui::tableSetColumnIndex(2);
                ImGui::setCursorPosY(yCenterText);
                // Track title with small artist thumb if available
                String artUrl;
                if (ensureAlbumArtUrl(track.albumId, artUrl) && imageCacheService != nullptr)
                {
                    String imagePath;

                    if (ensureImageFor(artUrl, 24, 24, imagePath))
                    {
                        if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                        {
                            float const imageH = 18.0f;
                            float const yCenterImg = rowStartY + (rowHeight - imageH) * 0.5f;
                            ImGui::setCursorPosY(yCenterImg);
                            ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(imageH, imageH));
                            ImGui::sameLine(0.0f, 6.0f);
                            ImGui::setCursorPosY(yCenterText);
                        }
                    }
                }

                float titleAvail = ImGui::GetColumnWidth();
                String truncated = truncateToWidth(track.name, std::max(0.0f, titleAvail));
                if (isCurrent)
                {
                    ImGui::pushStyleColor(ImGui::Color::Text, Theme::Accent());
                }
                bool navToTrack = renderLinkLabel(truncated);
                if (isCurrent)
                {
                    ImGui::popStyleColor();
                }
                if (navToTrack)
                {
                    pushHistory();
                    activeTrackId = track.id;
                    activeTrack = track;
                    viewMode = ViewMode::Track;
                }

                ImGui::tableSetColumnIndex(3);
                ImGui::setCursorPosY(yCenterText);
                {
                    bool isSaved = false;

                    if (auto it = savedTrackCache.find(track.id); it != savedTrackCache.end())
                    {
                        isSaved = it->second;
                    }
                    else
                    {
                        ensureSavedForTrack(track.id);
                    }
                    renderHeartIcon(isSaved, /*showWhenInactive*/ false);
                }

                ImGui::tableSetColumnIndex(4);
                ImGui::setCursorPosY(yCenterText);
                int sec = std::max(0, track.durationMs / 1000);
                int m = sec / 60;
                int s = sec % 60;
                ImGui::textFormat("{:02d}:{:02d}", m, s);

                ImGui::popID();
            }

            ImGui::endTable();
        }

        ImGui::popStyleVar();
    }

    void SpotifyView::renderArtistView()
    {
        float const cardWidth = 180.0f;
        float const cardHeight = 180.0f;
        float const metaHeight = 36.0f;
        float const spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float const avail = ImGui::getContentSize().x;
        int perRow = (int)std::max(1.0f, std::floor((avail + spacingWidth) / (cardWidth + spacingWidth)));
        int col = 0;

        if (!activeArtist.id.isEmpty() && !activeArtist.externalUrl.isEmpty())
        {
            if (ImGui::button("Open in Spotify"))
            {
                systemService->openUrl(activeArtist.externalUrl);
            }
        }

        // Header with artist image and scaled name
        if (!activeArtistId.isEmpty())
        {
            if (activeArtist.name.isEmpty() || activeArtist.imageUrl.isEmpty() || activeArtist.genres.isEmpty() || activeArtist.href.isEmpty())
            {
                SpotifyService::Artist artist = service->getArtist(activeArtistId);

                if (activeArtist.name.isEmpty())
                {
                    activeArtist.name = artist.name;
                }

                if (activeArtist.imageUrl.isEmpty())
                {
                    activeArtist.imageUrl = artist.imageUrl;
                }

                if (activeArtist.genres.isEmpty())
                {
                    activeArtist.genres = artist.genres;
                }

                if (activeArtist.href.isEmpty())
                {
                    activeArtist.href = artist.href;
                }
            }

            float const cover = 160.0f;

            ImGui::beginGroup();
            {
                String imagePath;
                if (!activeArtist.imageUrl.isEmpty() && ensureImageFor(activeArtist.imageUrl, (int)cover, (int)cover, imagePath))
                {
                    if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cover, cover));
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(cover, cover));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(cover, cover));
                }
            }
            ImGui::endGroup();
            ImGui::sameLine();

            ImGui::beginGroup();
            {
                ImGui::setWindowFontScale(1.6f);
                bool followed = false;
                {
                    String const& artistIdToCheck = !activeArtist.id.isEmpty() ? activeArtist.id : activeArtistId;

                    if (!artistIdToCheck.isEmpty())
                    {
                        auto now = std::chrono::steady_clock::now();
                        bool useCache = false;
                        {
                            std::lock_guard<std::mutex> lock(followingArtistMutex);

                            if (auto it = followingArtistCacheTime.find(artistIdToCheck); it != followingArtistCacheTime.end())
                            {
                                useCache = ((now - it->second) < std::chrono::milliseconds(SpotifyService::networkThrottleMs));
                            }
                            if (useCache)
                            {
                                if (auto it2 = followingArtistCache.find(artistIdToCheck); it2 != followingArtistCache.end())
                                    followed = it2->second;
                            }
                        }

                        if (!useCache)
                        {
                            bool shouldSpawn = false;
                            {
                                std::lock_guard<std::mutex> lock(followingArtistMutex);
                                if (followingArtistInFlight.find(artistIdToCheck) == followingArtistInFlight.end())
                                {
                                    followingArtistInFlight.insert(artistIdToCheck);
                                    shouldSpawn = true;
                                }
                            }
                            if (shouldSpawn)
                            {
                                std::thread([this, artistIdToCheck]()
                                            {
                                                Vector<String> ids;
                                                ids.append(artistIdToCheck);
                                                bool f = service->isFollowingArtists(ids);
                                                auto now = std::chrono::steady_clock::now();
                                                std::lock_guard<std::mutex> lock(followingArtistMutex);
                                                followingArtistCache[artistIdToCheck] = f;
                                                followingArtistCacheTime[artistIdToCheck] = now;
                                                followingArtistInFlight.remove(artistIdToCheck);
                                            })
                                    .detach();
                            }
                            std::lock_guard<std::mutex> lock(followingArtistMutex);

                            if (auto it3 = followingArtistCache.find(artistIdToCheck); it3 != followingArtistCache.end())
                                followed = it3->second;
                        }
                    }
                }

                ImGui::text(activeArtist.name.isEmpty() ? String("Artist") : activeArtist.name);

                ImGui::setWindowFontScale(1.0f);
                if (!activeArtist.genres.isEmpty())
                {
                    ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 10.0f);

                    for (usize i = 0; i < activeArtist.genres.getCount(); ++i)
                    {
                        if (i > 0)
                            ImGui::sameLine(0.0f, 6.0f);
                        ImGui::button(activeArtist.genres[i]);
                    }
                    ImGui::popStyleVar();
                }
                if (renderRoundHoverButton(followed ? "$(heart-filled)" : "$(heart)", ImVec2(36.0f, 36.0f), followed))
                {
                    std::thread([this, followed]()
                                {
                                    String targetId = !activeArtist.id.isEmpty() ? activeArtist.id : activeArtistId;
                                    if (targetId.isEmpty())
                                    {
                                        return;
                                    }

                                    if (followed)
                                    {
                                        service->unfollowArtist(targetId);
                                    }
                                    else
                                    {
                                        service->followArtist(targetId);
                                    }
                                    // Refresh cache immediately
                                    Vector<String> ids;
                                    ids.append(targetId);
                                    bool f = service->isFollowingArtists(ids, /*bypassThrottle*/ true);
                                    followingArtistCache[targetId] = f;
                                    followingArtistCacheTime[targetId] = std::chrono::steady_clock::now();
                                })
                        .detach();
                }
                // Stats line instead of raw href
                if (activeArtist.followersTotal >= 0 || activeArtist.popularity >= 0)
                {
                    String stats;

                    if (activeArtist.followersTotal >= 0)
                    {
                        stats += String("Followers: ") + StringUtilities::toString(activeArtist.followersTotal);
                    }

                    if (activeArtist.popularity >= 0)
                    {
                        if (!stats.isEmpty())
                        {
                            stats += "  •  ";
                        }

                        stats += String("Popularity: ") + StringUtilities::toString(activeArtist.popularity);
                    }

                    if (!stats.isEmpty())
                    {
                        ImGui::textDisabled(stats);
                    }
                }
            }

            ImGui::endGroup();
        }

        if (artistAlbumsFetchInFlight)
        {
            ImGui::textDisabled("Loading artist albums...");
            return;
        }

        if (activeArtistAlbums.isEmpty())
        {
            ImGui::textDisabled("No albums.");
            return;
        }

        // Controls: Type filter and Sort (aligned labels)
        ImGui::beginGroup();
        {
            float const labelW = 80.0f; // fixed width for both labels

            // Type filter combo
            float xStart = ImGui::getCursorPosX();
            ImGui::textDisabled("Types");
            ImGui::sameLine(0.0f, 6.0f);

            ImGui::setCursorPosX(xStart + labelW);
            ImGui::setNextItemWidth(140.0f);

            String typeLabel = toString(artistAlbumsTypeFilter);
            if (ImGui::beginCombo("##artistType", typeLabel))
            {
                auto selectable = [&](ArtistAlbumsTypeFilter selected, ArtistAlbumsTypeFilter filter)
                {
                    if (ImGui::selectable(toString(filter), selected == filter))
                    {
                        artistAlbumsTypeFilter = filter;
                    }
                };

                selectable(artistAlbumsTypeFilter, ArtistAlbumsTypeFilter::All);
                selectable(artistAlbumsTypeFilter, ArtistAlbumsTypeFilter::Album);
                selectable(artistAlbumsTypeFilter, ArtistAlbumsTypeFilter::Single);
                selectable(artistAlbumsTypeFilter, ArtistAlbumsTypeFilter::Compilation);

                ImGui::endCombo();
            }

            // place sort controls to the right of type filter
            ImGui::sameLine(0.0f, 16.0f);
            // Sort combo with direction toggle
            float xStart2 = ImGui::getCursorPosX();
            ImGui::textDisabled("Sort by");
            ImGui::sameLine(0.0f, 6.0f);
            ImGui::setCursorPosX(xStart2 + labelW);
            ImGui::setNextItemWidth(160.0f);
            String sortLabel = toString(artistAlbumsSort);

            bool sortEmph = true;
            if (sortEmph)
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::Accent());
            }

            bool opened = ImGui::beginCombo("##artistSort", sortLabel);
            if (sortEmph)
            {
                ImGui::popStyleColor();
            }

            if (opened)
            {
                auto selectable = [&](ArtistAlbumsSort selected, ArtistAlbumsSort sort)
                {
                    if (ImGui::selectable(toString(sort), selected == sort))
                    {
                        artistAlbumsSort = sort;
                    }
                };
                selectable(artistAlbumsSort, ArtistAlbumsSort::ReleaseDate);
                selectable(artistAlbumsSort, ArtistAlbumsSort::Name);

                ImGui::endCombo();
            }
            ImGui::sameLine(0.0f, 8.0f);

            String dirIcon = artistAlbumsSortAsc ? String("$(arrow-up)") : String("$(arrow-down)");
            if (ImGui::button(dirIcon))
            {
                artistAlbumsSortAsc = !artistAlbumsSortAsc;
            }
        }
        ImGui::endGroup();

        // Build filtered/sorted list view
        Vector<SpotifyService::Album> viewAlbums;
        {
            std::vector<SpotifyService::Album> tmp;
            tmp.reserve((size_t)activeArtistAlbums.getCount());
            // Filter by type
            for (auto const& alb : activeArtistAlbums)
            {
                bool keep = true;
                switch (artistAlbumsTypeFilter)
                {
                    case ArtistAlbumsTypeFilter::All:
                        keep = true;
                        break;
                    case ArtistAlbumsTypeFilter::Album:
                        keep = (alb.albumType == "album" || alb.albumType.isEmpty());
                        break;
                    case ArtistAlbumsTypeFilter::Single:
                        keep = (alb.albumType == "single");
                        break;
                    case ArtistAlbumsTypeFilter::Compilation:
                        keep = (alb.albumType == "compilation");
                        break;
                }
                if (keep)
                {
                    tmp.push_back(alb);
                }
            }
            // Sort
            std::sort(tmp.begin(), tmp.end(), [&](SpotifyService::Album const& a, SpotifyService::Album const& b)
                      {
                          bool asc = artistAlbumsSortAsc;
                          if (artistAlbumsSort == ArtistAlbumsSort::Name)
                          {
                              int cmp = StringUtilities::compareIgnoreCase(a.name, b.name);
                              return asc ? (cmp < 0) : (cmp > 0);
                          }
                          // Release Date: compare YYYY prefix if present
                          String ay = (a.releaseDate.getCount() >= 4) ? String(a.releaseDate.substring(0, 4)) : String();
                          String by = (b.releaseDate.getCount() >= 4) ? String(b.releaseDate.substring(0, 4)) : String();
                          int ia = ay.isEmpty() ? -1 : StringUtilities::toInt(ay);
                          int ib = by.isEmpty() ? -1 : StringUtilities::toInt(by);
                          if (ia == ib)
                          {
                              int cmp = StringUtilities::compareIgnoreCase(a.name, b.name);
                              return asc ? (cmp < 0) : (cmp > 0);
                          }
                          return asc ? (ia < ib) : (ia > ib);
                      });
            // Copy back to Ark::Collections::Array
            for (auto const& alb : tmp)
            {
                viewAlbums.append(alb);
            }
        }

        for (auto const& a : viewAlbums)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacingWidth);
            }

            String year;
            if (!a.releaseDate.isEmpty() && a.releaseDate.getCount() >= 4)
            {
                year = a.releaseDate.substring(0, 4);
            }

            String meta;
            if (!a.albumType.isEmpty())
            {
                meta += a.albumType;
            }

            if (!year.isEmpty())
            {
                if (!meta.isEmpty())
                    meta += String("  •  ");
                meta += year;
            }

            drawCard(
                a.id,
                a.imageUrl,
                cardWidth,
                cardHeight,
                a.name,
                meta,
                true,
                true,
                true,
                metaHeight - ImGui::getTextLineHeight() * 2.0f,
                [this, id = a.id]()
                {
                    if (!albumFetchInFlight)
                    {
                        activeAlbumId = id;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async,
                            [this]()
                            {
                                auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                if (result.hasValue())
                                {
                                    activeAlbumTracks = std::move(result.getValue());
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });
                        viewMode = ViewMode::Album;
                    }
                },
                [this, id = a.id]()
                {
                    if (!albumFetchInFlight)
                    {
                        activeAlbumId = id;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async,
                            [this]()
                            {
                                auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                if (result.hasValue())
                                {
                                    activeAlbumTracks = std::move(result.getValue());
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });
                        viewMode = ViewMode::Album;
                    }
                });
            col = (col + 1) % perRow;
        }
    }

    void SpotifyView::renderSearchAlbumsView()
    {
        float const cardWidth = 180.0f;
        float const cardHeight = 180.0f;
        float const metaHeight = 36.0f;
        float const spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float const avail = ImGui::getContentSize().x;

        int perRow = (int)std::max(1.0f, std::floor((avail + spacingWidth) / (cardWidth + spacingWidth)));
        int col = 0;

        for (auto const& a : searchAlbums)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacingWidth);
            }

            drawCard(
                a.id,
                a.imageUrl,
                cardWidth,
                cardHeight,
                a.name,
                a.artistNames,
                true,
                true,
                true,
                metaHeight - ImGui::getTextLineHeight() * 2.0f,
                [this, id = a.id]()
                {
                    if (!albumFetchInFlight)
                    {
                        pushHistory();
                        activeAlbumId = id;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async,
                            [this]()
                            {
                                {
                                    auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                    if (result.hasValue())
                                    {
                                        activeAlbumTracks = std::move(result.getValue());
                                    }
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });
                        viewMode = ViewMode::Album;
                    }
                },
                [this, id = a.id]()
                {
                    if (!albumFetchInFlight)
                    {
                        navigateToAlbum(id);
                    }
                });

            col = (col + 1) % perRow;
        }
    }

    void SpotifyView::renderSearchArtistsView()
    {
        float const cardWidth = 180.0f;
        float const cardHeight = 180.0f;
        float const spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float const avail = ImGui::getContentSize().x;

        int perRow = (int)std::max(1.0f, std::floor((avail + spacingWidth) / (cardWidth + spacingWidth)));
        int col = 0;

        for (auto const& ar : searchArtists)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacingWidth);
            }

            drawCard(
                ar.id,
                ar.imageUrl,
                cardWidth,
                cardHeight,
                ar.name,
                String(),
                true,
                true,
                true,
                0.0f,
                [this, id = ar.id]()
                {
                    pushHistory();
                    activeArtistId = id;
                    activeArtist = {};
                    activeArtistAlbums = service->getArtistAlbums(activeArtistId, 0, 30);
                    viewMode = ViewMode::Artist;
                },
                [this, id = ar.id]()
                {
                    pushHistory();
                    activeArtistId = id;
                    activeArtist = {};
                    activeArtistAlbums = service->getArtistAlbums(activeArtistId, 0, 30);
                    viewMode = ViewMode::Artist;
                });

            col = (col + 1) % perRow;
        }
    }

    void SpotifyView::renderSearchTracksView()
    {
        float const avail = ImGui::getContentSize().x;

        if (ImGui::beginTable("tracksSearch", 3, ImGui::TableFlags::SizingFixedFit | ImGui::TableFlags::RowBg | ImGui::TableFlags::Resizable))
        {
            ImGui::tableSetupColumn("Title", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Artist", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Duration", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::tableHeadersRow();

            for (auto const& track : searchTracks)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                String title = truncateToWidth(track.name, avail * 0.5f);

                if (renderLinkLabel(title))
                {
                    pushHistory();

                    activeTrackId = track.id;
                    activeTrack = track;
                    viewMode = ViewMode::Track;
                }
                // Double-click to play
                if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    std::thread([this, id = track.id]()
                                {
                                    service->playTrack(id);
                                })
                        .detach();
                }

                ImGui::tableSetColumnIndex(1);
                ImGui::text(truncateToWidth(track.artistNames, avail * 0.3f));

                ImGui::tableSetColumnIndex(2);
                int sec = std::max(0, track.durationMs / 1000);
                int m = sec / 60;
                int s = sec % 60;
                ImGui::textFormat("{:02d}:{:02d}", m, s);
            }

            ImGui::endTable();
        }
    }

    void SpotifyView::renderNewReleasesView()
    {
        // Rendering uses cached snapshot; scheduling moved to update()
        if (cachedNewReleases.isEmpty())
        {
            ImGui::textDisabled(newReleasesFetchInFlight ? "Loading new releases..." : "No new releases.");
            return;
        }

        float const cardWidth = 180.0f;
        float const cardHeight = 180.0f;
        float const spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float const avail = ImGui::getContentSize().x;
        int perRow = (int)std::max(1.0f, std::floor((avail + spacingWidth) / (cardWidth + spacingWidth)));
        int col = 0;

        for (auto const& a : cachedNewReleases)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacingWidth);
            }

            drawCard(
                a.id,
                a.imageUrl,
                cardWidth,
                cardHeight,
                a.name,
                a.artistNames,
                true,
                false,
                false,
                0.0f,
                [this, id = a.id]()
                {
                    if (!albumFetchInFlight)
                    {
                        navigateToAlbum(id);
                    }
                },
                nullptr);

            col = (col + 1) % perRow;
        }
    }

    void SpotifyView::renderPlaylistView()
    {
        if (activePlaylistId.isEmpty())
        {
            viewMode = ViewMode::NewReleases;
            return;
        }

        float const cover = 160.0f;
        ImGui::beginGroup();
        {
            String imagePath;
            if (!activePlaylistId.isEmpty())
            {
                String artUrl;
                // Prefer the playlist's own image if we have it cached in library
                if (playlistsCache.find(activePlaylistId) != playlistsCache.end())
                {
                    artUrl = playlistsCache[activePlaylistId].imageUrl;
                }
                // Fallback: use first track album art
                if (artUrl.isEmpty() && !activePlaylistTracks.isEmpty())
                {
                    ensureAlbumArtUrl(activePlaylistTracks[0].albumId, artUrl);
                }

                String displayUrl = artUrl;
                if (activePlaylistId == "__liked_songs__")
                {
                    displayUrl = "https://misc.scdn.co/liked-songs/liked-songs-300.jpg";
                }
                if (!displayUrl.isEmpty() && ensureImageFor(displayUrl, (int)cover, (int)cover, imagePath))
                {
                    if (auto const* image = imageCacheService != nullptr ? imageCacheService->getImage(imagePath) : nullptr; (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cover, cover));
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(cover, cover));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(cover, cover));
                }
            }
            else
            {
                ImGui::dummy(ImVec2(cover, cover));
            }
        }
        ImGui::endGroup();
        ImGui::sameLine();

        ImGui::beginGroup();
        {
            ImGui::setWindowFontScale(1.4f);
            ImGui::text(activePlaylistName.isEmpty() ? String("Playlist") : activePlaylistName);
            ImGui::setWindowFontScale(1.0f);

            // Owner and total tracks (prefer cached total; fetch on demand if missing)
            if (activePlaylistId != "__liked_songs__")
            {
                int totalTracks = -1;
                String owner;
                if (playlistsCache.find(activePlaylistId) != playlistsCache.end())
                {
                    owner = playlistsCache[activePlaylistId].ownerName;
                    totalTracks = playlistsCache[activePlaylistId].total;
                }
                if (totalTracks < 0)
                {
                    auto detail = service->getPlaylist(activePlaylistId);

                    if (!detail.id.isEmpty())
                    {
                        owner = detail.ownerName.isEmpty() ? owner : detail.ownerName;
                        totalTracks = detail.total;
                        playlistsCache[activePlaylistId] = detail;
                    }
                }
                if (!owner.isEmpty())
                {
                    ImGui::textDisabled(owner);
                }
                if (totalTracks >= 0)
                {
                    ImGui::textDisabled(StringUtilities::toString(totalTracks) + " tracks");
                }
            }

            // Controls row: Play and Shuffle
            {
                ImVec2 btnSize(36.0f, 36.0f);
                bool clickedPlay = renderRoundHoverButton("$(play)", btnSize, false);
                if (clickedPlay)
                {
                    std::thread([this]()
                                {
                                    if (!activePlaylistTracks.isEmpty())
                                    {
                                        service->playTrack(activePlaylistTracks[0].id);
                                    }
                                })
                        .detach();
                }

                ImGui::sameLine(0.0f, 8.0f);
                bool nextShuffle = !playbackShuffle;
                bool clickedShuffle = renderRoundHoverButton("$(versions)", btnSize, playbackShuffle);
                if (clickedShuffle)
                {
                    playbackShuffle = nextShuffle;
                    std::thread([this, nextShuffle]()
                                {
                                    service->setShuffle(nextShuffle);
                                    forcePlaybackRefresh();
                                })
                        .detach();
                }
            }
        }
        ImGui::endGroup();

        if (activePlaylistTracks.isEmpty())
        {
            bool isLoading = playlistTracksFetchInFlight || (fetchedPlaylistTracksForId != activePlaylistId);
            if (isLoading)
                ImGui::textDisabled(activePlaylistId == "__liked_songs__" ? String("Loading liked songs...") : String("Loading tracks..."));
            else
                ImGui::textDisabled("No tracks.");
            return;
        }

        ImGui::pushStyleVar(ImGui::StyleVar::CellPadding, ImVec2(ImGui::getStyle().CellPadding.x, 2.0f));
        auto const tableFlags = ImGui::TableFlags::SizingFixedFit |
                                ImGui::TableFlags::RowBg |
                                ImGui::TableFlags::Resizable |
                                ImGui::TableFlags::ScrollY |
                                ImGui::TableFlags::BordersInnerV;

        if (ImGui::beginTable("PlaylistTracksTable", 7, tableFlags))
        {
            if (resetPlaylistScrollPending)
            {
                ImGui::setScrollY(0.0f);
                resetPlaylistScrollPending = false;
            }
            ImGui::tableSetupScrollFreeze(0, 1);
            ImGui::tableSetupColumn("", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("#", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("Title", ImGui::TableColumnFlags::WidthStretch | ImGui::TableColumnFlags::NoHide);
            ImGui::tableSetupColumn("Artist", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Album", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Added", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            ImGui::tableSetupColumn("🕒 Duration", ImGui::TableColumnFlags::WidthFixed, 80.0f);

            ImGui::tableHeadersRow();

            float const baseTextH = ImGui::getTextLineHeight();
            float const cellPadY = ImGui::getStyle().CellPadding.y;
            float const imageH = 18.0f;
            float const contentH = std::max(baseTextH, imageH);
            float const rowHeight = std::max(contentH + cellPadY * 2.0f, 32.0f);

            for (int i = 0; i < (int)activePlaylistTracks.getCount(); ++i)
            {
                auto const& track = activePlaylistTracks[(usize)i];
                ImGui::tableNextRow(ImGui::TableRowFlags::None, rowHeight);

                // Ensure stable unique row ID even when track.id may be empty/duplicated across contexts
                ImGui::pushID((track.id + String("/") + StringUtilities::toString(i)).asPointer());

                ImGui::tableSetColumnIndex(0);
                float rowStartY = ImGui::getCursorPosY();
                ImGui::SetNextItemAllowOverlap();
                if (ImGui::selectable("##row", false, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap, ImVec2(0.0f, rowHeight)))
                {
                }
                bool hoveredRow = ImGui::isItemHovered();

                ImGui::tableSetColumnIndex(0);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                if (hoveredRow)
                {
                    float colW = ImGui::GetColumnWidth();
                    String const iconLabel = (playbackTrackId == track.id && playbackIsPlaying) ? String("$(debug-pause)") : String("$(play)");
                    ImVec2 iconSize = ImGui::measureText(iconLabel);
                    float startX = ImGui::getCursorPosX();
                    float offset = 0.5f * (colW - iconSize.x);

                    if (offset > 0.0f)
                    {
                        ImGui::setCursorPosX(startX + offset);
                    }
                    ImGui::text(iconLabel);
                    bool clickedPlay = ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left);

                    if (clickedPlay)
                    {
                        std::thread([this, isCurrent = (playbackTrackId == track.id), id = track.id]()
                                    {
                                        if (service != nullptr)
                                        {
                                            if (isCurrent && playbackIsPlaying)
                                            {
                                                service->pausePlayback();
                                            }
                                            else
                                            {
                                                service->playTrack(id);
                                            }
                                        }
                                    })
                            .detach();
                    }
                }

                ImGui::tableSetColumnIndex(1);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                ImGui::textFormat("{}", i + 1);

                ImGui::tableSetColumnIndex(2);
                {
                    ImGui::setCursorPosY(rowStartY + (rowHeight - imageH) * 0.5f);
                    String artUrl;

                    if (ensureAlbumArtUrl(track.albumId, artUrl) && imageCacheService != nullptr)
                    {
                        String imagePath;
                        if (ensureImageFor(artUrl, 24, 24, imagePath))
                        {
                            if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                            {
                                ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(imageH, imageH));
                                ImGui::sameLine(0.0f, 6.0f);
                            }
                        }
                    }
                    ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                    float titleAvail = ImGui::GetColumnWidth();
                    String titleText = truncateToWidth(track.name, std::max(0.0f, titleAvail));

                    if (renderLinkLabel(titleText))
                    {
                        navigateToTrack(track);
                    }
                }

                ImGui::tableSetColumnIndex(3);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                {
                    // Render each artist name as a link (split by ", ")
                    StringView artistsView = track.artistNames;
                    usize start = 0;
                    int idx = 0;
                    while (start < artistsView.getCount())
                    {
                        // find next ", "
                        String delim = ", ";
                        auto posOpt = artistsView.findFirst(delim, start);
                        usize end = posOpt != String::InvalidIndex ? posOpt : artistsView.getCount();
                        String part = artistsView.substring(start, end - start);
                        if (idx > 0)
                        {
                            ImGui::sameLine(0.0f, 4.0f);
                            ImGui::textDisabled(",");
                            ImGui::sameLine(0.0f, 4.0f);
                        }

                        if (renderLinkLabel(part))
                        {
                            navigateToArtistByName(part);
                        }
                        ++idx;
                        if (posOpt == String::InvalidIndex)
                            break;
                        start = end + 2; // skip ", "
                    }
                }

                ImGui::tableSetColumnIndex(4);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                {
                    float w = ImGui::GetColumnWidth();
                    String albumText = truncateToWidth(track.albumName, w);

                    if (!track.albumId.isEmpty())
                    {
                        if (renderLinkLabel(albumText))
                        {
                            navigateToAlbum(track.albumId);
                        }
                    }
                    else
                    {
                        ImGui::text(albumText);
                    }
                }

                ImGui::tableSetColumnIndex(5);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                if (!track.addedAt.isEmpty())
                {
                    // Show ISO date (YYYY-MM-DD) prefix if present
                    String disp = track.addedAt.getCount() >= 10 ? String(track.addedAt.substring(0, 10)) : String(track.addedAt);
                    ImGui::text(disp);
                }
                else
                {
                    ImGui::textDisabled("-");
                }

                ImGui::tableSetColumnIndex(6);
                ImGui::setCursorPosY(rowStartY + (rowHeight - baseTextH) * 0.5f);
                int sec = std::max(0, track.durationMs / 1000);
                int m = sec / 60;
                int s = sec % 60;
                ImGui::textFormat("{:02d}:{:02d}", m, s);

                // Double-click anywhere on the row to play
                if (hoveredRow && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    std::thread([this, id = track.id]()
                                {
                                    if (service != nullptr)
                                    {
                                        service->playTrack(id);
                                    }
                                })
                        .detach();
                }

                ImGui::popID();
            }

            // Infinite scroll: when near bottom, fetch next page if any
            float scrollY = ImGui::getScrollY();
            float scrollMaxY = ImGui::getScrollMaxY();
            if (playlistHasMore && !playlistTracksFetchInFlight && fetchedPlaylistTracksForId == activePlaylistId)
            {
                if (scrollMaxY - scrollY < 200.0f)
                {
                    playlistTracksFetchInFlight = true;
                    downloadFutures.appendMake(std::async(std::launch::async, [this]()
                                                           {
                                                               if (activePlaylistId == "__liked_songs__")
                                                               {
                                                                   Vector<SpotifyService::Track> page = service->getSavedTracks(playlistOffset, playlistPageSize);
                                                                   for (auto& t : page)
                                                                       activePlaylistTracks.append(t);
                                                                   playlistHasMore = (page.getCount() >= playlistPageSize);
                                                                   playlistOffset += static_cast<int>(page.getCount());
                                                               }
                                                               else
                                                               {
                                                                   Vector<SpotifyService::Track> page = service->getPlaylistTracks(activePlaylistId, playlistOffset, playlistPageSize);
                                                                   for (auto& t : page)
                                                                       activePlaylistTracks.append(t);
                                                                   playlistHasMore = (page.getCount() >= playlistPageSize);
                                                                   playlistOffset += static_cast<int>(page.getCount());
                                                               }
                                                               fetchedPlaylistTracksForId = activePlaylistId;
                                                               playlistTracksFetchInFlight = false;
                                                           }));
                }
            }

            ImGui::endTable();
        }
        ImGui::popStyleVar();
    }

    void SpotifyView::renderTrackView()
    {
        // Fallback to current playback if we don'track have a selected track context
        if (activeTrackId.isEmpty() && !playbackTrackId.isEmpty())
        {
            activeTrackId = playbackTrackId;

            if (activeTrack.name.isEmpty())
            {
                activeTrack.name = playbackSongName;
                activeTrack.albumId = playbackAlbumId;
                activeTrack.albumName = playbackAlbumName;
                activeTrack.durationMs = (playbackDurationMs > 0 ? playbackDurationMs : activeTrack.durationMs);
            }

            if (activeAlbum.artists.isEmpty() && !activeTrack.albumId.isEmpty())
            {
                String fetchId = activeTrack.albumId;
                downloadFutures.appendMake(std::async(
                    std::launch::async,
                    [this, fetchId]()
                    {
                        auto d = service->getAlbumDetail(fetchId);
                        if (!d.artists.isEmpty())
                        {
                            activeAlbum.artists = d.artists;

                            if (activeAlbum.imageUrl.isEmpty() && !d.imageUrl.isEmpty())
                            {
                                activeAlbum.imageUrl = d.imageUrl;
                            }
                            if (activeAlbum.name.isEmpty() && !d.name.isEmpty())
                            {
                                activeAlbum.name = d.name;
                            }
                        }
                    }));
            }

            {
                String const& targetAlbumId = !activeTrack.albumId.isEmpty() ? activeTrack.albumId : playbackAlbumId;
                if (!targetAlbumId.isEmpty())
                {
                    // Try cached image url first
                    String cachedUrl;

                    if (albumArtUrlCache.find(targetAlbumId) != albumArtUrlCache.end())
                    {
                        activeAlbum.imageUrl = albumArtUrlCache[targetAlbumId];
                    }
                    // Always try to resolve detail; update both caches and active state
                    else
                    {
                        downloadFutures.appendMake(std::async(
                            std::launch::async,
                            [this, id = targetAlbumId]()
                            {
                                auto d = service->getAlbumDetail(id);
                                if (!d.imageUrl.isEmpty())
                                {
                                    albumArtUrlCache[id] = d.imageUrl;
                                    // Also set the active album image url so UI can display immediately
                                    activeAlbum.imageUrl = d.imageUrl;
                                }
                            }));
                    }
                }
            }
        }

        if (activeTrackId.isEmpty())
        {
            viewMode = ViewMode::NewReleases;
            return;
        }

        if (!lyricsFetchInFlight && fetchedLyricsForTrackId != activeTrackId)
        {
            lyricsFetchInFlight = true;
            activeTrackLyrics.removeAll();
            lyricsFuture = std::async(
                std::launch::async,
                [this]()
                {
                    String artists = activeAlbum.artistNames.isEmpty() ? playbackArtistNames : activeAlbum.artistNames;
                    int dur = activeTrack.durationMs > 0 ? activeTrack.durationMs : playbackDurationMs;
                    activeTrackLyrics = service->getTrackLyricsByInfo(activeTrack.name, artists, dur);
                    fetchedLyricsForTrackId = activeTrackId;
                    lyricsFetchInFlight = false;
                });
        }

        float const cover = 160.0f;

        ImGui::beginGroup();
        {
            String imagePath;
            bool drew = false;
            // Prefer loading by album id via helper (consistent with other views)
            if (!activeTrack.albumId.isEmpty())
            {
                String artUrl;
                if (ensureAlbumArtUrl(activeTrack.albumId, artUrl) && ensureImageFor(artUrl, (int)cover, (int)cover, imagePath))
                {
                    if (auto const* image = imageCacheService != nullptr ? imageCacheService->getImage(imagePath) : nullptr; (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cover, cover));
                        drew = true;
                    }
                }
            }

            if (!drew)
            {
                if (!activeAlbum.imageUrl.isEmpty() && ensureImageFor(activeAlbum.imageUrl, (int)cover, (int)cover, imagePath))
                {
                    if (auto const* image = imageCacheService != nullptr ? imageCacheService->getImage(imagePath) : nullptr; (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cover, cover));
                        drew = true;
                    }
                }
            }

            if (!drew)
            {
                ImGui::dummy(ImVec2(cover, cover));
            }
        }

        ImGui::endGroup();
        ImGui::sameLine();

        ImGui::beginGroup();
        {
            ImGui::setWindowFontScale(1.4f);
            String titleLine = activeTrack.name.isEmpty() ? playbackSongName : activeTrack.name;
            ImGui::text(titleLine);
            ImGui::setWindowFontScale(1.0f);

            bool useAlbumArtists = !activeAlbum.artists.isEmpty();
            Vector<SpotifyService::Artist> const& artists = useAlbumArtists ? activeAlbum.artists : playbackArtists;

            if (!artists.isEmpty())
            {
                int idx = 0;
                for (auto const& ar : artists)
                {
                    if (idx > 0)
                    {
                        ImGui::sameLine(0.0f, 4.0f);
                        ImGui::textDisabled(",");
                        ImGui::sameLine(0.0f, 4.0f);
                    }

                    if (ar.imageUrl.isEmpty() && artistInfoInFlight.getCount(ar.id) == 0)
                    {
                        artistInfoInFlight.insert(ar.id);
                        downloadFutures.appendMake(std::async(
                            std::launch::async,
                            [this, id = ar.id, useAlbumArtists]()
                            {
                                auto full = service->getArtist(id);
                                if (useAlbumArtists)
                                {
                                    for (auto& a : activeAlbum.artists)
                                    {
                                        if (a.id == id)
                                        {
                                            a.imageUrl = full.imageUrl;
                                            break;
                                        }
                                    }
                                }
                                else
                                {
                                    for (auto& a : playbackArtists)
                                    {
                                        if (a.id == id)
                                        {
                                            a.imageUrl = full.imageUrl;
                                            break;
                                        }
                                    }
                                }

                                artistInfoInFlight.remove(id);
                            }));
                    }

                    if (!ar.imageUrl.isEmpty() && imageCacheService != nullptr)
                    {
                        String imagePath;
                        if (ensureImageFor(ar.imageUrl, 24, 24, imagePath))
                        {
                            if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                            {
                                ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(18.0f, 18.0f));
                                ImGui::sameLine(0.0f, 6.0f);
                            }
                        }
                    }

                    ImGui::pushID(ar.id);

                    if (renderLinkLabel(ar.name))
                    {
                        pushHistory();

                        navigateToArtist(ar.id);
                    }

                    ImGui::popID();
                    ++idx;
                }
            }

            // Album (clickable)
            String const& albumName = activeTrack.albumName.isEmpty() ? playbackAlbumName : activeTrack.albumName;
            String const& albumId = activeTrack.albumId.isEmpty() ? playbackAlbumId : activeTrack.albumId;

            if (!albumName.isEmpty())
            {
                if (renderLinkLabel(albumName) && !albumId.isEmpty() && !albumFetchInFlight)
                {
                    pushHistory();
                    activeAlbumId = albumId;
                    activeAlbum = {};
                    albumFetchInFlight = true;
                    fetchedAlbumTracksForId.removeAll();
                    albumFuture = std::async(
                        std::launch::async,
                        [this]()
                        {
                            {
                                auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                if (result.hasValue())
                                {
                                    activeAlbumTracks = std::move(result.getValue());
                                }
                            }
                            fetchedAlbumTracksForId = activeAlbumId;
                            albumFetchInFlight = false;
                        });
                    viewMode = ViewMode::Album;
                }
            }

            // Reuse Now Playing play/pause control + like icon
            {
                bool npIsPlaying = playbackIsPlaying && (!activeTrackId.isEmpty() && playbackTrackId == activeTrackId);
                ImVec2 btnSize(36.0f, 36.0f);
                bool clicked = renderRoundHoverButton(npIsPlaying ? "$(debug-pause)" : "$(play)", btnSize, npIsPlaying);
                if (clicked)
                {
                    std::thread([this, npIsPlaying]()
                                {
                                    if (npIsPlaying)
                                    {
                                        service->pausePlayback();
                                    }
                                    else
                                    {
                                        if (!activeTrackId.isEmpty())
                                        {
                                            service->playTrack(activeTrackId);
                                        }
                                    }
                                })
                        .detach();
                }

                // Heart button next to play/pause (same size and baseline alignment)
                ImGui::sameLine(0.0f, 8.0f);
                bool likedSong = false;
                if (!activeTrackId.isEmpty())
                {
                    ensureSavedForTrack(activeTrackId);

                    if (auto iter = savedTrackCache.find(activeTrackId); iter != savedTrackCache.end())
                        likedSong = iter->second;
                }
                if (renderRoundHoverButton(likedSong ? "$(heart-filled)" : "$(heart)", btnSize, likedSong))
                {
                    std::thread([this, likedSong]()
                                {
                                    bool ok = false;
                                    bool newState = !likedSong;
                                    if (likedSong)
                                    {
                                        ok = service->removeSavedTrack(activeTrackId);
                                        newState = false;
                                    }
                                    else
                                    {
                                        ok = service->saveTrack(activeTrackId);
                                        newState = true;
                                    }
                                    if (ok)
                                    {
                                        std::lock_guard<std::mutex> lock(savedMutex);
                                        savedTrackCache[activeTrackId] = newState;
                                    }
                                    else
                                    {
                                        ensureSavedForTrack(activeTrackId);
                                    }
                                })
                        .detach();
                }
            }
        }

        ImGui::endGroup();
        ImGui::separator();

        // Fill remaining available space
        if (ImGui::beginChild("Lyrics", ImVec2(0.0f, 0.0f), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
        {
            if (activeTrackLyrics.isEmpty())
            {
                ImGui::textDisabled(lyricsFetchInFlight ? "Loading lyrics..." : "No lyrics.");
            }
            else
            {
                int currentMs = playbackProgressMs;
                int currentIdx = -1;
                for (int i = 0; i < (int)activeTrackLyrics.getCount(); ++i)
                {
                    int start = activeTrackLyrics[i].startTimeMs;
                    int next = (i + 1 < (int)activeTrackLyrics.getCount()) ? activeTrackLyrics[i + 1].startTimeMs : (start + 6000);

                    if (currentMs >= start && currentMs < next)
                    {
                        currentIdx = i;
                        break;
                    }
                }

                for (int i = 0; i < (int)activeTrackLyrics.getCount(); ++i)
                {
                    bool isCur = (i == currentIdx);

                    if (isCur)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered));
                        ImGui::setWindowFontScale(1.1f);
                    }

                    ImGui::text(activeTrackLyrics[i].words);

                    if (isCur)
                    {
                        ImGui::setWindowFontScale(1.0f);
                        ImGui::popStyleColor();
                    }
                }
            }
        }

        ImGui::endChild();
    }

    void SpotifyView::update()
    {
        if (pendingExchange.valid())
        {
            auto status = pendingExchange.wait_for(std::chrono::milliseconds(0));
            if (status == std::future_status::ready)
            {
                bool ok = pendingExchange.get();

                authorizeUrl.removeAll();
                codeVerifier.removeAll();
                authState.removeAll();
                manualCodeInput.removeAll();

                if (auto* ns = MOSAIC_SERVICE(NotificationService))
                {
                    if (ok)
                    {
                        ns->showTemporarySuccess("Connected to Spotify", 3);
                    }
                    else
                    {
                        ns->showTemporaryError("Failed to connect to Spotify", 5);
                    }
                }
            }
        }

        // Clean up completed download futures to prevent memory accumulation
        downloadFutures.removeAllIf(
            [](std::future<void> const& future)
            {
                return future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
            });

        // Schedule New Releases fetch in background when visible
        if (service != nullptr && service->isConnected())
        {
            if (viewMode == ViewMode::NewReleases)
            {
                if (!newReleasesFetchRequested && !newReleasesFetchInFlight)
                {
                    newReleasesFetchInFlight = true;
                    newReleasesFuture = std::async(
                        std::launch::async,
                        [this]()
                        {
                            cachedNewReleases = service->getNewReleases(0, 24);
                            lastNewReleasesFetch = std::chrono::steady_clock::now();
                            newReleasesFetchInFlight = false;
                            newReleasesFetchRequested = true;
                        });
                }
            }
            else
            {
                newReleasesFetchRequested = false;
            }
        }
        // Poll playback state periodically when connected (feeds Now Playing)
        if (service != nullptr && service->isConnected())
        {
            auto now = std::chrono::steady_clock::now();
            bool expired = (lastPlaybackPoll.time_since_epoch().count() == 0) || (now - lastPlaybackPoll) > std::chrono::milliseconds(SpotifyService::networkThrottleMs);
            if (expired && !playbackFetchInFlight)
            {
                lastPlaybackPoll = now;
                playbackFetchInFlight = true;
                playbackFuture = std::async(
                    std::launch::async,
                    [this]()
                    {
                        auto state = service->getPlaybackState();
                        if (state.hasValue())
                        {
                            playbackIsPlaying = state->isPlaying;
                            playbackProgressMs = state->progressMs;
                            playbackDurationMs = state->durationMs;
                            playbackShuffle = state->shuffle;
                            playbackRepeatMode = state->repeatMode;
                            playbackTrackId = state->trackId;
                            playbackSongName = state->trackName;
                            playbackAlbumName = state->albumName;
                            playbackArtistNames = state->trackArtistNames;
                            playbackAlbumId = state->albumId;
                            playbackArtists = state->artists;

                            if (playbackImageUrl != state->trackImageUrl)
                            {
                                playbackImageUrl = state->trackImageUrl;
                                nowPlayingCoverUrl.removeAll();
                                nowPlayingCoverPath.removeAll();
                            }
                            playbackExternalUrl = state->trackExternalUrl;
                        }
                        playbackFetchInFlight = false;
                    });
            }
        }

        // Schedule devices list refresh periodically (cached)
        if (service != nullptr && service->isConnected())
        {
            auto now = std::chrono::steady_clock::now();
            bool expired = (lastDevicesPoll.time_since_epoch().count() == 0) || ((now - lastDevicesPoll) > std::chrono::seconds(5));
            if (expired && !devicesFetchInFlight)
            {
                devicesFetchInFlight = true;
                devicesFuture = std::async(
                    std::launch::async,
                    [this]()
                    {
                        devicesCache = service->getDevices();
                        lastDevicesPoll = std::chrono::steady_clock::now();
                        devicesFetchInFlight = false;
                    });
            }
        }

        // Schedule queue refresh periodically when connected and queue panel might be visible
        if (service != nullptr && service->isConnected())
        {
            auto now = std::chrono::steady_clock::now();
            bool expired = (lastQueueFetch.time_since_epoch().count() == 0) || ((now - lastQueueFetch) > std::chrono::milliseconds(queueTtlMs));
            if (expired && !queueFetchInFlight)
            {
                queueFetchInFlight = true;
                queueFuture = std::async(
                    std::launch::async,
                    [this]()
                    {
                        cachedQueue = service->getPlaybackQueue();
                        lastQueueFetch = std::chrono::steady_clock::now();
                        queueFetchInFlight = false;
                    });
            }
        }

        // Schedule library playlists refresh when connected and Library panel may be shown
        if (service != nullptr && service->isConnected())
        {
            auto now = std::chrono::steady_clock::now();
            bool expired = (lastLibraryFetch.time_since_epoch().count() == 0) || ((now - lastLibraryFetch) > std::chrono::seconds(libraryTtlSeconds));
            bool needsAny = cachedPlaylists.isEmpty() || cachedLibraryAlbums.isEmpty() || cachedLibraryArtists.isEmpty();
            if ((needsAny || expired) && !libraryFetchInFlight)
            {
                libraryFetchInFlight = true;
                libraryFuture = std::async(
                    std::launch::async,
                    [this]()
                    {
                        cachedPlaylists = service->getUserPlaylists(0, 50);
                        cachedLibraryAlbums = service->getSavedAlbums(0, 50);
                        cachedLibraryArtists = service->getFollowedArtists(0, 50);
                        lastLibraryFetch = std::chrono::steady_clock::now();
                        libraryFetchInFlight = false;
                    });
            }
        }

        // Persist state occasionally
        String sig = computeStateSignature();
        if (sig != lastPersistedSignature)
        {
            persistCurrentView();
            lastPersistedSignature = sig;
        }
    }

    void SpotifyView::startAuthorization()
    {
        if (!service)
        {
            return;
        }

        SpotifyService::AuthorizationRequest request;
        if (!service->beginAuthorization(request))
        {
            return;
        }

        authorizeUrl = request.authorizeUrl;
        codeVerifier = request.codeVerifier;
        authState = request.state;

        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            systemService->openUrl(authorizeUrl);
        }

        if (auto* ns = MOSAIC_SERVICE(NotificationService))
        {
            ns->showTemporaryInfo("Authorize Mosaic in your browser...", 3);
        }
    }

    void SpotifyView::renderToolBar()
    {
        if (service == nullptr || !service->isConnected())
        {
            if (ImGui::button("$(sign-in) Connect"))
            {
                startAuthorization();
            }

            return;
        }

        auto user = service->getCurrentUser();
        String label = user.displayName.isEmpty() ? String("Account") : user.displayName;
        if (!user.product.isEmpty() && user.product == "premium")
        {
            label = String("\xF0\x9F\x8C\x9F ") + label;
        }

        ImGuiStyle& st = ImGui::getStyle();
        float const framePad = st.FramePadding.x;
        float const spacingWidth = st.ItemSpacing.x;
        float const topY = ImGui::getCursorPosY();
        float labelW = ImGui::measureText(label).x + framePad * 2.0f + (user.imageUrl.isEmpty() ? 0.0f : (18.0f + spacingWidth)) + framePad; // extra pad for dropdown

        String const viewsLabel = "\xF0\x9F\x91\x81 Views"; // "👁 Views" in UTF-8
        float const viewsW = ImGui::measureText(viewsLabel).x + framePad * 2.0f;
        float const rightStart = ImGui::getWindowSize().x - st.WindowPadding.x - labelW - st.ItemSpacing.x - viewsW;

        bool canGoBack = hasHistory();
        if (canGoBack)
        {
            if (ImGui::button("$(arrow-left) Back"))
            {
                if (hasHistory())
                {
                    HistoryFrame f = history.back();
                    history.removeLast();

                    viewMode = f.viewMode;
                    searchKind = f.searchKind;

                    switch (f.viewMode)
                    {
                        case ViewMode::SearchResults:
                            searchQuery = f.context;
                            break;
                        case ViewMode::Artist:
                            activeArtistId = f.context;
                            break;
                        case ViewMode::Album:
                            activeAlbumId = f.context;
                            break;
                        case ViewMode::Track:
                            activeTrackId = f.context;
                            break;
                        case ViewMode::Playlist:
                            activePlaylistId = f.context;
                            break;
                        default:
                            break;
                    }
                }
            }

            ImGui::sameLine();
        }

        if (ImGui::button("New Releases"))
        {
            viewMode = ViewMode::NewReleases;
        }
        ImGui::sameLine();

        float searchWidth = 260.0f;
        ImGui::setNextItemWidth(searchWidth);
        bool changed = searchBox.render(
            "##spotifySearch",
            searchQuery,
            "Search albums...",
            searchWidth,
            [this]()
            {
                lastSearchEdit = std::chrono::steady_clock::now();
            });
        if (changed)
        {
            lastSearchEdit = std::chrono::steady_clock::now();
        }
        ImGui::sameLine();

        // Search type selector
        int kindIdx = 0;
        switch (searchKind)
        {
            case SearchKind::Artists:
                kindIdx = 0;
                break;
            case SearchKind::Albums:
                kindIdx = 1;
                break;
            case SearchKind::Tracks:
                kindIdx = 2;
                break;
        }

        ImGui::setNextItemWidth(140.0f);
        if (ImGui::combo("##spotifySearchKind", &kindIdx, {"Artists", "Albums", "Songs"}))
        {
            SearchKind newKind = SearchKind::Artists;
            if (kindIdx == 0)
            {
                newKind = SearchKind::Artists;
            }
            else if (kindIdx == 1)
            {
                newKind = SearchKind::Albums;
            }
            else
            {
                newKind = SearchKind::Tracks;
            }

            if (newKind != searchKind)
            {
                searchKind = newKind;
                lastIssuedSearchQuery.removeAll();
            }
        }

        if (!searchInFlight && !searchQuery.isEmpty())
        {
            auto now = std::chrono::steady_clock::now();
            if (lastSearchEdit.time_since_epoch().count() != 0 && (now - lastSearchEdit) > std::chrono::milliseconds(350))
            {
                if (searchQuery != lastIssuedSearchQuery)
                {
                    lastIssuedSearchQuery = searchQuery;
                    searchInFlight = true;
                    searchFuture = std::async(
                        std::launch::async,
                        [this]()
                        {
                            switch (searchKind)
                            {
                                case SearchKind::Artists:
                                    searchArtists = service->searchArtists(searchQuery, 0, 24);
                                    viewMode = ViewMode::SearchResults;
                                    break;
                                case SearchKind::Albums:
                                    searchAlbums = service->searchAlbums(searchQuery, 0, 24);
                                    viewMode = ViewMode::SearchResults;
                                    break;
                                case SearchKind::Tracks:
                                    searchTracks = service->searchTracks(searchQuery, 0, 24);
                                    viewMode = ViewMode::SearchResults;
                                    break;
                            }

                            searchInFlight = false;
                        });
                }
            }
        }
        ImGui::sameLine();

        renderLocalViewsButton();
        ImGui::sameLine();

        ImGui::setCursorPos(ImVec2(std::max(st.WindowPadding.x, rightStart), topY));

        static UI::DropdownButton accountButton;
        accountButton.render(
            "##SpotifyAccountMenu",
            [this, &user, &label]() -> bool
            {
                if (!user.imageUrl.isEmpty() && imageCacheService != nullptr)
                {
                    if (ensureProfileAvatarFor(user.imageUrl))
                    {
                        if (CachedImage const* image = imageCacheService->getImage(profileAvatarPath); image && image->textureId != 0)
                        {
                            ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(18.0f, 18.0f));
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

                    if (auto* ns = MOSAIC_SERVICE(NotificationService))
                    {
                        ns->showTemporaryInfo("Disconnected from Spotify", 3);
                    }
                }
            });
    }

    void SpotifyView::renderStatusBar()
    {
        if (service == nullptr || !service->isConnected())
        {
            if (!authorizeUrl.isEmpty())
            {
                ImGui::textDisabled("Waiting for authorization in browser...");
            }
            else
            {
                ImGui::textDisabled("Disconnected");
            }

            return;
        }

        ImGui::textDisabled("Connected");
        ImGui::sameLine();

        ImGui::separatorVertical();
        ImGui::sameLine();

        int volume = 0;
        // Prefer immediate UI volume after a recent set to avoid flicker
        auto nowVol = std::chrono::steady_clock::now();
        bool useUiVol = (lastVolumeSet.time_since_epoch().count() != 0) && ((nowVol - lastVolumeSet) < std::chrono::milliseconds(800));
        if (useUiVol && uiVolume >= 0)
        {
            volume = uiVolume;
        }
        else
        {
            bool haveDeviceVolume = false;

            for (auto const& d : devicesCache)
            {
                if (d.isActive && d.volumePercent >= 0)
                {
                    volume = d.volumePercent;
                    haveDeviceVolume = true;
                    break;
                }
            }

            if (!haveDeviceVolume && !volumeSliderActive)
            {
                SpotifyService::PlaybackState cachedPlayback{};
                if (service->tryGetCachedPlaybackState(cachedPlayback) && cachedPlayback.volumePercent >= 0)
                {
                    volume = cachedPlayback.volumePercent;
                }
            }
        }

        static int lastNonZeroVol = 50;
        bool muted = (volume == 0);

        if (ImGui::button(muted ? "$(mute)" : "$(unmute)"))
        {
            if (muted)
            {
                int targetVolume = (lastNonZeroVol > 0 ? lastNonZeroVol : 50);
                auto nowSet = std::chrono::steady_clock::now();
                bool canCall = (lastVolumeServiceSet.time_since_epoch().count() == 0) || ((nowSet - lastVolumeServiceSet) > std::chrono::milliseconds(SpotifyService::networkThrottleMs));
                if (canCall)
                {
                    service->setVolume(targetVolume);
                    lastVolumeServiceSet = nowSet;
                }
                volume = targetVolume;
                uiVolume = targetVolume;
                lastVolumeSet = std::chrono::steady_clock::now();
                for (auto& d : devicesCache)
                {
                    if (d.isActive)
                    {
                        d.volumePercent = targetVolume;
                        break;
                    }
                }
            }
            else
            {
                lastNonZeroVol = volume;
                auto nowSet = std::chrono::steady_clock::now();
                bool canCall = (lastVolumeServiceSet.time_since_epoch().count() == 0) || ((nowSet - lastVolumeServiceSet) > std::chrono::milliseconds(SpotifyService::networkThrottleMs));
                if (canCall)
                {
                    service->setVolume(0);
                    lastVolumeServiceSet = nowSet;
                }
                volume = 0;
                uiVolume = 0;
                lastVolumeSet = std::chrono::steady_clock::now();
                for (auto& d : devicesCache)
                {
                    if (d.isActive)
                    {
                        d.volumePercent = 0;
                        break;
                    }
                }
            }
        }
        ImGui::sameLine();

        float volumeFloat = (float)volume;
        ImGui::setNextItemWidth(140.0f);
        {
            float frac = std::clamp(volumeFloat / 100.0f, 0.0f, 1.0f);
            bool hovered = false;
            bool sliderNowActive = false;
            float widthPx = 140.0f;
            float barH = 4.0f;
            float thumbR = 6.0f;
            float hitH = std::max(barH, thumbR * 2.0f + 2.0f);
            float baseY = ImGui::getCursorPosY();
            float lineH = ImGui::getFrameHeight();
            float yAlign = baseY + std::max(0.0f, (lineH - hitH) * 0.5f);
            ImGui::setCursorPosY(yAlign);
            drawNowPlayingStyleSlider("##spotifyVolNP", widthPx, barH, thumbR, frac, hovered, sliderNowActive);
            if (sliderNowActive)
            {
                volumeFloat = frac * 100.0f;
            }

            if (sliderNowActive)
            {
                volumeSliderActive = true;
            }
            bool volumeChanged = sliderNowActive;
            if (volumeChanged)
            {
                int volInt = (int)volumeFloat;
                if (volInt > 0)
                {
                    lastNonZeroVol = volInt;
                }
                volume = volInt;
                uiVolume = volInt;
                lastVolumeSet = std::chrono::steady_clock::now();
                for (auto& d : devicesCache)
                {
                    if (d.isActive)
                    {
                        d.volumePercent = volInt;
                        break;
                    }
                }
            }

            if (volumeSliderActive && !sliderNowActive)
            {
                volumeSliderActive = false;
                int commitVol = (int)volumeFloat;
                volumeSetFuture = std::async(
                    std::launch::async,
                    [this, commitVol]()
                    {
                        service->setVolume(commitVol);
                    });
            }
        }
        ImGui::sameLine();

        String deviceName;
        for (auto const& d : devicesCache)
        {
            if (d.isActive)
            {
                deviceName = d.name;
                break;
            }
        }

        if (deviceName.isEmpty())
        {
            deviceName = "Device";
        }

        if (ImGui::button(deviceName))
        {
            ImGui::openPopup("##spotify_devices_popup");
        }

        if (ImGui::beginPopup("##spotify_devices_popup"))
        {
            for (int i = 0; i < (int)devicesCache.getCount(); ++i)
            {
                auto const& device = devicesCache[i];
                bool disabled = device.isRestricted;
                if (disabled)
                {
                    ImGui::beginDisabled();
                }

                ImGui::pushID(i);
                bool chosen = ImGui::menuItem(device.name, device.isActive ? "Current" : "");
                ImGui::popID();
                if (chosen)
                {
                    std::thread([this, id = device.id]()
                                {
                                    service->transferPlayback(id, true);
                                })
                        .detach();
                }

                if (disabled)
                {
                    ImGui::endDisabled();
                }
            }

            ImGui::endPopup();
        }
    }

    void SpotifyView::persistCurrentView()
    {
        ExtensionSettings::set("view/state/viewMode", (int)viewMode);
        ExtensionSettings::set("view/state/searchKind", (int)searchKind);
        ExtensionSettings::set("view/state/searchQuery", searchQuery);
        ExtensionSettings::set("view/state/artistId", activeArtistId);
        ExtensionSettings::set("view/state/albumId", activeAlbumId);
        ExtensionSettings::set("view/state/trackId", activeTrackId);
    }

    void SpotifyView::restoreLastView()
    {
        int viewModeInt = ExtensionSettings::get<int>("view/state/viewMode");
        int searchKindInt = ExtensionSettings::get<int>("view/state/searchKind");

        String searchQueryStr = ExtensionSettings::get<String>("view/state/searchQuery");
        String artistIdStr = ExtensionSettings::get<String>("view/state/artistId");
        String albumIdStr = ExtensionSettings::get<String>("view/state/albumId");
        String trackIdStr = ExtensionSettings::get<String>("view/state/trackId");

        if (viewModeInt >= (int)ViewMode::NewReleases && viewModeInt <= (int)ViewMode::Playlist)
        {
            viewMode = (ViewMode)viewModeInt;
        }

        if (searchKindInt >= (int)SearchKind::Albums && searchKindInt <= (int)SearchKind::Tracks)
        {
            searchKind = (SearchKind)searchKindInt;
        }

        searchQuery = searchQueryStr;
        activeArtistId = artistIdStr;
        activeAlbumId = albumIdStr;
        activeTrackId = trackIdStr;

        lastPersistedSignature = computeStateSignature();
    }

    void SpotifyView::renderContent()
    {
        if (service == nullptr || !service->isConnected())
        {
            return;
        }

        renderLocalDockspaceAndPanels();
    }

    void SpotifyView::onKeyPressed(int key, int mods)
    {
        if (service == nullptr || !service->isConnected())
        {
            return;
        }
        bool cmd = (mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER)) != 0;
        switch (key)
        {
            case ' ': // Space toggles play/pause
            {
                if (playbackIsPlaying)
                {
                    std::thread([this]()
                                {
                                    service->pausePlayback();
                                })
                        .detach();
                }
                else
                {
                    std::thread([this]()
                                {
                                    service->resumePlayback();
                                })
                        .detach();
                }
                break;
            }
            case GLFW_KEY_LEFT:
            {
                if (cmd)
                {
                    std::thread([this]()
                                {
                                    service->previousTrack();
                                })
                        .detach();
                }
                break;
            }
            case GLFW_KEY_RIGHT:
            {
                if (cmd)
                {
                    std::thread([this]()
                                {
                                    service->nextTrack();
                                })
                        .detach();
                }
                break;
            }
            case GLFW_KEY_UP:
            {
                if (cmd)
                {
                    int cur = 0;
                    SpotifyService::PlaybackState cached{};

                    if (service->tryGetCachedPlaybackState(cached) && cached.volumePercent >= 0)
                    {
                        cur = cached.volumePercent;
                    }
                    int target = std::min(100, cur + 5);
                    std::thread([this, target]()
                                {
                                    service->setVolume(target);
                                })
                        .detach();
                }
                break;
            }
            case GLFW_KEY_DOWN:
            {
                if (cmd)
                {
                    int cur = 0;
                    SpotifyService::PlaybackState cached{};

                    if (service->tryGetCachedPlaybackState(cached) && cached.volumePercent >= 0)
                    {
                        cur = cached.volumePercent;
                    }
                    int target = std::max(0, cur - 5);
                    std::thread([this, target]()
                                {
                                    service->setVolume(target);
                                })
                        .detach();
                }
                break;
            }
            default:
                break;
        }
    }

    void SpotifyView::forcePlaybackRefresh()
    {
        lastPlaybackPoll = std::chrono::steady_clock::time_point{};
    }

    bool SpotifyView::ensureProfileAvatarFor(String const& url)
    {
        if (currentAvatarUrl == url && !profileAvatarPath.isEmpty())
        {
            return true;
        }

        Mosaic::Path avatarsDir = Mosaic::Path(systemService->getAppDataDirectory("Mosaic")) / String(MOSAIC_EXTENSION_NAME) / ".cache" / "profile";
        FileUtilities::createDirectories(avatarsDir);
        std::hash<String> hasher;
        size_t const h = hasher(url);
        profileAvatarPath = (avatarsDir / (String("avatar_") + StringUtilities::toString(h) + ".png")).string();
        if (FileUtilities::exists(Mosaic::Path(profileAvatarPath)))
        {
            currentAvatarUrl = url;
            return true;
        }
        // Async download
        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this, url]()
            {
                Network::HttpClient httpClient("");
                auto resp = httpClient.getRequest(url);
                if (!resp.isSuccess() || resp.body.isEmpty())
                {
                    return;
                }
                FileUtilities::ensureParentDirectory(Mosaic::Path(profileAvatarPath));
                std::ofstream out(std::string(profileAvatarPath), std::ios::binary);
                if (!out.is_open())
                {
                    return;
                }
                out.write(resp.body.asPointer(), static_cast<std::streamsize>(resp.body.getCount()));
                out.close();
            }));
        currentAvatarUrl = url;
        return false;
    }

    bool SpotifyView::ensureImageFor(String const& url, int width, int height, String& outPath)
    {
        String key = url + String("?") + StringUtilities::toString(width) + "x" + StringUtilities::toString(height);

        auto iter = imageCache.find(key);
        if (iter != imageCache.end())
        {
            outPath = iter->second;
            return true;
        }

        Mosaic::Path imagesDir = Mosaic::Path(systemService->getAppDataDirectory("Mosaic")) / String(MOSAIC_EXTENSION_NAME) / ".cache";
        FileUtilities::createDirectories(imagesDir);
        std::hash<String> hasher;
        size_t const h = hasher(key);
        String filePath = (imagesDir / (StringUtilities::toString(h) + ".png")).string();

        if (FileUtilities::exists(Mosaic::Path(filePath)))
        {
            outPath = filePath;
            imageCache[key] = filePath;
            return true;
        }

        {
            std::lock_guard<std::mutex> lock(imageMutex);

            if (imageInFlight.find(key) != imageInFlight.end())
            {
                return false;
            }

            imageInFlight.insert(key);
        }

        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this, url, filePath, key]()
            {
                Network::HttpClient client("");
                auto resp = client.getRequest(url);

                if (!resp.isSuccess() || resp.body.isEmpty())
                {
                    std::lock_guard<std::mutex> lock(imageMutex);
                    imageInFlight.remove(key);
                    return;
                }

                FileUtilities::ensureParentDirectory(Mosaic::Path(filePath));
                std::ofstream out(std::string(filePath), std::ios::binary);
                if (!out.is_open())
                {
                    std::lock_guard<std::mutex> lock(imageMutex);
                    imageInFlight.remove(key);
                    return;
                }

                out.write(resp.body.asPointer(), static_cast<std::streamsize>(resp.body.getCount()));
                out.close();
                {
                    std::lock_guard<std::mutex> lock(imageMutex);
                    imageInFlight.remove(key);
                }
            }));

        return false;
    }

    void SpotifyView::renderNowPlayingPanel()
    {
        // Use cached snapshot from update() to avoid per-frame HTTP
        if (playbackSongName.isEmpty() && playbackDurationMs == 0 && !playbackIsPlaying)
        {
            ImGui::textDisabled("No playback");
            return;
        }

        // Image first (top) - stretch to full width, preserve aspect (album art is square)
        if (!playbackImageUrl.isEmpty() && imageCacheService != nullptr)
        {
            float availW = std::max(0.0f, ImGui::getContentSize().x);
            int target = (int)std::min<float>(availW, (float)kNowPlayingCoverMaxPx);
            int iw = std::max(1, target);
            int ih = iw; // square cover

            // Cache cover path for current URL; don'track re-download on resize
            if (nowPlayingCoverUrl != playbackImageUrl || nowPlayingCoverPath.isEmpty())
            {
                String imagePath;
                if (ensureImageFor(playbackImageUrl, iw, ih, imagePath))
                {
                    nowPlayingCoverUrl = playbackImageUrl;
                    nowPlayingCoverPath = imagePath;
                }
            }

            if (!nowPlayingCoverPath.isEmpty())
            {
                if (auto const* image = imageCacheService->getImage(nowPlayingCoverPath); (image != nullptr) && image->textureId != 0)
                {
                    float padX = std::max(0.0f, (availW - (float)iw) * 0.5f);

                    if (padX > 0.0f)
                    {
                        ImGui::setCursorPosX(ImGui::getCursorPosX() + padX);
                    }
                    ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2((float)iw, (float)ih));
                }
            }
        }

        // Title (larger), then artists
        ImGui::setWindowFontScale(1.2f);
        {
            ImVec2 posStart = ImGui::getCursorScreenPos();
            ImGui::text(playbackSongName.isEmpty() ? "Unknown" : playbackSongName);
            ImVec2 posAfter = ImGui::getCursorScreenPos();
            ImVec2 size = ImGui::GetItemRectSize();
            ImGui::setCursorScreenPos(posStart);
            ImGui::invisibleButton("##np_track_link", size);
            bool hovered = ImGui::isItemHovered();
            bool clicked = ImGui::isItemClicked();

            if (hovered)
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                ImDrawList* draw = ImGui::GetWindowDrawList();
                float y = posStart.y + size.y;
                draw->AddLine(ImVec2(posStart.x, y), ImVec2(posStart.x + size.x, y), ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered)));
            }
            ImGui::setCursorScreenPos(posAfter);
            if (clicked && !playbackTrackId.isEmpty())
            {
                pushHistory();
                activeTrackId = playbackTrackId;
                activeTrack = {};
                viewMode = ViewMode::Track;
            }
        }

        ImGui::setWindowFontScale(1.0f);
        // Clickable album and artists in Now Playing summary
        if (!playbackSongName.isEmpty())
        {
            // Album link (if available)
            if (!playbackAlbumName.isEmpty())
            {
                if (renderLinkLabel(playbackAlbumName))
                {
                    if (!playbackAlbumId.isEmpty() && !albumFetchInFlight)
                    {
                        pushHistory();
                        activeAlbumId = playbackAlbumId;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async, [this]()
                            {
                                {
                                    auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                    if (result.hasValue())
                                    {
                                        activeAlbumTracks = std::move(result.getValue());
                                    }
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });

                        viewMode = ViewMode::Album;
                    }
                }
            }

            // Artists list (clickable)
            if (!playbackArtists.isEmpty())
            {
                int idx = 0;
                for (auto const& ar : playbackArtists)
                {
                    if (idx > 0)
                    {
                        ImGui::sameLine(0.0f, 4.0f);
                        ImGui::textDisabled(",");
                        ImGui::sameLine(0.0f, 4.0f);
                    }

                    ImGui::pushID(ar.id);

                    if (renderLinkLabel(ar.name))
                    {
                        navigateToArtist(ar.id);
                    }
                    ImGui::popID();
                    ++idx;
                }
            }
        }

        // Progress bar with hover thumb (circle)
        int dur = std::max(1, playbackDurationMs);
        float prog = dur > 0 ? (float)playbackProgressMs / (float)dur : 0.0f;
        bool hoveredSlider = false;
        bool activeSlider = false;
        float widthPx = ImGui::getContentSize().x;
        float barH = 4.0f;
        float thumbR = 6.0f;
        drawNowPlayingStyleSlider("##np_progress", widthPx, barH, thumbR, prog, hoveredSlider, activeSlider);

        if (activeSlider)
        {
            int pos = (int)std::llround(prog * (double)dur);
            if (pos >= dur)
            {
                pos = dur - 1;
            }

            if (pos < 0)
            {
                pos = 0;
            }

            playbackProgressMs = pos;
            std::thread([this, pos]()
                        {
                            service->seekPlayback(pos);
                        })
                .detach();
        }

        // Time labels under slider (left: current, right: total)
        auto formatTime = [](int ms) -> String
        {
            if (ms < 0)
            {
                ms = 0;
            }

            int totalSec = ms / 1000;
            int minutes = totalSec / 60;
            int seconds = totalSec % 60;
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d:%02d", minutes, seconds);
            return String(buf);
        };

        String left = formatTime((int)(prog * dur));
        String right = formatTime(dur);
        float rightW = ImGui::measureText(right).x;

        ImGui::textDisabled(left);
        ImGui::sameLine();

        ImGui::setCursorPosX(ImGui::getCursorPosX() + std::max(0.0f, ImGui::getContentSize().x - rightW));
        ImGui::textDisabled(right);

        // Controls row: optionally show [shuffle] prev | play/pause | next [repeat]
        bool isPlaying = playbackIsPlaying;
        float totalW = ImGui::getContentSize().x;
        float spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float buttonSpacing = spacingWidth * 0.5f;
        bool showEdges = (totalW >= (5.0f * 40.0f + 4.0f * buttonSpacing));
        int numButtons = showEdges ? 5 : 3;
        float slotW = (totalW - buttonSpacing * (numButtons - 1)) / (float)numButtons;
        float d = std::min(slotW, 40.0f);
        ImVec2 square(d, d);

        float startX = ImGui::getCursorPosX();
        float y = ImGui::getCursorPosY();

        auto placeButton = [&](int idx, StringView label, bool round, bool active, StringView overlay, auto onClick, StringView tooltip)
        {
            float baseX = startX + idx * (slotW + buttonSpacing);
            ImGui::setCursorPos(ImVec2(baseX + (slotW - d) * 0.5f, y));

            bool clicked = renderRoundHoverButton(String(label), square, active);

            if (active && !overlay.isEmpty())
            {
                ImVec2 min = ImGui::GetItemRectMin();
                ImVec2 max = ImGui::GetItemRectMax();
                ImVec2 center = ImVec2((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);

                ImGui::DrawContext draw = ImGui::getWindowDrawContext();
                ImVec2 ts = ImGui::measureText(overlay);
                ImVec2 pos = ImVec2(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f);
                draw.addText(pos, ImGui::getColorU32(ImGui::Color::Text), overlay);
            }

            if (ImGui::isItemHovered() && !tooltip.isEmpty())
            {
                ImGui::setTooltip(tooltip);
            }

            if (clicked)
            {
                onClick();
            }
        };

        int col = 0;
        if (showEdges)
        {
            placeButton(
                col++, "$(versions)", false, playbackShuffle, "", [&, this]()
                {
                    bool nextShuffle = !playbackShuffle;
                    playbackShuffle = nextShuffle;
                    std::thread([this, nextShuffle]()
                                {
                                    service->setShuffle(nextShuffle);
                                    forcePlaybackRefresh();
                                })
                        .detach();
                },
                "Shuffle");
        }

        placeButton(col++, "$(debug-step-back)", false, false, "", [this]()
                    {
                        std::thread([this]()
                                    {
                                        // If we're >3s into the song, restart; else go to previous
                                        int pos = playbackProgressMs;
                                        if (pos > 3000)
                                        {
                                            service->seekPlayback(0);
                                        }
                                        else
                                        {
                                            service->previousTrack();
                                        }
                                        forcePlaybackRefresh();
                                    })
                            .detach();
                    },
                    "Previous");

        placeButton(col++, isPlaying ? "$(debug-pause)" : "$(play)", true, false, "", [this, isPlaying]()
                    {
                        std::thread([this, isPlaying]()
                                    {
                                        if (isPlaying)
                                        {
                                            service->pausePlayback();
                                        }
                                        else
                                        {
                                            service->resumePlayback();
                                        }
                                        forcePlaybackRefresh();
                                    })
                            .detach();
                    },
                    isPlaying ? "Pause" : "Play");

        placeButton(col++, "$(debug-step-over)", false, false, "", [this]()
                    {
                        if (!cachedQueue.next.isEmpty())
                        {
                            jumpToQueuedTrack(cachedQueue.next[0].id);
                        }
                        else
                        {
                            std::thread([this]()
                                        {
                                            service->nextTrack();
                                            forcePlaybackRefresh();
                                        })
                                .detach();
                        }
                    },
                    "Next");

        if (showEdges)
        {
            bool repActive = (playbackRepeatMode != "off");
            const char* overlay = (playbackRepeatMode == "track") ? "1" : "";
            String repIcon = "$(debug-restart)";
            String tip = String("Repeat: ") + playbackRepeatMode;
            placeButton(col++, repIcon, false, repActive, overlay, [this]()
                        {
                            String nextMode = playbackRepeatMode;

                            if (nextMode == "off")
                            {
                                nextMode = "context";
                            }
                            else if (nextMode == "context")
                            {
                                nextMode = "track";
                            }
                            else
                            {
                                nextMode = "off";
                            }

                            playbackRepeatMode = nextMode;
                            std::thread([this, nextMode]()
                                        {
                                            service->setRepeat(nextMode);
                                        })
                                .detach();
                        },
                        tip);
        }
    }

    void SpotifyView::renderQueuePanel()
    {
        if (service == nullptr || !service->isConnected())
        {
            ImGui::textDisabled("Disconnected");
            return;
        }

        // Scheduling moved to update(); render uses cachedQueue
        auto renderRow = [this](SpotifyService::Track const& track, bool emphasized)
        {
            float const imageSize = 48.0f;
            String artUrl;
            if (ensureAlbumArtUrl(track.albumId, artUrl) && imageCacheService != nullptr)
            {
                String imagePath;
                if (ensureImageFor(artUrl, (int)imageSize, (int)imageSize, imagePath))
                {
                    if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                    {
                        ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(imageSize, imageSize));

                        // Overlay play/pause icon on hover (no background)
                        ImVec2 min = ImGui::GetItemRectMin();
                        ImVec2 max = ImGui::GetItemRectMax();
                        bool hovered = ImGui::isItemHovered();

                        if (hovered)
                        {
                            bool isCurrent = (!playbackTrackId.isEmpty() && playbackTrackId == track.id);
                            String icon = (isCurrent && playbackIsPlaying) ? String("$(debug-pause)") : String("$(play)");
                            ImGui::DrawContext draw = ImGui::getWindowDrawContext();

                            ImVec2 ts = ImGui::measureText(icon);
                            ImVec2 pos = ImVec2((min.x + max.x - ts.x) * 0.5f, (min.y + max.y - ts.y) * 0.5f);
                            draw.addText(pos, ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::Text)), icon);

                            if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                            {
                                if (!(isCurrent && playbackIsPlaying))
                                {
                                    if (jumpToQueuedTrack(track.id))
                                    {
                                        return;
                                    }
                                }

                                if (isCurrent && playbackIsPlaying)
                                {
                                    std::thread([this]()
                                                {
                                                    service->pausePlayback();
                                                })
                                        .detach();
                                }
                            }
                        }
                    }
                    else
                    {
                        ImGui::dummy(ImVec2(imageSize, imageSize));
                    }
                }
                else
                {
                    ImGui::dummy(ImVec2(imageSize, imageSize));
                }
            }
            else
            {
                ImGui::dummy(ImVec2(imageSize, imageSize));
            }
            ImGui::sameLine();

            ImGui::beginGroup();

            bool trackClicked = false;
            if (emphasized)
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::Accent());
                trackClicked = renderLinkLabel(track.name);
                ImGui::popStyleColor();
            }
            else
            {
                trackClicked = renderLinkLabel(track.name);
            }

            if (trackClicked && !track.id.isEmpty())
            {
                navigateToTrack(track);
            }

            if (!track.artistNames.isEmpty())
            {
                String first = track.artistNames;
                // Extract first artist name before comma
                for (usize i = 0; i < first.getCount(); ++i)
                {
                    if (first[i] == ',')
                    {
                        first = first.substring(0, (int)i);
                        break;
                    }
                }

                if (renderLinkLabel(first))
                {
                    navigateToArtistByName(first);
                }
            }

            ImGui::endGroup();
        };

        ImGui::setWindowFontScale(1.3f);
        ImGui::text("Now playing");
        ImGui::setWindowFontScale(1.0f);

        if (cachedQueue.hasCurrent)
        {
            renderRow(cachedQueue.current, true);
        }
        else
        {
            ImGui::textDisabled("Nothing playing");
        }

        if (cachedQueue.next.isEmpty())
        {
            return;
        }

        ImGui::separator();

        ImGui::setWindowFontScale(1.2f);
        ImGui::textFormat("Next from: {}", cachedQueue.current.albumName);
        ImGui::setWindowFontScale(1.0f);

        String lastRenderedId;
        for (size_t i = 0; i < (size_t)cachedQueue.next.getCount(); ++i)
        {
            auto const& track = cachedQueue.next[i];
            if (!lastRenderedId.isEmpty() && track.id == lastRenderedId)
            {
                continue;
            }

            lastRenderedId = track.id;
            renderRow(track, false);
        }
    }

    void SpotifyView::renderLibraryPanel()
    {
        if (service == nullptr || !service->isConnected())
        {
            ImGui::textDisabled("Disconnected");
            return;
        }

        ImGui::beginGroup();
        {
            ImGui::textDisabled("Show");
            ImGui::sameLine(0.0f, 6.0f);
            ImGui::setNextItemWidth(160.0f);
            String libLabel = toString(libraryKind);
            const char* current = libLabel.asPointer();
            if (ImGui::beginCombo("##libraryKind", current))
            {
                if (ImGui::selectable("Playlists", libraryKind == LibraryKind::Playlists))
                {
                    libraryKind = LibraryKind::Playlists;
                }
                if (ImGui::selectable("Artists", libraryKind == LibraryKind::Artists))
                {
                    libraryKind = LibraryKind::Artists;
                }
                if (ImGui::selectable("Albums", libraryKind == LibraryKind::Albums))
                {
                    libraryKind = LibraryKind::Albums;
                }

                ImGui::endCombo();
            }
        }
        ImGui::endGroup();

        float const cardWidth = 180.0f;
        float const cardHeight = 180.0f;
        float const spacingWidth = ImGui::getStyle().ItemSpacing.x;
        float const contentWidth = ImGui::getContentSize().x;
        int perRow = (int)std::max(1.0f, std::floor((contentWidth + spacingWidth) / (cardWidth + spacingWidth)));
        int col = 0;

        if (libraryKind == LibraryKind::Playlists)
        {
            if (cachedPlaylists.isEmpty())
            {
                ImGui::textDisabled("No playlists.");
                return;
            }

            // Inject a synthetic "Liked Songs" entry as the first item
            {
                Mosaic::Spotify::SpotifyService::Playlist liked;
                liked.id = "__liked_songs__";
                liked.name = "Liked Songs";
                liked.ownerName = "You";

                if (col > 0)
                {
                    ImGui::sameLine(0.0f, spacingWidth);
                }

                drawCard(
                    liked.id,
                    String("https://misc.scdn.co/liked-songs/liked-songs-300.jpg"),
                    cardWidth,
                    cardHeight,
                    liked.name,
                    liked.ownerName,
                    true,
                    true,
                    true,
                    0.0f,
                    [this]()
                    {
                        pushHistory();
                        activePlaylistId = "__liked_songs__";
                        activePlaylistName = "Liked Songs";
                        viewMode = ViewMode::Playlist;
                        activePlaylistTracks.removeAll();
                        playlistOffset = 0;
                        playlistPageSize = 50;
                        playlistHasMore = true;
                        resetPlaylistScrollPending = true;
                        playlistTracksFetchInFlight = true;
                        fetchedPlaylistTracksForId.removeAll();
                        downloadFutures.appendMake(std::async(std::launch::async, [this]()
                                                               {
                                                                   activePlaylistTracks = service->getSavedTracks(playlistOffset, playlistPageSize);
                                                                   int total = service->getSavedTracksTotal();
                                                                   playlistHasMore = (total < 0) ? (activePlaylistTracks.getCount() >= playlistPageSize)
                                                                                                 : (playlistOffset + (int)activePlaylistTracks.getCount() < total);
                                                                   playlistOffset += static_cast<int>(activePlaylistTracks.getCount());
                                                                   fetchedPlaylistTracksForId = activePlaylistId;
                                                                   playlistTracksFetchInFlight = false;
                                                               }));
                    },
                    [this]()
                    {
                        pushHistory();
                        activePlaylistId = "__liked_songs__";
                        activePlaylistName = "Liked Songs";
                        viewMode = ViewMode::Playlist;
                        activePlaylistTracks.removeAll();
                        playlistOffset = 0;
                        playlistPageSize = 50;
                        playlistHasMore = true;
                        resetPlaylistScrollPending = true;
                        playlistTracksFetchInFlight = true;
                        fetchedPlaylistTracksForId.removeAll();
                        downloadFutures.appendMake(std::async(std::launch::async, [this]()
                                                               {
                                                                   activePlaylistTracks = service->getSavedTracks(playlistOffset, playlistPageSize);
                                                                   int total = service->getSavedTracksTotal();
                                                                   playlistHasMore = (total < 0) ? (activePlaylistTracks.getCount() >= playlistPageSize)
                                                                                                 : (playlistOffset + (int)activePlaylistTracks.getCount() < total);
                                                                   playlistOffset += static_cast<int>(activePlaylistTracks.getCount());
                                                                   fetchedPlaylistTracksForId = activePlaylistId;
                                                                   playlistTracksFetchInFlight = false;
                                                               }));
                    });
                col = (col + 1) % perRow;
            }

            for (auto const& p : cachedPlaylists)
            {
                if (col > 0)
                {
                    ImGui::sameLine(0.0f, spacingWidth);
                }

                drawCard(
                    p.id,
                    p.imageUrl,
                    cardWidth,
                    cardHeight,
                    p.name,
                    (p.total >= 0 ? StringUtilities::toString(p.total) + " tracks" : p.ownerName),
                    true,
                    true,
                    true,
                    0.0f,
                    [this, p]()
                    {
                        pushHistory();
                        activePlaylistId = p.id;
                        activePlaylistName = p.name;
                        viewMode = ViewMode::Playlist;
                        activePlaylistTracks.removeAll();
                        playlistOffset = 0;
                        playlistPageSize = 50;
                        playlistHasMore = true;
                        resetPlaylistScrollPending = true;
                        playlistTracksFetchInFlight = true;
                        fetchedPlaylistTracksForId.removeAll();
                        downloadFutures.appendMake(std::async(std::launch::async, [this, id = p.id]()
                                                               {
                                                                   Vector<SpotifyService::Track> page = service->getPlaylistTracks(id, playlistOffset, playlistPageSize);
                                                                   activePlaylistTracks = page;
                                                                   int total = -1;
                                                                   if (playlistsCache.find(id) != playlistsCache.end() && playlistsCache[id].total >= 0)
                                                                   {
                                                                       total = playlistsCache[id].total;
                                                                   }
                                                                   else
                                                                   {
                                                                       auto d = service->getPlaylist(id);
                                                                       if (!d.id.isEmpty())
                                                                       {
                                                                           playlistsCache[id] = d;
                                                                           total = d.total;
                                                                       }
                                                                   }
                                                                   playlistHasMore = (total < 0) ? (page.getCount() >= playlistPageSize)
                                                                                                 : (playlistOffset + (int)page.getCount() < total);
                                                                   playlistOffset += static_cast<int>(page.getCount());
                                                                   fetchedPlaylistTracksForId = id;
                                                                   playlistTracksFetchInFlight = false;
                                                               }));
                    },
                    [this, p]()
                    {
                        pushHistory();
                        activePlaylistId = p.id;
                        activePlaylistName = p.name;
                        viewMode = ViewMode::Playlist;
                        activePlaylistTracks.removeAll();
                        playlistOffset = 0;
                        playlistPageSize = 50;
                        playlistHasMore = true;
                        resetPlaylistScrollPending = true;
                        playlistTracksFetchInFlight = true;
                        fetchedPlaylistTracksForId.removeAll();
                        downloadFutures.appendMake(std::async(std::launch::async, [this, id = p.id]()
                                                               {
                                                                   Vector<SpotifyService::Track> page = service->getPlaylistTracks(id, playlistOffset, playlistPageSize);
                                                                   activePlaylistTracks = page;
                                                                   int total = -1;
                                                                   if (playlistsCache.find(id) != playlistsCache.end() && playlistsCache[id].total >= 0)
                                                                   {
                                                                       total = playlistsCache[id].total;
                                                                   }
                                                                   else
                                                                   {
                                                                       auto d = service->getPlaylist(id);
                                                                       if (!d.id.isEmpty())
                                                                       {
                                                                           playlistsCache[id] = d;
                                                                           total = d.total;
                                                                       }
                                                                   }
                                                                   playlistHasMore = (total < 0) ? (page.getCount() >= playlistPageSize)
                                                                                                 : (playlistOffset + (int)page.getCount() < total);
                                                                   playlistOffset += static_cast<int>(page.getCount());
                                                                   fetchedPlaylistTracksForId = id;
                                                                   playlistTracksFetchInFlight = false;
                                                               }));
                    });
                col = (col + 1) % perRow;
            }

            return;
        }

        if (libraryKind == LibraryKind::Albums)
        {
            if (cachedLibraryAlbums.isEmpty())
            {
                ImGui::textDisabled("No saved albums.");
                return;
            }

            col = 0;

            for (auto const& album : cachedLibraryAlbums)
            {
                if (col > 0)
                {
                    ImGui::sameLine(0.0f, spacingWidth);
                }

                drawCard(
                    album.id,
                    album.imageUrl,
                    cardWidth,
                    cardHeight,
                    album.name,
                    album.artistNames,
                    true,
                    false,
                    true,
                    0.0f,
                    [this, id = album.id]()
                    {
                        pushHistory();
                        activeAlbumId = id;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async, [this]()
                            {
                                auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                if (result.hasValue())
                                {
                                    activeAlbumTracks = std::move(result.getValue());
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });
                        viewMode = ViewMode::Album;
                    },
                    [this, id = album.id]()
                    {
                        pushHistory();
                        activeAlbumId = id;
                        activeAlbum = {};
                        albumFetchInFlight = true;
                        fetchedAlbumTracksForId.removeAll();
                        albumFuture = std::async(
                            std::launch::async, [this]()
                            {
                                auto result = service->getAlbumTracks(activeAlbumId, 0, 50);
                                if (result.hasValue())
                                {
                                    activeAlbumTracks = std::move(result.getValue());
                                }
                                fetchedAlbumTracksForId = activeAlbumId;
                                albumFetchInFlight = false;
                            });
                        viewMode = ViewMode::Album;
                    });
                col = (col + 1) % perRow;
            }

            return;
        }

        // Artists
        if (cachedLibraryArtists.isEmpty())
        {
            ImGui::textDisabled("No followed artists.");
            return;
        }

        col = 0;

        for (auto const& artist : cachedLibraryArtists)
        {
            if (col > 0)
            {
                ImGui::sameLine(0.0f, spacingWidth);
            }

            drawCard(
                artist.id,
                artist.imageUrl,
                cardWidth,
                cardHeight,
                artist.name,
                String(),
                true,
                false,
                false,
                0.0f,
                [this, id = artist.id]()
                {
                    navigateToArtist(id);
                },
                nullptr);
            col = (col + 1) % perRow;
        }
    }

    void SpotifyView::ensureSavedForTrack(String const& trackId)
    {
        if (trackId.isEmpty())
        {
            return;
        }

        {
            std::lock_guard<std::mutex> lock(savedMutex);
            if (savedTrackCache.find(trackId) != savedTrackCache.end())
            {
                return;
            }
        }

        if (savedInFlight.find(trackId) != savedInFlight.end())
        {
            return;
        }

        savedInFlight.insert(trackId);
        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this, trackId]()
            {
                Vector<String> ids;
                ids.append(trackId);
                auto response = service->areTracksSaved(ids);
                bool saved = (!response.isEmpty() && response[0]);
                {
                    std::lock_guard<std::mutex> lock(savedMutex);
                    savedTrackCache[trackId] = saved;
                }
                savedInFlight.remove(trackId);
            }));
    }

    bool SpotifyView::tryGetSavedTrackCached(String const& trackId, bool& outSaved) const
    {
        std::lock_guard<std::mutex> lock(savedMutex);
        if (auto it = savedTrackCache.find(trackId); it != savedTrackCache.end())
        {
            outSaved = it->second;
            return true;
        }
        return false;
    }

    bool SpotifyView::ensureAlbumArtUrl(String const& albumId, String& outUrl)
    {
        if (albumId.isEmpty())
        {
            return false;
        }

        auto iter = albumArtUrlCache.find(albumId);
        if (iter != albumArtUrlCache.end())
        {
            outUrl = iter->second;
            return !outUrl.isEmpty();
        }

        if (albumArtInFlight.find(albumId) != albumArtInFlight.end())
        {
            return false;
        }

        albumArtInFlight.insert(albumId);
        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this, albumId]()
            {
                auto d = service->getAlbumDetail(albumId);
                if (!d.imageUrl.isEmpty())
                {
                    albumArtUrlCache[albumId] = d.imageUrl;
                }
                albumArtInFlight.remove(albumId);
            }));

        return false;
    }

    bool SpotifyView::ensureArtistImageUrl(String const& artistId, String& outUrl)
    {
        if (artistId.isEmpty())
        {
            return false;
        }

        auto iter = artistImageUrlCache.find(artistId);
        if (iter != artistImageUrlCache.end())
        {
            outUrl = iter->second;
            return !outUrl.isEmpty();
        }

        if (artistInfoInFlight.find(artistId) != artistInfoInFlight.end())
        {
            return false;
        }

        artistInfoInFlight.insert(artistId);
        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this, artistId]()
            {
                auto full = service->getArtist(artistId);
                if (!full.imageUrl.isEmpty())
                {
                    artistImageUrlCache[artistId] = full.imageUrl;
                }
                artistInfoInFlight.remove(artistId);
            }));

        return false;
    }

    bool SpotifyView::jumpToQueuedTrack(String const& trackId)
    {
        if (trackId.isEmpty())
        {
            return false;
        }

        // Use cached queue; assume update() refreshes it periodically
        if (cachedQueue.hasCurrent && cachedQueue.current.id == trackId)
        {
            // Restart current
            std::thread([this]()
                        {
                            service->seekPlayback(0);
                        })
                .detach();
            return true;
        }

        // Find in next list
        int index = -1;
        for (int i = 0; i < (int)cachedQueue.next.getCount(); ++i)
        {
            if (cachedQueue.next[i].id == trackId)
            {
                index = i;
                break;
            }
        }

        if (index >= 0)
        {
            // Manually start selected track and enqueue remaining queue to preserve order
            std::thread([this, index]()
                        {
                            String targetId = cachedQueue.next[(usize)index].id;

                            if (!targetId.isEmpty())
                            {
                                service->playTrack(targetId);
                                for (int i = index + 1; i < (int)cachedQueue.next.getCount(); ++i)
                                {
                                    String nid = cachedQueue.next[(usize)i].id;
                                    if (!nid.isEmpty())
                                    {
                                        service->addTrackToQueue(nid);
                                    }
                                }
                                forcePlaybackRefresh();
                            }
                        })
                .detach();
            return true;
        }
        return false;
    }

    void SpotifyView::navigateToArtist(String const& artistId)
    {
        if (artistId.isEmpty())
        {
            return;
        }
        pushHistory();
        activeArtistId = artistId;
        activeArtist = {};

        artistAlbumsFetchInFlight = true;
        downloadFutures.appendMake(std::async(
            std::launch::async,
            [this]()
            {
                activeArtistAlbums = service->getArtistAlbums(activeArtistId, 0, 30);
                fetchedArtistAlbumsForId = activeArtistId;
                artistAlbumsFetchInFlight = false;
            }));
        viewMode = ViewMode::Artist;
    }

    void SpotifyView::navigateToArtistByName(String const& artistName)
    {
        if (artistName.isEmpty())
        {
            return;
        }
        std::thread([this, name = artistName]()
                    {
                        auto results = service->searchArtists(name, 0, 1);
                        if (!results.isEmpty())
                        {
                            navigateToArtist(results[0].id);
                        }
                    })
            .detach();
    }

    void SpotifyView::navigateToAlbum(String const& albumId)
    {
        if (albumId.isEmpty() || albumFetchInFlight)
        {
            return;
        }
        pushHistory();
        activeAlbumId = albumId;
        activeAlbum = {};

        albumFetchInFlight = true;
        fetchedAlbumTracksForId.removeAll();
        albumFuture = std::async(
            std::launch::async,
            [this]()
            {
                auto detail = service->getAlbumDetail(activeAlbumId);
                if (!detail.id.isEmpty())
                {
                    activeAlbum = detail;
                }
                auto tracks = service->getAlbumTracks(activeAlbumId, 0, 50);
                if (tracks.hasValue())
                {
                    activeAlbumTracks = std::move(tracks.getValue());
                }
                fetchedAlbumDetailForId = activeAlbumId;
                fetchedAlbumTracksForId = activeAlbumId;
                albumFetchInFlight = false;
            });
        viewMode = ViewMode::Album;
    }

    void SpotifyView::navigateToTrack(SpotifyService::Track const& track)
    {
        if (track.id.isEmpty())
        {
            return;
        }
        pushHistory();
        activeTrackId = track.id;
        activeTrack = track;
        viewMode = ViewMode::Track;
    }

    void SpotifyView::navigateToPlaylist(String const& playlistId, String const& playlistName)
    {
        if (playlistId.isEmpty())
        {
            return;
        }
        pushHistory();
        activePlaylistId = playlistId;
        activePlaylistName = playlistName;
        viewMode = ViewMode::Playlist;
        activePlaylistTracks.removeAll();
        downloadFutures.appendMake(
            std::async(std::launch::async, [this, id = playlistId]()
                       {
                           activePlaylistTracks = service->getPlaylistTracks(id, 0, 100);
                       }));
    }

    void Mosaic::Spotify::SpotifyView::drawCard(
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
        CardClickHandler const& onTitleClick)
    {
        float const pad = 6.0f;
        ImDrawList* draw = ::ImGui::GetWindowDrawList();
        draw->ChannelsSplit(2);
        draw->ChannelsSetCurrent(1);

        ::ImGui::beginGroup(); // outer group (includes left/right padding dummies)
        {
            ::ImGui::dummy(ImVec2(pad, 0));
            ::ImGui::sameLine(0.0f, 0.0f);

            ::ImGui::beginGroup(); // inner content group
            {
                ::ImGui::dummy(ImVec2(0, pad)); // top padding

                bool drew = false;
                if (!imageUrl.isEmpty() && imageCacheService != nullptr)
                {
                    String imagePath;

                    if (ensureImageFor(imageUrl, (int)cardWidth, (int)cardHeight, imagePath))
                    {
                        if (auto const* image = imageCacheService->getImage(imagePath); (image != nullptr) && image->textureId != 0)
                        {
                            if (imageClickable)
                            {
                                ::ImGui::pushID(id);
                                ImVec2 imgPos = ::ImGui::getCursorScreenPos();
                                bool clicked = ::ImGui::invisibleButton("##img", ImVec2(cardWidth, cardHeight));
                                ::ImGui::popID();
                                draw->AddImage((ImTextureID)(uintptr_t)image->textureId, imgPos, ImVec2(imgPos.x + cardWidth, imgPos.y + cardHeight));
                                if (clicked && onImageClick)
                                {
                                    onImageClick();
                                }
                            }
                            else
                            {
                                ::ImGui::image((ImTextureID)(uintptr_t)image->textureId, ImVec2(cardWidth, cardHeight));
                            }
                            drew = true;
                        }
                    }
                }

                if (!drew)
                {
                    if (missingClickable && imageClickable)
                    {
                        ::ImGui::pushID(id);
                        bool clicked = ::ImGui::invisibleButton("##img_hit", ImVec2(cardWidth, cardHeight));
                        ::ImGui::popID();
                        if (clicked && onImageClick)
                        {
                            onImageClick();
                        }
                    }
                    else
                    {
                        ::ImGui::dummy(ImVec2(cardWidth, cardHeight));
                    }
                }

                float textArea = cardWidth;
                String dispTitle = truncateOrPrefix(title, textArea, 6);
                if (titleIsLink)
                {
                    if (renderLinkLabel(dispTitle) && onTitleClick)
                    {
                        onTitleClick();
                    }
                }
                else
                {
                    ::ImGui::text(dispTitle);
                }

                if (!subtitle.isEmpty())
                {
                    ::ImGui::textDisabled(truncateToWidth(subtitle, textArea));
                }

                if (bottomPad > 0.0f)
                {
                    ::ImGui::dummy(ImVec2(cardWidth, bottomPad));
                }

                ::ImGui::dummy(ImVec2(0, pad)); // bottom padding
            }
            ::ImGui::endGroup(); // inner content

            ::ImGui::sameLine(0.0f, 0.0f);
            ::ImGui::dummy(ImVec2(pad, 0));
        }
        ::ImGui::endGroup(); // outer group

        ImVec2 min = ::ImGui::getItemRectMin();
        ImVec2 max = ::ImGui::getItemRectMax();
        if (::ImGui::isItemHovered())
        {
            draw->ChannelsSetCurrent(0);
            ImU32 bg = ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered));
            draw->AddRectFilled(min, max, bg, 0.0f);
        }

        if (::ImGui::isItemClicked())
        {
            if (onImageClick)
            {
                onImageClick();
            }
        }
        draw->ChannelsMerge();
    }

    bool SpotifyView::drawNowPlayingStyleSlider(
        StringView id,
        float width,
        float barHeight,
        float thumbRadius,
        float& fraction,
        bool& hovered,
        bool& active)
    {
        float barW = width;
        float barH = barHeight;
        float thumbR = thumbRadius;
        float hitH = std::max(barH, thumbR * 2.0f + 2.0f);

        ImVec2 barPos = ImGui::getCursorScreenPos();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        ImU32 bg = ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::FrameBg));
        ImU32 fg = ImGui::getColorU32(ImGui::getStyleColorVec4(ImGui::Color::SliderGrabActive));

        draw->AddRectFilled(barPos, ImVec2(barPos.x + barW, barPos.y + barH), bg, 0.0f);
        draw->AddRectFilled(barPos, ImVec2(barPos.x + barW * fraction, barPos.y + barH), fg, 0.0f);

        ImGui::invisibleButton(id, ImVec2(barW, hitH));
        hovered = ImGui::isItemHovered();
        active = ImGui::isItemActive();

        if (active)
        {
            float localX = (ImGui::getIO().MousePos.x - ImGui::GetItemRectMin().x);
            float widthPx = std::max(1.0f, ImGui::GetItemRectSize().x);
            fraction = std::clamp(localX / widthPx, 0.0f, 1.0f);
        }

        if (hovered || active)
        {
            float cx = barPos.x + barW * fraction;
            float cy = barPos.y + barH * 0.5f;
            ImU32 thumbCol = ImGui::getColorU32(Theme::Accent());
            draw->AddCircleFilled(ImVec2(cx, cy), thumbR, thumbCol);
        }

        return active;
    }
}
