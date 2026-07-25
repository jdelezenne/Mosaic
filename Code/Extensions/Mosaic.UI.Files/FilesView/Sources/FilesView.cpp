#include "FilesView.hpp"
#include "FileService.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Platform/FileSystem.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"
#include "Mosaic/UI/Breadcrumb.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/MenuService.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <thread>

namespace Mosaic
{
    float constexpr SearchBoxWidth = 220.0f;

    FilesView::FilesView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
        , systemService(getService<SystemService>())
        , settingsService(getService<SettingsService>())
        , extensionService(getService<ExtensionService>())
        , fileService(getService<UI::FileService>())
        , systemIconService(getService<SystemIconService>())
    {
    }

    static ViewSettings::PreviewMode getGlobalPreviewMode()
    {
        String const previewMode = ExtensionSettings::get<String>("previewMode");
        if (previewMode == "Icon")
        {
            return ViewSettings::PreviewMode::Icon;
        }

        if (previewMode == "LiveThumbnail")
        {
            return ViewSettings::PreviewMode::LiveThumbnail;
        }
        return ViewSettings::PreviewMode::Thumbnail;
    }

    // Helper function to extract a meaningful folder name from a path
    static String getFolderNameFromPath(String const& path)
    {
        if (path.isEmpty())
        {
            return "";
        }

        Path const fsPath(Mosaic::Path(path).lexicallyNormal().string());

        // Get the filename (last component)
        String folderName = fsPath.filename();

        // If filename is empty (e.g., root path), use drive display name
        if (folderName.isEmpty())
        {
            // For root paths, try to get parent path and use its filename
            if (fsPath.hasParentPath())
            {
                folderName = fsPath.parentPath().filename();
            }

            // If still empty, get drive/volume display name
            if (folderName.isEmpty())
            {
                folderName = FileUtilities::getDriveDisplayName(path);
                if (folderName.isEmpty())
                {
                    folderName = fsPath.string();
                }
            }
        }

        return folderName;
    }

    static String getDriveLabelForPath(FileSystem* fileSystem, String const& path)
    {
        if (fileSystem == nullptr || fileSystem->getType() != FileSystemType::Platform)
        {
            return "";
        }

        FileSystem* fsEnum = dynamic_cast<FileSystem*>(fileSystem);
        if (fsEnum == nullptr)
        {
            return "";
        }

        // Use centralized volume path extraction
        String const volumePath = FileUtilities::getVolumePathFromPath(path);
        if (volumePath.isEmpty())
        {
            return "";
        }

#if defined(MOSAIC_PLATFORM_WINDOWS)
        // Extract drive letter for Windows drive info lookup
        if (volumePath.getCount() >= 2 && volumePath[1] == ':')
        {
            char const letter = StringUtilities::toUpper(String(1, volumePath[0]))[0];
            VolumeInfo const info = Platform::FileSystem::getVolumeInfo(String(1, letter));
            return info.label;
        }
        return "";
#else
        // Use volume path directly for macOS drive info lookup
        VolumeInfo const info = Platform::FileSystem::getVolumeInfo(volumePath);
        return info.label;
#endif
    }

    FilesView::~FilesView()
    {
        finalize();
    }

    bool FilesView::initialize()
    {
        fileSystem = std::make_unique<PlatformFileSystem>();
        repeatKey = -1;
        repeatNextTime = 0.0;
        repeatInterval = 0.0;
        repeatCount = 0;
        repeatExtend = false;

        registerSearchBox(&searchBox);

        String path = currentPath;

        if (fileSystem->getType() == FileSystemType::Platform)
        {
            if (path.isEmpty())
            {
                String const defaultPath = ExtensionSettings::get<String>("defaultPath");
                if (!defaultPath.isEmpty() && fileSystem->exists(defaultPath))
                {
                    path = defaultPath;
                }

                if (path.isEmpty())
                {
                    String const home = systemService.getKnownFolderPath(SystemService::KnownFolder::Home);

                    if (!home.isEmpty() && fileSystem->exists(home))
                    {
                        path = home;
                    }
                }

                if (path.isEmpty())
                {
                    auto roots = fileSystem->getRoots();
                    path = roots.isEmpty() ? String() : roots.front().path;
                }
            }

            bool const useFolderAsTitle = ExtensionSettings::get<bool>("useFolderAsTitle");
            if (useFolderAsTitle)
            {
                String titleName = getFolderNameFromPath(path);

                auto const entry = fileSystem->getEntry(path);
                if (entry.type == EntryType::Volume)
                {
                    String driveLabel = getDriveLabelForPath(fileSystem.get(), path);

                    if (!driveLabel.isEmpty())
                    {
                        titleName = driveLabel;
                    }
                }
                else if (FileUtilities::isRootPath(path))
                {
                    String driveLabel = getDriveLabelForPath(fileSystem.get(), path);

                    if (!driveLabel.isEmpty())
                    {
                        titleName = driveLabel;
                    }
                }

                if (titleName.isEmpty())
                {
                    resetTitle();
                }
                else
                {
                    setTitle(titleName);
                }
            }
            else
            {
                resetTitle();
            }

            if (homePath.isEmpty())
            {
                homePath = path;
            }
        }
        else
        {
            path.removeAll();

            if (!documentPath.isEmpty())
            {
                String const documentName = Path(documentPath).filename();
                if (!documentName.isEmpty())
                {
                    setTitle(documentName);
                }
            }
        }

        navigateToPath(path);
        return true;
    }

    void FilesView::registerViewSettings(UI::ViewSettings& viewSettings)
    {
        viewSettings.registerKey<String>("currentPath");
        viewSettings.registerKey<String>("homePath");

        viewSettings.registerKey<int>("options/mode", static_cast<int>(settings.mode));
        viewSettings.registerKey<int>("options/sortColumn", static_cast<int>(settings.sortColumn));
        viewSettings.registerKey<int>("options/sortOrder", static_cast<int>(settings.sortOrder));
        viewSettings.registerKey<bool>("options/showHiddenFiles", settings.showHiddenFiles);
        viewSettings.registerKey<bool>("options/showSystemFiles", settings.showSystemFiles);
        viewSettings.registerKey<bool>("options/groupDirectoriesFirst", settings.groupDirectoriesFirst);
        viewSettings.registerKey<float>("options/thumbnailSize", settings.thumbnailSize);
    }

    void FilesView::saveViewState(UI::ViewSettings const& viewSettings) const
    {
        viewSettings.set<String>("currentPath", currentPath);
        viewSettings.set<String>("homePath", homePath);

        viewSettings.set<int>("options/mode", static_cast<int>(settings.mode));
        viewSettings.set<int>("options/sortColumn", static_cast<int>(settings.sortColumn));
        viewSettings.set<int>("options/sortOrder", static_cast<int>(settings.sortOrder));
        viewSettings.set<bool>("options/showHiddenFiles", settings.showHiddenFiles);
        viewSettings.set<bool>("options/showSystemFiles", settings.showSystemFiles);
        viewSettings.set<bool>("options/groupDirectoriesFirst", settings.groupDirectoriesFirst);
        viewSettings.set<float>("options/thumbnailSize", settings.thumbnailSize);
    }

    void FilesView::loadViewState(UI::ViewSettings const& viewSettings)
    {
        String const restoredCurrent = viewSettings.get<String>("currentPath");
        if (!restoredCurrent.isEmpty())
        {
            currentPath = restoredCurrent;
        }
        homePath = viewSettings.get<String>("homePath");

        // Load options dropdown selections
        int const mode = viewSettings.get<int>("options/mode");
        settings.mode = static_cast<ViewMode>(mode);

        int const sortColumn = viewSettings.get<int>("options/sortColumn");
        settings.sortColumn = static_cast<SortColumn>(sortColumn);

        int const sortOrder = viewSettings.get<int>("options/sortOrder");
        settings.sortOrder = static_cast<SortOrder>(sortOrder);

        settings.showHiddenFiles = viewSettings.get<bool>("options/showHiddenFiles");
        settings.showSystemFiles = viewSettings.get<bool>("options/showSystemFiles");
        settings.groupDirectoriesFirst = viewSettings.get<bool>("options/groupDirectoriesFirst");
        settings.thumbnailSize = viewSettings.get<float>("options/thumbnailSize");
        // Preview mode is global via ExtensionSettings; not loaded per view
    }

    void FilesView::finalize()
    {
        thumbnailShutdown.store(true, std::memory_order_release);
        clearSelection();
        currentFiles.removeAll();
        navigationService.removeAll();
        fileSystem.reset();
    }

    void FilesView::handleNavigation()
    {
        if (fileSystem->getType() == FileSystemType::Platform)
        {
            bool const useFolderAsTitle = ExtensionSettings::get<bool>("useFolderAsTitle");
            if (useFolderAsTitle)
            {
                String base = getFolderNameFromPath(currentPath);

                auto const entry = fileSystem->getEntry(currentPath);
                if (entry.type == EntryType::Volume)
                {
                    String driveLabel = getDriveLabelForPath(fileSystem.get(), currentPath);

                    if (!driveLabel.isEmpty())
                    {
                        base = driveLabel;
                    }
                }
                else if (FileUtilities::isRootPath(currentPath))
                {
                    String driveLabel = getDriveLabelForPath(fileSystem.get(), currentPath);

                    if (!driveLabel.isEmpty())
                    {
                        base = driveLabel;
                    }
                }

                if (base.isEmpty())
                {
                    base = "Files";
                }

                setTitle(base);
            }
            else
            {
                setTitle("Files");
            }
        }
    }

    void FilesView::navigateToPath(String const& path)
    {
        if (!navigationService.isEmpty() && path == currentPath)
        {
            return;
        }

        String const newPath = path;

        loadDirectory(newPath);
        addToHistory(newPath);
        clearSelection();

        handleNavigation();
    }

    bool FilesView::openContext(String const& context)
    {
        if (context.isEmpty())
        {
            return false;
        }
        navigateToPath(context);
        return true;
    }

    bool FilesView::canSelect() const
    {
        return true;
    }

    void FilesView::navigateBack()
    {
        if (!getCanNavigateBack())
        {
            return;
        }

        --historyIndex;
        currentPath = navigationService[historyIndex];
        loadDirectory(currentPath);
        clearSelection();

        handleNavigation();
    }

    void FilesView::navigateForward()
    {
        if (!getCanNavigateForward())
        {
            return;
        }

        ++historyIndex;
        currentPath = navigationService[historyIndex];
        loadDirectory(currentPath);
        clearSelection();

        handleNavigation();
    }

    void FilesView::navigateUp()
    {
        if (fileSystem == nullptr)
        {
            return;
        }

        if (fileSystem->getType() == FileSystemType::Platform)
        {
            String const parentPath = fileSystem->getParentPath(currentPath);
            if (!parentPath.isEmpty() && parentPath != currentPath)
            {
                navigateToPath(parentPath);
            }
        }
        else
        {
            if (currentPath.isEmpty())
            {
                return;
            }

            String const parentPath = fileSystem->getParentPath(currentPath);

            if (parentPath.isEmpty() || parentPath == currentPath)
            {
                navigateToPath("");
            }
            else
            {
                navigateToPath(parentPath);
            }
        }
    }

    bool FilesView::refresh()
    {
        loadDirectory(currentPath);
        clearSelection();
        return true;
    }

    void FilesView::selectFile(int index)
    {
        if (index < 0 || index >= static_cast<int>(currentFiles.getCount()))
        {
            return;
        }

        selectedIndices.removeAll();
        selectedIndices.append(index);
        focusedIndex = index;

        updateSelection();
    }

    void FilesView::selectFiles(Vector<int> const& indices)
    {
        selectedIndices.removeAll();

        for (int index : indices)
        {
            if (index >= 0 && index < static_cast<int>(currentFiles.getCount()))
            {
                selectedIndices.append(index);
            }
        }

        if (!selectedIndices.isEmpty())
        {
            focusedIndex = selectedIndices[0];
        }

        updateSelection();
    }

    void FilesView::selectFileByName(String const& filename)
    {
        for (usize i = 0; i < currentFiles.getCount(); ++i)
        {
            if (currentFiles[i].name == filename)
            {
                selectFile(static_cast<int>(i));
                return;
            }
        }
    }

    void FilesView::selectAll()
    {
        selectedIndices.removeAll();
        selectedIndices.reserve(currentFiles.getCount());

        for (usize i = 0; i < currentFiles.getCount(); ++i)
        {
            selectedIndices.append(static_cast<int>(i));
        }

        if (!selectedIndices.isEmpty())
        {
            focusedIndex = selectedIndices[0];
        }

        updateSelection();
    }

    void FilesView::clearSelection()
    {
        selectedIndices.removeAll();
        focusedIndex = -1;
        updateSelection();
    }

    void FilesView::toggleSelection(int index)
    {
        if (index < 0 || index >= static_cast<int>(currentFiles.getCount()))
        {
            return;
        }

        auto iter = std::find(selectedIndices.begin(), selectedIndices.end(), index);
        if (iter != selectedIndices.end())
        {
            selectedIndices.removeAt(iter);
        }
        else
        {
            selectedIndices.append(index);
        }

        focusedIndex = index;
        updateSelection();
    }

    Vector<FileEntry> FilesView::getSelectedFiles() const
    {
        // While a context menu is open for a specific path (e.g., breadcrumb), treat it as the selection
        if (!activeContextPath.isEmpty())
        {
            Vector<FileEntry> overrideSel;
            if (fileSystem != nullptr && fileSystem->exists(activeContextPath))
            {
                overrideSel.append(fileSystem->getEntry(activeContextPath));
            }

            return overrideSel;
        }

        Vector<FileEntry> selected;
        selected.reserve(selectedIndices.getCount());

        for (int index : selectedIndices)
        {
            if (index >= 0 && index < static_cast<int>(currentFiles.getCount()))
            {
                selected.append(currentFiles[index]);
            }
        }

        return selected;
    }

    FileEntry const* FilesView::getFocusedFile() const
    {
        if (focusedIndex >= 0 && focusedIndex < static_cast<int>(currentFiles.getCount()))
        {
            return &currentFiles[focusedIndex];
        }

        return nullptr;
    }

    bool FilesView::hasSelection() const
    {
        return selectedIndices.getCount() > 0;
    }

    usize FilesView::getSelectionCount() const
    {
        return selectedIndices.getCount();
    }

    void FilesView::setViewSettings(ViewSettings const& newSettings)
    {
        settings = newSettings;

        needsSort = true;
    }

    void FilesView::setViewMode(ViewMode mode)
    {
        settings.mode = mode;
    }

    void FilesView::setSortColumn(SortColumn column)
    {
        if (settings.sortColumn == column)
        {
            toggleSortOrder();
        }
        else
        {
            settings.sortColumn = column;
            settings.sortOrder = SortOrder::Ascending;
        }

        needsSort = true;
    }

    void FilesView::setSortOrder(SortOrder order)
    {
        settings.sortOrder = order;

        needsSort = true;
    }

    void FilesView::toggleSortOrder()
    {
        settings.sortOrder = (settings.sortOrder == SortOrder::Ascending) ? SortOrder::Descending : SortOrder::Ascending;

        needsSort = true;
    }

    void FilesView::setFilterText(String const& filter)
    {
        filterText = filter;

        needsRefresh = true;
    }

    void FilesView::clearFilter()
    {
        filterText.removeAll();

        needsRefresh = true;
    }

    bool FilesView::getCanNavigateBack() const
    {
        return historyIndex > 0;
    }

    bool FilesView::getCanNavigateForward() const
    {
        return historyIndex < navigationService.getCount() - 1;
    }

    void FilesView::update()
    {
        // Always reflect the global preview mode from extension settings
        settings.previewMode = getGlobalPreviewMode();

        resetTitle();

        // Sync title to setting each frame so changes take effect immediately
        if (fileSystem != nullptr && fileSystem->getType() == FileSystemType::Platform)
        {
            bool useFolderAsTitle = ExtensionSettings::get<bool>("useFolderAsTitle");
            if (useFolderAsTitle)
            {
                String base = getFolderNameFromPath(currentPath);
                bool const isRoot = FileUtilities::isRootPath(currentPath);

                if (isRoot)
                {
                    String driveLabel = getDriveLabelForPath(fileSystem.get(), currentPath);

                    if (!driveLabel.isEmpty())
                    {
                        setTitle(driveLabel);
                    }
                }
                else
                {
                    setTitle(base);
                }
            }
        }

        if (needsRefresh)
        {
            filterFiles();

            needsSort = true;
            needsRefresh = false;
        }

        if (needsSort)
        {
            sortFiles();

            needsSort = false;
        }

        updateKeyboardNavigation();
    }

