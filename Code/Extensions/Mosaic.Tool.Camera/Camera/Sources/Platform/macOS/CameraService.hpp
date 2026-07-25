#pragma once

#include "../../CameraService.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class MacCameraServiceImpl;

    class MacCameraService final : public CameraService
    {
    public:
        MacCameraService() = default;
        ~MacCameraService() override;

        bool start(CameraFrameCallback onFrame) override;
        void stop() override;
        bool isRunning() const override;
        bool capturePhoto(Vector<uint8_t>& outRgba, int& outWidth, int& outHeight) override;

        void onVideoFrame(Vector<uint8_t> const& rgba, int width, int height);

    private:
        bool running = false;
        CameraFrameCallback callback;
        MacCameraServiceImpl* impl = nullptr;
    };
}
