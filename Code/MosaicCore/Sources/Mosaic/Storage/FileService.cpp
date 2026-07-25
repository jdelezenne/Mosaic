#include "Mosaic/Storage/FileService.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Platform/FileSystem.hpp"
#include "Mosaic/Storage/Platform/PlatformFileSystem.hpp"

#include <algorithm>
#include <filesystem>

namespace Mosaic
{
    FileService::FileService(SystemService* systemService, ExtensionService* extensionService)
        : systemService(systemService)
        , extensionService(extensionService)
    {
    }

    FileService::~FileService()
    {
        finalize();
    }

    bool FileService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        if (systemService == nullptr || extensionService == nullptr)
        {
            return false;
        }

        // Create platform filesystem adapter instance
        platformFileSystem = std::make_unique<PlatformFileSystem>();
        if (platformFileSystem == nullptr)
        {
            return false;
        }

        // Set initial navigation state to file system
        if (!switchToPlatformFileSystem())
        {
            return false;
        }

        // Navigate to current directory
        String const currentDir = Platform::FileSystem::currentDirectory();
        if (!currentDir.isEmpty())
        {
            navigationState.currentPath = currentDir;
        }

        initialized = true;
        return true;
    }

    void FileService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        navigationState.currentFileSystem.reset();
        platformFileSystem.reset();

        initialized = false;
    }

    bool FileService::isInitialized() const
    {
        return initialized;
    }

    SystemService* FileService::getSystemService() const
    {
        return systemService;
    }

    ExtensionService* FileService::getExtensionService() const
    {
        return extensionService;
    }

    bool FileService::navigateToPath(String const& path)
    {
        if (!initialized || path.isEmpty())
        {
            return false;
        }

        // Regular directory navigation
        if (!getDirectoryExists(path))
        {
            return false;
        }

        // Add current path to back history
        if (!navigationState.currentPath.isEmpty())
        {
            addToBackHistory(navigationState.currentPath);
        }

        // Switch to file system if not already
        if (!switchToPlatformFileSystem())
        {
            return false;
        }

        navigationState.currentPath = Path(path).lexicallyNormal().string();
        clearForwardHistory();

        return true;
    }

    bool FileService::navigateToParent()
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return false;
        }

        String const parentPath = navigationState.currentFileSystem->getParentPath(navigationState.currentPath);
        if (parentPath.isEmpty() || parentPath == navigationState.currentPath)
        {
            return false;
        }

        addToBackHistory(navigationState.currentPath);
        navigationState.currentPath = parentPath;
        clearForwardHistory();

        return true;
    }

    bool FileService::navigateBack()
    {
        if (!canNavigateBack())
        {
            return false;
        }

        String const backPath = navigationState.backHistory.back();
        navigationState.backHistory.removeLast();

        navigationState.forwardHistory.append(navigationState.currentPath);
        navigationState.currentPath = backPath;

        return true;
    }

    bool FileService::navigateForward()
    {
        if (!canNavigateForward())
        {
            return false;
        }

        String const forwardPath = navigationState.forwardHistory.back();
        navigationState.forwardHistory.removeLast();

        navigationState.backHistory.append(navigationState.currentPath);
        navigationState.currentPath = forwardPath;

        return true;
    }

    bool FileService::canNavigateBack() const
    {
        return !navigationState.backHistory.isEmpty();
    }

    bool FileService::canNavigateForward() const
    {
        return !navigationState.forwardHistory.isEmpty();
    }

    String FileService::getCurrentPath() const
    {
        return navigationState.currentPath;
    }

    Vector<FileEntry> FileService::getCurrentDirectoryContents()
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return {};
        }

        return navigationState.currentFileSystem->list(navigationState.currentPath);
    }

    Vector<FileEntry> FileService::enumerateDirectory(String const& path)
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return {};
        }

        return navigationState.currentFileSystem->list(path);
    }

    Vector<FileEntry> FileService::enumerateDirectoryRecursive(
        String const& path,
        FileSystem::FilterCallback filter,
        ProgressCallback progress)
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return {};
        }

        return navigationState.currentFileSystem->listRecursive(path, filter, progress);
    }

    FileEntry FileService::getFileInfo(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return FileEntry{};
        }

        return navigationState.currentFileSystem->getEntry(path);
    }

    bool FileService::getFileExists(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return false;
        }

        return navigationState.currentFileSystem->exists(path);
    }

    bool FileService::getDirectoryExists(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return false;
        }

        return navigationState.currentFileSystem->isDirectory(path);
    }

    Vector<VolumeInfo> FileService::getAvailableDrives() const
    {
        if (!initialized || platformFileSystem == nullptr)
        {
            return {};
        }

        return Platform::FileSystem::listVolumes();
    }

    VolumeInfo FileService::getDriveInfo(String const& driveLetter) const
    {
        if (!initialized || platformFileSystem == nullptr)
        {
            return VolumeInfo{};
        }

        return Platform::FileSystem::getVolumeInfo(driveLetter);
    }

