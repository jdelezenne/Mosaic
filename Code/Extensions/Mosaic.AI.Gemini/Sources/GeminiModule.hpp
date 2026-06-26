#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class GeminiModule final : public Module
    {
    public:
        GeminiModule() = default;
        ~GeminiModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}

