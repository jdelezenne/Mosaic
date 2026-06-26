#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ConsoleModule final : public Module
    {
    public:
        ConsoleModule() = default;
        ~ConsoleModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
