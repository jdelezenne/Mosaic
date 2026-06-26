#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/Service.hpp"
#include "Mosaic/Storage/FileSystem.hpp"

namespace Mosaic
{
    class SystemService;
    class CommandService;
}

namespace Mosaic::UI
{
    class MenuService;
    class ViewService;

    class IFileSystemView
    {
    public:
        virtual ~IFileSystemView() = default;

        virtual FileSystem* getFileSystem() const = 0;

        virtual Vector<FileEntry> getSelectedFiles() const = 0;

        virtual void navigateToPath(String const& path) = 0;

        // Current location path represented by the view (e.g., current folder)
        virtual String const& getCurrentPath() const = 0;

        bool canPaste() const;
    };

    class FileService final : public Service
    {
    private:
        SystemService* systemService = nullptr;
        CommandService* commandService = nullptr;
        UI::MenuService* menuService = nullptr;
        UI::ViewService* viewService = nullptr;

        bool initialized = false;

        // Track the most recently active FilesView instance
        String lastActiveFilesViewId;
        Mosaic::CallbackHandle viewFocusedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;
        Mosaic::CallbackHandle viewCreatedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;

    public:
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override;

        void renderFileIcon(FileEntry const& file, SystemIconSize iconSize, Optional<float> renderSize = std::nullopt);
        void renderFileTooltip(FileEntry const& file);

        void renderFileContextMenu(String const& viewId);

        // Shared drag source rendering for file entries (icon+label list preview, count badge)
        void renderDragSourceForFiles(
            FileEntry const& primary,
            bool primaryIsSelected,
            Vector<int> const& selectedIndices,
            Vector<FileEntry> const& currentFiles);

        // Navigate the most-recent FilesView without stealing focus
        void navigateActiveFilesViewTo(String const& path);

        // Focus the most-recent FilesView (creating one if needed) and navigate
        void focusAndNavigateActiveFilesViewTo(String const& path);

        // Explicitly set the provided FilesView as the active one and mark special tab
        void setActiveFilesView(String const& viewId);

        // Getters for active FilesView
        String getActiveFilesViewId() const
        {
            return lastActiveFilesViewId;
        }

        String getActiveFilesViewPath() const;
    };

    IFileSystemView* getFileSystemView(String const& viewId);
}
