#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Bmp
{
    class BmpImageModule final : public Module
    {
    public:
        BmpImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
