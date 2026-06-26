#include "Mosaic/Core/SystemInformation.hpp"
#include "Mosaic/Core/LocaleUtilities.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include "Mosaic/Core/Platform/Windows/SystemInformation.hpp"
#elif defined(MOSAIC_PLATFORM_MACOS)
#include "Mosaic/Core/Platform/Mac/SystemInformation.hpp"
#endif

namespace Mosaic
{
    std::unique_ptr<SystemInformation> SystemInformation::create()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        return std::make_unique<WindowsSystemInformation>();
#elif defined(MOSAIC_PLATFORM_MACOS)
        return std::make_unique<MacSystemInformation>();
#else
        return nullptr;
#endif
    }
}
