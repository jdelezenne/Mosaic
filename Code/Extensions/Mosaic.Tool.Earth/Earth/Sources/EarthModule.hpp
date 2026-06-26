#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class EarthModule final : public Module
    {
    public:
        EarthModule() = default;
        ~EarthModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
