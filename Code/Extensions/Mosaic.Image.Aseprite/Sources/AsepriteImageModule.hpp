#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Aseprite
{
    class AsepriteImageModule final : public Module
    {
    public:
        AsepriteImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}

