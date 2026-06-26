#pragma once

#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/Storage/FileSystem.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>

namespace Mosaic
{
    class SystemService;

    /// @brief Information for contributing the host file system enumerator
    struct FileSystemInfo final
    {
        /// @brief Human-readable name for the host file system
        String name;

        /// @brief Description of the host file system
        String description;

        /// @brief Function to create the host file system enumerator
        /// @param systemService The system service instance
        /// @return Unique pointer to platform file system, nullptr if creation failed
        std::function<std::unique_ptr<FileSystem>(SystemService* systemService)> create;
    };

    /// @brief Provider that contributes the host file system enumerator to the system
    /// Typically only one instance per application for the host OS file system
    class FileSystemProvider final : public Provider
    {
    private:
        FileSystemInfo fileSystem;

    public:
        /// @brief Create a file system provider with host file system definition
        explicit FileSystemProvider(FileSystemInfo fileSystem);

        void registerContributions() override;
        void unregisterContributions() override;

        /// @brief Get the file system contributed by this provider
        FileSystemInfo const& getFileSystem() const;
    };
}
