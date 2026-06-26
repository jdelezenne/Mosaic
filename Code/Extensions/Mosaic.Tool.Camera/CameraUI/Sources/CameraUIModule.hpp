#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class CameraUIModule final : public Module
    {
    public:
        CameraUIModule() = default;
        ~CameraUIModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
