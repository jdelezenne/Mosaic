#include "Mosaic/Compression/Lzma.hpp"

#if __has_include(<lzma.h>)
#include <lzma.h>
#define MOSAIC_HAVE_LZMA 1
#endif

namespace Mosaic::Compression
{
    bool lzmaDecompress(LzmaParams const& params)
    {
#if MOSAIC_HAVE_LZMA
        lzma_stream strm = LZMA_STREAM_INIT;
        lzma_ret ret = lzma_stream_decoder(&strm, UINT64_MAX, 0);
        if (ret != LZMA_OK)
        {
            return false;
        }

        strm.next_in = params.input;
        strm.avail_in = static_cast<size_t>(params.inputSize);
        strm.next_out = params.output;
        strm.avail_out = static_cast<size_t>(params.outputCapacity);

        ret = lzma_code(&strm, LZMA_FINISH);
        lzma_end(&strm);

        if (ret != LZMA_STREAM_END)
        {
            return false;
        }

        *params.outputSize = static_cast<usize>(reinterpret_cast<uint8*>(strm.next_out) - params.output);
        return true;
#else
        (void)params;
        return false;
#endif
    }
}


