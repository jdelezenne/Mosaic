#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Compression
{
    struct Bzip2Params final
    {
        uint8 const* input;
        usize inputSize;
        uint8* output;
        usize outputCapacity;
        usize* outputSize;
    };

    bool bzip2Decompress(Bzip2Params const& params);
}


