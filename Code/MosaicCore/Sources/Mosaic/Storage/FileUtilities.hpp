#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <filesystem>
#include <functional>
#include <utility>

#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/Storage/VolumeInfo.hpp"

namespace Mosaic
{
    class FileUtilities
    {
    public:
        /// @brief Callback type for iterating directory entries (path and isDirectory flag).
        using DirectoryEntryCallback = std::function<void(Path const& path, bool isDirectory)>;
        /// @brief Format a size in bytes into a human-readable string (e.g., "1.2 MB").
        /// @param size Size in bytes.
        /// @return Human-readable size string with units.
        static String formatFileSize(uint64 size);

        /// @brief Format a system clock timestamp as "YYYY-MM-DD HH:MM:SS".
        /// @param time Timestamp to format.
        /// @return Formatted date-time string.
        static String formatDateTime(std::chrono::system_clock::time_point const& time);

        /// @brief Format timestamp as "YYYY/MM/DD, HH:MM" for compact UI display.
        static String formatDateShort(std::chrono::system_clock::time_point const& time);

        /// @brief Format raw byte count with thousands separators, e.g., "12,582,912".
        static String formatBytesWithSeparators(uint64 size);

        static bool isDirectory(Path const& path);

        static bool isRegularFile(Path const& path);

        /// @brief Heuristically detect whether a file is text based on sample bytes.
        /// @param filePath Path to file to inspect.
        /// @return True if likely text, false if likely binary.
        static bool isTextFile(String const& filePath);

        /// @name Cross-platform drive/volume utilities
        /// @{
        /// @brief For an absolute path, get display label and root path.
        /// @param absolutePath Absolute input path.
        /// @return Pair of (label, rootPath); empty strings if invalid.
        static std::pair<String, String> getRootLabelAndPath(String const& absolutePath);

        /// @brief Get a short, user-friendly display name for a drive/volume path.
        /// @param path Input path.
        /// @return Display name (e.g., "C:" on Windows, volume name on macOS), or path.
        static String getDriveDisplayName(String const& path);

        /// @brief Get the root volume path for a given absolute path.
        /// @param path Absolute input path.
        /// @return Volume root path, or empty if invalid.
        static String getVolumePathFromPath(String const& path);

        /// @brief Check if the path is a filesystem root (drive root or '/'/Volumes/... root).
        /// @param path Input path.
        /// @return True if path is a root.
        static bool isRootPath(String const& path);

        /// @brief Check if the path refers to a "drive path" on the platform.
        /// @param path Input path.
        /// @return True if path is a drive path.
        static bool isDrivePath(String const& path);

        /// @brief Get platform `VolumeInfo` for the volume containing the given path.
        /// @param absolutePath Absolute input path.
        /// @return Populated `VolumeInfo` if resolvable, otherwise default instance.
        static VolumeInfo getVolumeInfoForPath(String const& absolutePath);
        /// @}

        /// @name Filesystem operations (safe wrappers)
        /// @{
        /// @brief Check whether a path exists.
        /// @param path Path to check.
        /// @return True if path exists.
        static bool exists(Path const& path);

        /// @brief Create directory and parents if needed.
        /// @param path Directory path to create.
        /// @return True if no error was reported.
        static bool createDirectories(Path const& path);

        /// @brief Ensure parent directory for a file path exists (mkdir -p on parent).
        /// @param filePath Target file path.
        /// @return True if parent exists or was created.
        static bool ensureParentDirectory(Path const& filePath);

        /// @brief Remove a single file or empty directory.
        /// @param path Path to remove.
        /// @return True if removed or already absent.
        static bool remove(Path const& path);

        /// @brief Remove a file or directory recursively.
        /// @param path Path to remove.
        /// @return True if removal succeeded or path absent.
        static bool removeAll(Path const& path);

        /// @brief Get file size in bytes.
        /// @param path Path to file.
        /// @return Size in bytes, or 0 on error.
        static uint64 fileSize(Path const& path);

        // Removed: relative and relativePath (use Path::relative instead)

        /// @brief Copy a directory tree recursively.
        /// @param source Source directory.
        /// @param destination Destination directory.
        /// @param overwriteExisting Whether to overwrite existing files.
        /// @return True if copy reported no errors.
        static bool copyDirectoryRecursively(Path const& source, Path const& destination, bool overwriteExisting = false);

        /// @brief Copy a single file.
        /// @param source Source file path.
        /// @param destination Destination file path.
        /// @param overwriteExisting Whether to overwrite existing destination file.
        /// @return True if the copy reported no errors.
        static bool copyFile(Path const& source, Path const& destination, bool overwriteExisting = false);

        /// @brief Rename or move a file or directory.
        /// @param from Source path.
        /// @param to Destination path.
        /// @param overwriteExisting If true and destination exists, it will be removed first.
        /// @return True if operation succeeded.
        static bool rename(Path const& from, Path const& to, bool overwriteExisting = false);
        /// @}

        /// @name File I/O helpers
        /// @{
        /// @brief Read entire text file into a String.
        /// @return True on success.
        static bool readFileToString(Path const& path, String& outContents);

        /// @brief Write text to a file (overwrites). Creates parent directory.
        /// @return True on success.
        static bool writeStringToFile(Path const& path, StringView contents);

        /// @brief Read entire binary file into bytes.
        /// @return True on success.
        static bool readFileToBytes(Path const& path, Vector<uint8>& outBytes);

        /// @brief Write binary bytes to a file (overwrites). Creates parent directory.
        /// @return True on success.
        static bool writeBytesToFile(Path const& path, Vector<uint8> const& bytes);
        /// @}

        /// @name Additional helpers
        /// @{
        static Path currentPath();
        static Vector<Path> listDirectories(Path const& directory);
        static Vector<Path> listFiles(Path const& directory);
        static Vector<Path> listEntries(Path const& directory, bool includeDirectories, bool includeFiles);

        /// @brief Iterate over entries in a directory and invoke a callback for each.
        /// @param directory Directory to iterate.
        /// @param includeDirectories Whether to include directories.
        /// @param includeFiles Whether to include files.
        /// @param callback Callback invoked with entry path and whether it is a directory.
        static void forEachEntry(Path const& directory, bool includeDirectories, bool includeFiles, DirectoryEntryCallback const& callback);
        /// @brief Check if a file or directory should be considered hidden on the platform.
        /// @param path Path to check.
        /// @return True if hidden.
        static bool isHidden(Path const& path);

        /// @brief Get the last write time as system_clock time_point.
        /// @param path File or directory path.
        /// @return Timestamp; epoch if unavailable.
        static std::chrono::system_clock::time_point lastWriteTime(Path const& path);

        /// @brief Get the last write time as std::filesystem::file_time_type.
        /// @param path File or directory path.
        /// @return Filesystem clock timestamp; default if unavailable.
        static std::filesystem::file_time_type lastWriteTimeFs(Path const& path);
        /// @}
    };
}
