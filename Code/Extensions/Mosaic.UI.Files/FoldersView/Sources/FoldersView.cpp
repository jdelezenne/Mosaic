#include "FoldersView.hpp"
#include "FileService.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <algorithm>

namespace Mosaic
{
    FoldersView::FoldersView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    bool FoldersView::initialize()
    {
        systemService = tryGetService<SystemService>();

        fileSystem = std::make_unique<PlatformFileSystem>();

        availableRoots = fileSystem->getRoots();

        cachedShowHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        cachedShowSystem = ExtensionSettings::get<bool>("showSystemFiles");

        registerSearchBox(&searchBox);
        if (!selectedNodePath.isEmpty() && fileSystem->exists(selectedNodePath))
        {
            navigateToPath(selectedNodePath);
        }

        needsRefresh = true;
        return true;
    }

    void FoldersView::syncWithActiveFilesView()
    {
        auto* fileService = MOSAIC_SERVICE(UI::FileService);
        if (fileService == nullptr)
        {
            return;
        }

        String const path = fileService->getActiveFilesViewPath();

        if (path.isEmpty())
        {
            return;
        }

        if (selectedNodePath != path)
        {
            navigateToPath(path);
        }
    }

    void FoldersView::navigateToPath(String const& path)
    {
        if (fileSystem == nullptr || path.isEmpty())
        {
            return;
        }

        if (!fileSystem->exists(path))
        {
            return;
        }

        // Expand ancestors so the node becomes visible, and include the root volume
        String current = Path(path).parentPath().string();
        while (!current.isEmpty() && current != Path(current).parentPath().string())
        {
            expandedNodeIds.insert(current);
            current = Path(current).parentPath().string();
        }

        if (!current.isEmpty())
        {
            expandedNodeIds.insert(current);
        }

        selectedNodePath = path;
        scrollToSelectionPending = true;
        notifySelectionChanged();
    }

    void FoldersView::registerViewSettings(UI::ViewSettings& settings)
    {
        settings.registerKey<bool>("options/showFiles", showFilesOption);
        settings.registerKey<String>("options/selectedPath", selectedNodePath);
    }

    void FoldersView::saveViewState(UI::ViewSettings const& settings) const
    {
        settings.set<bool>("options/showFiles", showFilesOption);
        settings.set<String>("options/selectedPath", selectedNodePath);
    }

    void FoldersView::loadViewState(UI::ViewSettings const& settings)
    {
        showFilesOption = settings.get<bool>("options/showFiles");
        selectedNodePath = settings.get<String>("options/selectedPath");
    }

    void FoldersView::renderToolBar()
    {
        if (ImGui::button("$(refresh)"))
        {
            needsRefresh = true;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Refresh");
        }

        ImGui::sameLine();
        float const contentWidth = ImGui::getContentSize().x;
        float const rightWidth = UI::Layout::measureButtonWidth("$(tools) Options") + UI::Layout::getItemSpacing().x +
                                 UI::Layout::measureButtonWidth("$(kebab-vertical)") + UI::Layout::getItemSpacing().x;
        float const searchWidth = std::max(0.0f, contentWidth - rightWidth);

        ImGui::setNextItemWidth(searchWidth);
        if (searchBox.render("##FolderSearch", searchText, "Filter folders...", searchWidth))
        {
            previousSearchText = searchText;
        }

        ImGui::sameLine();
        optionsDropdownButton.render(
            "FoldersOptions",
            []() -> bool
            {
                return ImGui::button("$(tools) Options");
            },
            [this]()
            {
                bool showFiles = showFilesOption;
                if (ImGui::menuItem("$(file) Show Files", {}, showFiles))
                {
                    showFilesOption = !showFilesOption;
                    needsRefresh = true;
                }

                bool follow = ExtensionSettings::get<bool>("folders/followFilesView");
                if (ImGui::menuItem("$(link) Follow Active Files View", {}, follow))
                {
                    bool const newValue = !follow;
                    ExtensionSettings::set("folders/followFilesView", newValue);

                    if (newValue)
                    {
                        syncWithActiveFilesView();
                    }
                }
            });

        ImGui::sameLine();
        moreDropdownButton.render(
            "FoldersMore",
            []() -> bool
            {
                return ImGui::button("$(kebab-vertical)");
            },
            [this]()
            {
                if (ImGui::menuItem("$(collapse-all)  Collapse All"))
                {
                    expandedNodeIds.removeAll();
                }
            });
    }

