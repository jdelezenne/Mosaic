#pragma once

#include "Mosaic/Services/ConsoleService.hpp"

namespace Mosaic
{
    // Registers archive-related console commands under the provided 'data' command root
    void registerArchiveCommands(Console::ConsoleCommandBuilder& data);
}


