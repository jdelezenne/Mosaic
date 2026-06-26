#pragma once

#include "FileService.hpp"

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class FoldersView final : public UI::ToolView, public UI::IFileSystemView
    {
    private:
        SystemService* systemService = nullptr;

        std::unique_ptr<FileSystem> fileSystem;

        Vector<FileEntry> availableRoots;
        HashSet<String> expandedNodeIds;
        HashMap<String, bool> pathChildrenLoaded;
        HashMap<String, Vector<FileEntry>> childrenByParent;

        bool showFilesOption = false;
        bool needsRefresh = false;
        String selectedNodePath;
        String activeContextPath;

        // UI helpers
        UI::DropdownButton optionsDropdownButton;
        UI::DropdownButton moreDropdownButton;
        UI::SearchBox searchBox;
        String searchText;
        String previousSearchText;

        // Settings cache and scroll behavior
        bool cachedShowHidden = false;
        bool cachedShowSystem = false;
        bool scrollToSelectionPending = false;
        bool suppressDragFromArrow = false;

        // Filter memoization per frame
        HashMap<String, bool> filterMatchCache;
        HashMap<String, bool> visibleFilterCache;
        FileEntry selectedEntryCache;
        bool hasSelectedEntryCache = false;

    public:
        FoldersView();
        bool initialize() override;

        // UI::IFileSystemView
        FileSystem* getFileSystem() const override
        {
            return fileSystem.get();
        }

        Vector<FileEntry> getSelectedFiles() const override
        {
            // While a context menu is open, treat the active context item as the selection
            if (!activeContextPath.isEmpty())
            {
                return selectedNodePath.isEmpty() && activeContextPath.isEmpty() ? Vector<FileEntry>{} : Vector<FileEntry>{fileSystem->getEntry(activeContextPath)};
            }

            if (selectedNodePath.isEmpty())
            {
                return {};
            }

            return Vector<FileEntry>{fileSystem->getEntry(selectedNodePath)};
        }

        void navigateToPath(String const& path) override;

        String const& getCurrentPath() const override
        {
            return selectedNodePath;
        }

        bool canSelect() const override
        {
            return true;
        }

        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void renderTree();
        void renderNode(FileEntry const& entry, int depth);
        void ensureChildrenLoaded(String const& path);
        void refreshTree();

        bool matchesFilter(String const& path, String const& label) const;
        bool hasAnyMatch(String const& path);
        bool isVisibleAfterFilter(String const& path, String const& label);

        void notifySelectionChanged();

        void syncWithActiveFilesView();
    };
}
