#include "FileService.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/UI/MenuService.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    bool IFileSystemView::canPaste() const
    {
        if (getFileSystem()->getType() == FileSystemType::Platform)
        {
            return MOSAIC_SERVICE(SystemService)->hasClipboardFiles();
        }

        return false;
    }

    IFileSystemView* getFileSystemView(String const& viewId)
    {
        auto* viewService = MOSAIC_SERVICE(ViewService);

        auto* view = viewService->getView(viewId);
        if (view == nullptr)
        {
            return nullptr;
        }

        return dynamic_cast<IFileSystemView*>(view);
    }

    bool FileService::initialize()
    {
        systemService = MOSAIC_SERVICE(SystemService);
        commandService = MOSAIC_SERVICE(CommandService);
        menuService = MOSAIC_SERVICE(UI::MenuService);
        viewService = MOSAIC_SERVICE(UI::ViewService);

        if (viewService != nullptr)
        {
            viewFocusedCallbackHandle = viewService->onViewFocusedCallback(
                [this](String const& viewId)
                {
                    auto* view = viewService->getView(viewId);

                    if (view == nullptr)
                    {
                        return;
                    }

                    if (view->getViewTypeId() == "view.files")
                    {
                        // Mark previous special off, new one on
                        if (!lastActiveFilesViewId.isEmpty() && lastActiveFilesViewId != viewId)
                        {
                            viewService->setSpecialTabEnabled(lastActiveFilesViewId, false);
                        }
                        lastActiveFilesViewId = viewId;
                        viewService->setSpecialTabEnabled(viewId, true);
                    }
                });

            viewCreatedCallbackHandle = viewService->onViewCreatedCallback(
                [this](String const& viewId)
                {
                    auto* view = viewService->getView(viewId);

                    if (view == nullptr)
                    {
                        return;
                    }

                    if (view->getViewTypeId() == "view.files")
                    {
                        // Make the first FilesView the active one if none yet
                        if (lastActiveFilesViewId.isEmpty())
                        {
                            lastActiveFilesViewId = viewId;
                            viewService->setSpecialTabEnabled(viewId, true);
                        }
                    }
                });
        }

        initialized = true;
        return true;
    }

    void FileService::finalize()
    {
        if (viewService != nullptr)
        {
            if (viewFocusedCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                viewService->removeCallback(viewFocusedCallbackHandle);
                viewFocusedCallbackHandle = INVALID_CALLBACK_HANDLE;
            }

            if (viewCreatedCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                viewService->removeCallback(viewCreatedCallbackHandle);
                viewCreatedCallbackHandle = INVALID_CALLBACK_HANDLE;
            }
        }
        initialized = false;
    }

    void FileService::navigateActiveFilesViewTo(String const& path)
    {
        if (lastActiveFilesViewId.isEmpty())
        {
            return;
        }
        auto* view = viewService != nullptr ? viewService->getView(lastActiveFilesViewId) : nullptr;
        auto* filesView = dynamic_cast<IFileSystemView*>(view);
        if (filesView == nullptr)
        {
            return;
        }
        filesView->navigateToPath(path);
    }

    void FileService::focusAndNavigateActiveFilesViewTo(String const& path)
    {
        if (viewService == nullptr)
        {
            return;
        }

        String targetViewId = lastActiveFilesViewId;
        if (targetViewId.isEmpty())
        {
            targetViewId = viewService->getFirstViewOfType("view.files");
            if (targetViewId.isEmpty())
            {
                targetViewId = viewService->createView("view.files");
            }

            if (targetViewId.isEmpty())
            {
                return;
            }
            lastActiveFilesViewId = targetViewId;
            viewService->setSpecialTabEnabled(targetViewId, true);
        }

        viewService->showView(targetViewId);
        viewService->focusView(targetViewId);

        if (auto* fileSystemView = getFileSystemView(targetViewId))
        {
            fileSystemView->navigateToPath(path);
        }
    }

    void FileService::setActiveFilesView(String const& viewId)
    {
        if (viewId.isEmpty())
        {
            return;
        }

        lastActiveFilesViewId = viewId;
        viewService->setSpecialTabEnabled(viewId, true);
    }

    String FileService::getActiveFilesViewPath() const
    {
        if (viewService == nullptr)
        {
            return String();
        }

        String targetViewId = lastActiveFilesViewId;
        if (targetViewId.isEmpty())
        {
            targetViewId = viewService->getFirstViewOfType("view.files");
            if (targetViewId.isEmpty())
            {
                return String();
            }
        }

        auto* view = viewService->getView(targetViewId);
        auto* fileSystemView = dynamic_cast<IFileSystemView*>(view);
        if (fileSystemView == nullptr || fileSystemView->getFileSystem() == nullptr)
        {
            return String();
        }

        return fileSystemView->getCurrentPath();
    }

    bool FileService::isInitialized() const
    {
        return initialized;
    }

    void FileService::renderFileIcon(FileEntry const& file, SystemIconSize iconSize, Optional<float> renderSize)
    {
        auto systemIconService = MOSAIC_SERVICE(SystemIconService);

        SystemIconService::Icon icon{
            .path = file.path,
            .size = renderSize ? renderSize.getValue() : SystemIconService::getIconSize(iconSize),
            .iconSize = iconSize,
        };
        systemIconService->renderIcon(icon);
    }

    void FileService::renderFileTooltip(FileEntry const& file)
    {
        ImGui::WithTooltip tooltip;

        {
            ImGui::WithGroup group;

            renderFileIcon(file, SystemIconSize::Large);
        }

        ImGui::sameLine();

        {
            ImGui::WithGroup group;

            UI::textBold(file.name);
            {
                bool const isVolume = (file.type == EntryType::Volume) || FileUtilities::isRootPath(file.path);
                String const kind = isVolume ? String("Volume") : (file.isDirectory() ? String("Directory") : String("File"));
                ImGui::textDisabled(kind);
            }
        }

        {
            String path;
            bool const isVolume = (file.type == EntryType::Volume);
            if (isVolume)
            {
                path = file.path;
            }
            else
            {
                path = Path(file.path).parentPath().string();
            }

            usize const maxLen = 80;
            if (path.getCount() > maxLen)
            {
                usize const keepStart = 24;
                usize const keepEnd = 32;
                usize const endCount = std::min(keepEnd, path.getCount() - keepStart - 3);
                path = path.substring(0, keepStart) + "..." + path.substring(path.getCount() - endCount);
            }

            ImGui::textDisabledFormat("Path: {}", path);
        }

        if (file.type == EntryType::Volume)
        {
            uint64 totalSize = 0;
            uint64 usedSize = 0;
            uint64 freeSize = 0;
            if (std::holds_alternative<VolumeEntryExtras>(file.extras))
            {
                auto const& v = std::get<VolumeEntryExtras>(file.extras);
                if (!v.fileSystem.isEmpty())
                {
                    ImGui::textDisabledFormat("File System: {}", v.fileSystem);
                }
                totalSize = v.totalSize;
                usedSize = v.usedSize > 0 ? v.usedSize : (v.totalSize >= v.freeSize ? (v.totalSize - v.freeSize) : 0);
                freeSize = v.freeSize;
            }

            if (totalSize == 0 && freeSize == 0 && usedSize == 0)
            {
                return;
            }

            ImGui::textDisabledFormat("Total: {}", FileUtilities::formatFileSize(totalSize));
            ImGui::textDisabledFormat("Used: {}", FileUtilities::formatFileSize(usedSize));
            ImGui::textDisabledFormat("Free: {}", FileUtilities::formatFileSize(freeSize));

            double usedPercentage = (totalSize > 0) ? (static_cast<double>(usedSize) * 100.0 / static_cast<double>(totalSize)) : 0.0;
            usedPercentage = std::clamp(usedPercentage / 100.0, 0.0, 1.0);

            ImVec2 const contentSize = ImGui::getContentSize();
            float const height = std::max(14.0f, ImGui::getTextLineHeight() * 0.9f);
            ImVec2 const origin = ImGui::getCursorScreenPos();

            auto drawContext = ImGui::getWindowDrawContext();
            ImU32 const backgroundColor = ImGui::getColorU32(ImGui::Color::FrameBg);
            ImU32 const usedColor = ImGui::getColorU32(ImGui::Color::PlotHistogram);
            ImU32 const freeColor = ImGui::getColorU32(ImGui::Color::FrameBgHovered);

            float const usedWidth = contentSize.x * static_cast<float>(usedPercentage);
            float const freeWidth = contentSize.x - usedWidth;

            drawContext.addRectFilled(origin, ImVec2(origin.x + contentSize.x, origin.y + height), backgroundColor, height * 0.25f);
            drawContext.addRectFilled(origin, ImVec2(origin.x + usedWidth, origin.y + height), usedColor, height * 0.25f);
            drawContext.addRectFilled(ImVec2(origin.x + usedWidth, origin.y), ImVec2(origin.x + usedWidth + freeWidth, origin.y + height), freeColor, height * 0.25f);

            String const label = std::format("{:.0f}% used", usedPercentage * 100.0);
            ImVec2 const textSz = ImGui::measureText(label);
            ImVec2 const textPos(origin.x + (contentSize.x - textSz.x) * 0.5f, origin.y + (height - textSz.y) * 0.5f);
            drawContext.addText(textPos, ImGui::getColorU32(ImGui::Color::Text), label);

            ImGui::dummy(ImVec2(contentSize.x, height + ImGui::getStyle().ItemSpacing.y));
        }
    }

    void FileService::renderFileContextMenu(String const& viewId)
    {
        Vector<UI::MenuItem> items;

        {
            UI::MenuItem openFolderCommand = menuService->createCommandItem(
                "filesView.openFolder.item",
                "filesView.openFolder",
                "open",
                CommandArguments{viewId});
            openFolderCommand.group = "open";
            items.append(std::move(openFolderCommand));

            UI::MenuItem openFileCommand = menuService->createCommandItem(
                "filesView.openFile.item",
                "filesView.openFile",
                "open",
                CommandArguments{viewId});
            openFileCommand.group = "open";
            items.append(std::move(openFileCommand));
        }

        {
            items.append(menuService->createCommandItem(
                "filesView.openInNewTab.item",
                "filesView.openInNewTab",
                "open",
                CommandArguments{viewId}));

            // Dynamic "Open With" submenu (between Open and Open As)
            UI::MenuItem openWithSubmenu;
            openWithSubmenu.type = UI::MenuItemType::Custom;
            openWithSubmenu.id = "file.openWith.item";
            openWithSubmenu.group = "open";

            // Alias for custom renderer callback type
            using MenuItemRenderCallback = std::function<void()>;

            openWithSubmenu.customRenderer = MenuItemRenderCallback(
                [this, viewId]()
                {
                    auto view = getFileSystemView(viewId);

                    if (view == nullptr)
                    {
                        return;
                    }

                    Vector<FileEntry> selection = view->getSelectedFiles();

                    if (selection.isEmpty())
                    {
                        return;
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
                        for (auto const& info : registry.getDocumentViewsForFile(entry.path))
                        {
                            currentIds.append(info.id);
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
                                if (std::find(currentIds.begin(), currentIds.end(), id) != currentIds.end())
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
                        auto commandService = MOSAIC_SERVICE(CommandService);
                        for (auto const& id : commonIds)
                        {
                            auto iter = idToInfo.find(id);
                            String title = (iter != idToInfo.end()) ? iter->second.title : id;
                            String icon = (iter != idToInfo.end()) ? iter->second.icon : String();
                            String label = icon.isEmpty() ? title : (icon + String(" ") + title);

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
                        }
                        ImGui::endMenu();
                    }
                });

            items.append(std::move(openWithSubmenu));

            Vector<std::pair<String, CommandArguments>> openAsCommands = {
                {"fileView.openAs.text", {viewId}},
                {"fileView.openAs.binary", {viewId}},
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

            using MenuItemRenderCallback = std::function<void()>;
            openWithAppSubmenu.customRenderer = MenuItemRenderCallback(
                [this, viewId]()
                {
                    auto view = getFileSystemView(viewId);

                    if (view == nullptr)
                    {
                        return;
                    }

                    Vector<FileEntry> selection = view->getSelectedFiles();

                    if (selection.isEmpty())
                    {
                        return;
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
                        auto apps = systemService->getAssociatedApplications(entry.path);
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
                                if (setApps.contains(key))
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
                            String def = systemService->getDefaultApplication(entry.path);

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

                        std::sort(entries.begin(), entries.end(), [&](AppEntry const& a, AppEntry const& b)
                                  {
                                      return StringUtilities::toLower(a.label) < StringUtilities::toLower(b.label);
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
                                    if (ImGui::selectable("##row", false, ImGui::SelectableFlags::SpanAllColumns))
                                    {
                                        for (auto const& entry : selection)
                                        {
                                            systemService->openFileWith(entry.path, item.path);
                                        }
                                    }
                                    ImVec2 const rectMin = ImGui::GetItemRectMin();
                                    ImVec2 const rectMax = ImGui::GetItemRectMax();
                                    float const textH = ImGui::GetTextLineHeight();
                                    float const iconSize = textH;
                                    float const yCenter = rectMin.y + (rectMax.y - rectMin.y - iconSize) * 0.5f;
                                    float const textY = rectMin.y + (rectMax.y - rectMin.y - textH) * 0.5f;
                                    float x = rectMin.x + ImGui::getStyle().FramePadding.x;

                                    if (auto const icon = MOSAIC_SERVICE(SystemIconService)->getIcon(item.path))
                                    {
                                        if (icon->isValid)
                                        {
                                            ImGui::setCursorScreenPos(ImVec2(x, yCenter));
                                            ImGui::image((ImTextureID)(intptr_t)icon->textureId, ImVec2(iconSize, iconSize));
                                            x += iconSize + ImGui::getStyle().ItemSpacing.x;
                                        }
                                    }

                                    ImGui::setCursorScreenPos(ImVec2(x, textY));
                                    ImGui::text(item.label);
                                    ImGui::setCursorScreenPos(ImVec2(rectMin.x, rectMax.y));
                                    ImGui::dummy(ImVec2(0.0f, 0.0f));
                                    ImGui::popID();
                                };

                                renderRow(*iter);

                                bool const hasRemaining = entries.getCount() > 1;
                                if (hasRemaining)
                                {
                                    ImGui::Separator();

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
                                ImGui::EndMenu();
                                return;
                            }
                        }

                        // No default (or not common): render sorted list
                        for (auto const& item : entries)
                        {
                            ImGui::pushID(item.path);

                            if (ImGui::selectable("##row", false, ImGui::SelectableFlags::SpanAllColumns))
                            {
                                for (auto const& entry : selection)
                                {
                                    systemService->openFileWith(entry.path, item.path);
                                }
                            }
                            ImVec2 const rectMin = ImGui::GetItemRectMin();
                            ImVec2 const rectMax = ImGui::GetItemRectMax();
                            float const textH = ImGui::GetTextLineHeight();
                            float const iconSize = textH;
                            float const yCenter = rectMin.y + (rectMax.y - rectMin.y - iconSize) * 0.5f;
                            float const textY = rectMin.y + (rectMax.y - rectMin.y - textH) * 0.5f;
                            float x = rectMin.x + ImGui::getStyle().FramePadding.x;

                            if (auto const icon = MOSAIC_SERVICE(SystemIconService)->getIcon(item.path))
                            {
                                if (icon->isValid)
                                {
                                    ImGui::setCursorScreenPos(ImVec2(x, yCenter));
                                    ImGui::image((ImTextureID)(intptr_t)icon->textureId, ImVec2(iconSize, iconSize));
                                    x += iconSize + ImGui::getStyle().ItemSpacing.x;
                                }
                            }

                            ImGui::setCursorScreenPos(ImVec2(x, textY));
                            ImGui::text(item.label);
                            ImGui::setCursorScreenPos(ImVec2(rectMin.x, rectMax.y));
                            ImGui::dummy(ImVec2(0.0f, 0.0f));
                            ImGui::popID();
                        }

                        ImGui::EndMenu();
                    }
                });

            items.append(std::move(openWithAppSubmenu));
        }

        {
            UI::MenuItem convertSubmenu;
            convertSubmenu.type = UI::MenuItemType::Custom;
            convertSubmenu.id = "file.convert.item";
            convertSubmenu.group = "convert";

            using MenuItemRenderCallback = std::function<void()>;
            convertSubmenu.customRenderer = MenuItemRenderCallback(
                [this, viewId]()
                {
                    auto view = getFileSystemView(viewId);
                    if (view == nullptr)
                    {
                        return;
                    }

                    Vector<FileEntry> selection = view->getSelectedFiles();
                    if (selection.isEmpty())
                    {
                        return;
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

                    auto dataService = MOSAIC_SERVICE(Data::DataService);
                    if (dataService == nullptr)
                    {
                        return;
                    }

                    bool canConvert = false;
                    for (auto const& entry : selection)
                    {
                        String extension = Path(entry.path).extension();
                        if (extension.startsWith('.'))
                        {
                            extension = extension.substring(1);
                        }

                        Vector<Data::DecoderInfo const*> decoders = dataService->getDecodersForExtension(Data::FileExtension(extension));
                        if (decoders.isEmpty())
                        {
                            continue;
                        }

                        TypeId sourceTypeId = decoders.front()->types.front().typeId;
                        Vector<Data::EncoderInfo const*> allEncoders = dataService->getAllEncoders();

                        for (auto const* encoder : allEncoders)
                        {
                            for (auto const& encoderType : encoder->types)
                            {
                                if (encoderType.typeId == sourceTypeId)
                                {
                                    canConvert = true;
                                    break;
                                }
                            }
                            if (canConvert)
                            {
                                break;
                            }
                        }

                        if (canConvert)
                        {
                            break;
                        }
                    }

                    if (!canConvert)
                    {
                        return;
                    }

                    if (ImGui::menuItem("$(arrow-swap) Convert..."))
                    {
                        if (commandService != nullptr)
                        {
                            commandService->executeCommand("fileView.convert", {viewId});
                        }
                    }
                });

            items.append(std::move(convertSubmenu));
        }

        {
            UI::MenuItem revealCommand = menuService->createCommandItem(
                "filesView.reveal.item",
                "filesView.revealInFileManager",
                "platform",
                CommandArguments{viewId});
            revealCommand.group = "platform";
            items.append(std::move(revealCommand));

            UI::MenuItem terminalCommand = menuService->createCommandItem(
                "filesView.openTerminal.item",
                "filesView.openTerminal",
                "platform",
                CommandArguments{viewId});
            terminalCommand.group = "platform";
            items.append(std::move(terminalCommand));
        }

        {
            UI::MenuItem copyCommand = menuService->createCommandItem(
                "filesView.copy.item",
                "filesView.copy",
                "edit",
                CommandArguments{viewId});
            copyCommand.group = "edit";
            items.append(std::move(copyCommand));

            UI::MenuItem copyPathCommand = menuService->createCommandItem(
                "filesView.copyPath.item",
                "filesView.copyPath",
                "edit",
                CommandArguments{viewId});
            copyPathCommand.group = "edit";
            items.append(std::move(copyPathCommand));

            UI::MenuItem pasteCommand = menuService->createCommandItem(
                "filesView.paste.item",
                "filesView.paste",
                "edit",
                CommandArguments{viewId});
            pasteCommand.group = "edit";
            items.append(std::move(pasteCommand));
        }

        {
            UI::MenuItem renameCommand = menuService->createCommandItem(
                "filesView.rename.item",
                "filesView.rename",
                "manage",
                CommandArguments{viewId});
            renameCommand.group = "manage";
            items.append(std::move(renameCommand));

            UI::MenuItem deleteCommand = menuService->createCommandItem(
                "filesView.delete.item",
                "filesView.delete",
                "manage",
                CommandArguments{viewId});
            deleteCommand.group = "manage";
            items.append(std::move(deleteCommand));
        }

        if (commandService != nullptr)
        {
            commandService->setCommandContext(CommandContext{viewId});
        }

        menuService->renderMenuItems(items);

        if (commandService != nullptr)
        {
            commandService->clearCommandContext();
        }
    }

    void FileService::renderDragSourceForFiles(
        FileEntry const& primary,
        bool primaryIsSelected,
        Vector<int> const& selectedIndices,
        Vector<FileEntry> const& currentFiles)
    {
        bool started = false;
        if (ImGui::isMouseDragging(ImGui::MouseButton::Left))
        {
            started = ImGui::beginDragDropSource(ImGui::DragDropFlags::SourceAllowNullID | ImGui::DragDropFlags::SourceNoHoldToOpenOthers);
            if (!started)
            {
                started = ImGui::beginDragDropSource();
            }
        }

        if (!started)
        {
            return;
        }

        Vector<String> dragPaths;
        if (primaryIsSelected && !selectedIndices.isEmpty())
        {
            dragPaths.reserve(selectedIndices.getCount());

            for (int idx : selectedIndices)
            {
                if (idx >= 0 && idx < static_cast<int>(currentFiles.getCount()))
                {
                    dragPaths.append(currentFiles[static_cast<usize>(idx)].path);
                }
            }
        }
        else
        {
            dragPaths.append(primary.path);
        }

        String payloadStr;
        for (usize i = 0; i < dragPaths.getCount(); ++i)
        {
            payloadStr += dragPaths[i];
            if (i + 1 < dragPaths.getCount())
            {
                payloadStr.append('\n');
            }
        }
        ImGui::setDragDropPayload("MOSAIC_FILE_PATHS", payloadStr.asPointer(), payloadStr.getCount(), ImGui::Cond::Once);

        float const iconSize = SystemIconService::getIconSize(SystemIconSize::Small);
        usize const itemCount = static_cast<usize>(std::count(payloadStr.begin(), payloadStr.end(), '\n') + 1);
        ImVec2 const firstIconPos = ImGui::getCursorScreenPos();

        int shown = 0;
        int const maxPreview = 8;
        if (primaryIsSelected && !selectedIndices.isEmpty())
        {
            for (int idx : selectedIndices)
            {
                if (idx < 0 || idx >= static_cast<int>(currentFiles.getCount()))
                {
                    continue;
                }
                if (shown >= maxPreview)
                {
                    break;
                }
                FileEntry const& fe = currentFiles[static_cast<usize>(idx)];
                renderFileIcon(fe, SystemIconSize::Small);
                ImGui::sameLine(0.0f, 6.0f);
                ImGui::text(fe.name);
                ++shown;
            }
        }
        else
        {
            renderFileIcon(primary, SystemIconSize::Small);
            ImGui::sameLine(0.0f, 6.0f);
            ImGui::text(primary.name);
            shown = 1;
        }

        if (static_cast<usize>(shown) < itemCount)
        {
            ImGui::textDisabledFormat("+{} more", itemCount - static_cast<usize>(shown));
        }

        if (itemCount > 1)
        {
            auto dc = ImGui::getForegroundDrawContext();
            float const radius = 9.0f;
            ImVec2 const center(firstIconPos.x + iconSize + radius - 2.0f, firstIconPos.y - radius + 2.0f);
            ImU32 const bgCol = ImGui::getColorU32(ImVec4(0.12f, 0.52f, 1.0f, 1.0f));
            ImU32 const textCol = ImGui::getColorU32(ImVec4(1, 1, 1, 1));
            dc.addCircleFilled(center, radius, bgCol);
            String const num = StringUtilities::toString(itemCount);
            ImVec2 const ts = ImGui::measureText(num);
            ImVec2 const textPos(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f);
            dc.addText(textPos, textCol, num);
        }

        ImGui::endDragDropSource();
    }
}
