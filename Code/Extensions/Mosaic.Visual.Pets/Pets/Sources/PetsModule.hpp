#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class PetsModule final : public Module
    {
        MOSAIC_NON_COPYABLE_NON_MOVABLE(PetsModule)

    public:
        PetsModule() = default;
        ~PetsModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
