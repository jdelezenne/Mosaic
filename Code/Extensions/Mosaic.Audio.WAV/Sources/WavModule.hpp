#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Wav
{
    class WavModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}


