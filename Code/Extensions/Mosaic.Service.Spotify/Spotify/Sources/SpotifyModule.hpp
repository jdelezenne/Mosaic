#pragma once

#include "Mosaic/Extensions/Module.hpp"

namespace Mosaic::Spotify
{
    class SpotifyModule final : public Module
    {
    public:
        bool initialize() override;
        void finalize() override;
    };
}
