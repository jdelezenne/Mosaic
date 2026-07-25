#include "Mosaic/Compression/Bzip2.hpp"

#include "Ark/Compression/Bzip2.hpp"

namespace Mosaic::Compression
{
    bool bzip2Decompress(Bzip2Params const& params)
    {
        Ark::Compression::Bzip2Params arkParams{
            params.input,
            params.inputSize,
            params.output,
            params.outputCapacity,
            params.outputSize,
        };
        return Ark::Compression::bzip2Decompress(arkParams);
    }
}