    void FilesView::renderToolBar()
    {
        renderNavigationButtons();

        ImGui::sameLine();
        float const contentWidth = ImGui::getContentSize().x;
        float const rightWidth = SearchBoxWidth + UI::Layout::getItemSpacing().x +
                                 UI::Layout::measureButtonWidth("$(device-camera) $(chevron-down)") + UI::Layout::getItemSpacing().x +
                                 UI::Layout::measureButtonWidth("$(tools) Options") + UI::Layout::getItemSpacing().x +
                                 UI::Layout::measureButtonWidth(Mosaic::UI::Codicon::ThreeBars) + UI::Layout::getItemSpacing().x;
        float const pathBarWidth = std::max(0.0f, contentWidth - rightWidth);

        renderPathBar(pathBarWidth);

        ImGui::sameLine();
        ImGui::setNextItemWidth(SearchBoxWidth);
        if (searchBox.render("##FileSearch", filterText, "Filter files...", SearchBoxWidth))
        {
            setFilterText(filterText);
        }

        ImGui::sameLine();
        thumbnailsDropdownButton.render(
            "FilesThumbnailOptionsPopup",
            []() -> bool
            {
                return ImGui::button("$(device-camera) $(chevron-down)");
            },
            [this]()
            {
                ImGui::setNextWindowSize(ImVec2(320, 0), ImGui::Cond::Always);
                renderThumbnailsOptionsMenu();
            });

        ImGui::sameLine();
        optionsDropdownButton.render(
            "FilesViewOptionsPopup",
            [&]() -> bool
            {
                return ImGui::button("$(tools) Options");
            },
            [this]()
            {
                ImGui::setNextWindowSize(ImVec2(320, 0), ImGui::Cond::Always);
                renderViewOptionsMenu();
                renderSortOptionsMenu();
            });

        ImGui::sameLine();
        viewOptionsButton.render(
            getId(),
            Mosaic::UI::Codicon::ThreeBars,
            [](SettingsService* settings, String const& viewId) -> bool
            {
                if (!settings)
                {
                    return false;
                }
                String const base = String("ui/views/") + viewId + "/options/";
                return settings->contains(base + "mode") ||
                       settings->contains(base + "sortColumn") ||
                       settings->contains(base + "sortOrder") ||
                       settings->contains(base + "showHiddenFiles") ||
                       settings->contains(base + "showSystemFiles") ||
                       settings->contains(base + "groupDirectoriesFirst") ||
                       settings->contains(base + "thumbnailSize");
            });
    }

    void FilesView::renderNavigationButtons()
    {
        renderNavigationButtonWithPopup(
            "$(arrow-left)",
            "Navigate Back (Alt+Left)",
            getCanNavigateBack(),
            [this]()
            {
                navigateBack();
            },
            [this]()
            {
                return getBackHistory();
            },
            [this](String const& path)
            {
                // Find the index of the selected path and navigate to iter
                auto iter = std::find(navigationService.begin(), navigationService.end(), path);
                if (iter != navigationService.end())
                {
                    usize targetIndex = std::distance(navigationService.begin(), iter);
                    navigateToHistoryIndex(targetIndex);
                }
            },
            backPopupState);

        ImGui::sameLine();
        renderNavigationButtonWithPopup(
            "$(arrow-right)",
            "Navigate Forward (Alt+Right)",
            getCanNavigateForward(),
            [this]()
            {
                navigateForward();
            },
            [this]()
            {
                return getForwardHistory();
            },
            [this](String const& path)
            {
                // Find the index of the selected path and navigate to iter
                auto iter = std::find(navigationService.begin(), navigationService.end(), path);
                if (iter != navigationService.end())
                {
                    usize targetIndex = std::distance(navigationService.begin(), iter);
                    navigateToHistoryIndex(targetIndex);
                }
            },
            forwardPopupState);

        ImGui::sameLine();
        bool canUp = false;
        if (fileSystem->getType() == FileSystemType::Platform)
        {
            String const parentPath = fileSystem->getParentPath(currentPath);
            canUp = !parentPath.isEmpty() && parentPath != currentPath;
        }
        else
        {
            canUp = !currentPath.isEmpty();
        }

        UI::Layout::renderToolBarButton(
            "$(arrow-up)", "Navigate Up (Alt+Up)", canUp, [this]()
            {
                navigateUp();
            });

        ImGui::sameLine();
        UI::Layout::renderToolBarButton(
            "$(home)", "Home", true, [this]()
            {
                if (fileSystem->getType() == FileSystemType::Platform)
                {
                    String target = homePath;

                    if (target.isEmpty())
                    {
                        target = getDefaultPlatformHomePath();
                    }
                    navigateToPath(target);
                }
                else
                {
                    navigateToPath("");
                }
            });

        ImGui::sameLine();
        UI::Layout::renderToolBarButton(
            "$(refresh)", "Refresh", true, [this]()
            {
                refresh();
            });
    }

    void FilesView::renderPathBar(float stretchWidth)
    {
        // If in text input mode, render the input field; otherwise render breadcrumb
        if (pathInputActive)
        {
            // Focus request when switching from breadcrumb to text
            if (pathInputFocusRequested)
            {
                ImGui::SetKeyboardFocusHere(0);
                pathInputFocusRequested = false;
            }

            ImGui::setNextItemWidth(stretchWidth);

            ImGui::InputTextFlags flags = ImGui::InputTextFlags::AutoSelectAll | ImGui::InputTextFlags::EnterReturnsTrue | ImGui::InputTextFlags::CallbackAlways;
            bool const committed = ImGui::inputText(
                "##PathBar",
                pathInputText,
                flags,
                &FilesView::pathInputTextCallback,
                this);

            // Initialize original when activated; mark that we got focus
            if (ImGui::isItemActivated())
            {
                pathInputOriginal = currentPath;
                pathInputHadFocus = true;
            }

            // Enter commit (via EnterReturnsTrue return value)
            if (committed)
            {
                String entered = pathInputText;
                entered = systemService.resolvePath(entered);

                bool canNavigate = true;
                if (fileSystem != nullptr)
                {
                    if (fileSystem->getType() == FileSystemType::Platform)
                    {
                        canNavigate = fileSystem->exists(entered);
                    }
                    else
                    {
                        canNavigate = entered.isEmpty() || fileSystem->exists(entered);
                    }
                }

                if (canNavigate && (entered != currentPath))
                {
                    navigateToPath(entered);
                    pathInputOriginal = entered;
                    pathInputText = entered;
                }
                else if (!canNavigate)
                {
                    // Invalid: revert to last good
                    pathInputText = pathInputOriginal;
                }

                pathInputActive = false;
                return;
            }

            // Esc revert
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            {
                pathInputText = pathInputOriginal;
                pathInputActive = false;
                return;
            }

            // If input loses focus without commit/escape, exit to breadcrumb mode
            if (!ImGui::isItemActive() && pathInputHadFocus)
            {
                pathInputText = pathInputOriginal;
                pathInputActive = false;
                pathInputHadFocus = false;
                return;
            }

            return;
        }

        // Build breadcrumb segments from current path and fileSystem type
        Vector<Breadcrumb::Segment> segments;

        if (fileSystem != nullptr)
        {
            FileSystemType const type = fileSystem->getType();
            if (type == FileSystemType::Platform)
            {
                Path fsPath(currentPath);

                // Root segment if absolute
                if (fsPath.isAbsolute())
                {
                    auto const root = FileUtilities::getRootLabelAndPath(fsPath.string());

                    if (!root.first.isEmpty() && !root.second.isEmpty())
                    {
                        segments.append({root.first, root.second});
                    }

                    // Build cumulative path for each component
                    Path cumulative = fsPath.rootPath();

                    for (auto const& part : fsPath.relativePath())
                    {
                        if (String(part.string()).isEmpty())
                        {
                            continue;
                        }
                        cumulative /= part;
                        Breadcrumb::Segment seg;
                        seg.label = part.string();
                        seg.path = cumulative.string();
                        segments.append(seg);
                    }
                }
                else
                {
                    // Relative path (rare here) — produce components without root
                    Path cumulative;

                    for (auto const& part : fsPath)
                    {
                        if (String(part.string()).isEmpty())
                        {
                            continue;
                        }
                        cumulative /= part;
                        Breadcrumb::Segment seg{part.string(), cumulative.string()};
                        segments.append(seg);
                    }
                }
            }
            else
            {
                // Archive/DiskImage: first segment is container name, path=""
                Breadcrumb::Segment rootSeg;
                rootSeg.label = fileSystem->getDisplayName();
                rootSeg.path = "";
                segments.append(rootSeg);

                // Split currentPath by '/'
                String accum;
                if (!currentPath.isEmpty())
                {
                    usize start = 0;
                    while (start <= currentPath.getCount())
                    {
                        usize slash = currentPath.findFirstOf('/', start);
                        String token = (slash == String::InvalidIndex) ? String(currentPath.substring(start)) : String(currentPath.substring(start, slash - start));
                        if (!token.isEmpty())
                        {
                            if (accum.isEmpty())
                            {
                                accum = token;
                            }
                            else
                            {
                                accum = (Path(accum) / token).string();
                            }
                            segments.append({token, accum});
                        }

                        if (slash == String::InvalidIndex)
                        {
                            break;
                        }
                        start = slash + 1;
                    }
                }
            }
        }

        // Render breadcrumb
        Breadcrumb::LeadingIcon leadingIcon;
        if (fileSystem != nullptr && fileSystem->getType() == FileSystemType::Platform)
        {
            Path fsPath(currentPath);
            {
                if (SystemIconCache const* icon = systemIconService.getIcon(fsPath.string(), true, SystemIconSize::Small))
                {
                    if (icon->isValid && icon->textureId != 0)
                    {
                        leadingIcon.type = Breadcrumb::LeadingIcon::Type::Image;
                        leadingIcon.textureId = static_cast<uintptr_t>(icon->textureId);
                        leadingIcon.imageSize = ImGui::GetFrameHeight() * 0.8f;
                    }
                    else
                    {
                        leadingIcon.type = Breadcrumb::LeadingIcon::Type::Text;
                        leadingIcon.text = "$(folder)";
                    }
                }
            }

            if (leadingIcon.type == Breadcrumb::LeadingIcon::Type::None)
            {
                leadingIcon.type = Breadcrumb::LeadingIcon::Type::Text;
                leadingIcon.text = "$(folder)";
            }
        }

        Breadcrumb::Result const br = breadcrumb.render("##PathBreadcrumb_" + getId(), segments, stretchWidth, &leadingIcon);
        if (br.clickedSegmentIndex >= 0 && !br.rightClicked)
        {
            navigateToPath(segments[br.clickedSegmentIndex].path);
        }
        else if (br.clickedEmptyArea)
        {
            // Switch to text mode
            pathInputActive = true;
            pathInputText = currentPath;
            pathInputOriginal = currentPath;
            pathInputSelectAllPending = true;
            pathInputFocusRequested = true;
        }

        // Breadcrumb context menu support
        if (br.rightClicked && br.clickedSegmentIndex >= 0)
        {
            activeContextPath = segments[br.clickedSegmentIndex].path;
            ImGui::openPopup("BreadcrumbContextMenu_" + getId());
        }
        else if (br.rightClickedEmpty)
        {
            activeContextPath.removeAll();
        }

        if (ImGui::beginPopup("BreadcrumbContextMenu_" + getId()))
        {
            if (!activeContextPath.isEmpty() && fileSystem != nullptr)
            {
                FileEntry const entryForMenu = fileSystem->getEntry(activeContextPath);
                renderFileContextMenu(entryForMenu);
            }
            ImGui::endPopup();
        }

        // Clear activeContextPath when popup closes on right release
        if (!ImGui::isPopupOpen("BreadcrumbContextMenu_" + getId()) && ImGui::isMouseReleased(ImGui::MouseButton::Right) && !activeContextPath.isEmpty())
        {
            activeContextPath.removeAll();
        }
    }

    int FilesView::pathInputTextCallback(ImGuiInputTextCallbackData* data)
    {
        FilesView* self = static_cast<FilesView*>(data->UserData);
        if (self == nullptr)
        {
            return 0;
        }

        if (self->pathInputSelectAllPending)
        {
            data->SelectionStart = 0;
            data->SelectionEnd = data->BufTextLen;
            data->CursorPos = data->BufTextLen;
            self->pathInputSelectAllPending = false;
        }
        return 0;
    }

    void FilesView::renderViewOptionsMenu()
    {
        // View Mode section header
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("VIEW MODE");
        ImGui::popStyleColor();
        ImGui::separator();

        // View mode selection
        if (ImGui::menuItem("📃 List", UI::formatShortcut("1"), settings.mode == ViewMode::List))
        {
            setViewMode(ViewMode::List);
        }

        if (ImGui::menuItem("📋 Columns", UI::formatShortcut("2"), settings.mode == ViewMode::Columns))
        {
            setViewMode(ViewMode::Columns);
        }

        if (ImGui::menuItem("🖼 Icons", UI::formatShortcut("3"), settings.mode == ViewMode::Icons))
        {
            setViewMode(ViewMode::Icons);
        }

        if (ImGui::menuItem("🏛 Tiles", UI::formatShortcut("4"), settings.mode == ViewMode::Tiles))
        {
            setViewMode(ViewMode::Tiles);
        }

        ImGui::spacing();

        // View Options section header
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("VIEW OPTIONS");
        ImGui::popStyleColor();
        ImGui::separator();

        // General options
        bool flatNow = flatView;
        if (ImGui::menuItem("Flat view", "", &flatNow))
        {
            if (flatView != flatNow)
            {
                flatView = flatNow;
                loadDirectory(currentPath);
                clearSelection();
            }
        }

        bool showHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        if (ImGui::menuItem("Show Hidden Files", UI::formatShortcut("H"), &showHidden))
        {
            ExtensionSettings::set("showHiddenFiles", showHidden);
            needsRefresh = true;
        }

        bool showSystem = ExtensionSettings::get<bool>("showSystemFiles");
        if (ImGui::menuItem("Show System Files", "", &showSystem))
        {
            ExtensionSettings::set("showSystemFiles", showSystem);
            needsRefresh = true;
        }

        bool groupDirs = settings.groupDirectoriesFirst;
        if (ImGui::menuItem("Group Directories First", "", &groupDirs))
        {
            settings.groupDirectoriesFirst = groupDirs;
            needsSort = true;
        }
    }

    void FilesView::renderThumbnailsOptionsMenu()
    {
        ImGui::spacing();
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("PREVIEW");
        ImGui::popStyleColor();
        ImGui::separator();
        ViewSettings::PreviewMode currentGlobal = getGlobalPreviewMode();
        if (ImGui::menuItem("Icon", "", currentGlobal == ViewSettings::PreviewMode::Icon))
        {
            ExtensionSettings::set("previewMode", String("Icon"));
        }

        if (ImGui::menuItem("Thumbnail", "", currentGlobal == ViewSettings::PreviewMode::Thumbnail))
        {
            ExtensionSettings::set("previewMode", String("Thumbnail"));
        }

        if (ImGui::menuItem("Live Thumbnail", "", currentGlobal == ViewSettings::PreviewMode::LiveThumbnail))
        {
            ExtensionSettings::set("previewMode", String("LiveThumbnail"));
        }
        // Thumbnail background option
        ImGui::spacing();
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("THUMBNAIL BACKGROUND");
        ImGui::popStyleColor();
        ImGui::separator();
        String bg = ExtensionSettings::get<String>("thumbnailBackground");
        if (ImGui::menuItem("Transparent", "", bg == "Transparent"))
        {
            ExtensionSettings::set("thumbnailBackground", String("Transparent"));
        }

        if (ImGui::menuItem("Checkered", "", bg == "Checkered"))
        {
            ExtensionSettings::set("thumbnailBackground", String("Checkered"));
        }

        if (ImGui::menuItem("Filled", "", bg == "Filled"))
        {
            ExtensionSettings::set("thumbnailBackground", String("Filled"));
        }

        if (ImGui::menuItem("Slashed", "", bg == "Slashed"))
        {
            ExtensionSettings::set("thumbnailBackground", String("Slashed"));
        }
    }

