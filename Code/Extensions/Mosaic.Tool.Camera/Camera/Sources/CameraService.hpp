#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <cstdint>
#include <functional>

namespace Mosaic
{
    // Alias for camera frame callback providing RGBA pixels
    using CameraFrameCallback = std::function<void(uint8_t const* rgbaPixels, int width, int height)>;

    class CameraService
    {
    public:
        virtual ~CameraService() = default;

        virtual bool start(CameraFrameCallback onFrame) = 0;
        virtual void stop() = 0;
        virtual bool isRunning() const = 0;

        virtual bool capturePhoto(Vector<uint8_t>& outRgba, int& outWidth, int& outHeight) = 0;

        static std::unique_ptr<CameraService> make();

    protected:
        CameraService() = default;
    };
}
