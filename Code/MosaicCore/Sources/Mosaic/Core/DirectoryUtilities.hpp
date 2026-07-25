#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class SystemService;

    class DirectoryUtilities
    {
    public:
        // Get app data subdirectory using the same pattern as SettingsService
        // Returns the full path to appDataDir/subdirectoryName
        // Uses SystemService to get proper platform app data directory
        // Falls back to temp directory if SystemService unavailable
        static String getAppDataSubdirectory(
            String const& subdirectoryName,
            String const& appName = "Mosaic");
    };
}