    void FilesView::renderThumbnailSizeControls()
    {
        // Only show for icon and tiles views
        if (settings.mode != ViewMode::Icons && settings.mode != ViewMode::Tiles)
        {
            return;
        }

        ImGui::spacing();

        // Thumbnail Size section header
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("THUMBNAIL SIZE");
        ImGui::popStyleColor();
        ImGui::separator();

        float thumbnailSize = settings.thumbnailSize;
        ImGui::setNextItemWidth(-1.0f); // Use full width available
        if (ImGui::SliderFloat("##ThumbnailSize", &thumbnailSize, 32.0f, 256.0f, "%.0f px"))
        {
            settings.thumbnailSize = thumbnailSize;
        }

        // Preset sizes submenu
        if (ImGui::beginMenu("📐 Presets"))
        {
            if (ImGui::menuItem("32px"))
            {
                settings.thumbnailSize = 32.0f;
            }

            if (ImGui::menuItem("64px"))
            {
                settings.thumbnailSize = 64.0f;
            }

            if (ImGui::menuItem("96px"))
            {
                settings.thumbnailSize = 96.0f;
            }

            if (ImGui::menuItem("128px"))
            {
                settings.thumbnailSize = 128.0f;
            }

            if (ImGui::menuItem("192px"))
            {
                settings.thumbnailSize = 192.0f;
            }

            if (ImGui::menuItem("256px"))
            {
                settings.thumbnailSize = 256.0f;
            }

            ImGui::endMenu();
        }
    }

    void FilesView::renderSortOptionsMenu()
    {
        ImGui::spacing();

        // Sorting section header
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("SORT BY");
        ImGui::popStyleColor();
        ImGui::separator();

        if (ImGui::menuItem("Name", "", settings.sortColumn == SortColumn::Name))
        {
            setSortColumn(SortColumn::Name);
        }

        if (ImGui::menuItem("Size", "", settings.sortColumn == SortColumn::Size))
        {
            setSortColumn(SortColumn::Size);
        }

        if (ImGui::menuItem("Type", "", settings.sortColumn == SortColumn::Type))
        {
            setSortColumn(SortColumn::Type);
        }

        if (ImGui::menuItem("Modified", "", settings.sortColumn == SortColumn::Modified))
        {
            setSortColumn(SortColumn::Modified);
        }

        // Sort Order section with both options and checkboxes
        ImGui::spacing();

        // Sort Order section header
        ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
        ImGui::text("SORT ORDER");
        ImGui::popStyleColor();
        ImGui::separator();

        // Show both ascending and descending options with checkboxes
        if (ImGui::menuItem("🔼 Ascending", "", settings.sortOrder == SortOrder::Ascending))
        {
            if (settings.sortOrder != SortOrder::Ascending)
            {
                setSortOrder(SortOrder::Ascending);
            }
        }

        if (ImGui::menuItem("🔽 Descending", "", settings.sortOrder == SortOrder::Descending))
        {
            if (settings.sortOrder != SortOrder::Descending)
            {
                setSortOrder(SortOrder::Descending);
            }
        }
    }

