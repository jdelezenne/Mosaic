#pragma once

#include "Mosaic/Storage/FileEntry.hpp"
#include "Mosaic/Storage/FileSystem.hpp"
#include "Mosaic/Storage/VolumeInfo.hpp"

namespace Mosaic::Platform::FileSystem
{
    // Volumes
    Vector<VolumeInfo> listVolumes();
    VolumeInfo getVolumeInfo(String const& volumeId);

    // Directory listing and file info
    Vector<Mosaic::FileEntry> list(String const& path);
    Mosaic::FileEntry stat(String const& path);
    bool exists(String const& path);
    bool isDirectory(String const& path);

    // Paths
    String parentPath(String const& path);
    String currentDirectory();
    String fileName(String const& path);
    String extension(String const& path);
    String join(String const& a, String const& b);
    String normalize(String const& path);

    // Icons (platform dependent)
    void* fileIcon(String const& path, bool large = false);
    void* directoryIcon(bool large = false);
    void releaseIcon(void* handle);
}
