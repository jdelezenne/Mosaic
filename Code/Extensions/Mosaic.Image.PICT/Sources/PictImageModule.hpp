#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Pict
{
    class PictImageModule final : public Module
    {
    public:
        PictImageModule() = default;
        
        bool initialize() override;
        void finalize() override;
    };
}

