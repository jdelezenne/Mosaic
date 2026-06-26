#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Pnm
{
    class PnmImageModule final : public Module
    {
    public:
        PnmImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}

