#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class CoffeeModule final : public Module
    {
    public:
        CoffeeModule() = default;
        ~CoffeeModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


