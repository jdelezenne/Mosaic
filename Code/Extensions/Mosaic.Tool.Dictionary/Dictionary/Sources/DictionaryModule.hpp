#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class DictionaryModule final : public Module
    {
    public:
        DictionaryModule() = default;
        ~DictionaryModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}


