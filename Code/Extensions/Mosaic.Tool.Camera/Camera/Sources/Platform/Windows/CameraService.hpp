#pragma once

#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "CameraService.hpp"

namespace Mosaic
{
    class WindowsCameraService final : public CameraService
    {
    public:
        WindowsCameraService() = default;
        ~WindowsCameraService() override = default;

        bool start(CameraFrameCallback onFrame) override;
        void stop() override;
        bool isRunning() const override;
        bool capturePhoto(Vector<uint8_t>& outRgba, int& outWidth, int& outHeight) override;

    private:
        bool running = false;
    };
}

#endif
