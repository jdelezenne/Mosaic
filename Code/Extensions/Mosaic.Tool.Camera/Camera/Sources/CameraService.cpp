#include "CameraService.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include "Platform/Windows/CameraService.hpp"
#elif defined(MOSAIC_PLATFORM_MACOS)
#include "Platform/macOS/CameraService.hpp"
#endif

namespace Mosaic
{
    std::unique_ptr<CameraService> CameraService::make()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        return std::unique_ptr<CameraService>(new WindowsCameraService());
#elif defined(MOSAIC_PLATFORM_MACOS)
        return std::unique_ptr<CameraService>(new MacCameraService());
#else
        return nullptr;
#endif
    }
}
