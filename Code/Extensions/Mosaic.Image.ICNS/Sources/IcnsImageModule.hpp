#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Icns
{
    class IcnsImageModule final : public Module
    {
    public:
        IcnsImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
