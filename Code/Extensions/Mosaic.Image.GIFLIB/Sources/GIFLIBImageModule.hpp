#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::GIFLIB
{
    class GIFLIBImageModule final : public Module
    {
    public:
        GIFLIBImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
