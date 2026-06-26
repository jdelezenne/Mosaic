#include "Mosaic/Storage/Platform/FileSystem.hpp"

#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"

#if defined(MOSAIC_PLATFORM_MACOS)

#include <sys/stat.h>
#include <sys/mount.h>
#include <CoreFoundation/CoreFoundation.h>
#include <filesystem>
#include <cstring>

namespace Mosaic::Platform::FileSystem
{
    static String cfStringToStd(CFStringRef s)
    {
        if (s == nullptr)
        {
            return {};
        }
        char buffer[512];
        if (CFStringGetCString(s, buffer, sizeof(buffer), kCFStringEncodingUTF8) != 0)
        {
            return String(buffer);
        }
        CFIndex const length = CFStringGetLength(s);
        CFIndex const maxSize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
        String out;
        out.resize(static_cast<size_t>(maxSize));
        if (CFStringGetCString(s, out.asMutablePointer(), maxSize, kCFStringEncodingUTF8) != 0)
        {
            out.resize(out.getCount());
            return out;
        }
        return {};
    }

    static String resolveVolumeName(String const& mountPoint)
    {
        CFURLRef url = CFURLCreateFromFileSystemRepresentation(
            kCFAllocatorDefault,
            reinterpret_cast<UInt8 const*>(mountPoint.asPointer()),
            static_cast<CFIndex>(mountPoint.getCount()),
            static_cast<Boolean>(true));
        if (url == nullptr)
        {
            return {};
        }
        CFTypeRef value = nullptr;
        String result;
        if (CFURLCopyResourcePropertyForKey(url, kCFURLVolumeLocalizedNameKey, reinterpret_cast<void*>(&value), nullptr) != 0)
        {
            if (value != nullptr && CFGetTypeID(value) == CFStringGetTypeID())
            {
                result = cfStringToStd(static_cast<CFStringRef>(value));
            }

            if (value != nullptr)
            {
                CFRelease(static_cast<CFTypeRef>(value));
                value = nullptr;
            }
        }

        if (result.isEmpty())
        {
            if (CFURLCopyResourcePropertyForKey(url, kCFURLVolumeNameKey, reinterpret_cast<void*>(&value), nullptr) != 0)
            {
                if (value != nullptr && CFGetTypeID(value) == CFStringGetTypeID())
                {
                    result = cfStringToStd(static_cast<CFStringRef>(value));
                }
                if (value != nullptr)
                {
                    CFRelease(static_cast<CFTypeRef>(value));
                    value = nullptr;
                }
            }
        }
        CFRelease(static_cast<CFTypeRef>(url));
        return result;
    }

    // Determine if a path should be considered a "system" path on macOS
    static bool isSystemPath(String const& inputPath)
    {
        if (inputPath.isEmpty())
        {
            return false;
        }

        String path = std::filesystem::path(inputPath.stdString()).lexically_normal().string();
        auto ensureSlash = [](String s) {
            if (!s.isEmpty() && s.back() != '/')
            {
                s.append('/');
            }

            return s;
        };

        String const withSlash = ensureSlash(String(path));

        // Paths considered "system" (subtrees). Root folders like /System and /Library remain visible.
        static char const* const kPrefixes[] = {
            "/bin/",
            "/dev/",
            "/etc/",
            "/private/",
            "/sbin/",
            "/tmp/",
            "/usr/",
            "/var/",
        };

        for (char const* prefix : kPrefixes)
        {
            // starts_with equivalent
            size_t const len = std::strlen(prefix);
            if (withSlash.getCount() >= len && std::strncmp(withSlash.asPointer(), prefix, len) == 0)
            {
                return true;
            }
        }

        return false;
    }

    Vector<VolumeInfo> listVolumes()
    {
        Vector<VolumeInfo> out;
        struct statfs* mounts = nullptr;
        int const count = getmntinfo(&mounts, MNT_NOWAIT);
        if (count <= 0 || mounts == nullptr)
        {
            return out;
        }
        out.reserve(static_cast<size_t>(count));
        for (int i = 0; i < count; ++i)
        {
            struct statfs const& s = mounts[i];

            // Show only Finder-like disk volumes: '/' and mounts under '/Volumes/'.
            char const* const mntPoint = s.f_mntonname;
            bool const isRoot = (std::strcmp(mntPoint, "/") == 0);
            bool const underVolumes = (std::strncmp(mntPoint, "/Volumes/", 9) == 0);
            if (!isRoot && !underVolumes)
            {
                continue;
            }
            // Exclude non-local mounts
            if ((s.f_flags & MNT_LOCAL) == 0)
            {
                continue;
            }
            // Exclude known virtual/system fs
            static char const* const kExcludedFs[] = {"autofs", "devfs", "procfs", "fdesc", "volfs"};
            bool excludeFs = false;

            for (char const* ex : kExcludedFs)
            {
                if (std::strcmp(s.f_fstypename, ex) == 0)
                {
                    excludeFs = true;
                    break;
                }
            }

            if (excludeFs)
            {
                continue;
            }
            VolumeInfo v;
            v.id = mntPoint;
            v.label = resolveVolumeName(v.id);
            if (v.label.isEmpty())
            {
                v.label = Path(v.id).filename();
                if (v.label.isEmpty() && v.id == "/")
                {
                    v.label = "/";
                }
            }
            v.fileSystem = s.f_fstypename;
            uint64 const bsize = static_cast<uint64>(s.f_bsize);
            uint64 const totalBlocks = static_cast<uint64>(s.f_blocks);
            uint64 const freeBlocks = static_cast<uint64>(s.f_bavail);
            v.totalSize = totalBlocks * bsize;
            v.freeSize = freeBlocks * bsize;
            v.usedSize = (v.totalSize >= v.freeSize) ? (v.totalSize - v.freeSize) : 0;
            v.type = VolumeInfo::Type::Fixed;
            if ((s.f_flags & MNT_LOCAL) == 0)
            {
                v.type = VolumeInfo::Type::Network;
            }
            else if (std::strcmp(s.f_fstypename, "cd9660") == 0 || std::strcmp(s.f_fstypename, "udf") == 0)
            {
                v.type = VolumeInfo::Type::CDROM;
            }
            out.append(std::move(v));
        }
        return out;
    }

