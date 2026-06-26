#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class SettingsViewModule final : public Module
    {
    public:
        SettingsViewModule() = default;
        ~SettingsViewModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
