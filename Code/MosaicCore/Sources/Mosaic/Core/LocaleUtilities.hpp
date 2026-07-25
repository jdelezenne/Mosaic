#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    // Returns a human-readable display name for a BCP-47 locale tag (e.g., "English (United States)" for "en-US").
    // If a UI locale is provided, the display name will be localized to that locale when possible.
    // If no mapping is available on the current platform, returns the input tag unchanged.
    String getLocaleDisplayName(String const& localeTag, String const& uiLocaleTag = {});
}
