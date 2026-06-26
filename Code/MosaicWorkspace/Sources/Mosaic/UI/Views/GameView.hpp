#pragma once

#include "Mosaic/Core/GameService.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/View.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>

namespace Mosaic
{
    // Docked view hosting game sources (left), content (center), info (right)
    class GameView final : public DocumentView
    {
    private:
        using SelectionChangedCallback = std::function<void(Vector<FileInfo> const& selectedFiles)>;
        using FileActionCallback = std::function<void(FileInfo const& file, String const& action)>;
        using SourceActionCallback = std::function<void(String const& sourcePath, String const& action)>;

        GameDetectionResult detection;
        SystemService* systemService = nullptr;
        ExtensionService* extensionService = nullptr;
        std::unique_ptr<SystemIconService> iconCache;

        // Internal docking
        ImGuiID dockSpaceId = 0;
        ImGuiID leftDockId = 0;    // Sources
        ImGuiID rightDockId = 0;   // Info (bottom)
        ImGuiID centerDockId = 0;  // Content/Files tabs
        ImGuiID filesDockId = 0;   // Unused with tabbed center (kept for compatibility)
        bool dockingInitialized = false;
        ImGuiWindowClass windowClass{};  // restrict docking to local dockspace
        bool windowClassInitialized = false;

        // Center tabs visibility + focus requests
        bool showContentTab = true;
        bool showFilesTab = true;
        bool requestFocusContent = false;
        bool requestFocusFiles = false;

        // Side/bottom panels visibility + focus requests
        bool showSourcesPanel = true;
        bool showInfoPanel = true;
        bool requestFocusSources = false;
        bool requestFocusInfo = false;

        // Sources and content
        int selectedSourceIndex = -1;
        std::unique_ptr<FileSystem> enumerator;
        String currentPath;  // path within selected source
        Vector<FileInfo> currentFiles;
        Vector<int> selectedIndices;
        SelectionChangedCallback onSelectionChanged = nullptr;
        FileActionCallback onFileAction = nullptr;
        SourceActionCallback onSourceAction = nullptr;
        bool showContextMenu = false;
        int contextIndex = -1;
        std::unique_ptr<FileSystem> folderEnumerator;
        String folderCurrentPath;
        std::unique_ptr<class FilesView> embeddedFilesView;

    public:
        GameView(String const& id,
                 String const& folder,
                 GameDetectionResult const& info,
                 SystemService* system,
                 ExtensionService* extensions);

        bool initialize() override;
        void render() override;

        GameDetectionResult const& getDetection() const
        {
            return detection;
        }

    private:
        void setupDockspace();
        void ensureWindowClass();
        void renderSourcesPanel();
        void renderInfoPanel();
        void renderContentPanel();
        void renderFilesPanel();
        void renderGameToolBar();
        void createEnumeratorForCurrentSource();
        void renderFileIconAndName(FileInfo const& fi, bool selected);
        void openFile(FileInfo const& fi);
        void showItemContextMenu(FileInfo const& fi);
        void openFileInFilesPanel(FileInfo const& fi);

        // Content detection helpers
        void renderAggregatedContent();
        void renderContentForEnumerator(FileSystem* enumPtr);

        // Higher-level content model and rendering (modes like FilesView)
        enum class ContentKind
        {
            Palette,
            Colormap,
            ImageFlat,
            ImagePatch,
            ImageSprite,
            Texture,
            TextScreen,
            SoundDigital,
            SoundPCSpeaker,
            Music,
            Map
        };
        struct ContentItem
        {
            String name;
            String path;
            ContentKind kind;
            uint64 size = 0;
        };
        enum class ContentViewMode
        {
            List,
            Columns,
            Icons
        };
        ContentViewMode contentViewMode = ContentViewMode::Columns;
        enum class ContentSortColumn
        {
            Name,
            Type
        };
        ContentSortColumn contentSortColumn = ContentSortColumn::Name;
        bool contentSortAscending = true;
        float contentThumbnailSize = 64.0f;
        Vector<ContentItem> contentItems;
        Vector<ContentItem> contentViewItems;  // filtered + sorted for rendering
        // Type filters (Unreal-like)
        struct ContentTypeFilter
        {
            bool showPalette = true;
            bool showColormap = true;
            bool showFlat = true;
            bool showPatch = true;
            bool showSprite = true;
            bool showTexture = true;
            bool showTextScreen = true;
            bool showSoundDigital = true;
            bool showSoundPCSpeaker = true;
            bool showMusic = true;
            bool showMap = true;
        } contentTypeFilter;
        // Text filter
        bool showFilterBar = false;
        String contentSearchText;
        enum class ActiveChild
        {
            Content,
            Files
        };
        ActiveChild activeChild = ActiveChild::Content;
        bool focusActiveChildOnFocus = false;
        void sortContentItems();
        void applyFiltersAndSort();
        bool typePass(ContentItem const& it) const;
        void buildContentFromEnumerator(FileSystem* enumPtr, Vector<ContentItem>& out);
        void buildAggregatedContent(Vector<ContentItem>& out);
        void renderContentToolBar();
        void renderContentList();
        void renderContentColumns();
        void renderContentIcons();
        const char* getContentKindIcon(ContentKind kind) const;

    public:
        void onFocus() override
        {
            focusActiveChildOnFocus = true;
        }

    public:
        void setSelectionChangedCallback(SelectionChangedCallback cb)
        {
            onSelectionChanged = std::move(cb);
        }
        void setFileActionCallback(FileActionCallback cb)
        {
            onFileAction = std::move(cb);
        }
        void setSourceActionCallback(SourceActionCallback cb)
        {
            onSourceAction = std::move(cb);
        }
    };
}
