#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class MarketplaceModule final : public Module
    {
    public:
        MarketplaceModule() = default;
        ~MarketplaceModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
