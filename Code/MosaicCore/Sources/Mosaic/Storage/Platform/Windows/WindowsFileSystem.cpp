#include "Mosaic/Storage/Platform/Windows/WindowsFileSystem.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)

#include <filesystem>

namespace Mosaic
{
    Vector<VolumeInfo> WindowsFileSystem::getAvailableVolumes() const
    {
        return {};
    }
    VolumeInfo WindowsFileSystem::getVolumeInfo(String const&) const
    {
        return {};
    }
    Vector<FileEntry> WindowsFileSystem::enumerateDirectory(String const& path)
    {
        Vector<FileEntry> out;
        std::error_code ec;
        for (auto const& de : std::filesystem::directory_iterator(path))
        {
            if (ec)
                break;
            FileEntry fe;
            fe.name = de.path().filename().string();
            fe.fullPath = de.path().string();
            fe.type = de.is_directory() ? EntryType::Directory : EntryType::Regular;
            fe.extension = de.path().extension().string();
            if (!fe.extension.isEmpty() && fe.extension[0] == '.')
                fe.extension.remove(0, 1);
            out.append(std::move(fe));
        }
        return out;
    }
    Vector<FileEntry> WindowsFileSystem::enumerateDirectoryRecursive(
        String const& path, FilterCallback filter, ProgressCallback progress)
    {
        Vector<FileEntry> out;
        size_t count = 0;
        std::error_code ec;
        for (auto it = std::filesystem::recursive_directory_iterator(path); !ec && it != std::filesystem::recursive_directory_iterator(); ++it)
        {
            if (progress)
                progress(it->path().string(), count);
            FileEntry fe;
            fe.name = it->path().filename().string();
            fe.fullPath = it->path().string();
            fe.type = it->is_directory() ? EntryType::Directory : EntryType::Regular;
            fe.extension = it->path().extension().string();
            if (!fe.extension.isEmpty() && fe.extension[0] == '.')
                fe.extension.remove(0, 1);
            if (!filter || filter(fe))
                out.append(std::move(fe));
            ++count;
        }
        return out;
    }
    FileEntry WindowsFileSystem::getFileInfo(String const& path) const
    {
        FileEntry fe;
        fe.fullPath = path;
        fe.name = std::filesystem::path(path).filename().string();
        std::error_code ec;
        fe.type = FileUtilities::isDirectory(path) ? EntryType::Directory : EntryType::Regular;
        fe.extension = std::filesystem::path(path).extension().string();
        if (!fe.extension.isEmpty() && fe.extension[0] == '.')
            fe.extension.remove(0, 1);
        return fe;
    }
    bool WindowsFileSystem::getFileExists(String const& path) const
    {
        std::error_code ec;
        return FileUtilities::exists(path) && std::filesystem::is_regular_file(path);
    }
    bool WindowsFileSystem::getDirectoryExists(String const& path) const
    {
        std::error_code ec;
        return FileUtilities::exists(path) && FileUtilities::isDirectory(path);
    }
    String WindowsFileSystem::getParentPath(String const& path) const
    {
        return std::filesystem::path(path).parent_path().string();
    }
    String WindowsFileSystem::getCurrentDirectory() const
    {
        std::error_code ec;
        return std::filesystem::current_path(ec).string();
    }
    String WindowsFileSystem::getFileName(String const& path) const
    {
        return std::filesystem::path(path).filename().string();
    }
    String WindowsFileSystem::getFileExtension(String const& path) const
    {
        String ext = std::filesystem::path(path).extension().string();
        if (!ext.isEmpty() && ext[0] == '.')
            ext.remove(0, 1);
        return ext;
    }
    String WindowsFileSystem::combinePaths(String const& a, String const& b) const
    {
        return (std::filesystem::path(a) / b).string();
    }
    String WindowsFileSystem::normalizePath(String const& path) const
    {
        return path;
    }
    void* WindowsFileSystem::fileIcon(String const&, bool) const
    {
        return nullptr;
    }
    void* WindowsFileSystem::directoryIcon(bool) const
    {
        return nullptr;
    }
    void WindowsFileSystem::releaseIcon(void*)
    {
    }
}

#endif
