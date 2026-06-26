#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Compression
{
    struct XzParams final
    {
        uint8 const* input;
        usize inputSize;
        uint8* output;
        usize outputCapacity;
        usize* outputSize;
    };

    bool xzDecompress(XzParams const& params);
}



