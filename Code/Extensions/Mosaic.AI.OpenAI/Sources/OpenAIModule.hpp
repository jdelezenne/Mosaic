#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class OpenAIModule final : public Module
    {
    public:
        OpenAIModule() = default;
        ~OpenAIModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