    void FilesView::renderStatusBar()
    {
        ImGui::text(formatFileCount());

        if (hasSelection())
        {
            ImGui::sameLine();
            ImGui::textFormat(" | {}", formatSelectionInfo());
        }

        {
            String const hiddenInfo = formatHiddenInfo();
            if (!hiddenInfo.isEmpty())
            {
                ImGui::sameLine();
                ImGui::textFormat(" | {}", hiddenInfo);
            }
        }

        if (isLoading)
        {
            ImGui::sameLine();
            ImGui::text(" | Loading...");
        }

        if (fileSystem != nullptr && fileSystem->getType() == FileSystemType::Archive)
        {
            ImGui::sameLine();
            ImGui::textFormat(" | Archive: {}", fileSystem->getDisplayName());
        }

        const char* viewLabel = "View";
        switch (settings.mode)
        {
            case ViewMode::List:
                viewLabel = "📃 View";
                break;
            case ViewMode::Columns:
                viewLabel = "📋 View";
                break;
            case ViewMode::Icons:
                viewLabel = "🖼 View";
                break;
            case ViewMode::Tiles:
                viewLabel = "🏛 View";
                break;
        }

        ImGui::sameLine();
        float avail = ImGui::getContentSize().x;

        String viewBtnText = String(viewLabel) + "$(chevron-down)";
        ImVec2 viewTextSize = ImGui::measureText(viewBtnText);
        float controlsWidth = viewTextSize.x;
        bool const showThumbControls = (settings.mode == ViewMode::Icons || settings.mode == ViewMode::Tiles);
        float const sliderWidth = showThumbControls ? 120.0f : 0.0f;
        ImVec2 sizeLabelSz = showThumbControls ? ImGui::measureText("Size") : ImVec2(0, 0);
        ImVec2 chevronSz = showThumbControls ? ImGui::measureText("$(chevron-down)") : ImVec2(0, 0);

        if (showThumbControls)
        {
            controlsWidth += 6.0f + sizeLabelSz.x + 6.0f + sliderWidth + 6.0f + chevronSz.x;
        }

        float offset = std::max(0.0f, avail - controlsWidth);
        ImGui::dummy(ImVec2(offset, 0.0f));

        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(0.0f, 0.0f));
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(6.0f, 0.0f));

        if (ImGui::smallButton((viewBtnText)))
        {
            ImGui::openPopup((String("FilesViewModePopup_") + getId()));
        }

        if (ImGui::beginPopup((String("FilesViewModePopup_") + getId())))
        {
            if (ImGui::menuItem("📃 List", "", settings.mode == ViewMode::List))
            {
                setViewMode(ViewMode::List);
            }

            if (ImGui::menuItem("📋 Columns", "", settings.mode == ViewMode::Columns))
            {
                setViewMode(ViewMode::Columns);
            }

            if (ImGui::menuItem("🖼 Icons", "", settings.mode == ViewMode::Icons))
            {
                setViewMode(ViewMode::Icons);
            }

            if (ImGui::menuItem("🏛 Tiles", "", settings.mode == ViewMode::Tiles))
            {
                setViewMode(ViewMode::Tiles);
            }

            ImGui::endPopup();
        }

        // Thumbnail size + layout controls (only for Icons/Tiles)
        if (showThumbControls)
        {
            ImGui::sameLine(0.0f, 6.0f);

            ImGui::text("Size");

            ImGui::sameLine(0.0f, 6.0f);

            float sz = settings.thumbnailSize;
            ImGui::setNextItemWidth(sliderWidth);
            if (ImGui::sliderFloat("##ThumbSizeStatus_" + getId(), &sz, 32.0f, 256.0f, "%.0f"))
            {
                settings.thumbnailSize = sz;
            }

            ImGui::sameLine(0.0f, 4.0f);

            if (ImGui::smallButton(("📐 Presets $(chevron-down)")))
            {
                ImGui::openPopup("ThumbPresetPopup_" + getId());
            }

            if (ImGui::beginPopup("ThumbPresetPopup_" + getId()))
            {
                if (ImGui::menuItem("32px"))
                {
                    settings.thumbnailSize = 32.0f;
                }
                if (ImGui::menuItem("64px"))
                {
                    settings.thumbnailSize = 64.0f;
                }
                if (ImGui::menuItem("96px"))
                {
                    settings.thumbnailSize = 96.0f;
                }
                if (ImGui::menuItem("128px"))
                {
                    settings.thumbnailSize = 128.0f;
                }
                if (ImGui::menuItem("192px"))
                {
                    settings.thumbnailSize = 192.0f;
                }
                if (ImGui::menuItem("256px"))
                {
                    settings.thumbnailSize = 256.0f;
                }
                ImGui::endPopup();
            }
        }

        ImGui::popStyleVar(2);
    }

    void FilesView::renderContent()
    {
        switch (settings.mode)
        {
            case ViewMode::List:
                renderListView();
                break;
            case ViewMode::Columns:
                renderColumnsView();
                break;
            case ViewMode::Icons:
                renderIconsView();
                break;
            case ViewMode::Tiles:
                renderTilesView();
                break;
        }
    }

    void FilesView::loadDirectory(String const& path)
    {
        if (fileSystem == nullptr)
        {
            return;
        }

        isLoading = true;
        currentPath = path;

        if (flatView)
        {
            auto filter = [this](FileEntry const& e) -> bool
            {
                return shouldShowFile(e);
            };
            allFiles = fileSystem->listRecursive(path, filter, nullptr);
        }
        else
        {
            allFiles = fileSystem->list(path);
        }
        filterFiles();
        sortFiles();

        isLoading = false;
    }

    void FilesView::sortFiles()
    {
        std::sort(currentFiles.begin(), currentFiles.end(), [this](FileEntry const& a, FileEntry const& b)
                  {
                      return compareFiles(a, b);
                  });
    }

    void FilesView::filterFiles()
    {
        currentFiles.removeAll();
        currentFiles.reserve(allFiles.getCount());
        for (FileEntry const& file : allFiles)
        {
            if (flatView)
            {
                if (file.isRegularFile() && shouldShowFile(file))
                {
                    currentFiles.append(file);
                }
            }
            else if (shouldShowFile(file))
            {
                currentFiles.append(file);
            }
        }
    }

    Vector<FileEntry> FilesView::getFilteredAndSortedFiles() const
    {
        return currentFiles; // Already filtered and sorted
    }

    void FilesView::addToHistory(String const& path)
    {
        // Remove any entries after current position
        if (!navigationService.isEmpty() && historyIndex < navigationService.getCount() - 1)
        {
            navigationService.removeRange(navigationService.begin() + historyIndex + 1, navigationService.end());
        }

        // Add new path
        navigationService.append(path);
        historyIndex = navigationService.getCount() - 1;

        // Limit history size
        if (navigationService.getCount() > 100)
        {
            navigationService.removeAt(navigationService.begin());
            --historyIndex;
        }
    }

    void FilesView::updateHistoryIndex()
    {
        // Called when navigation changes
    }

    void FilesView::updateSelection()
    {
        ensureValidSelection();
        notifySelectionChanged();
    }

    void FilesView::ensureValidSelection()
    {
        // Remove invalid indices
        selectedIndices.removeRange(
            std::remove_if(selectedIndices.begin(), selectedIndices.end(), [this](int index)
                           {
                               return index < 0 || index >= static_cast<int>(currentFiles.getCount());
                           }),
            selectedIndices.end());

        // Ensure focused index is valid
        if (focusedIndex < 0 || focusedIndex >= static_cast<int>(currentFiles.getCount()))
        {
            if (!selectedIndices.isEmpty())
            {
                focusedIndex = selectedIndices[0];
            }
            else
            {
                focusedIndex = -1;
            }
        }
    }

    void FilesView::notifySelectionChanged()
    {
        Mosaic::SelectionService* selection = getSelectionService();
        if (selection == nullptr)
        {
            return;
        }

        if (selectedIndices.isEmpty())
        {
            selection->clearSelection();
            return;
        }

        Vector<Mosaic::SelectionItem> items;
        items.reserve(selectedIndices.getCount());

        for (int index : selectedIndices)
        {
            if (index >= 0 && index < static_cast<int>(currentFiles.getCount()))
            {
                Mosaic::SelectionItem item;
                item.typeId = Mosaic::getTypeId<Mosaic::FileEntry>();
                item.payload = static_cast<void*>(&currentFiles[index]);
                item.viewId = getId();
                items.append(item);
            }
        }

        if (items.isEmpty())
        {
            selection->clearSelection();
        }
        else if (selection->isMultiSelectEnabled())
        {
            selection->setSelection(items);
        }
        else
        {
            selection->setSingleSelection(items.front());
        }
    }

    bool FilesView::compareFiles(FileEntry const& a, FileEntry const& b) const
    {
        // Group directories first if enabled
        if (settings.groupDirectoriesFirst && a.isDirectory() != b.isDirectory())
        {
            return a.isDirectory();
        }

        switch (settings.sortColumn)
        {
            case SortColumn::Name:
                return compareByName(a, b, settings.sortOrder);
            case SortColumn::Size:
                return compareBySize(a, b, settings.sortOrder);
            case SortColumn::Type:
                return compareByType(a, b, settings.sortOrder);
            case SortColumn::Modified:
                return compareByModified(a, b, settings.sortOrder);
            case SortColumn::Created:
                return compareByModified(a, b, settings.sortOrder); // Use modified for now
            default:
                return compareByName(a, b, settings.sortOrder);
        }
    }

    bool FilesView::compareByName(FileEntry const& a, FileEntry const& b, SortOrder order)
    {
        // Case-insensitive compare by name with deterministic tie-breaker
        String nameA = a.name;
        String nameB = b.name;
        nameA = StringUtilities::toLower(nameA);
        nameB = StringUtilities::toLower(nameB);

        bool result = nameA < nameB;
        if (!result && nameA == nameB)
        {
            // Tie-breaker: fall back to case-sensitive compare to keep ordering stable
            result = a.name < b.name;
        }
        return (order == SortOrder::Ascending) ? result : !result;
    }

    bool FilesView::compareBySize(FileEntry const& a, FileEntry const& b, SortOrder order)
    {
        bool const result = a.size < b.size;
        return (order == SortOrder::Ascending) ? result : !result;
    }

    bool FilesView::compareByType(FileEntry const& a, FileEntry const& b, SortOrder order)
    {
        // Case-insensitive compare by extension; tie-break by case-insensitive name
        String extA = a.extension;
        String extB = b.extension;
        extA = StringUtilities::toLower(extA);
        extB = StringUtilities::toLower(extB);

        bool result = extA < extB;
        if (!result && extA == extB)
        {
            // If same type, sort by name (case-insensitive) for a stable order
            String nameA = a.name;
            String nameB = b.name;
            nameA = StringUtilities::toLower(nameA);
            nameB = StringUtilities::toLower(nameB);
            result = nameA < nameB;
            if (!result && nameA == nameB)
            {
                // Final tie-breaker
                result = a.name < b.name;
            }
        }
        return (order == SortOrder::Ascending) ? result : !result;
    }

    bool FilesView::compareByModified(FileEntry const& a, FileEntry const& b, SortOrder order)
    {
        bool const result = a.modifiedTime < b.modifiedTime;
        return (order == SortOrder::Ascending) ? result : !result;
    }

    bool FilesView::shouldShowFile(FileEntry const& file) const
    {
        // Check hidden files
        if (!settings.showHiddenFiles && file.attributes.isHidden)
        {
            return false;
        }

        // Check system files
        if (!settings.showSystemFiles && file.attributes.isSystem)
        {
            return false;
        }

        // Check filter
        if (!filterText.isEmpty() && !matchesFilter(file, filterText))
        {
            return false;
        }

        return true;
    }

    bool FilesView::matchesFilter(FileEntry const& file, String const& filter) const
    {
        // Simple case-insensitive substring matching
        String lowerName = file.name;
        String lowerFilter = filter;

        lowerName = StringUtilities::toLower(lowerName);
        lowerFilter = StringUtilities::toLower(lowerFilter);

        return lowerName.findFirst(lowerFilter) != String::InvalidIndex;
    }

    void FilesView::renderListView()
    {
        // Calculate icon size based on settings
        float const iconSize = SystemIconService::getIconSize(SystemIconSize::Small);

        if (ImGui::beginChild("ListView_" + getId(), ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            bool hasInteractedWithItem = false;
            ImGuiIO& io = ImGui::GetIO();
            Vector<int> marqueeHitIndices;
            bool anyItemHovered = false;

            for (usize i = 0; i < currentFiles.getCount(); ++i)
            {
                FileEntry const& file = currentFiles[i];
                bool const isSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();

                ImGui::pushID(static_cast<int>(i));

                // Create selectable item
                ImVec2 const selectableSize(0, iconSize + 4);

                if (ImGui::selectable("##ListItem", isSelected, ImGui::SelectableFlags::AllowDoubleClick, selectableSize))
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (io.KeyShift && focusedIndex >= 0)
                    {
                        int const start = std::min(focusedIndex, static_cast<int>(i));
                        int const end = std::max(focusedIndex, static_cast<int>(i));
                        Vector<int> range;
                        range.reserve(static_cast<usize>(end - start + 1));

                        for (int idx = start; idx <= end; ++idx)
                        {
                            range.append(idx);
                        }

                        selectFiles(range);
                    }
                    else if (io.KeyCtrl || io.KeySuper)
                    {
                        toggleSelection(static_cast<int>(i));
                    }
                    else
                    {
                        pendingReplaceIndex = static_cast<int>(i);
                        pendingReplaceActive = true;
                    }

                    hasInteractedWithItem = true;
                }

                bool const hoveredRow = ImGui::isItemHovered();
                bool const hoveredRowDelayed = ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal);
                if (hoveredRow)
                {
                    anyItemHovered = true;
                }

                bool primaryIsSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();
                fileService.renderDragSourceForFiles(file, primaryIsSelected, selectedIndices, currentFiles);

                // Commit pending replace selection on mouse release (no modifiers)
                if (pendingReplaceActive)
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                    {
                        if (pendingReplaceIndex >= 0)
                        {
                            selectFile(pendingReplaceIndex);
                            selectionAnchorIndex = pendingReplaceIndex;
                        }
                        pendingReplaceIndex = -1;
                        pendingReplaceActive = false;
                    }
                }

                // Handle double-click
                if (hoveredRow && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    onFileDoubleClick(file);

                    ImGui::popID();
                    ImGui::endChild();
                    return;
                }

                // Context menu
                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    if (!isSelected)
                    {
                        selectFile(static_cast<int>(i));
                    }
                    ImGui::openPopup("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId());
                    hasInteractedWithItem = true;
                }

                // Render per-item popup
                if (ImGui::beginPopup("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId()))
                {
                    renderFileContextMenu(file);
                    ImGui::endPopup();
                }

                if (marqueeActive)
                {
                    ImVec2 const rmin = ImGui::GetItemRectMin();
                    ImVec2 const rmax = ImGui::GetItemRectMax();
                    float rx0 = std::min(marqueeStartX, marqueeEndX);
                    float ry0 = std::min(marqueeStartY, marqueeEndY);
                    float rx1 = std::max(marqueeStartX, marqueeEndX);
                    float ry1 = std::max(marqueeStartY, marqueeEndY);

                    if (!(rmax.x < rx0 || rmin.x > rx1 || rmax.y < ry0 || rmin.y > ry1))
                    {
                        marqueeHitIndices.append(static_cast<int>(i));
                    }
                }

                // Render icon and text on the same line as the selectable
                ImGui::sameLine(4); // Small indent
                renderFileIcon(file, iconSize);

                ImGui::sameLine();
                ImGui::text(file.name);

                if (hoveredRowDelayed)
                {
                    fileService.renderFileTooltip(file);
                }

                ImGui::popID();
            }

            if (!marqueeActive && ImGui::isWindowHovered() && !ImGui::isPopupOpen("", ImGui::PopupFlags::AnyPopup) && !anyItemHovered)
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    marqueeActive = true;
                    marqueeStartX = io.MousePos.x;
                    marqueeStartY = io.MousePos.y;
                    marqueeEndX = marqueeStartX;
                    marqueeEndY = marqueeStartY;
                    marqueeAdditive = (io.KeyCtrl || io.KeySuper);
                    marqueeBaseSelection = selectedIndices;

                    if (!marqueeAdditive)
                    {
                        selectedIndices.removeAll();
                        updateSelection();
                    }

                    hasInteractedWithItem = true;
                }
            }

            if (!hasInteractedWithItem && ImGui::isWindowHovered())
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                {
                    clearSelection();

                    ImGui::openPopup("EmptyAreaContextMenu_" + getId());
                }
            }

            if (marqueeActive)
            {
                marqueeEndX = io.MousePos.x;
                marqueeEndY = io.MousePos.y;

                Vector<int> newSelection;
                if (marqueeAdditive)
                {
                    newSelection = marqueeBaseSelection;

                    for (int idx : marqueeHitIndices)
                    {
                        if (std::find(newSelection.begin(), newSelection.end(), idx) == newSelection.end())
                        {
                            newSelection.append(idx);
                        }
                    }
                }
                else
                {
                    newSelection = marqueeHitIndices;
                }

                // Ensure deterministic unique selection
                std::sort(newSelection.begin(), newSelection.end());
                newSelection.removeRange(std::unique(newSelection.begin(), newSelection.end()), newSelection.end());
                selectedIndices = newSelection;
                updateSelection();

                ImDrawList* dl = ImGui::GetForegroundDrawList();
                ImVec2 p0(std::min(marqueeStartX, marqueeEndX), std::min(marqueeStartY, marqueeEndY));
                ImVec2 p1(std::max(marqueeStartX, marqueeEndX), std::max(marqueeStartY, marqueeEndY));
                ImU32 fillCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.2f));
                ImU32 borderCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.9f));
                dl->AddRectFilled(p0, p1, fillCol, 1.0f);
                dl->AddRect(p0, p1, borderCol, 1.0f, 0, 2.0f);

                if (!ImGui::isMouseDown(ImGui::MouseButton::Left))
                {
                    marqueeActive = false;
                    marqueeBaseSelection.removeAll();
                }
            }

            if (ImGui::beginPopup("EmptyAreaContextMenu_" + getId()))
            {
                renderEmptyAreaContextMenu();
                ImGui::endPopup();
            }
        }

        ImGui::endChild();
    }

    void FilesView::renderColumnsView()
    {
        ImGui::TableFlags const tableFlags = ImGui::TableFlags::Resizable |
                                             ImGui::TableFlags::RowBg |
                                             ImGui::TableFlags::Sortable |
                                             ImGui::TableFlags::ScrollY |
                                             ImGui::TableFlags::BordersOuter |
                                             ImGui::TableFlags::BordersV;

        if (ImGui::beginTable("FileDetails", 4, tableFlags))
        {
            ImGui::TableSetupScrollFreeze(0, 1);

            // Setup columns
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::DefaultSort | ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthFixed, 100);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 120);
            ImGui::tableSetupColumn("Modified", ImGui::TableColumnFlags::WidthFixed, 150);
            ImGui::tableHeadersRow();

            // Handle sorting from table headers
            ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs();
            if (sortSpecs != nullptr && sortSpecs->SpecsDirty)
            {
                if (sortSpecs->SpecsCount > 0)
                {
                    ImGuiTableColumnSortSpecs const& spec = sortSpecs->Specs[0];

                    SortColumn newColumn = static_cast<SortColumn>(spec.ColumnIndex);
                    SortOrder newOrder = (spec.SortDirection == ImGuiSortDirection_Ascending) ? SortOrder::Ascending : SortOrder::Descending;

                    if (settings.sortColumn != newColumn || settings.sortOrder != newOrder)
                    {
                        settings.sortColumn = newColumn;
                        settings.sortOrder = newOrder;
                        needsSort = true;
                    }
                }

                sortSpecs->SpecsDirty = false;
            }

            bool hasInteractedWithItem = false;

            for (usize i = 0; i < currentFiles.getCount(); ++i)
            {
                FileEntry const& file = currentFiles[i];
                bool const isSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();

                ImGui::tableNextRow();
                ImGui::tableNextColumn();

                ImGui::pushID(static_cast<int>(i));

                float const iconSize = SystemIconService::getIconSize(SystemIconSize::Small);
                renderFileIcon(file, iconSize);

                ImGui::sameLine();
                ImGui::selectable(file.name, isSelected, ImGui::SelectableFlags::SpanAllColumns);
                {
                    bool primaryIsSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();
                    fileService.renderDragSourceForFiles(file, primaryIsSelected, selectedIndices, currentFiles);
                }

                bool const hoveredRowDelayed = ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal);

                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                    {
                        if (io.KeyShift && focusedIndex >= 0)
                        {
                            int const start = std::min(focusedIndex, static_cast<int>(i));
                            int const end = std::max(focusedIndex, static_cast<int>(i));
                            Vector<int> range;
                            range.reserve(static_cast<usize>(end - start + 1));

                            for (int idx = start; idx <= end; ++idx)
                            {
                                range.append(idx);
                            }

                            selectFiles(range);
                        }
                        else if (io.KeyCtrl || io.KeySuper)
                        {
                            toggleSelection(static_cast<int>(i));
                        }
                        else
                        {
                            pendingReplaceIndex = static_cast<int>(i);
                            pendingReplaceActive = true;
                        }

                        hasInteractedWithItem = true;
                    }

                    if (pendingReplaceActive)
                    {
                        ImGuiIO& io = ImGui::GetIO();
                        if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                        {
                            if (pendingReplaceIndex >= 0)
                            {
                                selectFile(pendingReplaceIndex);
                                selectionAnchorIndex = pendingReplaceIndex;
                            }
                            pendingReplaceIndex = -1;
                            pendingReplaceActive = false;
                        }
                    }

                    if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                    {
                        if (!isSelected)
                        {
                            selectFile(static_cast<int>(i));
                        }

                        hasInteractedWithItem = true;
                    }
                }

                // Handle interactions
                if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    onFileDoubleClick(file);

                    ImGui::popID();
                    ImGui::endTable();
                    return;
                }

                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    ImGui::openPopup(("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId()));
                    hasInteractedWithItem = true;
                }

                // Render per-item popup
                if (ImGui::beginPopup(("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId())))
                {
                    renderFileContextMenu(file);
                    ImGui::endPopup();
                }

                if (hoveredRowDelayed)
                {
                    fileService.renderFileTooltip(file);
                }

                ImGui::popID();

                // Size column
                ImGui::tableNextColumn();
                if (file.isDirectory())
                {
                    ImGui::textDisabled("—");
                }
                else
                {
                    ImGui::text(FileUtilities::formatFileSize(file.size));
                }

                // Type column: show file extension for files; show descriptor for directories/volumes
                ImGui::tableNextColumn();
                if (!file.isDirectory())
                {
                    String extension = getFileExtension(file.name);
                    ImGui::text(extension.isEmpty() ? "—" : extension);
                }
                else
                {
                    String typeDesc = TypeRegistry::get().enumValueToString(file.type);
                    ImGui::text(typeDesc);
                }

                // Modified column
                ImGui::tableNextColumn();
                ImGui::text(FileUtilities::formatDateTime(file.modifiedTime));
            }

            // Empty area handling - only when not interacting with items
            if (!hasInteractedWithItem && ImGui::isWindowHovered())
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    // Left click in empty area - deselect all items
                    clearSelection();
                }
                else if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                {
                    // Right click in empty area - deselect all items then show context menu
                    clearSelection();
                    ImGui::openPopup(("EmptyAreaContextMenu_" + getId()));
                }
            }

            if (ImGui::beginPopup(("EmptyAreaContextMenu_" + getId())))
            {
                renderEmptyAreaContextMenu();
                ImGui::endPopup();
            }

            ImGui::endTable();
        }
    }

    void FilesView::renderIconsView()
    {
        float const iconSize = settings.thumbnailSize;
        float const itemWidth = iconSize + 20;  // Padding around icon
        float const itemHeight = iconSize + 60; // Space for icon + name + type + size + padding

        ImVec2 const availableSize = ImGui::getContentSize();
        int const columnsCount = std::max(1, static_cast<int>(availableSize.x / itemWidth));
        gridColumnsCount = columnsCount;

        if (ImGui::beginChild(("IconsView_" + getId()), ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            float const spacing = 8.0f;
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(spacing, spacing));

            bool hasInteractedWithItem = false;
            ImGuiIO& io = ImGui::GetIO();

            Vector<int> marqueeHitIndices;
            bool anyItemHovered = false;

            for (usize i = 0; i < currentFiles.getCount(); ++i)
            {
                FileEntry const& file = currentFiles[i];
                bool const isSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();

                // Calculate position
                int const column = static_cast<int>(i % columnsCount);
                int const row = static_cast<int>(i / columnsCount);

                ImGui::pushID(static_cast<int>(i));

                // Position the item
                ImVec2 const itemPos(column * itemWidth, row * itemHeight);
                ImGui::SetCursorPos(itemPos);

                // Create invisible button for interaction (respond to left and right mouse buttons)
                ImGui::invisibleButton(
                    "##IconItem_" + getId(),
                    ImVec2(itemWidth, itemHeight),
                    ImGui::ButtonFlags::MouseButtonLeft | ImGui::ButtonFlags::MouseButtonRight);
                // Start drag source immediately after the interactive region
                {
                    bool primaryIsSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();
                    fileService.renderDragSourceForFiles(file, primaryIsSelected, selectedIndices, currentFiles);
                }
                bool const isHovered = ImGui::isItemHovered();
                bool const isHoveredDelayed = ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal);
                if (isHovered)
                {
                    anyItemHovered = true;
                }

                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                    {
                        if (io.KeyShift && focusedIndex >= 0)
                        {
                            int const start = std::min(focusedIndex, static_cast<int>(i));
                            int const end = std::max(focusedIndex, static_cast<int>(i));
                            Vector<int> range;
                            range.reserve(static_cast<usize>(end - start + 1));

                            for (int idx = start; idx <= end; ++idx)
                            {
                                range.append(idx);
                            }

                            selectFiles(range);
                        }
                        else if (io.KeyCtrl || io.KeySuper)
                        {
                            toggleSelection(static_cast<int>(i));
                        }
                        else
                        {
                            pendingReplaceIndex = static_cast<int>(i);
                            pendingReplaceActive = true;
                        }

                        hasInteractedWithItem = true;
                    }

                    if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                    {
                        if (!isSelected)
                        {
                            selectFile(static_cast<int>(i));
                        }

                        ImGui::openPopup(("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId()));
                        hasInteractedWithItem = true;
                    }
                }

                if (isHovered && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    onFileDoubleClick(file);

                    if (pendingReplaceActive)
                    {
                        ImGuiIO& io = ImGui::GetIO();
                        if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                        {
                            if (pendingReplaceIndex >= 0)
                            {
                                selectFile(pendingReplaceIndex);
                                selectionAnchorIndex = pendingReplaceIndex;
                            }
                            pendingReplaceIndex = -1;
                            pendingReplaceActive = false;
                        }
                    }

                    ImGui::popID();
                    ImGui::popStyleVar();
                    ImGui::endChild();
                    return;
                }

                if (ImGui::beginPopup(("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId())))
                {
                    renderFileContextMenu(file);
                    ImGui::endPopup();
                }

                // Draw background (selection or hover)
                ImVec2 const backgroundMin = ImGui::GetItemRectMin();
                ImVec2 const backgroundMax = ImGui::GetItemRectMax();

                if (isSelected)
                {
                    ImGui::GetWindowDrawList()->AddRectFilled(
                        backgroundMin,
                        backgroundMax,
                        ImGui::getColorU32(ImGui::Color::ButtonActive),
                        4.0f);
                }
                else if (isHovered)
                {
                    ImGui::GetWindowDrawList()->AddRectFilled(
                        backgroundMin,
                        backgroundMax,
                        ImGui::getColorU32(ImGui::Color::ButtonHovered),
                        4.0f);
                }

                if (marqueeActive)
                {
                    float rx0 = std::min(marqueeStartX, marqueeEndX);
                    float ry0 = std::min(marqueeStartY, marqueeEndY);
                    float rx1 = std::max(marqueeStartX, marqueeEndX);
                    float ry1 = std::max(marqueeStartY, marqueeEndY);

                    if (!(backgroundMax.x < rx0 || backgroundMin.x > rx1 || backgroundMax.y < ry0 || backgroundMin.y > ry1))
                    {
                        marqueeHitIndices.append(static_cast<int>(i));
                    }
                }

                // Center the icon
                ImVec2 const iconPos(
                    itemPos.x + (itemWidth - iconSize) * 0.5f,
                    itemPos.y + 10);
                ImGui::SetCursorPos(iconPos);
                {
                    bool primaryIsSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();
                    fileService.renderDragSourceForFiles(file, primaryIsSelected, selectedIndices, currentFiles);
                }

                if (settings.previewMode == ViewSettings::PreviewMode::Icon)
                {
                    renderFileIcon(file, iconSize);
                }
                else
                {
                    renderFileThumbnail(file, iconSize);
                }

                // Center and clip the file name below icon
                String displayName = file.name;
                ImVec2 const fullNameSize = ImGui::measureText(displayName);
                float const maxTextWidth = itemWidth - 8; // Leave some padding

                // Clip text if too long
                if (fullNameSize.x > maxTextWidth)
                {
                    // Find the right length for ellipsis
                    String const ellipsis = "...";
                    ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                    float const availableWidth = maxTextWidth - ellipsisSize.x;

                    // Binary search for the right length
                    int left = 0;
                    int right = static_cast<int>(displayName.getCount());
                    int bestLength = 0;

                    while (left <= right)
                    {
                        int const mid = (left + right) / 2;
                        String const testStr = displayName.substring(0, mid);
                        ImVec2 const testSize = ImGui::measureText(testStr);

                        if (testSize.x <= availableWidth)
                        {
                            bestLength = mid;
                            left = mid + 1;
                        }
                        else
                        {
                            right = mid - 1;
                        }
                    }

                    displayName = displayName.substring(0, bestLength) + ellipsis;
                }

                // Draw file name using draw list
                // Prepare draw context and text layout metrics
                auto drawContext = ImGui::getWindowDrawContext();
                drawContext.pushClipRect(backgroundMin, backgroundMax, true);

                float const availableTextWidth = maxTextWidth;

                ImVec2 const nameSizeNow = ImGui::measureText(displayName);
                ImVec2 const textStartPos(
                    itemPos.x + (itemWidth - nameSizeNow.x) * 0.5f,
                    iconPos.y + iconSize + 6);

                ImGui::SetCursorPos(textStartPos);
                ImGui::text(displayName);

                if (!file.isDirectory())
                {
                    String sizeInfo = FileUtilities::formatFileSize(file.size);
                    ImVec2 sizeSize = ImGui::measureText(sizeInfo);
                    float const sizeX = itemPos.x + (itemWidth - sizeSize.x) * 0.5f;
                    ImVec2 const sizePos(sizeX, textStartPos.y + (ImGui::GetTextLineHeight() + 1));

                    // Clip size info if needed
                    if (sizeSize.x > availableTextWidth)
                    {
                        String const ellipsis = "...";
                        ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                        float const availableWidth = availableTextWidth - ellipsisSize.x;

                        int left = 0;
                        int right = static_cast<int>(sizeInfo.getCount());
                        int bestLength = 0;

                        while (left <= right)
                        {
                            int const mid = (left + right) / 2;
                            String const testStr = sizeInfo.substring(0, mid);
                            ImVec2 const testSize = ImGui::measureText(testStr);

                            if (testSize.x <= availableWidth)
                            {
                                bestLength = mid;
                                left = mid + 1;
                            }
                            else
                            {
                                right = mid - 1;
                            }
                        }

                        sizeInfo = sizeInfo.substring(0, bestLength) + ellipsis;
                        sizeSize = ImGui::measureText(sizeInfo);
                    }

                    ImGui::SetCursorPos(sizePos);
                    ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                    ImGui::text(sizeInfo);
                    ImGui::popStyleColor();
                }

                drawContext.popClipRect();

                if (ImGui::beginPopupContextItem(("IconTileCtx_" + StringUtilities::toString(i) + "_" + getId())))
                {
                    if (!isSelected)
                    {
                        selectFile(static_cast<int>(i));
                    }

                    renderFileContextMenu(file);

                    ImGui::endPopup();
                    hasInteractedWithItem = true;
                }

                bool const hoveredRowDelayed = isHoveredDelayed;
                if (hoveredRowDelayed)
                {
                    fileService.renderFileTooltip(file);
                }

                if (marqueeActive)
                {
                    float rx0 = std::min(marqueeStartX, marqueeEndX);
                    float ry0 = std::min(marqueeStartY, marqueeEndY);
                    float rx1 = std::max(marqueeStartX, marqueeEndX);
                    float ry1 = std::max(marqueeStartY, marqueeEndY);

                    if (!(backgroundMax.x < rx0 || backgroundMin.x > rx1 || backgroundMax.y < ry0 || backgroundMin.y > ry1))
                    {
                        marqueeHitIndices.append(static_cast<int>(i));
                    }
                }

                ImGui::popID();
            }

            if (!marqueeActive && ImGui::isWindowHovered() && !ImGui::isPopupOpen("", ImGui::PopupFlags::AnyPopup) && !anyItemHovered)
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    marqueeActive = true;
                    marqueeStartX = io.MousePos.x;
                    marqueeStartY = io.MousePos.y;
                    marqueeEndX = marqueeStartX;
                    marqueeEndY = marqueeStartY;
                    marqueeAdditive = (io.KeyCtrl || io.KeySuper);
                    marqueeBaseSelection = selectedIndices;

                    if (!marqueeAdditive)
                    {
                        selectedIndices.removeAll();
                        updateSelection();
                    }
                    hasInteractedWithItem = true;
                }
            }

            // Set content size for proper scrolling
            if (!currentFiles.isEmpty())
            {
                int const totalRows = static_cast<int>((currentFiles.getCount() + columnsCount - 1) / columnsCount);
                float const totalHeight = static_cast<float>(totalRows) * itemHeight;
                ImGui::SetCursorPosY(totalHeight);
                ImGui::dummy(ImVec2(1, 1));
            }

            if (!hasInteractedWithItem && ImGui::isWindowHovered() && !ImGui::isPopupOpen("", ImGui::PopupFlags::AnyPopup))
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                {
                    clearSelection();
                }
            }

            if (marqueeActive)
            {
                marqueeEndX = io.MousePos.x;
                marqueeEndY = io.MousePos.y;

                // Deduplicate hits before building selection
                std::sort(marqueeHitIndices.begin(), marqueeHitIndices.end());
                marqueeHitIndices.removeRange(std::unique(marqueeHitIndices.begin(), marqueeHitIndices.end()), marqueeHitIndices.end());

                Vector<int> newSelection;
                if (marqueeAdditive)
                {
                    newSelection = marqueeBaseSelection;

                    for (int idx : marqueeHitIndices)
                    {
                        if (std::find(newSelection.begin(), newSelection.end(), idx) == newSelection.end())
                        {
                            newSelection.append(idx);
                        }
                    }
                }
                else
                {
                    newSelection = marqueeHitIndices;
                }

                selectedIndices = newSelection;
                updateSelection();

                ImDrawList* dl = ImGui::GetForegroundDrawList();
                ImVec2 p0(std::min(marqueeStartX, marqueeEndX), std::min(marqueeStartY, marqueeEndY));
                ImVec2 p1(std::max(marqueeStartX, marqueeEndX), std::max(marqueeStartY, marqueeEndY));
                ImU32 fillCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.2f));
                ImU32 borderCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.9f));
                dl->AddRectFilled(p0, p1, fillCol, 1.0f);
                dl->AddRect(p0, p1, borderCol, 1.0f, 0, 2.0f);

                if (!ImGui::isMouseDown(ImGui::MouseButton::Left))
                {
                    marqueeActive = false;
                    marqueeBaseSelection.removeAll();
                }
            }

            // Commit pending replace selection at end of frame for Icons view
            if (pendingReplaceActive)
            {
                if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                {
                    if (pendingReplaceIndex >= 0)
                    {
                        selectFile(pendingReplaceIndex);
                        selectionAnchorIndex = pendingReplaceIndex;
                    }
                    pendingReplaceIndex = -1;
                    pendingReplaceActive = false;
                }
            }

            // Empty area context menu
            if (!hasInteractedWithItem)
            {
                if (ImGui::beginPopupContextWindow(
                        "EmptyAreaContextMenu_" + getId(),
                        ImGui::PopupFlags::MouseButtonRight |
                            ImGui::PopupFlags::NoOpenOverItems |
                            ImGui::PopupFlags::NoOpenOverExistingPopup))
                {
                    renderEmptyAreaContextMenu();
                    ImGui::endPopup();
                }
            }

            ImGui::popStyleVar();
        }

        ImGui::endChild();
    }

    void FilesView::renderTilesView()
    {
        float const tileWidth = 280.0f;
        float const tileHeight = 70.0f;
        float const iconSize = SystemIconService::getIconSize(SystemIconSize::Large);
        float const spacing = 8.0f;

        ImVec2 const availableSize = ImGui::getContentSize();
        int const columnsCount = std::max(1, static_cast<int>((availableSize.x + spacing) / (tileWidth + spacing)));
        gridColumnsCount = columnsCount;

        if (ImGui::beginChild(("TilesView_" + getId()), ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(spacing, spacing));

            bool hasInteractedWithItem = false;
            ImGuiIO& io = ImGui::GetIO();

            Vector<int> marqueeHitIndices;
            bool anyItemHovered = false;

            for (usize i = 0; i < currentFiles.getCount(); ++i)
            {
                FileEntry const& file = currentFiles[i];
                bool const isSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();

                // Calculate grid position
                int const column = static_cast<int>(i % columnsCount);

                ImGui::pushID(static_cast<int>(i));

                int const row = static_cast<int>(i / columnsCount);

                // Explicit grid positioning for consistent alignment
                ImVec2 const itemPos(
                    column * (tileWidth + spacing),
                    row * (tileHeight + spacing));
                ImGui::SetCursorPos(itemPos);

                // Create selectable tile with fixed size
                ImVec2 const tileSize(tileWidth, tileHeight);
                if (ImGui::selectable("##TileItem", isSelected, ImGui::SelectableFlags::AllowDoubleClick, tileSize))
                {
                    // no-op: handle click types below based on buttons/modifiers
                }
                // Start drag source immediately after the selectable region
                {
                    bool primaryIsSelected = std::find(selectedIndices.begin(), selectedIndices.end(), static_cast<int>(i)) != selectedIndices.end();
                    fileService.renderDragSourceForFiles(file, primaryIsSelected, selectedIndices, currentFiles);
                }
                // button-specific click handling
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                    {
                        if (io.KeyCtrl || io.KeySuper)
                        {
                            toggleSelection(static_cast<int>(i));
                        }
                        else
                        {
                            pendingReplaceIndex = static_cast<int>(i);
                            pendingReplaceActive = true;
                        }
                        hasInteractedWithItem = true;
                    }

                    if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                    {
                        if (!isSelected)
                        {
                            selectFile(static_cast<int>(i));
                        }
                        hasInteractedWithItem = true;
                    }
                }

                // Handle interactions
                bool const hoveredRow = ImGui::isItemHovered();
                if (hoveredRow && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    onFileDoubleClick(file);

                    ImGui::popID();
                    ImGui::popStyleVar();
                    ImGui::endChild();
                    return;
                }
                if (hoveredRow)
                {
                    anyItemHovered = true;
                }

                // Commit pending replace selection on mouse release (no modifiers)
                if (pendingReplaceActive)
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                    {
                        if (pendingReplaceIndex >= 0)
                        {
                            selectFile(pendingReplaceIndex);
                            selectionAnchorIndex = pendingReplaceIndex;
                        }
                        pendingReplaceIndex = -1;
                        pendingReplaceActive = false;
                    }
                }

                // Commit pending replace selection on mouse release (no modifiers)
                if (pendingReplaceActive)
                {
                    ImGuiIO& io = ImGui::GetIO();

                    if (!io.KeyCtrl && !io.KeySuper && !io.KeyShift && ImGui::isMouseReleased(ImGui::MouseButton::Left))
                    {
                        if (pendingReplaceIndex >= 0)
                        {
                            selectFile(pendingReplaceIndex);
                            selectionAnchorIndex = pendingReplaceIndex;
                        }
                        pendingReplaceIndex = -1;
                        pendingReplaceActive = false;
                    }
                }

                // Context menu attached to this item (right-click)
                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    if (!isSelected)
                    {
                        selectFile(static_cast<int>(i));
                    }
                    ImGui::openPopup("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId());
                    hasInteractedWithItem = true;
                }

                if (ImGui::beginPopup("FileContextMenu_" + StringUtilities::toString(i) + "_" + getId()))
                {
                    renderFileContextMenu(file);
                    ImGui::endPopup();
                }

                // Get the selectable's screen rect for overlay content
                ImVec2 const tileMin = ImGui::GetItemRectMin();
                ImVec2 const tileMax = ImGui::GetItemRectMax();

                // Draw tile content using modern DrawContext approach (no cursor manipulation)
                auto drawContext = ImGui::getWindowDrawContext();
                drawContext.pushClipRect(tileMin, tileMax, true);

                // Calculate positions for content
                ImVec2 const iconPos(
                    tileMin.x + 8,
                    tileMin.y + (tileHeight - iconSize) * 0.5f);

                ImVec2 const textStartPos(
                    iconPos.x + iconSize + 12,
                    iconPos.y);

                float const availableTextWidth = tileMax.x - textStartPos.x - 8;

                {
                    systemIconService.renderIcon(file, iconPos, iconSize);
                }

                // Prepare file name with clipping
                String displayName = file.name;
                ImVec2 nameSize = ImGui::measureText(displayName);

                if (nameSize.x > availableTextWidth)
                {
                    // Binary search for optimal text length with ellipsis
                    String const ellipsis = "...";
                    ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                    float const availableWidth = availableTextWidth - ellipsisSize.x;

                    int left = 0;
                    int right = static_cast<int>(displayName.getCount());
                    int bestLength = 0;

                    while (left <= right)
                    {
                        int const mid = (left + right) / 2;
                        String const testStr = displayName.substring(0, mid);
                        ImVec2 const testSize = ImGui::measureText(testStr);

                        if (testSize.x <= availableWidth)
                        {
                            bestLength = mid;
                            left = mid + 1;
                        }
                        else
                        {
                            right = mid - 1;
                        }
                    }

                    displayName = displayName.substring(0, bestLength) + ellipsis;
                }

                // Draw file name using draw list
                ImU32 const textColor = ImGui::getColorU32(ImGui::Color::Text);
                ImU32 const dimTextColor = ImGui::getColorU32(ImGui::Color::TextDisabled);

                ImGui::setCursorScreenPos(textStartPos);
                ImGui::text(displayName);

                // Prepare type information on separate line
                String typeInfo;
                if (file.isDirectory())
                {
                    typeInfo = "Directory";
                }
                else if (!file.extension.isEmpty())
                {
                    typeInfo = file.extension + " file";
                }
                else
                {
                    typeInfo = "File";
                }

                ImVec2 const typePos(textStartPos.x, textStartPos.y + ImGui::GetTextLineHeight() + 1);

                // Clip type info if needed
                ImVec2 typeSize = ImGui::measureText(typeInfo);
                if (typeSize.x > availableTextWidth)
                {
                    String const ellipsis = "...";
                    ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                    float const availableWidth = availableTextWidth - ellipsisSize.x;

                    int left = 0;
                    int right = static_cast<int>(typeInfo.getCount());
                    int bestLength = 0;

                    while (left <= right)
                    {
                        int const mid = (left + right) / 2;
                        String const testStr = typeInfo.substring(0, mid);
                        ImVec2 const testSize = ImGui::measureText(testStr);

                        if (testSize.x <= availableWidth)
                        {
                            bestLength = mid;
                            left = mid + 1;
                        }
                        else
                        {
                            right = mid - 1;
                        }
                    }

                    typeInfo = typeInfo.substring(0, bestLength) + ellipsis;
                }

                ImGui::setCursorScreenPos(typePos);
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::text(typeInfo);
                ImGui::popStyleColor();

                // Add size information on third line (for files only)
                if (!file.isDirectory())
                {
                    String sizeInfo = FileUtilities::formatFileSize(file.size);
                    ImVec2 const sizePos(textStartPos.x, textStartPos.y + 2 * (ImGui::GetTextLineHeight() + 1));

                    // Clip size info if needed
                    ImVec2 sizeSize = ImGui::measureText(sizeInfo);

                    if (sizeSize.x > availableTextWidth)
                    {
                        String const ellipsis = "...";
                        ImVec2 const ellipsisSize = ImGui::measureText(ellipsis);
                        float const availableWidth = availableTextWidth - ellipsisSize.x;

                        int left = 0;
                        int right = static_cast<int>(sizeInfo.getCount());
                        int bestLength = 0;

                        while (left <= right)
                        {
                            int const mid = (left + right) / 2;
                            String const testStr = sizeInfo.substring(0, mid);
                            ImVec2 const testSize = ImGui::measureText(testStr);

                            if (testSize.x <= availableWidth)
                            {
                                bestLength = mid;
                                left = mid + 1;
                            }
                            else
                            {
                                right = mid - 1;
                            }
                        }

                        sizeInfo = sizeInfo.substring(0, bestLength) + ellipsis;
                    }

                    ImGui::setCursorScreenPos(sizePos);
                    ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                    ImGui::text(sizeInfo);
                    ImGui::popStyleColor();
                }

                drawContext.popClipRect();

                // Context menu attached to this item (right-click)
                if (ImGui::beginPopupContextItem("IconTileCtx_" + StringUtilities::toString(i) + "_" + getId()))
                {
                    if (!isSelected)
                    {
                        selectFile(static_cast<int>(i));
                    }

                    renderFileContextMenu(file);

                    ImGui::endPopup();
                    hasInteractedWithItem = true;
                }

                bool const hoveredRowDelayed = ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal);
                if (hoveredRowDelayed)
                {
                    fileService.renderFileTooltip(file);
                }

                if (marqueeActive)
                {
                    float rx0 = std::min(marqueeStartX, marqueeEndX);
                    float ry0 = std::min(marqueeStartY, marqueeEndY);
                    float rx1 = std::max(marqueeStartX, marqueeEndX);
                    float ry1 = std::max(marqueeStartY, marqueeEndY);

                    if (!(tileMax.x < rx0 || tileMin.x > rx1 || tileMax.y < ry0 || tileMin.y > ry1))
                    {
                        marqueeHitIndices.append(static_cast<int>(i));
                    }
                }

                ImGui::popID();
            }

            if (!marqueeActive && ImGui::isWindowHovered() && !ImGui::isPopupOpen("", ImGui::PopupFlags::AnyPopup) && !anyItemHovered)
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Left))
                {
                    marqueeActive = true;
                    marqueeStartX = io.MousePos.x;
                    marqueeStartY = io.MousePos.y;
                    marqueeEndX = marqueeStartX;
                    marqueeEndY = marqueeStartY;
                    marqueeAdditive = (io.KeyCtrl || io.KeySuper);
                    marqueeBaseSelection = selectedIndices;

                    if (!marqueeAdditive)
                    {
                        selectedIndices.removeAll();
                        updateSelection();
                    }
                    hasInteractedWithItem = true;
                }
            }

            if (!hasInteractedWithItem && ImGui::isWindowHovered() && !ImGui::isPopupOpen("", ImGui::PopupFlags::AnyPopup))
            {
                if (ImGui::isMouseClicked(ImGui::MouseButton::Right))
                {
                    clearSelection();
                }
            }

            if (marqueeActive)
            {
                marqueeEndX = io.MousePos.x;
                marqueeEndY = io.MousePos.y;

                Vector<int> newSelection;
                if (marqueeAdditive)
                {
                    newSelection = marqueeBaseSelection;

                    for (int idx : marqueeHitIndices)
                    {
                        if (std::find(newSelection.begin(), newSelection.end(), idx) == newSelection.end())
                        {
                            newSelection.append(idx);
                        }
                    }
                }
                else
                {
                    newSelection = marqueeHitIndices;
                }
                selectedIndices = newSelection;
                updateSelection();

                ImDrawList* dl = ImGui::GetForegroundDrawList();
                ImVec2 p0(std::min(marqueeStartX, marqueeEndX), std::min(marqueeStartY, marqueeEndY));
                ImVec2 p1(std::max(marqueeStartX, marqueeEndX), std::max(marqueeStartY, marqueeEndY));
                ImU32 fillCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.2f));
                ImU32 borderCol = ImGui::getColorU32(ImVec4(0.2f, 0.5f, 1.0f, 0.9f));
                dl->AddRectFilled(p0, p1, fillCol, 1.0f);
                dl->AddRect(p0, p1, borderCol, 1.0f, 0, 2.0f);

                if (!ImGui::isMouseDown(ImGui::MouseButton::Left))
                {
                    marqueeActive = false;
                    marqueeBaseSelection.removeAll();
                }
            }

            // Empty area context menu
            if (!hasInteractedWithItem)
            {
                if (ImGui::beginPopupContextWindow(
                        "EmptyAreaContextMenu_" +
                            getId(),
                        ImGui::PopupFlags::MouseButtonRight |
                            ImGui::PopupFlags::NoOpenOverItems |
                            ImGui::PopupFlags::NoOpenOverExistingPopup))
                {
                    renderEmptyAreaContextMenu();
                    ImGui::endPopup();
                }
            }

            ImGui::popStyleVar();
        }
        ImGui::endChild();
    }

    void FilesView::requestThumbnailAsync(String const& path)
    {
        std::lock_guard<std::mutex> lock(thumbnailMutex);
        auto& item = thumbnailCache[path];
        if (item.state != ThumbnailItem::State::Empty)
        {
            return;
        }
        item.state = ThumbnailItem::State::Loading;

        std::thread(
            [this, path]()
            {
                if (thumbnailShutdown.load(std::memory_order_acquire))
                {
                    return;
                }

                auto* dataService = MOSAIC_SERVICE(Data::DataService);
                auto* viewService = MOSAIC_SERVICE(UI::ViewService);
                if (dataService == nullptr || viewService == nullptr)
                {
                    if (thumbnailShutdown.load(std::memory_order_acquire))
                    {
                        return;
                    }
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    thumbnailCache[path].state = ThumbnailItem::State::Error;
                    return;
                }

                Data::ResourceLocation location;
                location.kind = Data::ResourceKind::File;
                location.value = Data::FileLocation{path};

                auto resourceResult = dataService->openResource(location);
                if (resourceResult.isError())
                {
                    if (thumbnailShutdown.load(std::memory_order_acquire))
                    {
                        return;
                    }
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    thumbnailCache[path].state = ThumbnailItem::State::Error;
                    return;
                }

                Data::DataService::ResourceId resourceId = resourceResult.getValue();

                auto decoderSharedOption = dataService->getResourceDecoderShared(resourceId);
                if (!decoderSharedOption.hasValue())
                {
                    dataService->closeResource(resourceId);
                    if (thumbnailShutdown.load(std::memory_order_acquire))
                    {
                        return;
                    }
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    thumbnailCache[path].state = ThumbnailItem::State::Error;
                    return;
                }

                SharedPtr<Data::Decoder> decoder = decoderSharedOption.getValue();
                TypeId typeId = decoder->getTypeId();
                Data::DataType dtype{typeId};
                Data::DataHandle handle(dtype, decoder);

                auto providers = viewService->getRegistry().getPreviewProvidersForType(typeId);
                if (providers.isEmpty())
                {
                    dataService->closeResource(resourceId);
                    if (thumbnailShutdown.load(std::memory_order_acquire))
                    {
                        return;
                    }
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    thumbnailCache[path].state = ThumbnailItem::State::Error;
                    return;
                }

                auto panel = providers.front().create();
                if (!panel || !panel->load(handle))
                {
                    dataService->closeResource(resourceId);
                    if (thumbnailShutdown.load(std::memory_order_acquire))
                    {
                        return;
                    }
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    thumbnailCache[path].state = ThumbnailItem::State::Error;
                    return;
                }

                dataService->closeResource(resourceId);

                if (thumbnailShutdown.load(std::memory_order_acquire))
                {
                    return;
                }

                {
                    std::lock_guard<std::mutex> lk(thumbnailMutex);
                    auto& itm = thumbnailCache[path];
                    itm.panel = std::move(panel);
                    itm.state = ThumbnailItem::State::Ready;
                }
            })
            .detach();
    }

    void FilesView::renderFileThumbnail(FileEntry const& file, float size)
    {
        if (file.isDirectory())
        {
            renderFileIcon(file, size);
            return;
        }

        {
            std::lock_guard<std::mutex> lock(thumbnailMutex);

            auto iter = thumbnailCache.find(file.path);
            if (iter != thumbnailCache.end() && iter->second.state == ThumbnailItem::State::Ready && iter->second.panel)
            {
                UI::PreviewRenderMode mode = (getGlobalPreviewMode() == ViewSettings::PreviewMode::LiveThumbnail)
                                               ? UI::PreviewRenderMode::ThumbnailLive
                                               : UI::PreviewRenderMode::Thumbnail;

                String const bgStr = ExtensionSettings::get<String>("thumbnailBackground");
                UI::PreviewBackgroundMode bg = UI::PreviewBackgroundMode::Transparent;
                if (bgStr == "Filled")
                    bg = UI::PreviewBackgroundMode::Filled;
                else if (bgStr == "Checkered")
                    bg = UI::PreviewBackgroundMode::Checkered;
                else if (bgStr == "Slashed")
                    bg = UI::PreviewBackgroundMode::Slashed;

                iter->second.panel->render(ImVec2(size, size), mode, bg);
                return;
            }
        }

        requestThumbnailAsync(file.path);
        renderFileIcon(file, size);
    }

    void FilesView::renderFileIcon(FileEntry const& file, float size)
    {
        auto systemIconService = MOSAIC_SERVICE(SystemIconService);

        SystemIconService::Icon icon{
            .path = file.path,
            .size = size,
            .iconSize = SystemIconSize::Large,
        };

        systemIconService->renderIcon(icon);
    }

    void FilesView::renderFileName([[maybe_unused]] FileEntry const& file, [[maybe_unused]] bool isSelected, [[maybe_unused]] bool isFocused)
    {
        // TODO: Implement enhanced file name rendering with highlighting
    }

    void FilesView::renderEmptyAreaContextMenu()
    {
        auto* commandService = MOSAIC_SERVICE(CommandService);
        if (ImGui::menuItem("🔄 Refresh"))
        {
            commandService->executeCommand("view.refresh", {getId()});
        }

        ImGui::separator();

        if (ImGui::menuItem("📁 New Folder"))
        {
            commandService->executeCommand("filesView.newFolder", {getId()});
        }

        bool const canPasteFiles = canPaste();
        if (ImGui::menuItem("📋 Paste", "", false, canPasteFiles))
        {
            commandService->executeCommand("filesView.paste", {getId()});
        }

        ImGui::spacing();

        if (ImGui::beginMenu("$(tools) Options"))
        {
            renderViewOptionsMenu();
            renderSortOptionsMenu();
            ImGui::endMenu();
        }
    }

    void FilesView::renderFileContextMenu(FileEntry const& file)
    {
        fileService.renderFileContextMenu(getId());
        return;

        auto* menuService = MOSAIC_SERVICE(UI::MenuService);
        auto* viewService = MOSAIC_SERVICE(UI::ViewService);
        auto* commandService = MOSAIC_SERVICE(CommandService);

        Vector<UI::MenuItem> items;

        {
            UI::MenuItem openFolderCommand = menuService->createCommandItem(
                "filesView.openFolder.item",
                "filesView.openFolder",
                "open",
                Mosaic::CommandArguments{getId()});
            openFolderCommand.group = "open";
            items.append(std::move(openFolderCommand));

            UI::MenuItem openFileCommand = menuService->createCommandItem(
                "filesView.openFile.item",
                "filesView.openFile",
                "open",
                Mosaic::CommandArguments{getId()});
            openFileCommand.group = "open";
            items.append(std::move(openFileCommand));
        }

        {
            items.append(menuService->createCommandItem(
                "filesView.openInNewTab.item",
                "filesView.openInNewTab",
                "open",
                Mosaic::CommandArguments{getId()}));

            // Dynamic "Open With" submenu (between Open and Open As)
            UI::MenuItem openWithSubmenu;
            openWithSubmenu.type = UI::MenuItemType::Custom;
            openWithSubmenu.id = "file.openWith.item";
            openWithSubmenu.group = "open";

            // Alias for custom renderer callback type
            using MenuItemRenderCallback = std::function<void()>;

            FileEntry const clickedFile = file;
            openWithSubmenu.customRenderer = MenuItemRenderCallback(
                [this, viewService, clickedFile]()
                {
                    // Determine current selection; fallback to clicked item when nothing selected
                    Vector<FileEntry> selection = getSelectedFiles();

                    if (selection.isEmpty())
                    {
                        selection.append(clickedFile);
                    }

                    // Filter: only files allowed; hide when mixed or directories present
                    bool anyDirectory = false;
                    bool anyFile = false;

                    for (auto const& entry : selection)
                    {
                        if (entry.isDirectory())
                        {
                            anyDirectory = true;
                        }
                        else
                        {
                            anyFile = true;
                        }
                    }

                    if (!anyFile || anyDirectory)
                    {
                        return; // Do not show submenu for mixed selection or directories
                    }

                    if (viewService == nullptr)
                    {
                        return;
                    }

                    // Compute intersection of supported document views across selection
                    auto const& registry = viewService->getRegistry();

                    Vector<String> commonIds;
                    HashMap<String, UI::DocumentViewInfo> idToInfo;

                    bool first = true;

                    for (auto const& entry : selection)
                    {
                        Vector<String> currentIds;
                        HashSet<String> currentSet;
                        for (auto const& info : registry.getDocumentViewsForFile(entry.path))
                        {
                            if (currentSet.insert(info.id).second)
                            {
                                currentIds.append(info.id);
                            }
                            idToInfo.emplace(info.id, info);
                        }

                        if (first)
                        {
                            commonIds = std::move(currentIds);
                            first = false;
                        }
                        else
                        {
                            Vector<String> next;
                            next.reserve(commonIds.getCount());
                            for (auto const& id : commonIds)
                            {
                                if (currentSet.find(id) != currentSet.end())
                                {
                                    next.append(id);
                                }
                            }

                            commonIds.swap(next);

                            if (commonIds.isEmpty())
                            {
                                break;
                            }
                        }
                    }

                    if (commonIds.isEmpty())
                    {
                        return;
                    }

                    // Render submenu with provider-specific items
                    if (ImGui::beginMenu("Open With"))
                    {
                        auto* commandService = MOSAIC_SERVICE(CommandService);

                        for (auto const& id : commonIds)
                        {
                            auto iter = idToInfo.find(id);
                            String title = (iter != idToInfo.end()) ? iter->second.title : id;
                            String icon = (iter != idToInfo.end()) ? iter->second.icon : String();
                            String label = icon.isEmpty() ? title : (icon + String(" ") + title);

                            ImGui::pushID(id);

                            if (ImGui::menuItem(label))
                            {
                                if (commandService != nullptr)
                                {
                                    for (auto const& entry : selection)
                                    {
                                        commandService->executeCommand("file.openWith", {entry.path, id});
                                    }
                                }
                            }

                            ImGui::popID();
                        }

                        ImGui::endMenu();
                    }
                });

            items.append(std::move(openWithSubmenu));

            Vector<std::pair<String, Mosaic::CommandArguments>> openAsCommands = {
                {"fileView.openAs.text", {getId()}},
                {"fileView.openAs.binary", {getId()}},
            };

            UI::MenuItem submenu = menuService->createSubmenuFromCommands(
                "file.openAs.item",
                "Open As",
                openAsCommands,
                "",
                "open");
            items.append(std::move(submenu));
        }

        {
            UI::MenuItem openWithAppSubmenu;
            openWithAppSubmenu.type = UI::MenuItemType::Custom;
            openWithAppSubmenu.id = "file.openWithApplication.item";
            openWithAppSubmenu.group = "platform";

            FileEntry const clickedFile = file;
            using MenuItemRenderCallback = std::function<void()>;
            openWithAppSubmenu.customRenderer = MenuItemRenderCallback(
                [this, clickedFile]()
                {
                    Vector<FileEntry> selection = getSelectedFiles();

                    if (selection.isEmpty())
                    {
                        selection.append(clickedFile);
                    }

                    bool anyDirectory = false;
                    bool anyFile = false;

                    for (auto const& entry : selection)
                    {
                        if (entry.isDirectory())
                        {
                            anyDirectory = true;
                        }
                        else
                        {
                            anyFile = true;
                        }
                    }

                    if (!anyFile || anyDirectory)
                    {
                        return;
                    }

                    Vector<String> commonApps;
                    bool first = true;

                    for (auto const& entry : selection)
                    {
                        auto apps = systemService.getAssociatedApplications(entry.path);
                        // Deduplicate per-file app list while preserving order
                        {
                            HashSet<String> seen;
                            Vector<String> uniqueApps;
                            uniqueApps.reserve(apps.getCount());
                            for (auto const& p : apps)
                            {
                                String key = Path(p).lexicallyNormal().string();
                                if (seen.insert(key).second)
                                {
                                    uniqueApps.append(p);
                                }
                            }
                            apps.swap(uniqueApps);
                        }

                        if (first)
                        {
                            commonApps = std::move(apps);
                            first = false;
                        }
                        else
                        {
                            HashSet<String> setApps;
                            setApps.reserve(apps.getCount());
                            for (auto const& a : apps)
                            {
                                setApps.insert(Path(a).lexicallyNormal().string());
                            }

                            Vector<String> next;
                            for (auto const& app : commonApps)
                            {
                                String key = Path(app).lexicallyNormal().string();
                                if (setApps.find(key) != setApps.end())
                                {
                                    next.append(app);
                                }
                            }
                            commonApps.swap(next);

                            if (commonApps.isEmpty())
                            {
                                break;
                            }
                        }
                    }

                    // Final de-duplication in case of duplicates from the first list
                    if (!commonApps.isEmpty())
                    {
                        HashSet<String> seen;
                        Vector<String> unique;
                        unique.reserve(commonApps.getCount());
                        for (auto const& p : commonApps)
                        {
                            String key = Path(p).lexicallyNormal().string();

                            if (seen.insert(key).second)
                            {
                                unique.append(p);
                            }
                        }
                        commonApps.swap(unique);
                    }

                    if (commonApps.isEmpty())
                    {
                        return;
                    }

                    // Collapse duplicates by display label as well (apps with different locations but same name)
                    {
                        HashSet<String> seenLabels;
                        Vector<String> filtered;
                        filtered.reserve(commonApps.getCount());
                        for (auto const& p : commonApps)
                        {
                            String label = Path(p).stem();

                            if (label.isEmpty())
                            {
                                label = p;
                            }
                            String key;
                            key.reserve(label.getCount());
                            for (char ch : label)
                            {
                                key.append(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
                            }
                            if (seenLabels.insert(key).second)
                            {
                                filtered.append(p);
                            }
                        }
                        commonApps.swap(filtered);
                    }

                    if (ImGui::beginMenu("Open With Application"))
                    {
                        // Determine a single common default app across selection
                        String defaultAppNorm;
                        bool firstDefault = true;
                        for (auto const& entry : selection)
                        {
                            String def = systemService.getDefaultApplication(entry.path);

                            if (def.isEmpty())
                            {
                                defaultAppNorm.removeAll();
                                firstDefault = false;
                                break;
                            }
                            String norm = Path(def).lexicallyNormal().string();

                            if (firstDefault)
                            {
                                defaultAppNorm = norm;
                                firstDefault = false;
                            }
                            else if (norm != defaultAppNorm)
                            {
                                defaultAppNorm.removeAll();
                                break;
                            }
                        }

                        // Build labeled list and sort by case-insensitive title
                        struct AppEntry
                        {
                            String label;
                            String path;
                            String norm;
                        };
                        Vector<AppEntry> entries;
                        entries.reserve(commonApps.getCount());
                        for (auto const& p : commonApps)
                        {
                            String label = Path(p).stem();

                            if (label.isEmpty())
                            {
                                label = p;
                            }
                            entries.appendMake(label, p, Path(p).lexicallyNormal().string());
                        }

                        auto toLower = [](String s)
                        {
                            for (char& c : s)
                                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                            return s;
                        };

                        std::sort(entries.begin(), entries.end(), [&](AppEntry const& a, AppEntry const& b)
                                  {
                                      return toLower(a.label) < toLower(b.label);
                                  });

                        // Render default (if present) first
                        if (!defaultAppNorm.isEmpty())
                        {
                            auto iter = std::find_if(entries.begin(), entries.end(), [&](AppEntry const& e)
                                                     {
                                                         return e.norm == defaultAppNorm;
                                                     });

                            if (iter != entries.end())
                            {
                                auto renderRow = [&](AppEntry const& item)
                                {
                                    ImGui::pushID(item.path);

                                    float const textH = ImGui::GetTextLineHeight();
                                    float const iconSize = textH;
                                    float const textW = ImGui::measureText(item.label).x;
                                    float const totalW = ImGui::getStyle().FramePadding.x * 2.0f + iconSize + ImGui::getStyle().ItemSpacing.x + textW;

                                    ImVec4 const transparent(0, 0, 0, 0);
                                    ImGui::pushStyleColor(ImGui::Color::Text, transparent);

                                    if (ImGui::selectable(item.label, false, ImGui::SelectableFlags::None, ImVec2(totalW, 0)))
                                    {
                                        for (auto const& entry : selection)
                                        {
                                            systemService.openFileWith(entry.path, item.path);
                                        }
                                    }

                                    ImGui::popStyleColor();

                                    ImVec2 const rectMin = ImGui::GetItemRectMin();
                                    ImVec2 const rectMax = ImGui::GetItemRectMax();
                                    float const yCenter = rectMin.y + (rectMax.y - rectMin.y - iconSize) * 0.5f;
                                    float const textY = rectMin.y + (rectMax.y - rectMin.y - textH) * 0.5f;
                                    float x = rectMin.x + ImGui::getStyle().FramePadding.x;

                                    auto systemIconService = MOSAIC_SERVICE(SystemIconService);
                                    if (systemIconService != nullptr)
                                    {
                                        ImGui::setCursorScreenPos(ImVec2(x, yCenter));
                                        systemIconService->renderIcon({
                                            .path = item.path,
                                            .size = iconSize,
                                            .useSystemIcons = true,
                                            .iconSize = SystemIconSize::Small,
                                        });
                                    }

                                    x += iconSize + ImGui::getStyle().ItemSpacing.x;

                                    ImU32 const textCol = ImGui::getColorU32(ImGui::Color::Text);
                                    ImGui::getWindowDrawContext().addText(ImVec2(x, textY), textCol, item.label);

                                    ImGui::popID();
                                };

                                renderRow(*iter);

                                bool const hasRemaining = entries.getCount() > 1;
                                if (hasRemaining)
                                {
                                    ImGui::separator();

                                    // Render remaining excluding default
                                    for (auto const& item : entries)
                                    {
                                        if (item.norm == defaultAppNorm)
                                        {
                                            continue;
                                        }
                                        renderRow(item);
                                    }
                                }
                                ImGui::endMenu();
                                return;
                            }
                        }

                        // No default (or not common): render sorted list
                        for (auto const& item : entries)
                        {
                            ImGui::pushID(item.path);

                            float const textH = ImGui::GetTextLineHeight();
                            float const iconSize = textH;
                            float const textW = ImGui::measureText(item.label).x;
                            float const totalW = ImGui::getStyle().FramePadding.x * 2.0f + iconSize + ImGui::getStyle().ItemSpacing.x + textW;

                            ImVec4 const transparent(0, 0, 0, 0);
                            ImGui::pushStyleColor(ImGui::Color::Text, transparent);

                            if (ImGui::selectable(item.label, false, ImGui::SelectableFlags::None, ImVec2(totalW, 0)))
                            {
                                for (auto const& entry : selection)
                                {
                                    systemService.openFileWith(entry.path, item.path);
                                }
                            }
                            ImGui::popStyleColor();

                            ImVec2 const rectMin = ImGui::GetItemRectMin();
                            ImVec2 const rectMax = ImGui::GetItemRectMax();
                            float const yCenter = rectMin.y + (rectMax.y - rectMin.y - iconSize) * 0.5f;
                            float const textY = rectMin.y + (rectMax.y - rectMin.y - textH) * 0.5f;
                            float x = rectMin.x + ImGui::getStyle().FramePadding.x;

                            auto systemIconService = MOSAIC_SERVICE(SystemIconService);

                            if (systemIconService != nullptr)
                            {
                                ImGui::setCursorScreenPos(ImVec2(x, yCenter));
                                systemIconService->renderIcon({
                                    .path = item.path,
                                    .size = iconSize,
                                    .useSystemIcons = true,
                                    .iconSize = SystemIconSize::Small,
                                });
                            }

                            x += iconSize + ImGui::getStyle().ItemSpacing.x;

                            ImU32 const textCol = ImGui::getColorU32(ImGui::Color::Text);
                            ImGui::getWindowDrawContext().addText(ImVec2(x, textY), textCol, item.label);
                            ImGui::popID();
                        }
                        ImGui::endMenu();
                    }
                });

            items.append(std::move(openWithAppSubmenu));

            UI::MenuItem revealCommand = menuService->createCommandItem(
                "filesView.reveal.item",
                "filesView.revealInFileManager",
                "platform",
                Mosaic::CommandArguments{getId()});
            revealCommand.group = "platform";
            items.append(std::move(revealCommand));

            UI::MenuItem terminalCommand = menuService->createCommandItem(
                "filesView.openTerminal.item",
                "filesView.openTerminal",
                "platform",
                Mosaic::CommandArguments{getId()});
            terminalCommand.group = "platform";
            items.append(std::move(terminalCommand));
        }

        {
            UI::MenuItem copyCommand = menuService->createCommandItem(
                "filesView.copy.item",
                "filesView.copy",
                "edit",
                Mosaic::CommandArguments{getId()});
            copyCommand.group = "edit";
            items.append(std::move(copyCommand));

            UI::MenuItem copyPathCommand = menuService->createCommandItem(
                "filesView.copyPath.item",
                "filesView.copyPath",
                "edit",
                Mosaic::CommandArguments{getId()});
            copyPathCommand.group = "edit";
            items.append(std::move(copyPathCommand));

            UI::MenuItem pasteCommand = menuService->createCommandItem(
                "filesView.paste.item",
                "filesView.paste",
                "edit",
                Mosaic::CommandArguments{getId()});
            pasteCommand.group = "edit";
            items.append(std::move(pasteCommand));
        }

        {
            UI::MenuItem renameCommand = menuService->createCommandItem(
                "filesView.rename.item",
                "filesView.rename",
                "manage",
                Mosaic::CommandArguments{getId()});
            renameCommand.group = "manage";
            items.append(std::move(renameCommand));

            UI::MenuItem deleteCommand = menuService->createCommandItem(
                "filesView.delete.item",
                "filesView.delete",
                "manage",
                Mosaic::CommandArguments{getId()});
            deleteCommand.group = "manage";
            items.append(std::move(deleteCommand));
        }

        if (commandService != nullptr)
        {
            commandService->setCommandContext(Mosaic::CommandContext{getId()});
        }

        menuService->renderMenuItems(items);

        if (commandService != nullptr)
        {
            commandService->clearCommandContext();
        }
    }

    void FilesView::renderFilesViewSpecificItems(FileEntry const&)
    {
#if 0
        // Archive/disk image specific options when browsing real filesystem
        if (!file.isDirectory())
        {
            bool isArchiveFile = false;
            bool isDiskImageFile = false;
            if (getEnumeratorType() == FileSystemType::Platform && extensionService != nullptr)
            {
                isArchiveFile = extensionService->hasProviderForFile(file.fullPath, "archive");
                isDiskImageFile = extensionService->hasProviderForFile(file.fullPath, "diskimage");
            }

            if (isArchiveFile || isDiskImageFile)
            {
                if (isArchiveFile)
                {
                    if (ImGui::menuItem("📦 Extract Archive..."))
                    {
                        handleFileAction(file, "extract_archive");
                    }
                }

                if (isDiskImageFile)
                {
                    if (ImGui::menuItem("📦 Extract Disk Image..."))
                    {
                        handleFileAction(file, "extract_diskimage");
                    }
                }

                ImGui::separator();
            }
        }

        // Inside a container (archive or disk image): always allow Extract...
        if (getEnumeratorType() == EnumeratorType::Archive || getEnumeratorType() == EnumeratorType::DiskImage)
        {
            if (ImGui::menuItem("📦 Extract Selection..."))
            {
                handleFileAction(file, "extract");
            }
            ImGui::separator();
        }

        // FileSystem-specific options
        if (getEnumeratorType() == FileSystemType::Platform)
        {
            // Add to Favorites (directories only)
            if (fileSystem != nullptr && fileSystem->getType() != EnumeratorType::Archive && file.isDirectory())
            {
                if (ImGui::menuItem("⭐️ Add to Favorites"))
                {
                    handleFileAction(file, "add_to_favorites");
                }
                ImGui::separator();
            }
        }
#endif
    }

    void FilesView::onFileDoubleClick(FileEntry const& file)
    {
        if (file.isDirectory())
        {
            navigateToPath(file.path);
        }
        else
        {
            auto* commandService = MOSAIC_SERVICE(CommandService);
            if (commandService != nullptr)
            {
                CommandArguments args;
                args.append(file.path);
                commandService->executeCommand("file.open", args);
            }
        }
    }

    void FilesView::onKeyPressed(int key, int mods)
    {
        // Handle view mode shortcuts
        if (mods & UI::PrimaryMod)
        {
            switch (key)
            {
                case GLFW_KEY_1:
                    setViewMode(ViewMode::List);
                    break;

                case GLFW_KEY_2:
                    setViewMode(ViewMode::Columns);
                    break;

                case GLFW_KEY_3:
                    setViewMode(ViewMode::Icons);
                    break;

                case GLFW_KEY_4:
                    setViewMode(ViewMode::Tiles);
                    break;

                case GLFW_KEY_H:
                {
                    bool const current = ExtensionSettings::get<bool>("showHiddenFiles");
                    ExtensionSettings::set("showHiddenFiles", !current);
                    needsRefresh = true;
                    break;
                }

                case GLFW_KEY_C:
                    if (hasSelection())
                    {
                        Vector<FileEntry> const selectedFiles = getSelectedFiles();
                        copyFiles(selectedFiles);
                    }
                    break;

                case GLFW_KEY_V:
                    if (canPaste())
                    {
                        pasteFiles();
                    }
                    break;

                case GLFW_KEY_A:
                    selectAll();
                    break;
            }
        }
        else if (mods & GLFW_MOD_SHIFT)
        {
            switch (key)
            {
                case GLFW_KEY_UP:
                    moveActiveBy(getDirectionalDeltaForKey(key), true);
                    beginKeyRepeat(key, true);
                    break;

                case GLFW_KEY_DOWN:
                    moveActiveBy(getDirectionalDeltaForKey(key), true);
                    beginKeyRepeat(key, true);
                    break;

                case GLFW_KEY_LEFT:
                    moveActiveBy(getDirectionalDeltaForKey(key), true);
                    beginKeyRepeat(key, true);
                    break;

                case GLFW_KEY_RIGHT:
                    moveActiveBy(getDirectionalDeltaForKey(key), true);
                    beginKeyRepeat(key, true);
                    break;
            }
        }
        else if (mods == 0) // No modifier keys
        {
            switch (key)
            {
                case GLFW_KEY_UP:
                    moveActiveBy(getDirectionalDeltaForKey(key), false);
                    beginKeyRepeat(key, false);
                    break;

                case GLFW_KEY_DOWN:
                    moveActiveBy(getDirectionalDeltaForKey(key), false);
                    beginKeyRepeat(key, false);
                    break;

                case GLFW_KEY_LEFT:
                    moveActiveBy(getDirectionalDeltaForKey(key), false);
                    beginKeyRepeat(key, false);
                    break;

                case GLFW_KEY_RIGHT:
                    moveActiveBy(getDirectionalDeltaForKey(key), false);
                    beginKeyRepeat(key, false);
                    break;

                case GLFW_KEY_DELETE:
                {
                    auto* commandService = MOSAIC_SERVICE(CommandService);

                    if (commandService != nullptr)
                    {
                        commandService->executeCommand("filesView.delete", {getId()});
                    }
                }
                break;

                case GLFW_KEY_F2:
                {
                    auto* commandService = MOSAIC_SERVICE(CommandService);

                    if (commandService != nullptr)
                    {
                        commandService->executeCommand("filesView.rename", {getId()});
                    }
                }
                break;

                case GLFW_KEY_ENTER:
                    if (hasSelection() && getSelectionCount() == 1)
                    {
                        Vector<FileEntry> const selectedFiles = getSelectedFiles();
                        if (!selectedFiles.isEmpty())
                        {
                            onFileDoubleClick(selectedFiles[0]);
                        }
                    }
                    break;

                case GLFW_KEY_BACKSPACE:
                    navigateUp();
                    break;

                case GLFW_KEY_F5:
                    refresh();
                    break;
            }
        }
    }

    String FilesView::formatFileCount() const
    {
        StringBuilder sb;
        sb.appendFormat("{} items", currentFiles.getCount());
        return sb.takeString();
    }

    String FilesView::formatSelectionInfo() const
    {
        if (selectedIndices.isEmpty())
        {
            return "";
        }

        StringBuilder sb;
        sb.appendFormat("{} selected", selectedIndices.getCount());

        // Calculate total size of selected files
        uint64 totalSize = 0;
        for (int index : selectedIndices)
        {
            if (index >= 0 && index < static_cast<int>(currentFiles.getCount()))
            {
                FileEntry const& file = currentFiles[index];
                if (!file.isDirectory())
                {
                    totalSize += file.size;
                }
            }
        }

        if (totalSize > 0)
        {
            sb.append(" (");
            sb.append(FileUtilities::formatFileSize(totalSize));
            sb.append(")");
        }

        return sb.takeString();
    }

    String FilesView::formatHiddenInfo() const
    {
        if (ExtensionSettings::get<bool>("showHiddenFiles") && ExtensionSettings::get<bool>("showSystemFiles"))
        {
            return "";
        }

        usize hiddenCount = 0;
        for (FileEntry const& file : allFiles)
        {
            bool const isHidden = file.attributes.isHidden;
            bool const isSystem = file.attributes.isSystem;
            if ((!ExtensionSettings::get<bool>("showHiddenFiles") && isHidden) || (!ExtensionSettings::get<bool>("showSystemFiles") && isSystem))
            {
                hiddenCount++;
            }
        }

        if (hiddenCount == 0)
        {
            return "";
        }

        StringBuilder sb;
        sb.appendFormat("{} hidden", hiddenCount);
        return sb.takeString();
    }

    void FilesView::applyRangeSelection(int anchor, int target, bool windowsBehavior)
    {
        int const start = std::min(anchor, target);
        int const end = std::max(anchor, target);
        if (windowsBehavior)
        {
            Vector<int> range;
            range.reserve(static_cast<usize>(end - start + 1));

            for (int idx = start; idx <= end; ++idx)
            {
                range.append(idx);
            }
            selectFiles(range);
        }
        else
        {
            for (int idx = start; idx <= end; ++idx)
            {
                if (idx < 0 || idx >= static_cast<int>(currentFiles.getCount()))
                {
                    continue;
                }
                if (std::find(selectedIndices.begin(), selectedIndices.end(), idx) == selectedIndices.end())
                {
                    selectedIndices.append(idx);
                }
            }
            focusedIndex = target;
            notifySelectionChanged();
        }
    }

    void FilesView::moveActiveBy(int delta, bool extend)
    {
        if (currentFiles.isEmpty())
        {
            return;
        }
        int anchor = selectionAnchorIndex >= 0 ? selectionAnchorIndex : (focusedIndex >= 0 ? focusedIndex : 0);
        int next = focusedIndex;
        if (settings.mode == ViewMode::Icons || settings.mode == ViewMode::Tiles)
        {
            int const cols = std::max(1, gridColumnsCount);
            if (next < 0)
            {
                next = (delta > 0) ? 0 : static_cast<int>(currentFiles.getCount()) - 1;
            }
            else if (delta == -1 || delta == 1)
            {
                next += delta; // left/right
            }
            else if (delta < 0)
            {
                next -= cols; // up one row
            }
            else if (delta > 0)
            {
                next += cols; // down one row
            }
        }
        else
        {
            next = (next >= 0) ? (next + delta) : ((delta > 0) ? 0 : static_cast<int>(currentFiles.getCount()) - 1);
        }
        next = std::max(0, std::min(static_cast<int>(currentFiles.getCount()) - 1, next));

        if (extend)
        {
            applyRangeSelection(anchor, next, settings.windowsSelectionRange);
        }
        else
        {
            selectFile(next);
            selectionAnchorIndex = next;
        }
    }

    int FilesView::getDirectionalDeltaForKey(int key) const
    {
        switch (key)
        {
            case GLFW_KEY_UP:
                return -gridColumnsCount;
            case GLFW_KEY_DOWN:
                return gridColumnsCount;
            case GLFW_KEY_LEFT:
                return -1;
            case GLFW_KEY_RIGHT:
                return 1;
            default:
                return 0;
        }
    }

    void FilesView::beginKeyRepeat(int key, bool extend)
    {
        repeatKey = key;
        repeatExtend = extend;
        repeatCount = 0;
        repeatNextTime = ImGui::GetTime() + 0.4;
        repeatInterval = 0.4;
    }

    String FilesView::getDisplayPath() const
    {
        if (fileSystem == nullptr)
        {
            return currentPath;
        }

        if (fileSystem->getType() == FileSystemType::Archive)
        {
            // For archive, show archive name and internal path
            String displayName = fileSystem->getDisplayName();
            if (currentPath.isEmpty())
            {
                return displayName + " (Archive Root)";
            }
            else
            {
                return displayName + "::" + currentPath;
            }
        }
        else if (fileSystem->getType() == FileSystemType::DiskImage)
        {
            String displayName = fileSystem->getDisplayName();
            if (currentPath.isEmpty())
            {
                return displayName + " (Image Root)";
            }
            else
            {
                return displayName + "::" + currentPath;
            }
        }
        else
        {
            return currentPath;
        }
    }

    String FilesView::getParentPath() const
    {
        if (fileSystem == nullptr)
        {
            return "";
        }

        return fileSystem->getParentPath(currentPath);
    }

    String FilesView::getFileExtension(String const& fileName) const
    {
        return StringUtilities::toLower(Path(fileName).extension());
    }

    // Clipboard operations implementation
    void FilesView::copyFiles(Vector<FileEntry> const& files)
    {
        if (files.isEmpty())
        {
            return;
        }

        Vector<String> filePaths;
        for (FileEntry const& file : files)
        {
            filePaths.append(file.path);
        }

        // Copy to system clipboard
        systemService.copyFilesToClipboard(filePaths);
    }

    void FilesView::copyFilePaths(Vector<FileEntry> const& files)
    {
        if (files.isEmpty())
        {
            return;
        }

        // Create text with all file paths
        StringBuilder sb;
        for (usize i = 0; i < files.getCount(); ++i)
        {
            if (i > 0)
            {
                sb.append("\n");
            }
            sb.append(files[i].path);
        }

        // Copy paths as text to system clipboard
        systemService.copyToClipboard(sb.takeString());
    }

    void FilesView::pasteFiles()
    {
        if (!canPaste())
        {
            return;
        }

        Vector<String> clipboardFiles = systemService.getClipboardFiles();

        if (clipboardFiles.isEmpty())
        {
            return;
        }

        String const destinationDir = currentPath;

        for (String const& sourcePath : clipboardFiles)
        {
            try
            {
                Path source(sourcePath);
                Path destination = Path(destinationDir) / source.filename();

                // Avoid overwriting existing files - add number suffix if needed
                Path finalDestination = destination;
                int counter = 1;
                while (FileUtilities::exists(finalDestination))
                {
                    String stem = destination.stem();
                    String ext = destination.extension();
                    finalDestination = destination.parentPath() / (stem + " (" + StringUtilities::toString(counter) + ")" + ext);
                    counter++;
                }

                // Always copy - let the OS handle cut/copy distinction
                if (FileUtilities::isDirectory(source))
                {
                    FileUtilities::copyDirectoryRecursively(source, finalDestination, true);
                }
                else
                {
                    FileUtilities::copyFile(source, finalDestination);
                }
            }
            catch (std::filesystem::filesystem_error const& e)
            {
            }
        }

        refresh();
    }

    Vector<String> FilesView::getBackHistory() const
    {
        Vector<String> backHistory;
        if (historyIndex > 0)
        {
            // Add items from current position backwards (most recent first)
            for (usize i = historyIndex - 1; i != SIZE_MAX; --i)
            {
                backHistory.append(navigationService[i]);
            }
        }
        return backHistory;
    }

    Vector<String> FilesView::getForwardHistory() const
    {
        Vector<String> forwardHistory;
        if (historyIndex < navigationService.getCount() - 1)
        {
            // Add items from current position forwards
            for (usize i = historyIndex + 1; i < navigationService.getCount(); ++i)
            {
                forwardHistory.append(navigationService[i]);
            }
        }
        return forwardHistory;
    }

    String FilesView::getHistoryDisplayName(String const& path) const
    {
        if (path.isEmpty())
        {
            return "Root";
        }

        // Try to get a meaningful display name from the path
        if (fileSystem && fileSystem->getType() == FileSystemType::Platform)
        {
            // For file system paths, show just the folder name
            usize lastSlash = path.findLast("/\\");
            if (lastSlash != String::InvalidIndex && lastSlash < path.getCount() - 1)
            {
                return path.substring(lastSlash + 1);
            }

            // Handle root paths - try to get drive label
            if (FileUtilities::isRootPath(path))
            {
                String driveLabel = getDriveLabelForPath(fileSystem.get(), path);
                if (!driveLabel.isEmpty())
                {
                    return driveLabel;
                }
            }
        }

        // Fallback to full path if we can't get a meaningful name
        return path.isEmpty() ? "Root" : path;
    }

    void FilesView::navigateToHistoryIndex(usize index)
    {
        if (index >= navigationService.getCount())
        {
            return;
        }

        historyIndex = index;
        currentPath = navigationService[historyIndex];
        loadDirectory(currentPath);
        clearSelection();
        handleNavigation();
    }

    void FilesView::renderNavigationButtonWithPopup(
        char const* label,
        char const* tooltip,
        bool enabled,
        std::function<void()> const& action,
        std::function<Vector<String>()> const& getHistoryItems,
        std::function<void(String const&)> const& onHistoryItemSelected,
        NavigationButtonPopupState& state)
    {
        using namespace std::chrono;

        if (!enabled)
        {
            ImGui::beginDisabled();
        }

        ImGui::pushID(label);

        bool clicked = ImGui::button(label);
        bool isHovered = ImGui::isItemHovered();
        bool isItemActive = ImGui::isItemActive();

        // Track mouse state for this specific button
        String currentButtonLabel(label);
        bool isThisButtonTracked = (state.lastButtonLabel == currentButtonLabel);

        if (isItemActive && ImGui::isMouseDown(ImGui::MouseButton::Left))
        {
            if (!state.isMouseDown || !isThisButtonTracked)
            {
                // Start tracking mouse down
                state.mouseDownTime = steady_clock::now();
                state.isMouseDown = true;
                state.lastButtonLabel = currentButtonLabel;
                state.popupShouldOpen = false;
            }
            else if (isThisButtonTracked)
            {
                // Check if we've held long enough (500ms)
                auto elapsed = steady_clock::now() - state.mouseDownTime;
                if (elapsed >= milliseconds(500) && !state.popupShouldOpen)
                {
                    Vector<String> historyItems = getHistoryItems();

                    if (!historyItems.isEmpty())
                    {
                        state.popupShouldOpen = true;
                    }
                }
            }
        }
        else if (state.isMouseDown && isThisButtonTracked)
        {
            // Mouse released or no longer over this button
            if (clicked && !state.popupShouldOpen)
            {
                // Normal click - execute the action
                action();
            }

            // Reset tracking
            state.isMouseDown = false;
            state.lastButtonLabel.removeAll();
        }

        // Open popup if needed
        if (state.popupShouldOpen && isThisButtonTracked)
        {
            // Get button position for alignment
            ImVec2 const buttonMin = ImGui::GetItemRectMin();
            ImVec2 const buttonMax = ImGui::GetItemRectMax();

            String popupId = String("HistoryPopup_") + label + "_" + getId();
            ImGui::openPopup(popupId);

            // Position at bottom-left of the button
            ImVec2 const popupPos = ImVec2(buttonMin.x, buttonMax.y);
            ImGui::setNextWindowPos(popupPos, ImGui::Cond::Appearing);

            state.popupShouldOpen = false;
            state.isMouseDown = false;
        }

        // Render popup
        String popupId = String("HistoryPopup_") + label + "_" + getId();
        if (ImGui::beginPopup(popupId))
        {
            Vector<String> historyItems = getHistoryItems();

            // Limit the number of items shown to avoid huge popups
            usize maxItems = std::min(historyItems.getCount(), usize(15));

            for (usize i = 0; i < maxItems; ++i)
            {
                String const& path = historyItems[i];
                String displayName = getHistoryDisplayName(path);

                // Use Selectable instead of MenuItem for custom rendering with icon
                if (ImGui::selectable("##HistoryItem" + StringUtilities::toString(i), false))
                {
                    onHistoryItemSelected(path);
                    ImGui::CloseCurrentPopup();
                }

                // Render icon and text on the same line as the selectable
                ImGui::sameLine(4); // Small indent

                auto systemIconService = MOSAIC_SERVICE(SystemIconService);
                systemIconService->renderIcon(path, ImVec2(0, 0), 16, SystemIconSize::Small);

                ImGui::sameLine();
                ImGui::text(displayName);

                // Show tooltip with full path on hover
                if (ImGui::isItemHovered() && path != displayName)
                {
                    ImGui::setTooltip(path);
                }
            }

            if (historyItems.getCount() > maxItems)
            {
                ImGui::separator();
                ImGui::textDisabledFormat("... and {} more", historyItems.getCount() - maxItems);
            }

            ImGui::endPopup();
        }

        if (isHovered && !ImGui::isPopupOpen(popupId))
        {
            ImGui::setTooltip(tooltip);
        }

        ImGui::popID();

        if (!enabled)
        {
            ImGui::endDisabled();
        }
    }

    String FilesView::getDefaultPlatformHomePath() const
    {
        if (auto* sys = tryGetService<SystemService>())
        {
            String const home = sys->getKnownFolderPath(SystemService::KnownFolder::Home);
            if (!home.isEmpty() && fileSystem && fileSystem->exists(home))
            {
                return home;
            }
        }
        return String();
    }

    void FilesView::updateKeyboardNavigation()
    {
        if (repeatKey == -1)
        {
            return;
        }

        bool isHeld = false;
        switch (repeatKey)
        {
            case GLFW_KEY_UP:
                isHeld = ImGui::IsKeyDown(ImGuiKey_UpArrow);
                break;
            case GLFW_KEY_DOWN:
                isHeld = ImGui::IsKeyDown(ImGuiKey_DownArrow);
                break;
            case GLFW_KEY_LEFT:
                isHeld = ImGui::IsKeyDown(ImGuiKey_LeftArrow);
                break;
            case GLFW_KEY_RIGHT:
                isHeld = ImGui::IsKeyDown(ImGuiKey_RightArrow);
                break;
            default:
                isHeld = false;
                break;
        }

        if (!isHeld)
        {
            repeatKey = -1;
            repeatCount = 0;
            repeatInterval = 0.0;
            repeatNextTime = 0.0;
            return;
        }

        double const now = ImGui::GetTime();
        if (now < repeatNextTime)
        {
            return;
        }

        int delta = 0;
        switch (repeatKey)
        {
            case GLFW_KEY_UP:
                delta = -9999;
                break;
            case GLFW_KEY_DOWN:
                delta = 9999;
                break;
            case GLFW_KEY_LEFT:
                delta = -1;
                break;
            case GLFW_KEY_RIGHT:
                delta = 1;
                break;
            default:
                repeatKey = -1;
                return;
        }

        moveActiveBy(delta, repeatExtend);

        // We already scheduled the initial 0.4s delay on key press.
        // After the first repeat, switch to fast cadence immediately.
        repeatCount++;
        if (repeatCount < 6)
        {
            repeatInterval = 0.12;
        }
        else
        {
            repeatInterval = 0.05;
        }
        repeatNextTime = now + repeatInterval;
    }
}
