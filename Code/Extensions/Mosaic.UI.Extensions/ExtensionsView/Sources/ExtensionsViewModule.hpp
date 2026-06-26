#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ExtensionsViewModule final : public Module
    {
    public:
        ExtensionsViewModule() = default;
        ~ExtensionsViewModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
