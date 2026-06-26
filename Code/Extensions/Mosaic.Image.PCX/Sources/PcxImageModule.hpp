#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Pcx
{
    class PcxImageModule final : public Module
    {
    public:
        PcxImageModule() = default;
        
        bool initialize() override;
        void finalize() override;
    };
}