    void FoldersView::renderStatusBar()
    {
        ImGui::textFormat("Nodes: {}", childrenByParent.getCount());
    }

    void FoldersView::renderContent()
    {
        if (ExtensionSettings::get<bool>("folders/followFilesView"))
        {
            syncWithActiveFilesView();
        }

        bool const showHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        bool const showSystem = ExtensionSettings::get<bool>("showSystemFiles");

        if (showHidden != cachedShowHidden || showSystem != cachedShowSystem)
        {
            cachedShowHidden = showHidden;
            cachedShowSystem = showSystem;
            needsRefresh = true;
        }

        if (searchText != previousSearchText)
        {
            previousSearchText = searchText;
        }

        filterMatchCache.removeAll();
        visibleFilterCache.removeAll();

        if (needsRefresh)
        {
            refreshTree();

            needsRefresh = false;
            scrollToSelectionPending = true;
        }

        if (ImGui::beginChild("FoldersTree_" + getId(), ImVec2(0, 0), ImGui::ChildFlags::None))
        {
            renderTree();

            if (scrollToSelectionPending && !selectedNodePath.isEmpty())
            {
                ImGui::SetScrollHereY(0.5f);
                scrollToSelectionPending = false;
            }

            ImGui::endChild();
        }
    }

    void FoldersView::renderTree()
    {
        if (!availableRoots.isEmpty())
        {
            for (auto const& root : availableRoots)
            {
                String const rootPath = root.path;
                String const label = root.name.isEmpty() ? rootPath : root.name;

                if (isVisibleAfterFilter(rootPath, label))
                {
                    renderNode(root, 0);
                }
            }
        }
    }

    bool FoldersView::matchesFilter(String const& path, String const& label) const
    {
        if (searchText.isEmpty())
        {
            return true;
        }

        String needle = StringUtilities::toLower(searchText);
        String hayLabel = StringUtilities::toLower(label);
        String hayPath = StringUtilities::toLower(path);

        return hayLabel.contains(needle) || hayPath.contains(needle);
    }

    bool FoldersView::hasAnyMatch(String const& path)
    {
        if (searchText.isEmpty())
        {
            return true;
        }

        auto iter = filterMatchCache.find(path);
        if (iter != filterMatchCache.end())
        {
            return iter->second;
        }

        bool const showHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        bool const showSystem = ExtensionSettings::get<bool>("showSystemFiles");

        for (auto const& entry : fileSystem->list(path))
        {
            if (!entry.isDirectory() && !showFilesOption)
            {
                continue;
            }

            if (!showHidden && entry.attributes.isHidden)
            {
                continue;
            }

            if (!showSystem && entry.attributes.isSystem)
            {
                continue;
            }

            String const childLabel = Mosaic::Path(entry.path).filename();

            if (matchesFilter(entry.path, childLabel))
            {
                filterMatchCache[path] = true;
                return true;
            }

            if (entry.isDirectory() && hasAnyMatch(entry.path))
            {
                filterMatchCache[path] = true;
                return true;
            }
        }

        filterMatchCache[path] = false;
        return false;
    }

