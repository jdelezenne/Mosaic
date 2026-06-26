#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic
{
    class FFmpegModule final : public Module
    {
    public:
        FFmpegModule() = default;
        ~FFmpegModule() override = default;

        bool initialize() override;
        void finalize() override;
    };
}