#if 0
    bool FileService::openArchive(String const& archivePath)
    {
        if (!initialized || !getFileExists(archivePath))
        {
            return false;
        }

        // Get the appropriate archive extension
        Extension* const extension = extensionService->getExtensionForFile(archivePath);
        if (extension == nullptr || extension->getInfo().type != ExtensionType::Archive)
        {
            return false;
        }

        ArchiveExtension* const archiveExtension = static_cast<ArchiveExtension*>(extension);

        // Create archive enumerator
        auto archiveEnumerator = std::make_unique<ArchiveEnumerator>(
            archiveExtension, archivePath, systemService);

        if (!archiveEnumerator->openArchive())
        {
            return false;
        }

        // Switch to archive enumerator
        addToBackHistory(navigationState.currentPath);
        navigationState.currentEnumerator = std::move(archiveEnumerator);
        navigationState.currentPath = ""; // Root of archive
        clearForwardHistory();

        return true;
    }

    void FileService::closeCurrentArchive()
    {
        if (navigationState.currentEnumerator != nullptr &&
            navigationState.currentEnumerator->getType() == EnumeratorType::Archive)
        {
            static_cast<ArchiveEnumerator*>(navigationState.currentEnumerator.get())->closeArchive();
        }
    }

    bool FileService::getIsArchiveOpen() const
    {
        return navigationState.currentEnumerator != nullptr &&
               navigationState.currentEnumerator->getType() == EnumeratorType::Archive;
    }
#endif

    String FileService::getParentPath(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return "";
        }

        return navigationState.currentFileSystem->getParentPath(path);
    }

    String FileService::getFileName(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return "";
        }

        return navigationState.currentFileSystem->fileName(path);
    }

    String FileService::getFileExtension(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return "";
        }

        return navigationState.currentFileSystem->extension(path);
    }

    String FileService::combinePaths(String const& path1, String const& path2) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return "";
        }

        return navigationState.currentFileSystem->join(path1, path2);
    }

    String FileService::normalizePath(String const& path) const
    {
        if (!initialized || navigationState.currentFileSystem == nullptr)
        {
            return path;
        }

        return navigationState.currentFileSystem->normalize(path);
    }

    FileSystem* FileService::getCurrentFileSystem() const
    {
        return navigationState.currentFileSystem.get();
    }

    FileSystemType FileService::getCurrentFileSystemType() const
    {
        if (navigationState.currentFileSystem == nullptr)
        {
            return FileSystemType::Platform;
        }

        return navigationState.currentFileSystem->getType();
    }

    // Private methods

    void FileService::addToBackHistory(String const& path)
    {
        if (!path.isEmpty() && (navigationState.backHistory.isEmpty() || navigationState.backHistory.back() != path))
        {
            navigationState.backHistory.append(path);

            // Limit history size
            constexpr size_t maxHistorySize = 50;
            if (navigationState.backHistory.getCount() > maxHistorySize)
            {
                navigationState.backHistory.removeAt(navigationState.backHistory.begin());
            }
        }
    }

    void FileService::clearForwardHistory()
    {
        navigationState.forwardHistory.removeAll();
    }

    bool FileService::switchToPlatformFileSystem()
    {
        if (platformFileSystem == nullptr)
        {
            return false;
        }

        navigationState.currentFileSystem = std::make_unique<PlatformFileSystem>();
        return navigationState.currentFileSystem != nullptr;
    }

#if 0
    bool FileService::switchToArchiveEnumerator(String const& archivePath)
    {
        return openArchive(archivePath);
    }
#endif
}