    void FoldersView::renderNode(FileEntry const& entry, int depth)
    {
        String const path = entry.path;
        String const label = entry.name.isEmpty() ? Mosaic::Path(path).filename() : entry.name;
        if (!searchText.isEmpty())
        {
            if (!isVisibleAfterFilter(path, label))
            {
                return;
            }
        }

        ImGuiStyle const& style = ImGui::getStyle();
        float const rowHeight = ImGui::GetFrameHeight();
        float const fullWidth = ImGui::getContentSize().x;

        bool const showHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        bool const showSystem = ExtensionSettings::get<bool>("showSystemFiles");

        bool hasChildren = true;
        if (expandedNodeIds.getCount(path) == 0 && !pathChildrenLoaded[path])
        {
            hasChildren = false;

            for (auto const& entry : fileSystem->list(path))
            {
                if ((entry.isDirectory() || showFilesOption) &&
                    (showHidden || !entry.attributes.isHidden) &&
                    (showSystem || !entry.attributes.isSystem))
                {
                    hasChildren = true;
                    break;
                }
            }
        }

        bool const isSelected = (selectedNodePath == path);

        String const rowId = String("row_") + path;
        ImGui::pushID(rowId);

        ImGui::selectable(
            "##row",
            isSelected,
            ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick,
            ImVec2(fullWidth, rowHeight));

        // Defer drag start until after computing arrow hit region

        ImVec2 const min = ImGui::GetItemRectMin();
        auto draw = ImGui::getWindowDrawContext();

        float const fontH = ImGui::GetFontSize();
        float x = min.x + style.FramePadding.x + style.IndentSpacing * static_cast<float>(depth);
        float const padY = style.FramePadding.y;
        float const yAdjust = std::round(std::max(0.0f, padY * 0.25f));
        float const yText = std::round(min.y + (rowHeight - fontH) * 0.5f) + yAdjust;

        char const* arrow = hasChildren ? ((expandedNodeIds.getCount(path) > 0) ? "▾" : "▸") : " ";
        ImVec2 const arrowSz = ImGui::measureText(arrow);
        draw.addText(ImVec2(x, yText), ImGui::getColorU32(ImGui::Color::Text), arrow);

        float const arrowStart = x;
        float const arrowEnd = x + arrowSz.x + style.ItemSpacing.x;
        x = arrowEnd;

        // Begin drag source immediately after the interactive item, but not when dragging from the arrow region
        if (auto* fileServiceDrag = MOSAIC_SERVICE(UI::FileService))
        {
            ImVec2 const mouse = ImGui::GetIO().MousePos;
            bool const overArrow = (mouse.x >= arrowStart && mouse.x <= arrowEnd);
            if (!overArrow && !suppressDragFromArrow)
            {
                Vector<int> noneIdx;
                fileServiceDrag->renderDragSourceForFiles(entry, false, noneIdx, {entry});
            }
        }

        if (auto systemIconService = MOSAIC_SERVICE(SystemIconService); systemIconService != nullptr)
        {
            float const iconSize = SystemIconService::getIconSize(SystemIconSize::Small);
            float const yImg = std::round(min.y + (rowHeight - iconSize) * 0.5f) + yAdjust;

            systemIconService->renderIcon(entry, ImVec2(x, yImg), iconSize);

            x += iconSize + style.ItemSpacing.x;
        }

        draw.addText(ImVec2(x, yText), ImGui::getColorU32(ImGui::Color::Text), label);

        if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayNormal))
        {
            auto fileService = MOSAIC_SERVICE(UI::FileService);
            fileService->renderFileTooltip(entry);
        }

        bool const clicked = ImGui::isItemClicked(ImGui::MouseButton::Left);
        bool const dblClicked = ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left);

        if (ImGui::isItemClicked(ImGui::MouseButton::Right))
        {
            activeContextPath = path;
        }

        // Use a dedicated popup id per node to manage lifecycle and keep activeContextPath while open
        String popupId = String("FoldersCtx|").append(path);
        if (ImGui::beginPopupContextItem(popupId))
        {
            auto* fileService = MOSAIC_SERVICE(UI::FileService);
            fileService->renderFileContextMenu(getId());
            ImGui::endPopup();
        }
        bool const popupOpen = ImGui::isPopupOpen(popupId);

        if (clicked || dblClicked)
        {
            ImVec2 const mouse = ImGui::GetIO().MousePos;

            if ((mouse.x >= arrowStart && mouse.x <= arrowEnd && hasChildren) || (dblClicked && hasChildren))
            {
                if (clicked)
                {
                    suppressDragFromArrow = true;
                }
                if (expandedNodeIds.getCount(path) > 0)
                {
                    expandedNodeIds.remove(path);
                }
                else
                {
                    expandedNodeIds.insert(path);
                }
            }
            else if (clicked)
            {
                selectedNodePath = path;
                notifySelectionChanged();

                if (auto* fileService = MOSAIC_SERVICE(UI::FileService))
                {
                    fileService->focusAndNavigateActiveFilesViewTo(path);
                }
            }
        }

        // Clear suppression once mouse is released
        if (suppressDragFromArrow && ImGui::isMouseReleased(ImGui::MouseButton::Left))
        {
            suppressDragFromArrow = false;
        }

        if (expandedNodeIds.getCount(path) > 0 && hasChildren)
        {
            ensureChildrenLoaded(path);

            auto const iter = childrenByParent.find(path);
            if (iter != childrenByParent.end())
            {
                for (FileEntry const& child : iter->second)
                {
                    renderNode(child, depth + 1);
                }
            }
        }

        if (scrollToSelectionPending && selectedNodePath == path)
        {
            ImGui::SetScrollHereY(0.5f);
            scrollToSelectionPending = false;
        }

        // Outline active context item using accent color while popup is open
        if (!activeContextPath.isEmpty() && activeContextPath == path && popupOpen)
        {
            ImVec2 const rmin = ImGui::GetItemRectMin();
            ImVec2 const rmax = ImGui::GetItemRectMax();
            auto dl = ImGui::getWindowDrawContext();
            ImU32 col = ImGui::ColorConvertFloat4ToU32(Theme::Accent());
            dl.addRect(rmin, rmax, col, 4.0f, 0, 2.0f);
        }

        if (!popupOpen && ImGui::isMouseReleased(ImGui::MouseButton::Right) && activeContextPath == path)
        {
            activeContextPath.removeAll();
        }

        ImGui::popID();
    }

    void FoldersView::ensureChildrenLoaded(String const& path)
    {
        if (pathChildrenLoaded[path])
        {
            return;
        }
        pathChildrenLoaded[path] = true;

        bool const showHidden = ExtensionSettings::get<bool>("showHiddenFiles");
        bool const showSystem = ExtensionSettings::get<bool>("showSystemFiles");

        Vector<FileEntry> children;
        for (auto const& entry : fileSystem->list(path))
        {
            if (!entry.isDirectory() && !showFilesOption)
            {
                continue;
            }

            if (!showHidden && entry.attributes.isHidden)
            {
                continue;
            }

            if (!showSystem && entry.attributes.isSystem)
            {
                continue;
            }
            children.append(entry);
        }

        std::sort(children.begin(), children.end(), [](FileEntry const& a, FileEntry const& b)
                  {
                      return a.path < b.path;
                  });
        childrenByParent[path] = std::move(children);
    }

    void FoldersView::refreshTree()
    {
        if (fileSystem != nullptr)
        {
            availableRoots = fileSystem->getRoots();
        }

        childrenByParent.removeAll();
        pathChildrenLoaded.removeAll();
    }

    void FoldersView::notifySelectionChanged()
    {
        Mosaic::SelectionService* selection = getSelectionService();
        if (selection == nullptr)
        {
            return;
        }

        if (selectedNodePath.isEmpty())
        {
            selection->clearSelection();
            return;
        }

        hasSelectedEntryCache = false;

        bool matchedRoot = false;
        for (auto const& r : availableRoots)
        {
            if (r.path == selectedNodePath)
            {
                selectedEntryCache = r;
                matchedRoot = true;
                break;
            }
        }

        if (!matchedRoot)
        {
            selectedEntryCache = fileSystem->getEntry(selectedNodePath);
        }
        hasSelectedEntryCache = true;

        Mosaic::SelectionItem item;
        item.typeId = Mosaic::getTypeId<Mosaic::FileEntry>();
        item.payload = static_cast<void*>(&selectedEntryCache);
        item.viewId = getId();

        selection->setSelection({item});
    }

    bool FoldersView::isVisibleAfterFilter(String const& path, String const& label)
    {
        if (searchText.isEmpty())
        {
            return true;
        }

        auto iter = visibleFilterCache.find(path);
        if (iter != visibleFilterCache.end())
        {
            return iter->second;
        }

        if (matchesFilter(path, label))
        {
            visibleFilterCache[path] = true;
            return true;
        }

        if (expandedNodeIds.getCount(path) > 0)
        {
            ensureChildrenLoaded(path);
            auto const iter2 = childrenByParent.find(path);
            if (iter2 != childrenByParent.end())
            {
                for (FileEntry const& child : iter2->second)
                {
                    String const childLabel = child.name.isEmpty() ? Mosaic::Path(child.path).filename() : child.name;

                    if (isVisibleAfterFilter(child.path, childLabel))
                    {
                        visibleFilterCache[path] = true;
                        return true;
                    }
                }
            }
        }

        visibleFilterCache[path] = false;
        return false;
    }
}
