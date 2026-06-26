#include "NavigationView.hpp"

#include "FileService.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/ViewService.hpp"
#include "Mosaic/UI/WindowService.hpp"

#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>
#include <functional>

namespace Mosaic
{
    namespace
    {
        using SelectAction = std::function<void()>;

        struct NavigationItem final
        {
            String id;                         // Unique ID for ImGui
            Optional<SystemIconType> iconType; // If not set, use iconPath
            String iconPath;                   // If empty, use iconType
            String label;                      // Visible label
            String tooltip;                    // Secondary text (e.g., full path)
            SelectAction onSelect;             // Click handler
        };

        static void renderNavigationItem(NavigationItem const& item, bool selected, String const& /*viewId*/, String* activeContextPath, NavigationView::NavSection section)
        {
            float const rowHeight = ImGui::GetFrameHeight();
            ImVec2 const start = ImGui::GetCursorScreenPos();

            ImGui::pushID(item.id);

            bool const pressed = ImGui::selectable("##nav_item", selected, ImGui::SelectableFlags::None, ImVec2(ImGui::getContentSize().x, rowHeight));
            if (pressed)
            {
                if (item.onSelect)
                {
                    item.onSelect();
                }
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                if (activeContextPath != nullptr)
                {
                    *activeContextPath = item.tooltip;
                }
            }

            if (auto* systemIconService = MOSAIC_SERVICE(SystemIconService))
            {
                if (!item.iconPath.isEmpty())
                {
                    systemIconService->renderIcon(item.iconPath, start, rowHeight, SystemIconSize::Small);
                }
                else if (item.iconType.hasValue())
                {
                    systemIconService->renderIcon(item.iconType.getValue(), start, rowHeight, SystemIconSize::Small);
                }
            }

            ImVec2 const textPos(start.x + rowHeight + ImGui::getStyle().ItemSpacing.x, start.y);
            ImU32 const color = ImGui::getColorU32(ImGui::Color::Text);
            ImGui::getWindowDrawContext().addText(textPos, color, item.label);

            if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal))
            {
                if (auto* fileService = MOSAIC_SERVICE(UI::FileService))
                {
                    PlatformFileSystem fs;
                    FileEntry entry = fs.getEntry(item.tooltip);
                    fileService->renderFileTooltip(entry);
                }
            }

