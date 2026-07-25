#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::PathUtilities
{
    inline String normalizePosix(StringView path)
    {
        String out;
        out.reserve(path.getCount());
        size_t i = 0;
        while (i + 1 < path.getCount() && path[i] == '.' && (path[i + 1] == '/' || path[i + 1] == '\\'))
        {
            i += 2;
        }
        while (i < path.getCount() && (path[i] == '/' || path[i] == '\\'))
        {
            ++i;
        }
        for (; i < path.getCount(); ++i)
        {
            char c = static_cast<char>(path[i]);
            if (c == '\\')
            {
                c = '/';
            }
            out.append(c);
        }

        if (out.getCount() > 1 && out.back() == '/')
        {
            out.removeLast();
        }
        return out;
    }
}
