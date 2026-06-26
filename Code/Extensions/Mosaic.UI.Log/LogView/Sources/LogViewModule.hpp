#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class LogViewModule final : public Module
    {
    public:
        LogViewModule() = default;
        ~LogViewModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
