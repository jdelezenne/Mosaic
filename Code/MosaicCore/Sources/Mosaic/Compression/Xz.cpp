#include "Mosaic/Compression/Xz.hpp"

#if __has_include(<lzma.h>)
#include <lzma.h>
#define MOSAIC_HAVE_LZMA 1
#endif

namespace Mosaic::Compression
{
    bool xzDecompress(XzParams const& params)
    {
        if (params.input == nullptr || params.output == nullptr || params.outputSize == nullptr)
        {
            return false;
        }
#if MOSAIC_HAVE_LZMA
        lzma_stream strm = LZMA_STREAM_INIT;
        lzma_ret ret = lzma_stream_decoder(&strm, UINT64_MAX, 0);
        if (ret != LZMA_OK)
        {
            return false;
        }
        strm.next_in = reinterpret_cast<uint8_t const*>(params.input);
        strm.avail_in = static_cast<size_t>(params.inputSize);
        strm.next_out = reinterpret_cast<uint8_t*>(params.output);
        strm.avail_out = static_cast<size_t>(params.outputCapacity);

        ret = lzma_code(&strm, LZMA_FINISH);
        lzma_end(&strm);
        if (ret != LZMA_STREAM_END)
        {
            return false;
        }
        *params.outputSize = static_cast<usize>(params.outputCapacity - strm.avail_out);
        return true;
#else
        (void)params;
        return false;
#endif
    }
}



