#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class MacTTSModule final : public Module
    {
    public:
        MacTTSModule() = default;
        ~MacTTSModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


