#include "Mosaic/UI/Views/GameView.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

#include "Mosaic/Providers/ArchiveProvider.hpp"
#include "Mosaic/Providers/DiskImageProvider.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/PlatformFileSystem.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/Views/FilesView.hpp"

#include <algorithm>
#include <filesystem>

namespace Mosaic
{
    GameView::GameView(String const& id,
                       String const& folder,
                       GameDetectionResult const& info,
                       SystemService* system,
                       ExtensionService* extensions)
        : DocumentView(id, (info.title.isEmpty() ? String("Game") : info.title), "🎮")
        , folderPath(folder)
        , detection(info)
        , systemService(system)
        , extensionService(extensions)
    {
        setDockPosition(DockPosition::Center);
        currentPath = folderPath;
        if (systemService != nullptr)
        {
            iconCache = MOSAIC_SERVICE(SystemIconService);
        }
    }

    bool GameView::initialize()
    {
        ensureWindowClass();
        createEnumeratorForCurrentSource();
        // Create embedded Files view for the primary game folder
        if (systemService != nullptr)
        {
            std::unique_ptr<PlatformFileSystem> fsEnum = PlatformFileSystem::createPlatformFileSystem(systemService);
            String const fileViewId = getId() + String(":files_embedded");
            embeddedFilesView = std::make_unique<FilesView>(fileViewId, folderPath, std::move(fsEnum), systemService);
            embeddedFilesView->setExtensionService(extensionService);
            embeddedFilesView->setSelectionChangedCallback([this](Vector<FileInfo> const& sel)
                                                           {
                                                               if (onSelectionChanged)
                                                                   onSelectionChanged(sel);
                                                           });
            embeddedFilesView->setFileActionCallback([this](FileInfo const& fi, String const& action)
                                                     {
                                                         if (onFileAction)
                                                             onFileAction(fi, action);
                                                     });
            embeddedFilesView->initialize();
        }
        return true;
    }

    void GameView::ensureWindowClass()
    {
        if (windowClassInitialized)
        {
            return;
        }
        // Tag this window class so children/this dockspace are grouped together
        windowClass.ClassId = ImGui::getID((getId() + String("_GameViewWindowClass")));
        // Disallow docking into unclassified dockspaces (keeps GameView windows inside our dockspace only)
        windowClass.DockingAllowUnclassed = false;
        windowClassInitialized = true;
    }

