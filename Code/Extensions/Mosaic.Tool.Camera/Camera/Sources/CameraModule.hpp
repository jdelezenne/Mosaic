#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class CameraModule final : public Module
    {
    public:
        CameraModule() = default;
        ~CameraModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
