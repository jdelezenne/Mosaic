#include "Mosaic/Compression/Deflate.hpp"

#include "Ark/Compression/Deflate.hpp"

namespace Mosaic::Compression
{
    bool deflateDecompress(DeflateParams const& params)
    {
        Ark::Compression::DeflateParams arkParams{
            params.input,
            params.inputSize,
            params.output,
            params.outputCapacity,
            params.outputSize,
            params.rawDeflate,
        };
        return Ark::Compression::deflateDecompress(arkParams);
    }
}
