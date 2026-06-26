#pragma once

#include "FileService.hpp"

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/UI/Breadcrumb.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "Mosaic/UI/ViewOptionsButton.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>
#include <mutex>

namespace Mosaic
{
    class SystemService;
    class SettingsService;

    namespace UI
    {
        class PreviewPanel;
    }

    namespace Data
    {
        class DataHandle;
    }

    enum class ViewMode
    {
        List,
        Columns,
        Icons,
        Tiles,
    };

    enum class SortColumn
    {
        Name,
        Size,
        Type,
        Modified,
        Created,
    };

    enum class SortOrder
    {
        Ascending,
        Descending,
    };

    struct ViewSettings final
    {
        ViewMode mode = ViewMode::Columns;
        SortColumn sortColumn = SortColumn::Name;
        SortOrder sortOrder = SortOrder::Ascending;

        bool showHiddenFiles = false;
        bool showSystemFiles = false;
        bool groupDirectoriesFirst = true;
        float thumbnailSize = 64.0f;
        enum class PreviewMode
        {
            Icon,
            Thumbnail,
            LiveThumbnail
        } previewMode = PreviewMode::Thumbnail;
        bool windowsSelectionRange = false;
    };

    class FilesView final : public UI::ToolView, public UI::IFileSystemView
    {
    public:
        using FocusChangedCallback = std::function<void()>;
        using NavigationCallback = std::function<void(String const& newPath)>;
        using FileActionCallback = std::function<void(FileEntry const& file, String const& action)>;

    private:
        struct NavigationButtonPopupState
        {
            bool isMouseDown = false;
            std::chrono::steady_clock::time_point mouseDownTime;
            bool popupShouldOpen = false;
            String lastButtonLabel;
        };

        SystemService& systemService;
        SettingsService& settingsService;
        ExtensionService& extensionService;
        UI::FileService& fileService;
        SystemIconService& systemIconService;

        // File system
        std::unique_ptr<FileSystem> fileSystem;

        UI::SearchBox searchBox;
        Breadcrumb breadcrumb;

        NavigationButtonPopupState backPopupState;
        NavigationButtonPopupState forwardPopupState;

        UI::DropdownButton thumbnailsDropdownButton;
        UI::DropdownButton optionsDropdownButton;
        UI::ViewOptionsButton viewOptionsButton;

        String documentPath;
        String currentPath;
        String homePath;
        Vector<FileEntry> allFiles;
        Vector<FileEntry> currentFiles;
        Vector<int> selectedIndices;
        int focusedIndex = -1;
        int selectionAnchorIndex = -1;

        // Marquee selection state
        bool marqueeActive = false;
        float marqueeStartX = 0.0f;
        float marqueeStartY = 0.0f;
        float marqueeEndX = 0.0f;
        float marqueeEndY = 0.0f;
        bool marqueeAdditive = false;
        Vector<int> marqueeBaseSelection;

        // Navigation history
        Vector<String> navigationService;
        size_t historyIndex = 0;

        // View settings
        ViewSettings settings;

        // UI state
        bool isLoading = false;
        String filterText;
        bool flatView = false;

        // Path bar input state
        bool pathInputActive = false;
        String pathInputText;
        String pathInputOriginal;
        bool pathInputSelectAllPending = false;
        bool pathInputFocusRequested = false;
        bool pathInputHadFocus = false;

        // Active context path while a context menu is open (e.g., breadcrumb)
        String activeContextPath;

        // Sorting and filtering
        bool needsRefresh = false;
        bool needsSort = false;

        struct ThumbnailItem
        {
            enum class State
            {
                Empty,
                Loading,
                Ready,
                Error
            };
            State state = State::Empty;
            std::unique_ptr<UI::PreviewPanel> panel;
        };
        HashMap<String, ThumbnailItem> thumbnailCache;
        std::mutex thumbnailMutex;
        std::atomic<bool> thumbnailShutdown{false};

        // Keyboard repeat state for Finder-like navigation
        int repeatKey = -1; // GLFW key code
        double repeatNextTime = 0.0;
        double repeatInterval = 0.0;
        int repeatCount = 0;
        bool repeatExtend = false;
        int gridColumnsCount = 1; // Updated in Icons/Tiles views

        // Pending mouse selection (commit on left release when no modifiers)
        int pendingReplaceIndex = -1;
        bool pendingReplaceActive = false;

    public:
        FilesView();
        ~FilesView() override;

        // View interface
        bool initialize() override;
        void finalize() override;

        void update() override;

        void registerViewSettings(UI::ViewSettings& settings) override;
        void saveViewState(UI::ViewSettings const& settings) const override;
        void loadViewState(UI::ViewSettings const& settings) override;
        bool openContext(String const& context) override;
        bool canSelect() const override;

        // Navigation
        void navigateToPath(String const& path) override;
        void navigateBack();
        void navigateForward();
        void navigateUp();
        bool refresh() override;

