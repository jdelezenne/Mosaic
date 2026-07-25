#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"

namespace Mosaic::Data
{
    enum class GameReleaseType
    {
        Unknown,
        Release,
        CD,
        Beta,
        Shareware,
        Demo,
    };

    struct GameSourceMount
    {
        // A human-friendly name for the source (e.g. "DOOM.WAD")
        String name;
        // Absolute path to the mount (directory, archive, disk image, etc.)
        String path;
        // Optional hint: "folder", "wad", "pk3", "zip", ...
        String kind;
    };

    struct GameDetection
    {
        bool detected = false;
        // Stable identifier for the game (e.g. "doom.doom1")
        String gameId;
        String engineId;  // e.g. "idtech1"
        String title;
        String version;
        GameReleaseType releaseType = GameReleaseType::Unknown;
        String developer;
        Vector<GameSourceMount> sources;  // primary folder plus mounted archives
    };

    struct Executable
    {
        String format;        // e.g. "MS-DOS EXE", "Win32 PE", etc.
        String architecture;  // e.g. "x86", "x64", "arm"
        String errorMessage;

        // Basic executable info
        String entryPoint;
        size_t codeSize = 0;
        size_t dataSize = 0;

        MOSAIC_TYPE_INFO(Executable)
        MOSAIC_FIELD(format)
    };
}
