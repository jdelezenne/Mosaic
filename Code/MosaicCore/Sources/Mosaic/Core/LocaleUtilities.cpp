#include "Mosaic/Core/LocaleUtilities.hpp"

namespace Mosaic
{
#if !defined(__APPLE__)
    String getLocaleDisplayName(String const& localeTag, String const& uiLocaleTag)
    {
        (void)uiLocaleTag;
        return localeTag;
    }
#endif
}
