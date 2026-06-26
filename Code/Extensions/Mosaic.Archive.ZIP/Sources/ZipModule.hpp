#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Archive::Zip
{
    class ZipModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}
