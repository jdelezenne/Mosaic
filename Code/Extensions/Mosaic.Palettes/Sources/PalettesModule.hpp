#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Palettes
{
    class PalettesModule final : public Module
    {
    public:
        PalettesModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
