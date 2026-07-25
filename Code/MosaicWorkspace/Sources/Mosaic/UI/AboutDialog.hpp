#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/UI/ImageCache.hpp"

#include <array>

namespace Mosaic
{
    /// @brief Build information data structure for About dialog
    struct BuildInfoData final
    {
        String version;
        String buildTimestamp;
        String buildYear;
        String gitHash;
        String gitBranch;
        String gitTag;
    };

    /// @brief External library information for About dialog
    struct ExternalLibraryEntry final
    {
        StringView name;
        StringView description;
    };

    /// @brief Container for external libraries data
    struct ExternalLibrariesData final
    {
        Array<ExternalLibraryEntry, 32> libraries;
        size_t count = 0;
    };
}

namespace Mosaic::UI
{
    class AboutDialog final
    {
    public:
        AboutDialog() = default;
        ~AboutDialog() = default;

        void render(
            bool& showDialog,
            BuildInfoData const& buildInfo,
            ExternalLibrariesData const& externalLibraries,
            ImageCache* imageCache = nullptr);
    };
}
