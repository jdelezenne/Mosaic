#pragma once

#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/Platform/FileSystem.hpp"

namespace Mosaic
{
    class PlatformFileSystem final : public FileSystem
    {
    public:
        ~PlatformFileSystem() override = default;

        FileSystemType getType() const override
        {
            return FileSystemType::Platform;
        }
        String getDisplayName() const override
        {
            return "File System";
        }

        Vector<FileEntry> getRoots() const override
        {
            Vector<FileEntry> roots;

            for (auto const& volume : Platform::FileSystem::listVolumes())
            {
                FileEntry root;
                root.kind = FileSystemType::Platform;
                root.type = EntryType::Volume;
                root.name = volume.label.isEmpty() ? volume.getDisplayPath() : volume.label;
                root.path = volume.getDisplayPath();
                VolumeEntryExtras v{};
                v.id = volume.id;
                v.label = volume.label;
                v.fileSystem = volume.fileSystem;
                v.totalSize = volume.totalSize;
                v.freeSize = volume.freeSize;
                v.usedSize = volume.usedSize;
                root.extras = v;
                roots.append(std::move(root));
            }

            return roots;
        }

        Vector<FileEntry> list(String const& path) override
        {
            return Platform::FileSystem::list(path);
        }
        Vector<FileEntry> listRecursive(String const& path, FilterCallback filter = nullptr, ProgressCallback progress = nullptr) override
        {
            // Simple recursive implementation using breadth-first traversal
            Vector<FileEntry> out;
            Vector<String> stack{path};
            size_t processed = 0;
            while (!stack.isEmpty())
            {
                String const current = stack.back();
                stack.removeLast();
                for (auto& e : Platform::FileSystem::list(current))
                {
                    if (progress)
                    {
                        progress(e.path, processed);
                    }

                    if (!filter || filter(e))
                    {
                        out.append(e);
                    }
                    ++processed;

                    if (e.isDirectory())
                    {
                        stack.append(e.path);
                    }
                }
            }

            return out;
        }
        FileEntry getEntry(String const& path) const override
        {
            return Platform::FileSystem::stat(path);
        }
        bool exists(String const& path) const override
        {
            return Platform::FileSystem::exists(path);
        }
        bool isDirectory(String const& path) const override
        {
            return Platform::FileSystem::isDirectory(path);
        }
        String getParentPath(String const& path) const override
        {
            return Platform::FileSystem::parentPath(path);
        }
        String fileName(String const& path) const override
        {
            return Platform::FileSystem::fileName(path);
        }
        String extension(String const& path) const override
        {
            return Platform::FileSystem::extension(path);
        }
        String join(String const& a, String const& b) const override
        {
            return Platform::FileSystem::join(a, b);
        }
        String normalize(String const& path) const override
        {
            return Platform::FileSystem::normalize(path);
        }
        bool canWrite() const override
        {
            return true;
        }
        void* fileIcon(String const& path, bool large = false) const override
        {
            return Platform::FileSystem::fileIcon(path, large);
        }
        void* directoryIcon(bool large = false) const override
        {
            return Platform::FileSystem::directoryIcon(large);
        }
        void releaseIcon(void* handle) override
        {
            Platform::FileSystem::releaseIcon(handle);
        }
    };
}
