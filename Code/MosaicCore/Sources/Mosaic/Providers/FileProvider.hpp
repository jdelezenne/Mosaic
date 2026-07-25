#pragma once

#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Data/FileExtension.hpp"
#include "Mosaic/Providers/Provider.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    /// @brief Information for contributing file extension support
    /// Represents file extensions that can be handled by an extension
    struct FileDescriptor final
    {
        Vector<Data::FileExtension> extensions;
        String description;
        String icon;

        MOSAIC_TYPE_INFO(FileDescriptor)
        MOSAIC_FIELD(extensions)
        MOSAIC_FIELD(description)
        MOSAIC_FIELD(icon)
    };

    /// @brief Provider that contributes file extension support to the system
    /// Created by extension modules with FileDescriptor structures
    class FileProvider final : public Provider
    {
    private:
        Vector<FileDescriptor> fileTypes;

    public:
        /// @brief Create a file provider with file type definitions
        explicit FileProvider(Vector<FileDescriptor> fileTypes);

        void registerContributions() override;
        void unregisterContributions() override;

        /// @brief Get all file types contributed by this provider
        Vector<FileDescriptor> const& getFileTypes() const;

        MOSAIC_TYPE_INFO(FileProvider)
    };
}
