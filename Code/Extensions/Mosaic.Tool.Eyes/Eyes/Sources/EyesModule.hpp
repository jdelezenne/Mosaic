#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class EyesModule final : public Module
    {
    public:
        EyesModule() = default;
        ~EyesModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
