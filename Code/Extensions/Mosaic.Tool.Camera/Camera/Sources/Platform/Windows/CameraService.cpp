#include "Platform/Windows/CameraService.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)

namespace Mosaic
{
    bool WindowsCameraService::start(CameraFrameCallback onFrame)
    {
        running = true;
        (void)onFrame;
        return true;
    }

    void WindowsCameraService::stop()
    {
        running = false;
    }

    bool WindowsCameraService::isRunning() const
    {
        return running;
    }

    bool WindowsCameraService::capturePhoto(Vector<uint8_t>& outRgba, int& outWidth, int& outHeight)
    {
        (void)outRgba;
        (void)outWidth;
        (void)outHeight;
        return false;
    }
}

#endif
