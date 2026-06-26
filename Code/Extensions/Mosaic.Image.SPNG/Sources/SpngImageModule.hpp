#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class SpngImageModule final : public Module
    {
    public:
        SpngImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
