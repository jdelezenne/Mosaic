#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class ChatViewModule final : public Module
    {
    public:
        ChatViewModule() = default;
        ~ChatViewModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
