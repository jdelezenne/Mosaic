#include "Mosaic/Providers/FileProvider.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FileProvider)
    FileProvider::FileProvider(Vector<FileDescriptor> fileTypes)
        : fileTypes(std::move(fileTypes))
    {
    }

    void FileProvider::registerContributions()
    {
        auto* providerService = MOSAIC_SERVICE(ProviderService);
        if (providerService == nullptr)
        {
            MOSAIC_LOG_ERROR("FileProvider", "ProviderService not available for registration");
            return;
        }

        // Register each file type with the provider service
        for (auto const& fileInfo : fileTypes)
        {
            // Create a legacy-style provider adapter for each file type
            // This would be integrated with the existing ProviderService system
            // TODO: Integrate with actual file extension registry when available

            MOSAIC_LOG_DEBUG(
                "FileProvider",
                "Registered file extensions for {}: [{}]",
                fileInfo.description,
                [&]()
                {
                    String extList;

                    for (auto const& extension : fileInfo.extensions)
                    {
                        if (!extList.isEmpty())
                        {
                            extList += ", ";
                        }

                        extList += extension.getExtension();
                    }

                    return extList;
                }());
        }
    }

    void FileProvider::unregisterContributions()
    {
        auto* providerService = MOSAIC_SERVICE(ProviderService);
        if (providerService == nullptr)
        {
            return;
        }

        // Unregister file types
        for (auto const& fileInfo : fileTypes)
        {
            // TODO: Remove from file extension registry when available
            MOSAIC_LOG_DEBUG("FileProvider", "Unregistered file extensions for {}", fileInfo.description);
        }
    }

    Vector<FileDescriptor> const& FileProvider::getFileTypes() const
    {
        return fileTypes;
    }
}
