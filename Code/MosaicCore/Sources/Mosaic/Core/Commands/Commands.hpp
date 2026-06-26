#pragma once

#include "Mosaic/Services/ConsoleService.hpp"

namespace Mosaic
{
    void registerConsoleCommands(Console::ConsoleService& console);
    void registerTypeCommands(Console::ConsoleService& console);
    void registerExtensionCommands(Console::ConsoleService& console);
    void registerDataCommands(Console::ConsoleService& console);
}
