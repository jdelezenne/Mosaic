#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    struct Xml
    {
        String content;
        String parsedContent;  // For formatted/pretty-printed XML
        bool isValid = false;
        String errorMessage;
        String encoding = "UTF-8";
        String version = "1.0";

        bool getIsValid() const
        {
            return isValid && !content.isEmpty();
        }
    };
}
