#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Cryptography
{
    /// @brief Compute CRC32 of a memory buffer
    uint32 crc32Compute(uint8 const* data, usize size);
}


