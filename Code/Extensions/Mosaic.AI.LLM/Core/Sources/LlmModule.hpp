#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class LLMModule final : public Module
    {
    public:
        LLMModule() = default;
        ~LLMModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
