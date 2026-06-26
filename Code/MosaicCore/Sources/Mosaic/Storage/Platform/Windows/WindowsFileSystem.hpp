#pragma once

#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "Mosaic/Storage/Platform/PlatformFileSystemImpl.hpp"

namespace Mosaic
{
    class WindowsFileSystem final : public PlatformFileSystem
    {
    public:
        explicit WindowsFileSystem(SystemService* service)
            : PlatformFileSystem(service)
        {
        }

        ~WindowsFileSystem() override = default;

        Vector<VolumeInfo> getAvailableVolumes() const override;
        VolumeInfo getVolumeInfo(String const& volumeId) const override;

        Vector<FileEntry> enumerateDirectory(String const& path) override;
        Vector<FileEntry> enumerateDirectoryRecursive(
            String const& path,
            FilterCallback filter = nullptr,
            ProgressCallback progress = nullptr) override;

        FileEntry getFileInfo(String const& path) const override;
        bool getFileExists(String const& path) const override;
        bool getDirectoryExists(String const& path) const override;

        String getParentPath(String const& path) const override;
        String getCurrentDirectory() const override;
        String getFileName(String const& path) const override;
        String getFileExtension(String const& path) const override;
        String combinePaths(String const& a, String const& b) const override;
        String normalizePath(String const& path) const override;

        void* fileIcon(String const& path, bool large = false) const override;
        void* directoryIcon(bool large = false) const override;
        void releaseIcon(void* handle) override;

    protected:
        void populateFileInfo(FileEntry& /*unused*/) const
        {
        }
    };
}

#endif
