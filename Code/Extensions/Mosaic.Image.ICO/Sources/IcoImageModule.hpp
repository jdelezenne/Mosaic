#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Ico
{
    class IcoImageModule final : public Module
    {
    public:
        IcoImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}
