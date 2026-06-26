#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Voc
{
    class VocModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}

