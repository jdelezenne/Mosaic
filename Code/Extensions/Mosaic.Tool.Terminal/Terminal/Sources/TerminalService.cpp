#include "TerminalService.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include "Platform/Windows/TerminalService.hpp"
#elif defined(MOSAIC_PLATFORM_MACOS)
#include "Platform/Mac/TerminalService.hpp"
#endif

namespace Mosaic
{
    std::unique_ptr<TerminalService> TerminalService::make()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        return std::make_unique<WindowsTerminalService>();
#elif defined(MOSAIC_PLATFORM_MACOS)
        return std::make_unique<MacTerminalService>();
#elif defined(__linux__)
        // TODO: Implement Linux terminal service
        throw std::runtime_error("Linux TerminalService not implemented yet");
#else
        throw std::runtime_error("Unsupported platform for TerminalService");
#endif
    }
}
