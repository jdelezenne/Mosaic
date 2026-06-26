#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class TTSUIModule final : public Module
    {
    public:
        TTSUIModule() = default;
        ~TTSUIModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


