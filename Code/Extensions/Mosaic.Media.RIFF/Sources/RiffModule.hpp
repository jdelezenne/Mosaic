#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Riff
{
    class RiffModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}