            // Context menu lifespan and accent border while open
            String popupId = item.id + "_ctx";
            bool popupOpen = false;
            if (ImGui::beginPopupContextItem(popupId))
            {
                popupOpen = true;

                // Open (same as left click)
                if (ImGui::menuItem("Open"))
                {
                    if (item.onSelect)
                    {
                        item.onSelect();
                    }
                    ImGui::closeCurrentPopup();
                }

                // Open in New Tab
                if (ImGui::menuItem("Open in New Tab"))
                {
                    if (auto* viewService = MOSAIC_SERVICE(UI::ViewService))
                    {
                        String id = viewService->createView("view.files");
                        if (!id.isEmpty())
                        {
                            viewService->showView(id);
                            viewService->focusView(id);

                            if (auto* v = viewService->getView(id))
                            {
                                if (auto* fsView = dynamic_cast<UI::IFileSystemView*>(v))
                                {
                                    fsView->navigateToPath(item.tooltip);
                                }
                            }
                        }
                    }
                    ImGui::closeCurrentPopup();
                }

                if (section == NavigationView::NavSection::Locations)
                {
                    ImGui::separator();

                    if (ImGui::menuItem("Remove from Locations"))
                    {
                        if (auto* systemService = MOSAIC_SERVICE(SystemService))
                        {
                            struct Location
                            {
                                const char* setting;
                                SystemService::KnownFolder folder;
                            };
                            Location locations[] = {
                                {"navigation/locations/showHome", SystemService::KnownFolder::Home},
                                {"navigation/locations/showDesktop", SystemService::KnownFolder::Desktop},
                                {"navigation/locations/showDocuments", SystemService::KnownFolder::Documents},
                                {"navigation/locations/showDownloads", SystemService::KnownFolder::Downloads},
                                {"navigation/locations/showPictures", SystemService::KnownFolder::Pictures},
                                {"navigation/locations/showMusic", SystemService::KnownFolder::Music},
                                {"navigation/locations/showMovies", SystemService::KnownFolder::VideosOrMovies},
                            };
                            for (auto const& loc : locations)
                            {
                                String const p = systemService->getKnownFolderPath(loc.folder);
                                if (!p.isEmpty() && p == item.tooltip)
                                {
                                    ExtensionSettings::set(loc.setting, false);
                                    break;
                                }
                            }
                        }
                        ImGui::closeCurrentPopup();
                    }
                }

                if (section == NavigationView::NavSection::Favorites)
                {
                    ImGui::separator();

                    if (ImGui::menuItem("Edit..."))
                    {
                        if (auto* windowService = MOSAIC_SERVICE(UI::WindowService))
                        {
                            UI::InputBoxOptions options;
                            options.title = "Edit Favorite";
                            options.prompt = "Enter a new directory path";
                            options.value = item.tooltip;
                            options.modal = true;
                            auto thenable = windowService->showInputBox(options);

                            if (thenable)
                            {
                                thenable->onResolve(
                                    [oldPath = item.tooltip](String const& value)
                                    {
                                        String trimmed = StringUtilities::trimmed(value);
                                        if (!trimmed.isEmpty())
                                        {
                                            if (auto* sys = MOSAIC_SERVICE(SystemService))
                                            {
                                                String check = sys->resolvePath(trimmed);
                                                bool const isDir = FileUtilities::exists(check) && FileUtilities::isDirectory(check);
                                                if (isDir)
                                                {
                                                    Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                                                    for (auto& f : favorites)
                                                    {
                                                        if (f == oldPath)
                                                        {
                                                            f = trimmed;
                                                            break;
                                                        }
                                                    }
                                                    ExtensionSettings::set("navigation/favorites", favorites);
                                                }
                                            }
                                        }
                                    });
                            }
                        }
                        ImGui::closeCurrentPopup();
                    }

                    if (ImGui::menuItem("Remove from Favorites"))
                    {
                        Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                        favorites.removeIf([&](String const& s)
                                           {
                                               return s == item.tooltip;
                                           });
                        ExtensionSettings::set("navigation/favorites", favorites);
                        ImGui::closeCurrentPopup();
                    }
                }
                ImGui::endPopup();
            }
            popupOpen = popupOpen || ImGui::isPopupOpen(popupId);

            if (activeContextPath != nullptr && !activeContextPath->isEmpty() && *activeContextPath == item.tooltip && popupOpen)
            {
                ImVec2 const rectMin = ImGui::GetItemRectMin();
                ImVec2 const rectMax = ImGui::GetItemRectMax();
                ImU32 col = ImGui::ColorConvertFloat4ToU32(Theme::Accent());
                auto dl = ImGui::getWindowDrawContext();
                dl.addRect(rectMin, rectMax, col, 4.0f, 0, 2.0f);
            }

            if (activeContextPath != nullptr && !activeContextPath->isEmpty() && *activeContextPath == item.tooltip && !popupOpen && ImGui::isMouseReleased(ImGui::MouseButton::Right))
            {
                activeContextPath->removeAll();
            }

