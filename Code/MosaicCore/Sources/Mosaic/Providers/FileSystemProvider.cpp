#include "Mosaic/Providers/FileSystemProvider.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileService.hpp"

namespace Mosaic
{
    FileSystemProvider::FileSystemProvider(FileSystemInfo fileSystem)
        : fileSystem(std::move(fileSystem))
    {
    }

    void FileSystemProvider::registerContributions()
    {
        auto* fileService = MOSAIC_SERVICE(FileService);
        if (fileService == nullptr)
        {
            MOSAIC_LOG_ERROR("FileSystemProvider", "FileService not available for registration");
            return;
        }

        // Register the host file system with the file service
        // TODO: Register with actual file system registry when available
        // This would integrate with FileService to register the host file system enumerator

        MOSAIC_LOG_DEBUG("FileSystemProvider", "Registered host file system: {} ({})", fileSystem.name, fileSystem.description);
    }

    void FileSystemProvider::unregisterContributions()
    {
        auto* fileService = MOSAIC_SERVICE(FileService);
        if (fileService == nullptr)
        {
            return;
        }

        // Unregister the host file system
        // TODO: Remove from file system registry when available
        MOSAIC_LOG_DEBUG("FileSystemProvider", "Unregistered host file system: {}", fileSystem.name);
    }

    FileSystemInfo const& FileSystemProvider::getFileSystem() const
    {
        return fileSystem;
    }
}
