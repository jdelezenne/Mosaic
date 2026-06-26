#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic
{
    namespace Base64
    {
        String encode(StringView data);
        String encode(Vector<uint8> const& bytes);
        bool decode(StringView b64, Vector<uint8>& outBytes);
    }
}


