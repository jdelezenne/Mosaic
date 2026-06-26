#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Flic
{
    class FlicImageModule final : public Module
    {
    public:
        FlicImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