        // Selection management
        void selectFile(int index);
        void selectFiles(Vector<int> const& indices);
        void selectFileByName(String const& filename);
        void selectAll();
        void clearSelection();
        void toggleSelection(int index);

        Vector<FileEntry> getSelectedFiles() const override;
        FileEntry const* getFocusedFile() const;
        bool hasSelection() const;
        size_t getSelectionCount() const;

        // View settings
        ViewSettings const& getViewSettings() const
        {
            return settings;
        }

        void setViewSettings(ViewSettings const& newSettings);

        void setViewMode(ViewMode mode);
        void setSortColumn(SortColumn column);
        void setSortOrder(SortOrder order);
        void toggleSortOrder();

        // Filtering
        void setFilterText(String const& filter);

        String const& getFilterText() const
        {
            return filterText;
        }

        void clearFilter();

        // Properties
        Vector<FileEntry> const& getCurrentFiles() const
        {
            return currentFiles;
        }

        bool getIsLoading() const
        {
            return isLoading;
        }

        bool getCanNavigateBack() const;
        bool getCanNavigateForward() const;

        // File system access
        FileSystem* getFileSystem() const override
        {
            return fileSystem.get();
        }

        String const& getCurrentPath() const override
        {
            return currentPath;
        }

        FileSystemType getFileSystemType() const
        {
            return fileSystem ? fileSystem->getType() : FileSystemType::Platform;
        }

        // Clipboard operations
        void copyFiles(Vector<FileEntry> const& files);
        void copyFilePaths(Vector<FileEntry> const& files);
        void pasteFiles();

    private:
        // File operations
        void loadDirectory(String const& path);
        void sortFiles();
        void filterFiles();
        Vector<FileEntry> getFilteredAndSortedFiles() const;

        // Navigation helpers
        void handleNavigation();
        void addToHistory(String const& path);
        void updateHistoryIndex();

        // Selection helpers
        void updateSelection();
        void ensureValidSelection();
        void notifySelectionChanged();

        // Sorting helpers
        bool compareFiles(FileEntry const& a, FileEntry const& b) const;
        static bool compareByName(FileEntry const& a, FileEntry const& b, SortOrder order);
        static bool compareBySize(FileEntry const& a, FileEntry const& b, SortOrder order);
        static bool compareByType(FileEntry const& a, FileEntry const& b, SortOrder order);
        static bool compareByModified(FileEntry const& a, FileEntry const& b, SortOrder order);

        // Filtering helpers
        bool shouldShowFile(FileEntry const& file) const;
        bool matchesFilter(FileEntry const& file, String const& filter) const;

        void updateKeyboardNavigation();

        // UI rendering helpers
        void renderListView();
        void renderColumnsView();
        void renderIconsView();
        void renderTilesView();

        void renderViewOptionsMenu();
        void renderThumbnailsOptionsMenu();
        void renderSortOptionsMenu();
        void renderThumbnailSizeControls();

        void renderNavigationButtons();
        void renderPathBar(float stretchWidth);
        void renderSortHeader(char const* label, SortColumn column);
        void renderFileIcon(FileEntry const& file, float size);
        void renderFileThumbnail(FileEntry const& file, float size);
        void requestThumbnailAsync(String const& path);
        void renderFileName(FileEntry const& file, bool isSelected, bool isFocused);
        // moved to UI::FileService

        // Context menus
        void renderEmptyAreaContextMenu();
        void renderFileContextMenu(FileEntry const& file);
        void renderFilesViewSpecificItems(FileEntry const& file);

        // Event handlers
        void onFileDoubleClick(FileEntry const& file);
        void onKeyPressed(int key, int mods) override;
        int getDirectionalDeltaForKey(int key) const;
        void beginKeyRepeat(int key, bool extend);

        // Helper methods
        String formatFileCount() const;
        String formatSelectionInfo() const;
        String formatHiddenInfo() const;
        String getDisplayPath() const;
        String getParentPath() const;
        String getFileExtension(String const& fileName) const;

        // Selection helpers
        void applyRangeSelection(int anchor, int target, bool windowsBehavior);
        void moveActiveBy(int delta, bool extend);
        void addRangeToSelection(int start, int end);

        // Navigation history helpers
        Vector<String> getBackHistory() const;
        Vector<String> getForwardHistory() const;
        String getHistoryDisplayName(String const& path) const;
        void navigateToHistoryIndex(size_t index);

        // Navigation button with popup menu
        void renderNavigationButtonWithPopup(
            char const* label,
            char const* tooltip,
            bool enabled,
            std::function<void()> const& action,
            std::function<Vector<String>()> const& getHistoryItems,
            std::function<void(String const&)> const& onHistoryItemSelected,
            NavigationButtonPopupState& state);

        // ImGui callbacks
        static int pathInputTextCallback(ImGuiInputTextCallbackData* data);

        // Platform helpers
        String getDefaultPlatformHomePath() const;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;
    };
}
