#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class WeatherModule final : public Module
    {
    public:
        WeatherModule() = default;
        ~WeatherModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
