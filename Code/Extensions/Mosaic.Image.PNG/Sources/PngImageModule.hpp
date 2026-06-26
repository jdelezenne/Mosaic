#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Png
{
    class PngImageModule final : public Module
    {
    public:
        PngImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
