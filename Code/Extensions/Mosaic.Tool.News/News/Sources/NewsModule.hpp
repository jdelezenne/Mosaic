#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class NewsModule final : public Module
    {
    public:
        NewsModule() = default;
        ~NewsModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


