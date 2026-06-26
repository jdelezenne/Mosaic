#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class SearchViewModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}


