#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Storage/FileEntry.hpp"

#include <functional>

namespace Mosaic
{
    class FileSystem
    {
    public:
        using ProgressCallback = std::function<void(String const& currentPath, size_t processedCount)>;
        using FilterCallback = std::function<bool(FileEntry const& entry)>;

        virtual ~FileSystem() = default;

        virtual FileSystemType getType() const = 0;
        virtual String getDisplayName() const = 0;

        // Roots: Platform may return multiple; Virtual returns single root "/"
        virtual Vector<FileEntry> getRoots() const = 0;

        // Directory listing
        virtual Vector<FileEntry> list(String const& path) = 0;
        virtual Vector<FileEntry> listRecursive(
            String const& path,
            FilterCallback filter = nullptr,
            ProgressCallback progress = nullptr) = 0;

        // Queries
        virtual FileEntry getEntry(String const& path) const = 0;
        virtual bool exists(String const& path) const = 0;
        virtual bool isDirectory(String const& path) const = 0;

        // Path helpers
        virtual String getParentPath(String const& path) const = 0;
        virtual String fileName(String const& path) const = 0;
        virtual String extension(String const& path) const = 0;
        virtual String join(String const& a, String const& b) const = 0;
        virtual String normalize(String const& path) const = 0;

        // Capabilities
        virtual bool canWrite() const = 0;

        // Icons
        virtual void* fileIcon(String const& path, bool large = false) const = 0;
        virtual void* directoryIcon(bool large = false) const = 0;
        virtual void releaseIcon(void* handle) = 0;
    };
}
