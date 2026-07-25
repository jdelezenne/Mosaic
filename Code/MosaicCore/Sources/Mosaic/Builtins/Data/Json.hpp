#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    struct Json
    {
        String content;
        String parsedContent;  // For formatted/pretty-printed JSON
        bool isValid = false;
        String errorMessage;

        bool getIsValid() const
        {
            return isValid && !content.isEmpty();
        }
    };
}
