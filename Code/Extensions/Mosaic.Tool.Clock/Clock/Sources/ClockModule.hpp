#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ClockModule final : public Module
    {
    public:
        ClockModule() = default;
        ~ClockModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
