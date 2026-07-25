#include "Mosaic/Core/DirectoryUtilities.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <filesystem>

namespace Mosaic
{
    String DirectoryUtilities::getAppDataSubdirectory(
        String const& subdirectoryName,
        String const& appName)
    {
        // Try to get app data directory from SystemService (exactly like SettingsService does)
        auto& systemService = getService<SystemService>();
        String const appDataDir = systemService.getAppDataDirectory(appName);
        std::filesystem::path subdirPath = std::filesystem::path(std::string(appDataDir)) / std::string(subdirectoryName);
        return subdirPath.string();

        // Fallback to temp directory if SystemService unavailable
        try
        {
            std::filesystem::path tempDir = std::filesystem::temp_directory_path() / std::string(("mosaic-" + subdirectoryName));
            return tempDir.string();
        }
        catch (const std::exception& e)
        {
            // Final fallback to current directory
            MOSAIC_LOG_WARNING("DirectoryUtilities", "Failed to get temp directory ({}), using current directory fallback", e.what());
            return "./" + subdirectoryName;
        }
    }
}
