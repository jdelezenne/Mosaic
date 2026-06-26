#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class TTSModule final : public Module
    {
    public:
        TTSModule() = default;
        ~TTSModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


