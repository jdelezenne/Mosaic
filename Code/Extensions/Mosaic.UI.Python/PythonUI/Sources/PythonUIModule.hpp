#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class PythonUIModule final : public Module
    {
    public:
        PythonUIModule() = default;
        ~PythonUIModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
