#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class SystemMonitorModule final : public Module
    {
    public:
        SystemMonitorModule() = default;
        ~SystemMonitorModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


