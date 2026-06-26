#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class PlotModule final : public Module
    {
    public:
        PlotModule() = default;
        ~PlotModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


