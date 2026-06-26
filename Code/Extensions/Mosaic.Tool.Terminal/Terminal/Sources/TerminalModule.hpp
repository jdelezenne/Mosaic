#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class TerminalModule final : public Module
    {
    public:
        TerminalModule() = default;
        ~TerminalModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
