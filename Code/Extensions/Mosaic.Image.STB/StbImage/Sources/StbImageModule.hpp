#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class StbImageModule final : public Module
    {
    public:
        StbImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
