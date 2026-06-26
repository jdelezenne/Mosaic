#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ClipboardModule final : public Module
    {
    public:
        ClipboardModule() = default;
        ~ClipboardModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


