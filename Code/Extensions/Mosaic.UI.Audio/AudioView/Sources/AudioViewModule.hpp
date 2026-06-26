#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class AudioViewModule final : public Module
    {
    public:
        AudioViewModule() = default;

        bool initialize() override;
        void finalize() override;
    };
}

