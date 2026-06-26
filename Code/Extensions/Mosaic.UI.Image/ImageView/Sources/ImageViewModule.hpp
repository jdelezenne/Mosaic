#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ImageViewModule final : public Module
    {
    public:
        ImageViewModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
