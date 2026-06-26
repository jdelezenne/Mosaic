#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class AmbientVisualModule final : public Module
    {
        MOSAIC_NON_COPYABLE_NON_MOVABLE(AmbientVisualModule)

    public:
        AmbientVisualModule() = default;
        ~AmbientVisualModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
