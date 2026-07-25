#include "Mosaic/Cryptography/Crc32.hpp"

#include "Ark/Cryptography/Crc32.hpp"

namespace Mosaic::Cryptography
{
    uint32 crc32Compute(uint8 const* data, usize size)
    {
        return Ark::Cryptography::crc32Compute(data, size);
    }
}
