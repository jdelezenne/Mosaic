#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class CalculatorModule final : public Module
    {
    public:
        CalculatorModule() = default;
        ~CalculatorModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
