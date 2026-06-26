#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::RiffUI
{
    class RiffViewModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}