    VolumeInfo getVolumeInfo(String const& path)
    {
        VolumeInfo v;
        struct statfs s;
        if (statfs(path.asPointer(), &s) != 0)
        {
            return v;
        }
        v.id = s.f_mntonname;
        v.label = resolveVolumeName(v.id);
        if (v.label.isEmpty())
        {
            v.label = Path(v.id).filename();
            if (v.label.isEmpty() && v.id == "/")
            {
                v.label = "/";
            }
        }
        v.type = VolumeInfo::Type::Fixed;
        v.fileSystem = s.f_fstypename;
        uint64 const bsize = static_cast<uint64>(s.f_bsize);
        uint64 const totalBlocks = static_cast<uint64>(s.f_blocks);
        uint64 const freeBlocks = static_cast<uint64>(s.f_bavail);
        v.totalSize = totalBlocks * bsize;
        v.freeSize = freeBlocks * bsize;
        v.usedSize = (v.totalSize >= v.freeSize) ? (v.totalSize - v.freeSize) : 0;
        if ((s.f_flags & MNT_LOCAL) == 0)
        {
            v.type = VolumeInfo::Type::Network;
        }
        else if (std::strcmp(s.f_fstypename, "cd9660") == 0 || std::strcmp(s.f_fstypename, "udf") == 0)
        {
            v.type = VolumeInfo::Type::CDROM;
        }
        return v;
    }

    Vector<Mosaic::FileEntry> list(String const& path)
    {
        Vector<Mosaic::FileEntry> out;
        Mosaic::Path const base(path);
        // Directories
        for (auto const& dirPath : FileUtilities::listDirectories(base))
        {
            Mosaic::FileEntry fe;
            fe.name = dirPath.filename();
            fe.path = dirPath.string();
            fe.type = Mosaic::EntryType::Directory;
            fe.extension = "";
            fe.attributes.isHidden = FileUtilities::isHidden(dirPath);
            fe.attributes.isSystem = isSystemPath(fe.path);
            fe.modifiedTime = FileUtilities::lastWriteTime(dirPath);
            out.pushBack(std::move(fe));
        }
        // Files
        for (auto const& filePath : FileUtilities::listFiles(base))
        {
            Mosaic::FileEntry fe;
            fe.name = filePath.filename();
            fe.path = filePath.string();
            fe.type = Mosaic::EntryType::Regular;
            fe.extension = filePath.extension();
            fe.attributes.isHidden = FileUtilities::isHidden(filePath);
            fe.attributes.isSystem = isSystemPath(fe.path);
            fe.size = FileUtilities::fileSize(filePath);
            fe.modifiedTime = FileUtilities::lastWriteTime(filePath);
            out.pushBack(std::move(fe));
        }
        return out;
    }

    Mosaic::FileEntry stat(String const& path)
    {
        Mosaic::FileEntry fe;
        fe.path = path;
        Mosaic::Path const p(path);
        fe.name = p.filename();
        fe.type = FileUtilities::isDirectory(p) ? Mosaic::EntryType::Directory : Mosaic::EntryType::Regular;
        fe.extension = p.extension();
        fe.attributes.isHidden = FileUtilities::isHidden(p);
        fe.attributes.isSystem = isSystemPath(path);
        if (fe.type == Mosaic::EntryType::Regular)
        {
            fe.size = FileUtilities::fileSize(p);
        }
        fe.modifiedTime = FileUtilities::lastWriteTime(p);
        return fe;
    }

    bool exists(String const& path)
    {
        return FileUtilities::exists(Mosaic::Path(path));
    }

    bool isDirectory(String const& path)
    {
        return FileUtilities::isDirectory(Mosaic::Path(path));
    }

    String parentPath(String const& path)
    {
        return Mosaic::Path(path).parentPath().string();
    }

    String currentDirectory()
    {
        return FileUtilities::currentPath().string();
    }

    String fileName(String const& path)
    {
        return Mosaic::Path(path).filename();
    }

    String extension(String const& path)
    {
        return Mosaic::Path(path).extension();
    }

    String join(String const& a, String const& b)
    {
        return Mosaic::Path(a).join(b).string();
    }

    String normalize(String const& path)
    {
        return path;
    }

    void* fileIcon(String const&, bool) { return nullptr; }
    void* directoryIcon(bool) { return nullptr; }
    void releaseIcon(void*) {}
}

#endif


