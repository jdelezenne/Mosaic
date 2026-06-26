#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class DetailsViewModule final : public Module
    {
    public:
        DetailsViewModule() = default;
        ~DetailsViewModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


