#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class PythonModule final : public Module
    {
    public:
        PythonModule() = default;
        ~PythonModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
