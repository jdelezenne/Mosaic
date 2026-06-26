#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"

namespace Mosaic
{
    StringView::StringView(String const& s)
        : storage(s.stdString())
    {
    }

    StringView::StringView(String const& s, size_type pos, size_type count)
        : storage(s.stdString())
    {
        size_type const n = storage.size();
        size_type const start = (pos > n) ? n : pos;
        size_type const maxLen = n - start;
        size_type const len = (count == StringView::noPosition || count > maxLen) ? maxLen : count;
        storage = std::string_view(storage.data() + start, len);
    }
}
