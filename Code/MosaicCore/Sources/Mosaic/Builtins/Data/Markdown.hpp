#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    struct Markdown
    {
        String content;
        String renderedHtml;

        bool getIsValid() const
        {
            return !content.isEmpty();
        }
    };
}