            ImGui::popID();
        }

        static void ensureFavoritesSettingRegistered()
        {
        }

        static String buildNavItemId(NavigationView::NavSection section, String const& path)
        {
            switch (section)
            {
                case NavigationView::NavSection::Volumes:
                    return String("vol|").append(path);
                case NavigationView::NavSection::Locations:
                    return String("loc|").append(path);
                case NavigationView::NavSection::Recent:
                    return String("rec|").append(path);
                case NavigationView::NavSection::Favorites:
                    return String("fav|").append(path);
                default:
                    return path;
            }
        }

        static bool normalizeFavorites(SystemService* systemService, Vector<String>& favorites)
        {
            if (favorites.isEmpty())
            {
                return false;
            }

            bool changed = false;
            Vector<String> normalized;
            normalized.reserve(favorites.getCount());
            HashSet<String> seen;

            for (auto const& f : favorites)
            {
                String r = f;
                if (systemService != nullptr)
                {
                    r = systemService->resolvePath(r);
                }
                // On case-insensitive filesystems, compare with case-insensitive set to dedupe
                String key = r;
#if defined(__APPLE__)
                key = StringUtilities::toLower(key);
#endif
                if (r != f)
                {
                    changed = true;
                }
                if (seen.insert(key).second)
                {
                    normalized.append(r);
                }
                else
                {
                    changed = true;
                }
            }

            if (changed)
            {
                favorites.swap(normalized);
            }

            return changed;
        }
    }

    NavigationView::NavigationView()
        : ToolView(UI::ViewLayoutFlags::None)
        , systemService(MOSAIC_SERVICE(SystemService))
        , settingsService(MOSAIC_SERVICE(SettingsService))
        , viewService(MOSAIC_SERVICE(UI::ViewService))
    {
    }

    bool NavigationView::initialize()
    {
        return true;
    }

    void NavigationView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<bool>("navigation/sections/volumes", volumesOpen);
        settings.registerKey<bool>("navigation/sections/locations", locationsOpen);
        settings.registerKey<bool>("navigation/sections/recents", recentsOpen);
        settings.registerKey<bool>("navigation/sections/favorites", favoritesOpen);
    }

    void NavigationView::saveViewState(UI::ViewSettings const& settings) const
    {
        settings.set<bool>("navigation/sections/volumes", volumesOpen);
        settings.set<bool>("navigation/sections/locations", locationsOpen);
        settings.set<bool>("navigation/sections/recents", recentsOpen);
        settings.set<bool>("navigation/sections/favorites", favoritesOpen);
    }

    void NavigationView::loadViewState(UI::ViewSettings const& settings)
    {
        volumesOpen = settings.get<bool>("navigation/sections/volumes");
        locationsOpen = settings.get<bool>("navigation/sections/locations");
        recentsOpen = settings.get<bool>("navigation/sections/recents");
        favoritesOpen = settings.get<bool>("navigation/sections/favorites");
    }

    void NavigationView::renderContent()
    {
        if (ExtensionSettings::get<bool>("navigation/showVolumes"))
        {
            bool const headerOpen = ImGui::collapsingHeader("$(database) Volumes", volumesOpen ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None);

            if (ImGui::beginPopupContextItem())
            {
                if (ImGui::menuItem("Hide"))
                {
                    ExtensionSettings::set("navigation/showVolumes", false);
                }
                ImGui::endPopup();
            }

            if (headerOpen)
            {
                PlatformFileSystem fileSystem;

                for (auto const& root : fileSystem.getRoots())
                {
                    String const label = root.name.isEmpty() ? root.path : root.name;
                    NavigationItem const item{
                        .id = buildNavItemId(NavSection::Volumes, root.path),
                        .iconType = SystemIconType::Drive,
                        .iconPath = {},
                        .label = label,
                        .tooltip = root.path,
                        .onSelect = [this, path = root.path]()
                        {
                            if (navigationCallback != nullptr)
                            {
                                navigationCallback(path);
                            }
                            else if (auto* fs = MOSAIC_SERVICE(UI::FileService))
                            {
                                fs->focusAndNavigateActiveFilesViewTo(path);
                            }
                            selectedSection = NavSection::Volumes;
                            selectedPath = path;
                        },
                    };
                    renderNavigationItem(item, selectedSection == NavSection::Volumes && selectedPath == root.path, getId(), &activeContextPath, NavSection::Volumes);
                }
            }
        }

        if (ExtensionSettings::get<bool>("navigation/showLocations"))
        {
            bool const headerOpen = ImGui::collapsingHeader("$(pin) Locations", locationsOpen ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None);

            if (ImGui::beginPopupContextItem())
            {
                if (ImGui::menuItem("Hide"))
                {
                    ExtensionSettings::set("navigation/showLocations", false);
                }
                ImGui::endPopup();
            }

            if (headerOpen)
            {
                auto show = [&](char const* key)
                {
                    return ExtensionSettings::get<bool>(key);
                };

                struct Location
                {
                    const char* setting;
                    const char* label;
                    SystemService::KnownFolder folder;
                    SystemIconType iconType;
                };

                Location locations[] = {
                    {"navigation/locations/showHome", "Home", SystemService::KnownFolder::Home, SystemIconType::Home},
                    {"navigation/locations/showDesktop", "Desktop", SystemService::KnownFolder::Desktop, SystemIconType::Desktop},
                    {"navigation/locations/showDocuments", "Documents", SystemService::KnownFolder::Documents, SystemIconType::Documents},
                    {"navigation/locations/showDownloads", "Downloads", SystemService::KnownFolder::Downloads, SystemIconType::Downloads},
                    {"navigation/locations/showPictures", "Pictures", SystemService::KnownFolder::Pictures, SystemIconType::Pictures},
                    {"navigation/locations/showMusic", "Music", SystemService::KnownFolder::Music, SystemIconType::Music},
                    {"navigation/locations/showMovies", "Movies", SystemService::KnownFolder::VideosOrMovies, SystemIconType::Movies},
                };

                for (auto const& location : locations)
                {
                    if (!show(location.setting))
                    {
                        continue;
                    }

                    String const path = systemService->getKnownFolderPath(location.folder);

                    if (path.isEmpty())
                    {
                        continue;
                    }

                    String stem = Path(path).filename();

                    if (stem.isEmpty())
                    {
                        stem = path;
                    }

                    NavigationItem const item{
                        .id = buildNavItemId(NavSection::Locations, path),
                        .iconType = std::nullopt,
                        .iconPath = path,
                        .label = String(stem),
                        .tooltip = path,
                        .onSelect = [this, path]()
                        {
                            if (navigationCallback != nullptr)
                            {
                                navigationCallback(path);
                            }
                            else if (auto* fs = MOSAIC_SERVICE(UI::FileService))
                            {
                                fs->focusAndNavigateActiveFilesViewTo(path);
                            }
                            selectedSection = NavSection::Locations;
                            selectedPath = path;
                        },
                    };
                    renderNavigationItem(item, selectedSection == NavSection::Locations && selectedPath == path, getId(), &activeContextPath, NavSection::Locations);
                }
            }
        }

        if (ExtensionSettings::get<bool>("navigation/showRecent"))
        {
            bool const headerOpen = ImGui::collapsingHeader("🕘 Recent", recentsOpen ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None);

            if (ImGui::beginPopupContextItem())
            {
                if (ImGui::menuItem("Hide"))
                {
                    ExtensionSettings::set("navigation/showRecent", false);
                }
                ImGui::endPopup();
            }

            if (headerOpen)
            {
                auto historyService = MOSAIC_SERVICE(HistoryService);
                if (historyService != nullptr)
                {
                    auto const& entries = historyService->getEntries();

                    for (auto const& e : entries)
                    {
                        if (e.location.kind != Data::ResourceKind::File)
                        {
                            continue;
                        }

                        auto const& fileLocation = std::get<Data::FileLocation>(e.location.value);
                        String const& path = fileLocation.absolutePath;

                        if (path.isEmpty())
                        {
                            continue;
                        }

                        if (!FileUtilities::isDirectory(path))
                        {
                            continue;
                        }

                        String stem = Path(path).filename();
                        if (stem.isEmpty())
                        {
                            stem = path;
                        }

                        NavigationItem const item{
                            .id = buildNavItemId(NavSection::Recent, path),
                            .iconType = std::nullopt,
                            .iconPath = path,
                            .label = stem,
                            .tooltip = path,
                            .onSelect = [this, p = path]()
                            {
                                if (navigationCallback != nullptr)
                                {
                                    navigationCallback(p);
                                }
                                else if (auto* fs = MOSAIC_SERVICE(UI::FileService))
                                {
                                    fs->focusAndNavigateActiveFilesViewTo(p);
                                }
                                selectedSection = NavSection::Recent;
                                selectedPath = p;
                            },
                        };
                        renderNavigationItem(item, selectedSection == NavSection::Recent && selectedPath == path, getId(), &activeContextPath, NavSection::Recent);
                    }
                }
            }
        }

        if (ExtensionSettings::get<bool>("navigation/showFavorites"))
        {
            bool const headerOpen = ImGui::collapsingHeader("$(star) Favorites", favoritesOpen ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None);

            if (ImGui::beginPopupContextItem())
            {
                bool const useSystemDialog = ExtensionSettings::get<bool>("navigation/useSystemDialog");
                if (ImGui::menuItem("$(add) Add Favorite..."))
                {
                    if (useSystemDialog)
                    {
                        if (auto* systemService = MOSAIC_SERVICE(SystemService))
                        {
                            String selected = systemService->showSelectDirectoryDialog("Select Favorite Path");

                            if (!selected.isEmpty())
                            {
                                bool const isDir = FileUtilities::exists(selected) && FileUtilities::isDirectory(selected);
                                if (isDir)
                                {
                                    addFavorite(selected);
                                    Vector<String> favs = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                                    if (normalizeFavorites(systemService, favs))
                                    {
                                        ensureFavoritesSettingRegistered();
                                        ExtensionSettings::set("navigation/favorites", favs);
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        if (auto* windowService = MOSAIC_SERVICE(UI::WindowService))
                        {
                            UI::InputBoxOptions options;
                            options.title = "Add Favorite";
                            options.prompt = "Enter a directory path to add to Favorites";
                            options.modal = true;
                            auto thenable = windowService->showInputBox(options);

                            thenable->onResolve(
                                [this](String const& value)
                                {
                                    String trimmed = StringUtilities::trimmed(value);
                                    if (!trimmed.isEmpty())
                                    {
                                        String check = trimmed;
                                        if (auto* sys = MOSAIC_SERVICE(SystemService))
                                        {
                                            check = sys->resolvePath(check);
                                        }
                                        bool const isDir = FileUtilities::exists(check) && FileUtilities::isDirectory(check);
                                        if (isDir)
                                        {
                                            addFavorite(trimmed);
                                        }
                                    }
                                });
                        }
                    }
                }

                if (ImGui::menuItem("Hide"))
                {
                    ExtensionSettings::set("navigation/showFavorites", false);
                }

                ImGui::endPopup();
            }

            if (headerOpen)
            {
                Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                if (normalizeFavorites(systemService, favorites))
                {
                    ensureFavoritesSettingRegistered();
                    ExtensionSettings::set("navigation/favorites", favorites);
                }

                for (auto const& path : favorites)
                {
                    String stem = Path(path).filename();

                    if (stem.isEmpty())
                    {
                        stem = path;
                    }

                    NavigationItem const item{
                        .id = buildNavItemId(NavSection::Favorites, path),
                        .iconType = std::nullopt,
                        .iconPath = path,
                        .label = stem,
                        .tooltip = path,
                        .onSelect = [this, path]()
                        {
                            if (navigationCallback != nullptr)
                            {
                                navigationCallback(path);
                            }
                            else if (auto* fs = MOSAIC_SERVICE(UI::FileService))
                            {
                                fs->focusAndNavigateActiveFilesViewTo(path);
                            }
                            selectedSection = NavSection::Favorites;
                            selectedPath = path;
                        },
                    };

                    renderNavigationItem(item, selectedSection == NavSection::Favorites && selectedPath == path, getId(), &activeContextPath, NavSection::Favorites);

                    if (ImGui::beginPopupContextItem())
                    {
                        bool const useSystemDialog = ExtensionSettings::get<bool>("navigation/useSystemDialog");
                        if (ImGui::menuItem("$(edit) Edit..."))
                        {
                            if (useSystemDialog)
                            {
                                if (auto* systemService = MOSAIC_SERVICE(SystemService))
                                {
                                    String selected = systemService->showSelectDirectoryDialog("Select New Favorite Path", path);
                                    if (!selected.isEmpty() && selected != path)
                                    {
                                        bool const isDir = FileUtilities::exists(selected) && FileUtilities::isDirectory(selected);
                                        if (isDir)
                                        {
                                            Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                                            auto it = std::find(favorites.begin(), favorites.end(), path);
                                            if (it != favorites.end())
                                            {
                                                *it = selected;
                                                normalizeFavorites(systemService, favorites);
                                                ensureFavoritesSettingRegistered();
                                                ExtensionSettings::set("navigation/favorites", favorites);
                                            }
                                        }
                                    }
                                }
                            }
                            else
                            {
                                if (auto* windowService = MOSAIC_SERVICE(UI::WindowService))
                                {
                                    UI::InputBoxOptions options;
                                    options.title = "Edit Favorite";
                                    options.prompt = "Enter a new directory path";
                                    options.value = path;
                                    options.modal = true;
                                    auto thenable = windowService->showInputBox(options);

                                    thenable->onResolve(
                                        [this, path](String const& value)
                                        {
                                            String trimmed = StringUtilities::trimmed(value);
                                            if (!trimmed.isEmpty())
                                            {
                                                String check = trimmed;
                                                if (auto* sys = MOSAIC_SERVICE(SystemService))
                                                {
                                                    check = sys->resolvePath(check);
                                                }
                                                bool const isDir = FileUtilities::exists(check) && FileUtilities::isDirectory(check);
                                                if (isDir)
                                                {
                                                    Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");
                                                    auto it = std::find(favorites.begin(), favorites.end(), path);
                                                    if (it != favorites.end())
                                                    {
                                                        *it = trimmed;
                                                        normalizeFavorites(this->systemService, favorites);
                                                        ensureFavoritesSettingRegistered();
                                                        ExtensionSettings::set("navigation/favorites", favorites);
                                                    }
                                                }
                                            }
                                        });
                                }
                            }
                        }

                        if (ImGui::menuItem("$(clear-all) Remove from Favorites"))
                        {
                            removeFavorite(path);
                        }

                        ImGui::endPopup();
                    }
                }
            }
        }
    }

    void NavigationView::setNavigationCallback(NavigationCallback callback)
    {
        navigationCallback = std::move(callback);
    }

    void NavigationView::addFavorite(String const& path)
    {
        if (path.isEmpty())
        {
            return;
        }

        Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");

        String candidate = path;
        if (systemService != nullptr)
        {
            candidate = systemService->resolvePath(candidate);
        }

        if (std::find(favorites.begin(), favorites.end(), candidate) == favorites.end())
        {
            favorites.append(candidate);
        }

        normalizeFavorites(systemService, favorites);
        ensureFavoritesSettingRegistered();
        ExtensionSettings::set("navigation/favorites", favorites);
    }

    void NavigationView::removeFavorite(String const& path)
    {
        if (path.isEmpty())
        {
            return;
        }

        Vector<String> favorites = ExtensionSettings::get<Vector<String>>("navigation/favorites");

        String target = path;
        if (systemService != nullptr)
        {
            target = systemService->resolvePath(target);
        }

        favorites.removeIf([&](String const& s)
                           {
                               return s == target;
                           });
        normalizeFavorites(systemService, favorites);
        ensureFavoritesSettingRegistered();
        ExtensionSettings::set("navigation/favorites", favorites);
    }

    void NavigationView::navigateTo(String const& path)
    {
        if (navigationCallback != nullptr)
        {
            navigationCallback(path);
            return;
        }

        viewService->createDocumentView(path);
    }
}