    void GameView::setupDockspace()
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));
        ImGui::beginChild("GameViewDockHost", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoMove | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse);
        ImGui::popStyleVar();

        // Inline toolbar above the dockspace
        renderGameToolBar();

        if (!dockingInitialized)
        {
            dockSpaceId = ImGui::getID((getId() + String("_DockSpace")));
            // Clear and create node tree
            ImGui::DockBuilderRemoveNode(dockSpaceId);
            ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_NoDockingOverOther | ImGuiDockNodeFlags_NoDockingOverMe);
            ImGui::DockBuilderSetNodeSize(dockSpaceId, ImGui::getContentSize());

            ImGuiID remaining = dockSpaceId;
            // Left: sources; Bottom: info; Center hosts Content and Files (tabbed)
            leftDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Left, 0.25f, nullptr, &remaining);
            rightDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Down, 0.25f, nullptr, &remaining); // reuse rightDockId as bottom info dock
            centerDockId = remaining;                                                                        // both Content and Files windows will dock here as tabs

            ImGui::DockBuilderFinish(dockSpaceId);
            dockingInitialized = true;
        }

        // No outside docking into central node; keep isolation
        ImGui::DockSpace(dockSpaceId, ImVec2(0, 0), ImGuiDockNodeFlags_NoDockingInCentralNode, &windowClass);
        ImGui::endChild();
    }

    void GameView::renderSourcesPanel()
    {
        if (!showSourcesPanel)
            return;
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(leftDockId, ImGui::Cond::FirstUseEver);
        if (requestFocusSources)
            ImGui::setNextWindowFocus();
        String const winName = String("") + "📦 Sources###" + getId() + ":sources";
        if (ImGui::begin(winName, &showSourcesPanel, ImGui::WindowFlags::NoCollapse))
        {
            if (ImGui::isWindowFocused())
            {
                requestFocusSources = false;
            }
            // Special first entry: "All" aggregates all content sources (excluding the game folder)
            bool const allSelected = (selectedSourceIndex == -1);
            if (ImGui::selectable("🌐 All##src_all", allSelected))
            {
                selectedSourceIndex = -1;
                createEnumeratorForCurrentSource();
                selectedIndices.removeAll();
                if (onSelectionChanged)
                    onSelectionChanged({});
            }

            auto getIconForSource = [this](String const& path) -> String
            {
                if (FileUtilities::isDirectory(path) && !ec)
                {
                    return "📁 ";
                }
                if (extensionService != nullptr)
                {
                    if (extensionService->getProviderForFile(path, "archive") != nullptr)
                    {
                        return "🗜️ ";
                    }

                    if (extensionService->getProviderForFile(path, "diskimage") != nullptr)
                    {
                        return "💽 ";
                    }
                }
                return "📦 ";
            };

            for (int i = 0; i < static_cast<int>(detection.sources.getCount()); ++i)
            {
                auto const& src = detection.sources[i];
                // Hide the primary "Game Folder" entry in favor of Files panel
                if (src.name == "Game Folder")
                {
                    continue;
                }
                bool const selected = (i == selectedSourceIndex);
                String const label = getIconForSource(src.path) + src.name + "##src_" + StringUtilities::toString(i);
                if (ImGui::selectable(label, selected))
                {
                    selectedSourceIndex = i;
                    createEnumeratorForCurrentSource();
                    // Clear any previous selection and notify
                    selectedIndices.removeAll();

                    if (onSelectionChanged)
                    {
                        onSelectionChanged({});
                    }
                }
                if (ImGui::isItemHovered())
                {
                    // Show relative path to the game folder when possible
                    std::filesystem::path const base(folderPath);
                    std::filesystem::path const full(src.path);
                    std::filesystem::path rel = std::filesystem::relative(full, base);
                    String const tip = (!ec && !rel.isEmpty()) ? rel.string() : src.path;
                    ImGui::setTooltip(tip);
                }

                // Context menu on sources to open specialized content view
                if (ImGui::beginPopupContextItem(("src_ctx_" + StringUtilities::toString(i))))
                {
                    if (ImGui::menuItem("Open Content"))
                    {
                        if (onSourceAction)
                            onSourceAction(src.path, String("open_content"));
                    }
                    ImGui::endPopup();
                }
            }
        }
        ImGui::end();
    }

    void GameView::renderInfoPanel()
    {
        if (!showInfoPanel)
            return;
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(rightDockId, ImGui::Cond::FirstUseEver);
        if (requestFocusInfo)
            ImGui::setNextWindowFocus();
        String const winName = String("") + "📰 Info###" + getId() + ":info";
        if (ImGui::begin(winName, &showInfoPanel, ImGui::WindowFlags::NoCollapse))
        {
            if (ImGui::isWindowFocused())
            {
                requestFocusInfo = false;
            }
            // Wrap long text to fit panel width
            ImGui::PushTextWrapPos(0.0f);
            ImGui::text(detection.title);
            if (!detection.version.isEmpty())
            {
                ImGui::sameLine();
                ImGui::textDisabled("%s", detection.version);
            }

            if (!detection.developer.isEmpty())
            {
                ImGui::textDisabled("by %s", detection.developer);
            }
            ImGui::separator();
            ImGui::textDisabled("Engine: %s", detection.engineId);
            ImGui::textDisabled("Type: %d", static_cast<int>(detection.releaseType));
            ImGui::separator();
            ImGui::textDisabled("Folder: %s", folderPath);
            ImGui::PopTextWrapPos();
        }
        ImGui::end();
    }

    void GameView::renderContentPanel()
    {
        if (!showContentTab)
        {
            return;
        }
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(centerDockId, ImGui::Cond::FirstUseEver);
        if (requestFocusContent)
            ImGui::setNextWindowFocus();
        String const winName = String("") + "📁 Content###" + getId() + ":content";
        if (ImGui::begin(winName, &showContentTab, ImGui::WindowFlags::NoCollapse | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            if (ImGui::isWindowFocused())
            {
                activeChild = ActiveChild::Content;
            }
            contentItems.removeAll();
            if (selectedSourceIndex == -1)
                buildAggregatedContent(contentItems);
            else if (enumerator)
                buildContentFromEnumerator(enumerator.get(), contentItems);
            else
            {
                ImGui::textDisabled("No source selected");
                ImGui::end();
                return;
            }

            renderContentToolBar();
            // Dedicated scroll region so the toolbar stays fixed
            if (ImGui::beginChild("ContentScrollArea", ImVec2(0, 0), ImGui::ChildFlags::None))
            {
                switch (contentViewMode)
                {
                    case ContentViewMode::List:
                        renderContentList();
                        break;
                    case ContentViewMode::Columns:
                        renderContentColumns();
                        break;
                    case ContentViewMode::Icons:
                        renderContentIcons();
                        break;
                }
                ImGui::endChild();
            }
        }
        ImGui::end();
        requestFocusContent = false;
    }

    void GameView::renderFileIconAndName(FileInfo const& fi, bool selected)
    {
        (void)selected;
        if (iconCache != nullptr)
        {
            SystemIconCache const* icon = iconCache->getIcon(fi.fullPath, SystemIconSize::Small);
            if (icon != nullptr && icon->isValid && icon->textureId != 0)
            {
                ImGui::Image(reinterpret_cast<void*>(static_cast<intptr_t>(icon->textureId)), ImVec2(16, 16));
                ImGui::sameLine();
            }
            else
            {
                ImGui::text(fi.isDirectory() ? "📁" : "📄");
                ImGui::sameLine();
            }
        }
        else
        {
            ImGui::text(fi.isDirectory() ? "📁" : "📄");
            ImGui::sameLine();
        }
        String displayName = fi.name;
        if (fi.isDirectory())
        {
            displayName = (std::filesystem::path(fi.name) / "");
        }
        ImGui::text(displayName);
    }

    void GameView::openFile(FileInfo const& fi)
    {
        if (fi.isDirectory())
        {
            currentPath = enumerator->combinePaths(currentPath, fi.name);
            selectedIndices.removeAll();
            return;
        }

        if (onFileAction)
        {
            onFileAction(fi, "open");
        }
    }

    void GameView::openFileInFilesPanel(FileInfo const& fi)
    {
        openFile(fi);
    }

    void GameView::showItemContextMenu(FileInfo const& fi)
    {
        if (ImGui::menuItem("📂 Open"))
        {
            openFile(fi);
        }

        if (!fi.isDirectory())
        {
            if (ImGui::beginMenu("📂 Open With"))
            {
                String defaultLabel;
                if (extensionService != nullptr)
                {
                    if (extensionService->hasProviderForFile(fi.fullPath, "image"))
                        defaultLabel = "Image";
                    else if (extensionService->hasProviderForFile(fi.fullPath, "archive"))
                        defaultLabel = "Archive";
                    else if (extensionService->hasProviderForFile(fi.fullPath, "diskimage"))
                        defaultLabel = "Disk Image";
                    else if (extensionService->hasProviderForFile(fi.fullPath, "text"))
                        defaultLabel = "Text";
                }
                bool suppressTextForced = false;
                if (!defaultLabel.isEmpty())
                {
                    if (ImGui::menuItem(defaultLabel))
                    {
                        if (onFileAction)
                            onFileAction(fi, "open");
                    }
                    ImGui::separator();
                    suppressTextForced = (defaultLabel == "Text");
                }

                ImGui::separator();

                if (!suppressTextForced && ImGui::menuItem("Text"))
                {
                    if (onFileAction)
                        onFileAction(fi, "open_with_text");
                }
                if (ImGui::menuItem("Binary"))
                {
                    if (onFileAction)
                        onFileAction(fi, "open_with_binary");
                }

                ImGui::separator();

                if (ImGui::menuItem("Default", nullptr, false, systemService != nullptr))
                {
                    if (onFileAction)
                        onFileAction(fi, "open_system_default");
                }
                ImGui::endMenu();
            }
        }
    }

    void GameView::render()
    {
        setupDockspace();
        renderSourcesPanel();
        renderInfoPanel();
        // If we regained focus, request focus on the previously active tab before windows begin
        if (focusActiveChildOnFocus)
        {
            focusActiveChildOnFocus = false;
            if (activeChild == ActiveChild::Content)
            {
                if (showContentTab)
                {
                    requestFocusContent = true;
                }
                else if (showFilesTab)
                {
                    requestFocusFiles = true;
                    activeChild = ActiveChild::Files;
                }
            }
            else
            {
                if (showFilesTab)
                {
                    requestFocusFiles = true;
                }
                else if (showContentTab)
                {
                    requestFocusContent = true;
                    activeChild = ActiveChild::Content;
                }
            }
        }
        // Render both Content and Files windows consistently, but preserve active tab
        renderContentPanel();
        renderFilesPanel();
    }

    void GameView::createEnumeratorForCurrentSource()
    {
        enumerator.reset();
        if (extensionService == nullptr || systemService == nullptr)
        {
            return;
        }

        if (selectedSourceIndex < 0 || selectedSourceIndex >= static_cast<int>(detection.sources.getCount()))
        {
            currentPath.removeAll();
            return; // aggregated mode
        }

        GameSourceMount const& src = detection.sources[selectedSourceIndex];
        currentPath = src.path;

        // If it's a regular folder, use FS enumerator for Files panel, but Content panel relies on providers
        std::error_code ec;
        if (FileUtilities::isDirectory(src.path) && !ec)
        {
            enumerator = PlatformFileSystem::createPlatformFileSystem(systemService);
            return;
        }

        // Otherwise try known archive providers
        Provider* base = extensionService->getProviderForFile(src.path, "archive");
        if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
        {
            auto archEnum = std::make_unique<ArchiveEnumerator>(archiveProvider, src.path, systemService);
            if (archEnum->openArchive())
            {
                enumerator = std::move(archEnum);
                return;
            }
        }

        // Try disk image providers
        base = extensionService->getProviderForFile(src.path, "diskimage");
        if (DiskImageProvider* diskProvider = dynamic_cast<DiskImageProvider*>(base))
        {
            auto imageBufferEnum = std::make_unique<DiskImageEnumerator>(diskProvider, src.path, systemService);
            if (imageBufferEnum->openImage())
            {
                enumerator = std::move(imageBufferEnum);
                return;
            }
        }
    }

    void GameView::renderFilesPanel()
    {
        if (!showFilesTab)
        {
            return;
        }
        ImGui::setNextWindowClass(&windowClass);
        ImGui::setNextWindowDockID(centerDockId, ImGui::Cond::FirstUseEver);
        if (requestFocusFiles)
            ImGui::setNextWindowFocus();
        String const winName = String("") + "📂 Files###" + getId() + ":files";
        if (ImGui::begin(winName, &showFilesTab, ImGui::WindowFlags::NoCollapse))
        {
            if (ImGui::isWindowFocused())
            {
                activeChild = ActiveChild::Files;
            }

            if (embeddedFilesView)
            {
                embeddedFilesView->render();
            }
        }
        ImGui::end();
        requestFocusFiles = false;
    }

    void GameView::renderAggregatedContent()
    {
        // no-op (replaced by new high-level content pipeline)
    }

    void GameView::renderContentForEnumerator(FileEnumerator* /*enumPtr*/)
    {
        // no-op (replaced by new high-level content pipeline)
    }

    void GameView::buildContentFromEnumerator(FileEnumerator* enumPtr, Vector<ContentItem>& out)
    {
        if (enumPtr == nullptr)
            return;
        Vector<FileInfo> files = enumPtr->enumerateDirectory("");
        ArchiveEnumerator* archEnum = dynamic_cast<ArchiveEnumerator*>(enumPtr);
        bool inFlats = false;
        bool inPatches = false;
        bool inSprites = false;
        bool hasTexture1 = false;
        for (FileInfo const& f : files)
        {
            // Record presence of TEXTURE1/2 for later extraction (don't list as content)
            if (f.name == "TEXTURE1" || f.name == "TEXTURE2")
            {
                hasTexture1 = true;
                // Do not continue yet; allow other logic to skip appropriately
            }
            // Section markers (support F*_START/END, P*_START/END, S*_START/END)
            auto endsWith = [](String const& s, char const* suf)
            {
                size_t n = StringUtilities::length(suf);
                return s.getCount() >= n && s.compare(s.getCount() - n, n, suf) == 0;
            };
            if (endsWith(f.name, "_START") || endsWith(f.name, "_END"))
            {
                char c = !f.name.isEmpty() ? f.name[0] : '\0';
                bool const isStart = endsWith(f.name, "_START");
                if (c == 'F')
                    inFlats = isStart;
                else if (c == 'P')
                    inPatches = isStart;
                else if (c == 'S')
                    inSprites = isStart;
                continue;
            }

            // High-level content only
            if (f.name.findLast("PLAYPAL!", 0) == 0)
            {
                out.append({f.name, f.fullPath, ContentKind::Palette, f.size});
                continue;
            }

            if (f.name.findLast("COLORMAP!", 0) == 0)
            {
                out.append({f.name, f.fullPath, ContentKind::Colormap, f.size});
                continue;
            }
            // Flats are inside flat section only
            if (inFlats)
            {
                out.append({f.name, f.fullPath, ContentKind::ImageFlat, f.size});
                continue;
            }
            // Patches from P_* section
            if (inPatches)
            {
                out.append({f.name, f.fullPath, ContentKind::ImagePatch, f.size});
                continue;
            }
            // Sprites/graphics from S_* section as a distinct type
            if (inSprites)
            {
                out.append({f.name, f.fullPath, ContentKind::ImageSprite, f.size});
                continue;
            }
            // Explicit detection for special screens
            if (f.name == "ENDOOM")
            {
                out.append({f.name, f.fullPath, ContentKind::TextScreen, f.size});
                continue;
            }
            // Heuristic detection for standalone images (e.g., TITLEPIC, HELP1/2, CREDIT, ST* UI lumps) and audio (DS*/DP*)
            // Only when we can read from an archive enumerator
            if (archEnum != nullptr)
            {
                // Skip common non-image lumps
                if (f.name == "PNAMES" || f.name == "PLAYPAL" || f.name == "COLORMAP")
                {
                    continue;
                }
                // Detect synthesized Map entries (MAP!<NAME>)
                if (f.name.findLast("MAP!", 0) == 0)
                {
                    // Only expose the root map entry without scoped lump suffix
                    if (f.name.findFirst("::") == String::InvalidIndex)
                    {
                        out.append({f.name, f.fullPath, ContentKind::Map, f.size});
                        continue;
                    }
                }
                Vector<uint8> data = archEnum->readEntryData(f.fullPath);
                if (!data.isEmpty())
                {
                    auto rd16 = [](Vector<uint8> const& d, size_t off) -> uint16_t
                    {
                        return static_cast<uint16_t>(d[off] | (static_cast<uint16_t>(d[off + 1]) << 8));
                    };
                    auto rd32 = [](Vector<uint8> const& d, size_t off) -> uint32
                    {
                        return (uint32)d[off] | ((uint32)d[off + 1] << 8) | ((uint32)d[off + 2] << 16) | ((uint32)d[off + 3] << 24);
                    };
                    (void)rd32;
                    // Audio DS*/DP* and Music MUS (D_* with MUS header)
                    String upper = StringUtilities::toUpper(f.name);

                    if (upper.findLast("DS", 0) == 0 && data.getCount() >= 8 && rd16(data, 0) == 3)
                    {
                        out.append({f.name, f.fullPath, ContentKind::SoundDigital, f.size});
                        continue;
                    }

                    if (upper.findLast("DP", 0) == 0 && data.getCount() >= 4 && rd16(data, 0) == 0)
                    {
                        out.append({f.name, f.fullPath, ContentKind::SoundPCSpeaker, f.size});
                        continue;
                    }
                    // MUS header: 'M' 'U' 'S' 0x1A
                    if (upper.findLast("D_", 0) == 0 && data.getCount() >= 4 && data[0] == 'M' && data[1] == 'U' && data[2] == 'S' && data[3] == 0x1A)
                    {
                        out.append({f.name, f.fullPath, ContentKind::Music, f.size});
                        continue;
                    }
                    // Flat 64x64 (4096 bytes)
                    if (data.getCount() == 64u * 64u)
                    {
                        out.append({f.name, f.fullPath, ContentKind::ImageFlat, f.size});
                        continue;
                    }
                    // Doom patch header: w,h at start and column directory within bounds
                    if (data.getCount() >= 8)
                    {
                        uint16_t w = rd16(data, 0);
                        uint16_t h = rd16(data, 2);
                        if (w > 0 && h > 0 && w < 4096 && h < 4096)
                        {
                            size_t ofsTable = 8u + static_cast<size_t>(w) * 4u;

                            if (ofsTable <= data.getCount())
                            {
                                // Treat as a generic patch (covers TITLEPIC/HELP1/CREDIT/ST* etc.)
                                out.append({f.name, f.fullPath, ContentKind::ImagePatch, f.size});
                                continue;
                            }
                        }
                    }
                }
            }
            // Nothing else to do for this lump
        }

        // Extract textures from TEXTURE1 using PNAMES if possible (ArchiveEnumerator only)
        if (hasTexture1)
        {
            if (archEnum != nullptr)
            {
                // Load PNAMES
                Vector<uint8> pnames = archEnum->readEntryData("PNAMES");
                Vector<String> patchNames;
                if (pnames.getCount() >= 4)
                {
                    uint32 count = static_cast<uint32>(pnames[0] | (pnames[1] << 8) | (pnames[2] << 16) | (pnames[3] << 24));
                    size_t ofs = 4;

                    for (uint32 i = 0; i < count && ofs + 8 <= pnames.getCount(); ++i, ofs += 8)
                    {
                        String name(reinterpret_cast<char const*>(&pnames[ofs]), 8);
                        size_t q = name.findFirstOf('\0');
                        if (q != String::InvalidIndex)
                            name.resize(q);
                        // trim spaces
                        size_t p = name.find_last_not_of(' ');
                        if (p != String::InvalidIndex)
                            name.resize(p + 1);
                        else
                            name.removeAll();
                        name = StringUtilities::toUpper(name);
                        patchNames.append(name);
                    }
                }
                // Load TEXTURE1 and enumerate texture names
                Vector<uint8> tex = archEnum->readEntryData("TEXTURE1");
                if (tex.getCount() >= 4)
                {
                    // Removed unused rd16 lambda
                    auto rd32 = [](Vector<uint8> const& d, size_t off) -> uint32
                    {
                        return (uint32)d[off] | ((uint32)d[off + 1] << 8) | ((uint32)d[off + 2] << 16) | ((uint32)d[off + 3] << 24);
                    };
                    uint32 numTextures = rd32(tex, 0);

                    if (tex.getCount() >= 4 + numTextures * 4)
                    {
                        for (uint32 i = 0; i < numTextures; ++i)
                        {
                            uint32 tofs = rd32(tex, 4 + i * 4);

                            if (tofs + 22 > tex.getCount())
                                continue;
                            String tname(reinterpret_cast<char const*>(&tex[tofs]), 8);
                            size_t q = tname.findFirstOf('\0');

                            if (q != String::InvalidIndex)
                                tname.resize(q);
                            size_t p = tname.find_last_not_of(' ');

                            if (p != String::InvalidIndex)
                                tname.resize(p + 1);
                            else
                                tname.removeAll();
                            tname = StringUtilities::toUpper(tname);
                            // Create a synthetic path so Image provider can compose: "...!/TEXTURE1::NAME"
                            String synth = enumPtr->combinePaths("", String("TEXTURE1::") + tname);
                            out.append({tname, synth, ContentKind::Texture, 0});
                        }
                    }
                }
            }
        }
    }

    void GameView::buildAggregatedContent(Vector<ContentItem>& out)
    {
        for (auto const& src : detection.sources)
        {
            if (FileUtilities::isDirectory(src.path) && !ec)
                continue;
            Provider* base = extensionService ? extensionService->getProviderForFile(src.path, "archive") : nullptr;
            if (ArchiveProvider* archiveProvider = dynamic_cast<ArchiveProvider*>(base))
            {
                ArchiveEnumerator arch(archiveProvider, src.path, systemService);
                if (arch.openArchive())
                {
                    buildContentFromEnumerator(&arch, out);
                }
            }
        }
    }

    bool GameView::typePass(ContentItem const& it) const
    {
        switch (it.kind)
        {
            case ContentKind::Palette:
                return contentTypeFilter.showPalette;
            case ContentKind::Colormap:
                return contentTypeFilter.showColormap;
            case ContentKind::ImageFlat:
                return contentTypeFilter.showFlat;
            case ContentKind::ImagePatch:
                return contentTypeFilter.showPatch;
            case ContentKind::ImageSprite:
                return contentTypeFilter.showSprite;
            case ContentKind::Texture:
                return contentTypeFilter.showTexture;
            case ContentKind::TextScreen:
                return contentTypeFilter.showTextScreen;
            case ContentKind::SoundDigital:
                return contentTypeFilter.showSoundDigital;
            case ContentKind::SoundPCSpeaker:
                return contentTypeFilter.showSoundPCSpeaker;
            case ContentKind::Music:
                return contentTypeFilter.showMusic;
            case ContentKind::Map:
                return contentTypeFilter.showMap;
        }
        return true;
    }

    void GameView::applyFiltersAndSort()
    {
        contentViewItems.removeAll();
        // Type filter and text search
        for (auto const& it : contentItems)
        {
            if (!typePass(it))
                continue;
            if (!contentSearchText.isEmpty())
            {
                String nameLower = it.name;
                String query = contentSearchText;
                nameLower = StringUtilities::toLower(nameLower);
                query = StringUtilities::toLower(query);
                if (nameLower.findFirstOf(query) == String::InvalidIndex)
                    continue;
            }
            contentViewItems.append(it);
        }
        // Sort
        sortContentItems();
        // Apply sort to view items as well
        auto keyKind = [](ContentKind k) -> int
        {
            switch (k)
            {
                case ContentKind::Palette:
                    return 0;
                case ContentKind::Colormap:
                    return 1;
                case ContentKind::ImageFlat:
                    return 2;
                case ContentKind::ImagePatch:
                    return 3;
                case ContentKind::ImageSprite:
                    return 4;
                case ContentKind::Texture:
                    return 5;
                case ContentKind::TextScreen:
                    return 6;
                case ContentKind::SoundDigital:
                    return 7;
                case ContentKind::SoundPCSpeaker:
                    return 8;
                case ContentKind::Music:
                    return 9;
                case ContentKind::Map:
                    return 10;
            }

            return 99;
        };
        std::sort(contentViewItems.begin(), contentViewItems.end(), [&](ContentItem const& a, ContentItem const& b)
                  {
                      if (contentSortColumn == ContentSortColumn::Name)
                      {
                          int cmpLocal = static_cast<int>(a.name.compare(b.name));
                          return contentSortAscending ? (cmpLocal < 0) : (cmpLocal > 0);
                      }
                      int akLocal = keyKind(a.kind), bkLocal = keyKind(b.kind);
                      if (akLocal != bkLocal)
                          return contentSortAscending ? (akLocal < bkLocal) : (akLocal > bkLocal);
                      int cmpLocal = static_cast<int>(a.name.compare(b.name));
                      return contentSortAscending ? (cmpLocal < 0) : (cmpLocal > 0);
                  });
    }

    void GameView::renderContentToolBar()
    {
        if (ImGui::beginChild("ContentToolBar", ImVec2(0, 64), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar))
        {
            // View menu button (align with FilesView)
            if (ImGui::button("👁 View##ContentViewMenu"))
            {
                ImGui::openPopup("ContentViewOptionsPopup");
            }
            // Force size every frame to prevent progressive shrink from auto-resize
            ImGui::setNextWindowSize(ImVec2(320, 0), ImGui::Cond::Always);
            if (ImGui::beginPopup("ContentViewOptionsPopup"))
            {
                // VIEW MODE
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::text("VIEW MODE");
                ImGui::popStyleColor();
                ImGui::separator();
                if (ImGui::menuItem("📃 List", nullptr, contentViewMode == ContentViewMode::List))
                {
                    contentViewMode = ContentViewMode::List;
                }
                if (ImGui::menuItem("📋 Columns", nullptr, contentViewMode == ContentViewMode::Columns))
                {
                    contentViewMode = ContentViewMode::Columns;
                }
                if (ImGui::menuItem("🖼 Icons", nullptr, contentViewMode == ContentViewMode::Icons))
                {
                    contentViewMode = ContentViewMode::Icons;
                }

                ImGui::spacing();
                // SORTING
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::text("SORT BY");
                ImGui::popStyleColor();
                ImGui::separator();
                if (ImGui::menuItem("Name", nullptr, contentSortColumn == ContentSortColumn::Name))
                {
                    contentSortColumn = ContentSortColumn::Name;
                }
                if (ImGui::menuItem("Type", nullptr, contentSortColumn == ContentSortColumn::Type))
                {
                    contentSortColumn = ContentSortColumn::Type;
                }
                ImGui::spacing();
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::text("SORT ORDER");
                ImGui::popStyleColor();
                ImGui::separator();
                if (ImGui::menuItem("🔼 Ascending", nullptr, contentSortAscending))
                {
                    contentSortAscending = true;
                }
                if (ImGui::menuItem("🔽 Descending", nullptr, !contentSortAscending))
                {
                    contentSortAscending = false;
                }

                // THUMBNAIL SIZE (for Icons view)
                ImGui::spacing();
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::text("THUMBNAIL SIZE");
                ImGui::popStyleColor();
                ImGui::separator();
                ImGui::setNextItemWidth(-1.0f);
                float size = contentThumbnailSize;
                if (ImGui::SliderFloat("##ContentThumbSize", &size, 32.0f, 256.0f, "%.0f px"))
                {
                    contentThumbnailSize = size;
                }
                if (ImGui::beginMenu("📐 Presets"))
                {
                    if (ImGui::menuItem("32px"))
                        contentThumbnailSize = 32.0f;

                    if (ImGui::menuItem("64px"))
                        contentThumbnailSize = 64.0f;

                    if (ImGui::menuItem("96px"))
                        contentThumbnailSize = 96.0f;

                    if (ImGui::menuItem("128px"))
                        contentThumbnailSize = 128.0f;

                    if (ImGui::menuItem("192px"))
                        contentThumbnailSize = 192.0f;

                    if (ImGui::menuItem("256px"))
                        contentThumbnailSize = 256.0f;
                    ImGui::endMenu();
                }

                ImGui::endPopup();
            }

            ImGui::sameLine();
            // Content type filter as a popup menu with Select All/None
            if (ImGui::button("🧩 Types"))
            {
                ImGui::openPopup("ContentTypeFilterPopup");
            }

            if (ImGui::beginPopup("ContentTypeFilterPopup"))
            {
                // Keep the popup open after interacting with items (use inverted new flag)
                ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
                if (ImGui::menuItem("Select All"))
                {
                    contentTypeFilter.showPalette = true;
                    contentTypeFilter.showColormap = true;
                    contentTypeFilter.showFlat = true;
                    contentTypeFilter.showPatch = true;
                    contentTypeFilter.showSprite = true;
                    contentTypeFilter.showTexture = true;
                    contentTypeFilter.showTextScreen = true;
                    contentTypeFilter.showSoundDigital = true;
                    contentTypeFilter.showSoundPCSpeaker = true;
                    contentTypeFilter.showMusic = true;
                    contentTypeFilter.showMap = true;
                }
                if (ImGui::menuItem("Select None"))
                {
                    contentTypeFilter.showPalette = false;
                    contentTypeFilter.showColormap = false;
                    contentTypeFilter.showFlat = false;
                    contentTypeFilter.showPatch = false;
                    contentTypeFilter.showSprite = false;
                    contentTypeFilter.showTexture = false;
                    contentTypeFilter.showTextScreen = false;
                    contentTypeFilter.showSoundDigital = false;
                    contentTypeFilter.showSoundPCSpeaker = false;
                    contentTypeFilter.showMusic = false;
                    contentTypeFilter.showMap = false;
                }
                ImGui::separator();
                bool sp = contentTypeFilter.showPalette;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::Palette)) + " Palette"), nullptr, sp))
                {
                    contentTypeFilter.showPalette = !sp;
                }
                bool sc = contentTypeFilter.showColormap;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::Colormap)) + " Colormap"), nullptr, sc))
                {
                    contentTypeFilter.showColormap = !sc;
                }
                bool sf = contentTypeFilter.showFlat;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::ImageFlat)) + " Flat"), nullptr, sf))
                {
                    contentTypeFilter.showFlat = !sf;
                }
                bool spatch = contentTypeFilter.showPatch;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::ImagePatch)) + " Patch"), nullptr, spatch))
                {
                    contentTypeFilter.showPatch = !spatch;
                }
                bool ss = contentTypeFilter.showSprite;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::ImageSprite)) + " Sprite"), nullptr, ss))
                {
                    contentTypeFilter.showSprite = !ss;
                }
                bool st = contentTypeFilter.showTexture;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::Texture)) + " Texture"), nullptr, st))
                {
                    contentTypeFilter.showTexture = !st;
                }
                bool sts = contentTypeFilter.showTextScreen;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::TextScreen)) + " Text Screen"), nullptr, sts))
                {
                    contentTypeFilter.showTextScreen = !sts;
                }
                bool sds = contentTypeFilter.showSoundDigital;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::SoundDigital)) + " Audio (Digital)"), nullptr, sds))
                {
                    contentTypeFilter.showSoundDigital = !sds;
                }
                bool sps = contentTypeFilter.showSoundPCSpeaker;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::SoundPCSpeaker)) + " Audio (PC Speaker)"), nullptr, sps))
                {
                    contentTypeFilter.showSoundPCSpeaker = !sps;
                }
                bool smu = contentTypeFilter.showMusic;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::Music)) + " Music"), nullptr, smu))
                {
                    contentTypeFilter.showMusic = !smu;
                }
                bool smap = contentTypeFilter.showMap;
                if (ImGui::menuItem((String(getContentKindIcon(ContentKind::Map)) + " Map"), nullptr, smap))
                {
                    contentTypeFilter.showMap = !smap;
                }
                ImGui::PopItemFlag();
                ImGui::endPopup();
            }

            ImGui::sameLine();
            if (ImGui::button("🔍"))
            {
                showFilterBar = !showFilterBar;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Toggle Filter (Ctrl+F)");
            }

            // Inline filter bar (optional)
            if (showFilterBar)
            {
                ImGui::separator();
                ImGui::textDisabled("Filter:");
                ImGui::sameLine();
                char buf[256];
                buf[0] = '\0';
                StringUtilities::safeCopy(buf, contentSearchText, sizeof(buf));
                ImGui::setNextItemWidth(-80);
                if (ImGui::inputText("##ContentFilter", buf, sizeof(buf), ImGui::InputTextFlags::AutoSelectAll))
                {
                    contentSearchText = buf;
                }
                ImGui::sameLine();
                if (ImGui::SmallButton("Clear"))
                {
                    contentSearchText.removeAll();
                }
            }
        }
        ImGui::endChild();
    }

    void GameView::renderGameToolBar()
    {
        if (ImGui::beginChild("GameViewToolBar", ImVec2(0, 36), ImGui::ChildFlags::FrameStyle, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            ImGui::textDisabled("Panels:");
            ImGui::sameLine();
            bool prevSources = showSourcesPanel;
            bool prevInfo = showInfoPanel;
            bool prevContent = showContentTab;
            bool prevFiles = showFilesTab;
            if (ImGui::checkbox("📦 Sources", &showSourcesPanel))
            {
                if (showSourcesPanel && !prevSources)
                {
                    requestFocusSources = true;
                }
            }
            ImGui::sameLine();
            if (ImGui::checkbox("📰 Info", &showInfoPanel))
            {
                if (showInfoPanel && !prevInfo)
                {
                    requestFocusInfo = true;
                }
            }
            ImGui::sameLine();
            if (ImGui::checkbox("📁 Content", &showContentTab))
            {
                if (showContentTab && !prevContent)
                {
                    requestFocusContent = true;
                    activeChild = ActiveChild::Content;
                }
            }
            ImGui::sameLine();
            if (ImGui::checkbox("📂 Files", &showFilesTab))
            {
                if (showFilesTab && !prevFiles)
                {
                    requestFocusFiles = true;
                    activeChild = ActiveChild::Files;
                }
            }
        }
        ImGui::endChild();
    }
    const char* GameView::getContentKindIcon(ContentKind kind) const
    {
        switch (kind)
        {
            case ContentKind::Palette:
                return "🎨";
            case ContentKind::Colormap:
                return "🖼️";
            case ContentKind::ImageFlat:
                return "🧱";
            case ContentKind::ImagePatch:
                return "🖼️";
            case ContentKind::ImageSprite:
                return "🧍";
            case ContentKind::Texture:
                return "🧩";
            case ContentKind::TextScreen:
                return "🖥️";
            case ContentKind::SoundDigital:
                return "🔊";
            case ContentKind::SoundPCSpeaker:
                return "🔈";
            case ContentKind::Music:
                return "🎵";
            case ContentKind::Map:
                return "🗺";
        }
        return "📦";
    }

    void GameView::renderContentList()
    {
        applyFiltersAndSort();
        for (size_t i = 0; i < contentViewItems.getCount(); ++i)
        {
            ContentItem const& it = contentViewItems[i];
            bool const isSelected = (std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end());
            String const sizeStr = FileUtilities::formatFileSize(it.size);
            String const label = String(getContentKindIcon(it.kind)) + " " + it.name + "  (" + sizeStr + ")" + String("##c_list_") + StringUtilities::toString(i);
            if (ImGui::selectable(label, isSelected, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick))
            {
                // Click selection handling
                ImGuiIO& io = ImGui::GetIO();
                if (io.KeyCtrl || io.KeySuper)
                {
                    int idx = static_cast<int>(i);
                    auto itSel = std::find(selectedIndices.begin(), selectedIndices.end(), idx);

                    if (itSel != selectedIndices.end())
                        selectedIndices.remove(itSel);
                    else
                        selectedIndices.append(idx);
                }
                else
                {
                    selectedIndices.removeAll();
                    selectedIndices.append(static_cast<int>(i));
                }
                // Double-click to open
                if (ImGui::isMouseDoubleClicked(0) && onFileAction)
                {
                    FileInfo fi;
                    fi.name = it.name;
                    fi.fullPath = it.path;
                    fi.extension = (it.kind == ContentKind::Palette ? "palette" : (it.kind == ContentKind::Colormap ? "colormap" : ""));
                    fi.type = FileType::Regular;
                    fi.size = it.size;

                    if (onFileAction)
                        onFileAction(fi, "open");
                }
                // Notify selection change
                if (onSelectionChanged)
                {
                    Vector<FileInfo> sel;

                    for (int si : selectedIndices)
                    {
                        if (si >= 0 && si < static_cast<int>(contentViewItems.getCount()))
                        {
                            FileInfo fi;
                            fi.name = contentViewItems[static_cast<size_t>(si)].name;
                            fi.fullPath = contentViewItems[static_cast<size_t>(si)].path;
                            fi.type = FileType::Regular;
                            fi.size = contentViewItems[static_cast<size_t>(si)].size;
                            sel.append(fi);
                        }
                    }
                    onSelectionChanged(sel);
                }
            }
            // Context menu
            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                // Ensure item is selected before opening menu
                if (!isSelected)
                {
                    selectedIndices.removeAll();
                    selectedIndices.append(static_cast<int>(i));

                    if (onSelectionChanged)
                    {
                        Vector<FileInfo> sel;
                        FileInfo fi;
                        fi.name = it.name;
                        fi.fullPath = it.path;
                        fi.type = FileType::Regular;
                        fi.size = it.size;
                        sel.append(fi);
                        onSelectionChanged(sel);
                    }
                }
                ImGui::openPopup((String("ContentContextMenu_") + StringUtilities::toString(i)));
            }

            if (ImGui::beginPopup((String("ContentContextMenu_") + StringUtilities::toString(i))))
            {
                FileInfo fi;
                fi.name = it.name;
                fi.fullPath = it.path;
                fi.extension = (it.kind == ContentKind::Palette ? "palette" : (it.kind == ContentKind::Colormap ? "colormap" : ""));
                fi.type = FileType::Regular;
                fi.size = it.size;
                showItemContextMenu(fi);
                ImGui::endPopup();
            }
        }
    }

    void GameView::sortContentItems()
    {
        auto keyKind = [](ContentKind k) -> int
        {
            switch (k)
            {
                case ContentKind::Palette:
                    return 0;
                case ContentKind::Colormap:
                    return 1;
                case ContentKind::ImageFlat:
                    return 2;
                case ContentKind::ImagePatch:
                    return 3;
                case ContentKind::ImageSprite:
                    return 4;
                case ContentKind::Texture:
                    return 5;
                case ContentKind::TextScreen:
                    return 6;
                case ContentKind::SoundDigital:
                    return 7;
                case ContentKind::SoundPCSpeaker:
                    return 8;
                case ContentKind::Music:
                    return 9;
                case ContentKind::Map:
                    return 10;
            }

            return 99;
        };
        std::sort(contentItems.begin(), contentItems.end(), [&](ContentItem const& a, ContentItem const& b)
                  {
                      if (contentSortColumn == ContentSortColumn::Name)
                      {
                          int cmpLocal = static_cast<int>(a.name.compare(b.name));
                          return contentSortAscending ? (cmpLocal < 0) : (cmpLocal > 0);
                      }
                      int akLocal = keyKind(a.kind), bkLocal = keyKind(b.kind);
                      if (akLocal != bkLocal)
                          return contentSortAscending ? (akLocal < bkLocal) : (akLocal > bkLocal);
                      int cmpLocal = static_cast<int>(a.name.compare(b.name));
                      return contentSortAscending ? (cmpLocal < 0) : (cmpLocal > 0);
                  });
    }

    void GameView::renderContentColumns()
    {
        if (ImGui::beginTable("ContentColumns", 3, ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders | ImGui::TableFlags::Resizable | ImGui::TableFlags::ScrollY))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 160.0f);
            ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableHeadersRow();
            // Clickable headers
            if (ImGui::isItemClicked(ImGui::MouseButton::Left))
            {
                contentSortColumn = ContentSortColumn::Name;
                contentSortAscending = !contentSortAscending;
            }
            ImGui::tableSetColumnIndex(1);
            if (ImGui::isItemClicked(ImGui::MouseButton::Left))
            {
                contentSortColumn = ContentSortColumn::Type;
                contentSortAscending = !contentSortAscending;
            }
            ImGui::tableSetColumnIndex(0);
            applyFiltersAndSort();

            for (size_t i = 0; i < contentViewItems.getCount(); ++i)
            {
                ContentItem const& it = contentViewItems[i];
                ImGui::tableNextRow();
                ImGui::TableNextColumn();
                bool const isSelected = (std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end());
                String const label = String(getContentKindIcon(it.kind)) + " " + it.name + String("##c_col_") + StringUtilities::toString(i);
                bool const activated = ImGui::selectable(label, isSelected, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick);
                if (activated && ImGui::isMouseDoubleClicked(0) && onFileAction)
                {
                    FileInfo fi;
                    fi.name = it.name;
                    fi.fullPath = it.path;
                    fi.extension = (it.kind == ContentKind::Palette ? "palette" : (it.kind == ContentKind::Colormap ? "colormap" : ""));
                    fi.type = FileType::Regular;
                    fi.size = it.size;

                    if (onFileAction)
                        onFileAction(fi, "open");
                }
                // Click selection handling (single/multi)
                if (activated)
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (io.KeyCtrl || io.KeySuper)
                    {
                        int idx = static_cast<int>(i);
                        auto itSel = std::find(selectedIndices.begin(), selectedIndices.end(), idx);
                        if (itSel != selectedIndices.end())
                            selectedIndices.remove(itSel);
                        else
                            selectedIndices.append(idx);
                    }
                    else
                    {
                        selectedIndices.removeAll();
                        selectedIndices.append(static_cast<int>(i));
                    }

                    if (onSelectionChanged)
                    {
                        Vector<FileInfo> sel;
                        for (int si : selectedIndices)
                        {
                            if (si >= 0 && si < static_cast<int>(contentViewItems.getCount()))
                            {
                                FileInfo sfi;
                                sfi.name = contentViewItems[static_cast<size_t>(si)].name;
                                sfi.fullPath = contentViewItems[static_cast<size_t>(si)].path;
                                sfi.type = FileType::Regular;
                                sfi.size = contentViewItems[static_cast<size_t>(si)].size;
                                sel.append(sfi);
                            }
                        }
                        onSelectionChanged(sel);
                    }
                }
                // Context menu
                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    // Ensure selection includes this row
                    if (!isSelected)
                    {
                        selectedIndices.removeAll();
                        selectedIndices.append(static_cast<int>(i));
                        if (onSelectionChanged)
                        {
                            Vector<FileInfo> sel;
                            FileInfo sfi;
                            sfi.name = it.name;
                            sfi.fullPath = it.path;
                            sfi.type = FileType::Regular;
                            sfi.size = it.size;
                            sel.append(sfi);
                            onSelectionChanged(sel);
                        }
                    }
                    ImGui::openPopup((String("ContentContextMenu_") + StringUtilities::toString(i)));
                }
                if (ImGui::beginPopup((String("ContentContextMenu_") + StringUtilities::toString(i))))
                {
                    FileInfo fi;
                    fi.name = it.name;
                    fi.fullPath = it.path;
                    fi.extension = (it.kind == ContentKind::Palette ? "palette" : (it.kind == ContentKind::Colormap ? "colormap" : ""));
                    fi.type = FileType::Regular;
                    fi.size = it.size;
                    showItemContextMenu(fi);
                    ImGui::endPopup();
                }
                ImGui::TableNextColumn();
                switch (it.kind)
                {
                    case ContentKind::Palette:
                        ImGui::text("Palette");
                        break;
                    case ContentKind::Colormap:
                        ImGui::text("Colormap");
                        break;
                    case ContentKind::ImageFlat:
                        ImGui::text("Flat");
                        break;
                    case ContentKind::ImagePatch:
                        ImGui::text("Patch");
                        break;
                    case ContentKind::ImageSprite:
                        ImGui::text("Sprite");
                        break;
                    case ContentKind::Texture:
                        ImGui::text("Texture");
                        break;
                    case ContentKind::TextScreen:
                        ImGui::text("Text Screen");
                        break;
                    case ContentKind::SoundDigital:
                        ImGui::text("Sound (Digital)");
                        break;
                    case ContentKind::SoundPCSpeaker:
                        ImGui::text("Sound (PC Speaker)");
                        break;
                    case ContentKind::Music:
                        ImGui::text("Music");
                        break;
                    case ContentKind::Map:
                        ImGui::text("Map");
                        break;
                }
                ImGui::TableNextColumn();
                ImGui::text(FileUtilities::formatFileSize(it.size));
            }
            ImGui::endTable();
        }
    }

    void GameView::renderContentIcons()
    {
        float const iconSize = contentThumbnailSize;
        float const itemWidth = iconSize + 20.0f;
        float const itemHeight = iconSize + 48.0f; // icon + name + padding
        ImVec2 const available = ImGui::getContentSize();
        int const columns = std::max(1, static_cast<int>(available.x / itemWidth));
        if (ImGui::beginChild("ContentIconsView", ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            applyFiltersAndSort();

            for (size_t i = 0; i < contentViewItems.getCount(); ++i)
            {
                int const column = static_cast<int>(i % columns);
                int const row = static_cast<int>(i / columns);
                ImVec2 const itemPos(column * itemWidth, row * itemHeight);
                ImGui::SetCursorPos(itemPos);
                ImGui::pushID(static_cast<int>(i));
                bool const clicked = ImGui::invisibleButton("##ContentIcon", ImVec2(itemWidth, itemHeight), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
                (void)clicked; // Suppress unused warning
                bool const hovered = ImGui::isItemHovered();
                ImVec2 const rectMin = ImGui::GetItemRectMin();
                ImVec2 const rectMax = ImGui::GetItemRectMax();
                // Click selection handling
                if (clicked && ImGui::isItemClicked(ImGui::MouseButton::Left))
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (io.KeyCtrl || io.KeySuper)
                    {
                        int idx = static_cast<int>(i);
                        auto itSel = std::find(selectedIndices.begin(), selectedIndices.end(), idx);
                        if (itSel != selectedIndices.end())
                            selectedIndices.remove(itSel);
                        else
                            selectedIndices.append(idx);
                    }
                    else
                    {
                        selectedIndices.removeAll();
                        selectedIndices.append(static_cast<int>(i));
                    }

                    if (onSelectionChanged)
                    {
                        Vector<FileInfo> sel;
                        for (int si : selectedIndices)
                        {
                            if (si >= 0 && si < static_cast<int>(contentViewItems.getCount()))
                            {
                                FileInfo sfi;
                                sfi.name = contentViewItems[static_cast<size_t>(si)].name;
                                sfi.fullPath = contentViewItems[static_cast<size_t>(si)].path;
                                sfi.type = FileType::Regular;
                                sfi.size = contentViewItems[static_cast<size_t>(si)].size;
                                sel.append(sfi);
                            }
                        }
                        onSelectionChanged(sel);
                    }
                }
                // Draw selection/hover highlight after updating selection to reflect immediately
                bool const isSelected = (std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end());
                if (isSelected)
                {
                    // Use standard header colors for selection consistency with other views
                    ImU32 const fillCol = ImGui::getColorU32(ImGui::Color::HeaderActive);
                    ImU32 const borderCol = ImGui::getColorU32(ImGui::Color::Border);
                    ImGui::GetWindowDrawList()->AddRectFilled(rectMin, rectMax, fillCol, 6.0f);
                    ImGui::GetWindowDrawList()->AddRect(rectMin, rectMax, borderCol, 6.0f, ImDrawFlags_RoundCornersAll, 2.0f);
                }
                else if (hovered)
                {
                    ImU32 const hoverCol = ImGui::getColorU32(ImGui::Color::HeaderHovered);
                    ImGui::GetWindowDrawList()->AddRectFilled(rectMin, rectMax, hoverCol, 6.0f);
                }
                // Context menu
                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    // Ensure item is selected before menu
                    if (!isSelected)
                    {
                        selectedIndices.removeAll();
                        selectedIndices.append(static_cast<int>(i));
                        if (onSelectionChanged)
                        {
                            Vector<FileInfo> sel;
                            FileInfo sfi;
                            sfi.name = contentViewItems[i].name;
                            sfi.fullPath = contentViewItems[i].path;
                            sfi.type = FileType::Regular;
                            sfi.size = contentViewItems[i].size;
                            sel.append(sfi);
                            onSelectionChanged(sel);
                        }
                    }
                    ImGui::openPopup((String("ContentContextMenu_") + StringUtilities::toString(i)));
                }
                if (ImGui::beginPopup((String("ContentContextMenu_") + StringUtilities::toString(i))))
                {
                    ContentItem const& it2 = contentViewItems[i];
                    FileInfo fi;
                    fi.name = it2.name;
                    fi.fullPath = it2.path;
                    fi.extension = (it2.kind == ContentKind::Palette ? "palette" : (it2.kind == ContentKind::Colormap ? "colormap" : ""));
                    fi.type = FileType::Regular;
                    fi.size = it2.size;
                    showItemContextMenu(fi);
                    ImGui::endPopup();
                }
                // Icon (glyph) centered and scaled to iconSize
                ImVec2 const iconPos(itemPos.x + (itemWidth - iconSize) * 0.5f, itemPos.y + 8.0f);
                ImGui::SetCursorPos(iconPos);
                float const base = ImGui::GetFontSize();
                float const scale = iconSize / base;
                ImGui::setWindowFontScale(scale);
                ImGui::text(getContentKindIcon(contentViewItems[i].kind));
                ImGui::setWindowFontScale(1.0f);
                // Name and size centered below
                String sizeStr = FileUtilities::formatFileSize(contentViewItems[i].size);
                String nameAndSize = contentViewItems[i].name + "\n" + sizeStr;
                ImVec2 const nameSz = ImGui::measureText(nameAndSize);
                ImVec2 const namePos(itemPos.x + (itemWidth - nameSz.x) * 0.5f, itemPos.y + iconSize + 16.0f);
                ImGui::SetCursorPos(namePos);
                ImGui::textWrapped(nameAndSize);
                // Double-click to open
                if (hovered && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left) && onFileAction)
                {
                    FileInfo fi;
                    fi.name = contentViewItems[i].name;
                    fi.fullPath = contentViewItems[i].path;
                    fi.extension = (contentViewItems[i].kind == ContentKind::Palette ? "palette" : (contentViewItems[i].kind == ContentKind::Colormap ? "colormap" : ""));
                    fi.type = FileType::Regular;
                    fi.size = contentViewItems[i].size;
                    onFileAction(fi, "open");
                }
                ImGui::popID();
            }
            ImGui::endChild();
        }
    }
}
