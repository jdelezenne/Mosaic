#include "Mosaic/Platform/SystemService.hpp"

#include <stdexcept>

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include "Mosaic/Core/Platform/Windows/SystemService.hpp"
#elif defined(MOSAIC_PLATFORM_MACOS)
#include "Mosaic/Core/Platform/Mac/SystemService.hpp"
#endif

namespace Mosaic
{
    std::unique_ptr<SystemService> SystemService::make()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        return std::make_unique<WindowsSystemService>();
#elif defined(MOSAIC_PLATFORM_MACOS)
        return std::make_unique<MacSystemService>();
#elif defined(__linux__)
        throw std::runtime_error("Linux SystemService not implemented yet");
#else
        throw std::runtime_error("Unsupported platform for SystemService");
#endif
    }
}
