#include "Mosaic/Compression/Gzip.hpp"

#include "Ark/Compression/Gzip.hpp"

namespace Mosaic::Compression
{
    bool gzipDecompress(GzipParams const& params)
    {
        Ark::Compression::GzipParams arkParams{
            params.input,
            params.inputSize,
            params.output,
            params.outputCapacity,
            params.outputSize,
        };
        return Ark::Compression::gzipDecompress(arkParams);
    }
}
