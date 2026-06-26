#pragma once

#include "Mosaic/Services/Service.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    class VisualService : public Service
    {
        MOSAIC_NON_COPYABLE_NON_MOVABLE(VisualService)

    public:
        VisualService() = default;

        virtual void update(ImVec2 const& size) = 0;

        virtual void renderBackground(ImVec2 const& pos, ImVec2 const& size) = 0;

        virtual void renderForeground(ImVec2 const& pos, ImVec2 const& size) = 0;
    };
}
