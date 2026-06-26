#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::libwebp
{
    class libwebpImageModule final : public Module
    {
    public:
        libwebpImageModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}

