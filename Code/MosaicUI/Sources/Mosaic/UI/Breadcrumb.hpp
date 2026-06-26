#pragma once

#include "Mosaic/Core/Core.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    class Breadcrumb final
    {
    public:
        struct LeadingIcon
        {
            enum class Type
            {
                None,
                Text,
                Image,
            };

            Type type = Type::None;
            String text;
            uintptr_t textureId = 0;
            float imageSize = 0.0f;
        };

        struct Segment
        {
            String label;
            String path;  // Target path when this segment is clicked
        };

        struct Result
        {
            bool clickedEmptyArea = false;
            int clickedSegmentIndex = -1;  // -1 when none
            String clickedPath;            // Valid when clickedSegmentIndex >= 0
            bool rightClicked = false;     // True when a segment was right-clicked
            bool rightClickedEmpty = false; // True when empty area was right-clicked
        };

        // Render a breadcrumb bar within the current layout row.
        // - id: unique id for ImGui items
        // - segments: ordered from root to current
        // - width: desired width (-1 for full available)
        // - leadingIcon: optional icon rendered before the first segment (text or image)
        // Returns interaction result for this frame
        Result render(StringView id, Vector<Segment> const& segments, float width = -1.0f, LeadingIcon const* leadingIcon = nullptr);
    };
}
