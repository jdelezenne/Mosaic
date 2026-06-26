#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>

namespace Mosaic
{
    struct NavigationState final
    {
        std::unique_ptr<FileSystem> currentFileSystem;
        String currentPath;
        Vector<String> backHistory;
        Vector<String> forwardHistory;

        NavigationState() = default;
        MOSAIC_NON_COPYABLE(NavigationState)
        NavigationState(NavigationState&&) = default;
        NavigationState& operator=(NavigationState&&) = default;
    };

    class FileService : public Service
    {
    private:
        SystemService* systemService = nullptr;
        ExtensionService* extensionService = nullptr;
        std::unique_ptr<FileSystem> platformFileSystem = nullptr;
        NavigationState navigationState;
        bool initialized = false;

    public:
        using ProgressCallback = std::function<void(String const& currentPath, size_t processedCount)>;

        FileService(SystemService* systemService, ExtensionService* extensionService);
        ~FileService();

        // Lifecycle
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override;

        // Service access
        SystemService* getSystemService() const;
        ExtensionService* getExtensionService() const;

        // Navigation
        bool navigateToPath(String const& path);
        bool navigateToParent();
        bool navigateBack();
        bool navigateForward();
        bool canNavigateBack() const;
        bool canNavigateForward() const;

        // Current state
        String getCurrentPath() const;
        Vector<FileEntry> getCurrentDirectoryContents();

        // Directory enumeration
        Vector<FileEntry> enumerateDirectory(String const& path);
        Vector<FileEntry> enumerateDirectoryRecursive(
            String const& path,
            FileSystem::FilterCallback filter = nullptr,
            ProgressCallback progress = nullptr);

        // File operations
        FileEntry getFileInfo(String const& path) const;
        bool getFileExists(String const& path) const;
        bool getDirectoryExists(String const& path) const;

        // Volume operations (file system specific)
        Vector<VolumeInfo> getAvailableDrives() const;
        VolumeInfo getDriveInfo(String const& driveLetter) const;

        // Path utilities
        String getParentPath(String const& path) const;
        String getFileName(String const& path) const;
        String getFileExtension(String const& path) const;
        String combinePaths(String const& path1, String const& path2) const;
        String normalizePath(String const& path) const;

        // File system access
        FileSystem* getCurrentFileSystem() const;
        FileSystemType getCurrentFileSystemType() const;

    private:
        // Navigation history management
        void addToBackHistory(String const& path);
        void clearForwardHistory();

        // File system switching
        bool switchToPlatformFileSystem();
    };
}
