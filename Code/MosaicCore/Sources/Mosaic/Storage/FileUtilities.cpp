#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Platform/FileSystem.hpp"
#include "Mosaic/Storage/TextUtilities.hpp"
#if defined(MOSAIC_PLATFORM_WINDOWS)
#include "Mosaic/Core/StringUtilities.hpp"
#endif

#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#if defined(MOSAIC_PLATFORM_MACOS)
#include <sys/stat.h>
#endif

namespace Mosaic
{
    String FileUtilities::formatFileSize(uint64 size)
    {
        double const sizeInBytes = static_cast<double>(size);
        String const units[] = {"B", "KB", "MB", "GB", "TB"};
        int unitIndex = 0;
        double displaySize = sizeInBytes;

        while (displaySize >= 1024.0 && unitIndex < 4)
        {
            displaySize /= 1024.0;
            ++unitIndex;
        }

        std::ostringstream oss;
        if (unitIndex == 0)
        {
            oss << static_cast<uint64>(displaySize) << " " << units[unitIndex];
        }
        else
        {
            oss << std::fixed << std::setprecision(1) << displaySize << " " << units[unitIndex];
        }

        return oss.str();
    }

    String FileUtilities::formatDateTime(std::chrono::system_clock::time_point const& time)
    {
        auto const timeT = std::chrono::system_clock::to_time_t(time);
        std::tm const* timeInfo = std::localtime(&timeT);

        if (timeInfo == nullptr)
        {
            return "";
        }

        std::ostringstream oss;
        oss << std::put_time(timeInfo, "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }

    static String formatWithCommas(uint64 value)
    {
        String s = StringUtilities::toString(value);
        if (s.getCount() <= 3)
        {
            return s;
        }
        for (std::ptrdiff_t i = static_cast<std::ptrdiff_t>(s.getCount()) - 3; i > 0; i -= 3)
        {
            s.insert(static_cast<usize>(i), 1, ',');
        }
        return s;
    }

    String FileUtilities::formatDateShort(std::chrono::system_clock::time_point const& time)
    {
        if (time.time_since_epoch().count() == 0)
        {
            return {};
        }
        auto const timeT = std::chrono::system_clock::to_time_t(time);
        std::tm const* timeInfo = std::localtime(&timeT);
        if (timeInfo == nullptr)
        {
            return {};
        }
        std::ostringstream oss;
        oss << std::put_time(timeInfo, "%Y/%m/%d, %H:%M");
        return oss.str();
    }

    String FileUtilities::formatBytesWithSeparators(uint64 size)
    {
        return formatWithCommas(size);
    }

    bool FileUtilities::isDirectory(Path const& path)
    {
        std::error_code errorCode;
        bool const result = std::filesystem::is_directory(std::filesystem::path(std::string(path.string())), errorCode);
        return result && errorCode.value() == 0;
    }

    bool FileUtilities::isRegularFile(Path const& path)
    {
        std::error_code errorCode;
        bool const result = std::filesystem::is_regular_file(std::filesystem::path(std::string(path.string())), errorCode);
        return result && errorCode.value() == 0;
    }

    bool FileUtilities::isTextFile(String const& filePath)
    {
        std::ifstream file(std::string(filePath), std::ios::binary);
        if (!file.is_open())
        {
            return true;
        }

        // Read first 8KB of the file for analysis
        constexpr usize sampleSize = 8192;
        Vector<char> buffer(sampleSize);
        file.read(buffer.asMutablePointer(), sampleSize);
        std::streamsize const bytesRead = file.gcount();
        file.close();

        if (bytesRead == 0)
        {
            // Empty file - treat as text
            return true;
        }

        // Check for null bytes
        for (std::streamsize i = 0; i < bytesRead; ++i)
        {
            if (buffer[i] == '\0')
            {
                return false;
            }
        }

        // First check if the entire buffer is valid UTF-8
        bool const isValidUtf8Buffer = TextUtilities::isValidUtf8(buffer.asPointer(), static_cast<usize>(bytesRead));

        // Analyze each character - be strict about what we consider text
        usize i = 0;
        while (i < static_cast<usize>(bytesRead))
        {
            unsigned char const c = static_cast<unsigned char>(buffer[i]);

            // Printable ASCII
            if (c >= 32 && c <= 126)
            {
                i++;
            }
            // Common text control chars
            else if (c == '\t' || c == '\n' || c == '\r')
            {
                i++;
            }
            // High-bit characters - must be valid UTF-8
            else if (c >= 128)
            {
                if (isValidUtf8Buffer && TextUtilities::isValidUtf8Sequence(buffer.asPointer(), static_cast<usize>(bytesRead), i))
                {
                    // Valid UTF-8 sequence - advance by character length
                    usize const charLength = TextUtilities::getUtf8CharacterLength(c);
                    i += charLength;
                }
                else
                {
                    // Invalid UTF-8 - treat as binary immediately
                    return false;
                }
            }
            else
            {
                // Other control characters - treat as binary immediately
                return false;
            }
        }

        // If we made it through all characters without finding binary data, it's text
        return true;
    }

    std::pair<String, String> FileUtilities::getRootLabelAndPath(String const& absolutePath)
    {
        try
        {
            std::filesystem::path const fsPath{std::string(absolutePath)};
            if (!fsPath.is_absolute())
            {
                return {"", ""};
            }

#if defined(MOSAIC_PLATFORM_WINDOWS)
            // For Windows: use root_name (e.g., "C:") and root_path (e.g., "C:\")
            String const label = fsPath.root_name().string();
            String const root = fsPath.root_path().string();
            if (!label.isEmpty() && !root.isEmpty())
            {
                return {label, root};
            }
            // UNC paths: root_name can be server name like "\\\server"; show as that
            if (label.isEmpty() && !root.isEmpty())
            {
                return {root, root};
            }

            return {"", ""};
#else
            // POSIX/macOS: root is always "/"
            return {"/", "/"};
#endif
        }
        catch (...)
        {
            return {"", ""};
        }
    }

    String FileUtilities::getDriveDisplayName(String const& path)
    {
        if (path.isEmpty())
        {
            return "";
        }

        try
        {
            Path const fsPath{std::string(path)};
            String const pathStr = fsPath.string();

#if defined(MOSAIC_PLATFORM_WINDOWS)
            // Windows drive root (e.g., "C:\")
            if (pathStr.getCount() >= 2 && pathStr[1] == ':')
            {
                return String(1, StringUtilities::toUpper(String(1, pathStr[0]))[0]) + ":";
            }

            return pathStr;
#else
            // Unix-like root or special paths
            if (pathStr == "/")
            {
                return "/";
            }

            // macOS volume path
            if (auto index = pathStr.findFirst("/Volumes/", 0); index == 0)
            {
                usize const start = String("/Volumes/").getCount();
                auto const end = pathStr.findFirst('/', start);
                if (end == String::InvalidIndex)
                {
                    return pathStr.substring(start);
                }
                else
                {
                    return pathStr.substring(start, end - start);
                }
            }

            return pathStr;
#endif
        }
        catch (...)
        {
            return path;
        }
    }

    String FileUtilities::getVolumePathFromPath(String const& path)
    {
        if (path.isEmpty())
        {
            return "";
        }

        try
        {
            Path const fsPath{std::string(path)};
            if (!fsPath.isAbsolute())
            {
                return "";
            }

#if defined(MOSAIC_PLATFORM_WINDOWS)
            return fsPath.root_path().string();
#else
            // Unix-like: root is either "/" or "/Volumes/<Name>"
            String const pathStr = fsPath.string();
            if (auto index = pathStr.findFirst("/Volumes/", 0); index == 0)
            {
                usize const start = String("/Volumes/").getCount();
                auto const slash = pathStr.findFirst('/', start);
                if (slash == String::InvalidIndex)
                {
                    return pathStr;
                }
                else
                {
                    return pathStr.substring(0, slash);
                }
            }

            return "/";
#endif
        }
        catch (...)
        {
            return "";
        }
    }

    VolumeInfo FileUtilities::getVolumeInfoForPath(String const& absolutePath)
    {
        try
        {
            if (absolutePath.isEmpty())
            {
                return {};
            }

            String const volumePath = getVolumePathFromPath(absolutePath);
            if (volumePath.isEmpty())
            {
                return {};
            }
#if defined(MOSAIC_PLATFORM_WINDOWS)
            if (volumePath.getCount() >= 2 && volumePath[1] == ':')
            {
                char const letter = StringUtilities::toUpper(String(1, volumePath[0]))[0];
                return Platform::FileSystem::getVolumeInfo(String(1, letter));
            }

            return {};
#else
            return Platform::FileSystem::getVolumeInfo(volumePath);
#endif
        }
        catch (...)
        {
            return {};
        }
    }

    bool FileUtilities::isRootPath(String const& path)
    {
        if (path.isEmpty())
        {
            return false;
        }

        try
        {
            Path const fsPath{std::string(path)};
            if (!fsPath.isAbsolute())
            {
                return false;
            }

#if defined(MOSAIC_PLATFORM_WINDOWS)
            String const pathStr = fsPath.string();
            // Check for drive root like "C:\" or "C:/"
            return (pathStr.getCount() == 3 && pathStr[1] == ':' && (pathStr[2] == '\\' || pathStr[2] == '/')) ||
                   (pathStr.getCount() == 2 && pathStr[1] == ':');
#else
            String const pathStr = fsPath.string();
            // Unix root is "/"
            if (pathStr == "/")
            {
                return true;
            }

            // macOS volume root is "/Volumes/VolumeName"
            if (pathStr.startsWith("/Volumes/"))
            {
                usize const start = String("/Volumes/").getCount();
                return pathStr.findFirst('/', start) == String::InvalidIndex;
            }

            return false;
#endif
        }
        catch (...)
        {
            return false;
        }
    }

    bool FileUtilities::isDrivePath(String const& path)
    {
        if (path.isEmpty())
        {
            return false;
        }

        try
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            // Windows: check for drive letter format (C: or C:\)
            return (path.getCount() >= 2 && path[1] == ':' &&
                    ((path.getCount() == 2) || (path.getCount() == 3 && (path[2] == '\\' || path[2] == '/'))));
#else
            // Unix-like: "/" or "/Volumes/..." are considered drive paths
            return path == "/" || path.startsWith("/Volumes/");
#endif
        }
        catch (...)
        {
            return false;
        }
    }

    bool FileUtilities::exists(Path const& path)
    {
        std::error_code errorCode;
        bool const result = std::filesystem::exists(std::filesystem::path(std::string(path.string())), errorCode);
        return result && errorCode.value() == 0;
    }

    bool FileUtilities::createDirectories(Path const& path)
    {
        std::error_code errorCode;
        std::filesystem::create_directories(std::string(path.string()), errorCode);
        return errorCode.value() == 0;
    }

    bool FileUtilities::ensureParentDirectory(Path const& filePath)
    {
        Path const p{std::string(filePath.string())};
        Path const parent = p.parentPath();
        if (parent.isEmpty())
        {
            return true;
        }
        return createDirectories(Path(parent.string()));
    }

    bool FileUtilities::remove(Path const& path)
    {
        std::error_code errorCode;
        std::filesystem::remove(std::string(path.string()), errorCode);
        return errorCode.value() == 0;
    }

    bool FileUtilities::removeAll(Path const& path)
    {
        std::error_code errorCode;
        std::filesystem::remove_all(std::string(path.string()), errorCode);
        return errorCode.value() == 0;
    }

    uint64 FileUtilities::fileSize(Path const& path)
    {
        std::error_code errorCode;
        auto const size = std::filesystem::file_size(std::string(path.string()), errorCode);
        return errorCode.value() == 0 ? static_cast<uint64>(size) : 0ULL;
    }

    bool FileUtilities::copyDirectoryRecursively(Path const& source, Path const& destination, bool overwriteExisting)
    {
        std::error_code errorCode;
        std::filesystem::create_directories(std::string(destination.string()), errorCode);
        std::filesystem::copy_options const options =
            overwriteExisting ? (std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing)
                              : std::filesystem::copy_options::recursive;
        std::filesystem::copy(std::string(source.string()), std::string(destination.string()), options, errorCode);
        return errorCode.value() == 0;
    }

    bool FileUtilities::copyFile(Path const& source, Path const& destination, bool overwriteExisting)
    {
        std::error_code errorCode;
        std::filesystem::copy_options const options =
            overwriteExisting ? std::filesystem::copy_options::overwrite_existing
                              : std::filesystem::copy_options::none;
        std::filesystem::create_directories(std::filesystem::path(std::string(destination.string())).parent_path(), errorCode);
        errorCode.clear();
        std::filesystem::copy_file(std::string(source.string()), std::string(destination.string()), options, errorCode);
        return errorCode.value() == 0;
    }

    bool FileUtilities::rename(Path const& from, Path const& to, bool overwriteExisting)
    {
        std::error_code errorCode;
        if (overwriteExisting)
        {
            FileUtilities::removeAll(to.string());
        }
        FileUtilities::createDirectories(Path(std::string(to.string())).parentPath());
        std::filesystem::rename(std::string(from.string()), std::string(to.string()), errorCode);
        return errorCode.value() == 0;
    }

    bool FileUtilities::readFileToString(Path const& path, String& outContents)
    {
        try
        {
            std::ifstream in{std::string(path.string())};
            if (!in.is_open())
            {
                return false;
            }

            std::ostringstream ss;
            ss << in.rdbuf();
            outContents = ss.str();
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool FileUtilities::writeStringToFile(Path const& path, StringView contents)
    {
        try
        {
            std::error_code errorCode;
            std::filesystem::create_directories(std::filesystem::path(std::string(path.string())).parent_path(), errorCode);
            std::ofstream out{std::string(path.string())};
            if (!out.is_open())
            {
                return false;
            }

            out << static_cast<StringView>(contents);
            return out.good();
        }
        catch (...)
        {
            return false;
        }
    }

    bool FileUtilities::readFileToBytes(Path const& path, Vector<uint8>& outBytes)
    {
        try
        {
            std::ifstream in(std::string(path.string()), std::ios::binary);
            if (!in.is_open())
            {
                return false;
            }

            in.seekg(0, std::ios::end);
            std::streamsize const n = in.tellg();
            if (n < 0)
            {
                return false;
            }

            outBytes.resize(static_cast<usize>(n));
            in.seekg(0, std::ios::beg);
            in.read(reinterpret_cast<char*>(outBytes.asMutablePointer()), n);
            return in.good();
        }
        catch (...)
        {
            return false;
        }
    }

    bool FileUtilities::writeBytesToFile(Path const& path, Vector<uint8> const& bytes)
    {
        try
        {
            FileUtilities::createDirectories(Path(path.string()).parentPath());
            std::ofstream out(std::string(path.string()), std::ios::binary);
            if (!out.is_open())
            {
                return false;
            }

            out.write(reinterpret_cast<char const*>(bytes.asPointer()), static_cast<std::streamsize>(bytes.getCount()));
            return out.good();
        }
        catch (...)
        {
            return false;
        }
    }

    Path FileUtilities::currentPath()
    {
        try
        {
            std::error_code errorCode;
            auto const fsPath = std::filesystem::current_path(errorCode);
            if (errorCode.value() != 0)
            {
                return {};
            }

            return Path(fsPath.string());
        }
        catch (...)
        {
            return {};
        }
    }

    Vector<Path> FileUtilities::listDirectories(Path const& directory)
    {
        Vector<Path> out;
        for (auto const& entry : std::filesystem::directory_iterator(std::string(directory.string())))
        {
            if (entry.is_directory())
            {
                out.append(Path(entry.path().string()));
            }
        }
        return out;
    }

    Vector<Path> FileUtilities::listFiles(Path const& directory)
    {
        Vector<Path> out;
        std::error_code errorCode;
        for (auto const& entry : std::filesystem::directory_iterator(std::string(directory.string()), errorCode))
        {
            if (errorCode)
            {
                break;
            }

            if (entry.is_regular_file())
            {
                out.append(Path(entry.path().string()));
            }
        }
        return out;
    }

    static void appendEntriesForFlags(Path const& dir, bool includeDirectories, bool includeFiles, Vector<Path>& out)
    {
        for (auto const& entry : std::filesystem::directory_iterator(std::string(dir.string())))
        {
            if (includeDirectories && entry.is_directory())
            {
                out.append(Path(entry.path().string()));
            }
            else if (includeFiles && entry.is_regular_file())
            {
                out.append(Path(entry.path().string()));
            }
        }
    }

    Vector<Path> FileUtilities::listEntries(Path const& directory, bool includeDirectories, bool includeFiles)
    {
        Vector<Path> out;
        appendEntriesForFlags(Path(std::string(directory.string())), includeDirectories, includeFiles, out);
        return out;
    }

    void FileUtilities::forEachEntry(Path const& directory, bool includeDirectories, bool includeFiles, DirectoryEntryCallback const& callback)
    {
        std::error_code errorCode;
        for (auto const& entry : std::filesystem::directory_iterator(std::string(directory.string()), errorCode))
        {
            if (errorCode)
            {
                break;
            }
            bool const isDir = entry.is_directory();
            bool const isFile = entry.is_regular_file();
            if ((includeDirectories && isDir) || (includeFiles && isFile))
            {
                callback(Path(entry.path().string()), isDir);
            }
        }
    }

    bool FileUtilities::isHidden(Path const& path)
    {
        try
        {
            String const name = Path(path).filename();
            if (!name.isEmpty() && name[0] == '.')
            {
                return true;
            }
#if defined(MOSAIC_PLATFORM_MACOS)
            struct stat st;
            if (stat(std::string(path.string()).c_str(), &st) == 0)
            {
                return (st.st_flags & UF_HIDDEN) != 0;
            }
#endif
            return false;
        }
        catch (...)
        {
            return false;
        }
    }

    std::chrono::system_clock::time_point FileUtilities::lastWriteTime(Path const& path)
    {
        try
        {
            auto const ftime = std::filesystem::last_write_time(std::string(path.string()));
            using file_clock = std::filesystem::file_time_type::clock;
            auto const delta = std::chrono::duration_cast<std::chrono::system_clock::duration>(ftime - file_clock::now());
            return std::chrono::system_clock::now() + delta;
        }
        catch (...)
        {
            return {};
        }
    }

    std::filesystem::file_time_type FileUtilities::lastWriteTimeFs(Path const& path)
    {
        try
        {
            auto const ftime = std::filesystem::last_write_time(std::string(path.string()));
            return ftime;
        }
        catch (...)
        {
            return std::filesystem::file_time_type{};
        }
    }
}
