#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Compression
{
    struct LzmaParams final
    {
        uint8 const* input;
        usize inputSize;
        uint8* output;
        usize outputCapacity;
        usize* outputSize;
        bool hasHeader;
    };

    bool lzmaDecompress(LzmaParams const& params);
}


