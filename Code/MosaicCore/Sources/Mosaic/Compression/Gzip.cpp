#include "Mosaic/Compression/Gzip.hpp"

#if __has_include(<libdeflate.h>)
#include <libdeflate.h>
#define MOSAIC_HAVE_LIBDEFLATE 1
#elif __has_include(<zlib.h>)
#include <zlib.h>
#define MOSAIC_HAVE_ZLIB 1
#endif

namespace Mosaic::Compression
{
    bool gzipDecompress(GzipParams const& params)
    {
        if (params.input == nullptr || params.output == nullptr || params.outputSize == nullptr)
        {
            return false;
        }

#if MOSAIC_HAVE_LIBDEFLATE
        libdeflate_decompressor* d = libdeflate_alloc_decompressor();
        if (d == nullptr)
        {
            return false;
        }
        size_t actual_out = 0;
        libdeflate_result r = libdeflate_gzip_decompress(
            d,
            params.input,
            params.inputSize,
            params.output,
            params.outputCapacity,
            &actual_out);
        libdeflate_free_decompressor(d);
        if (r != LIBDEFLATE_SUCCESS)
        {
            return false;
        }
        *params.outputSize = actual_out;
        return true;
#elif MOSAIC_HAVE_ZLIB
        z_stream strm{};
        strm.next_in = const_cast<Bytef*>(reinterpret_cast<Bytef const*>(params.input));
        strm.avail_in = static_cast<uInt>(params.inputSize);
        strm.next_out = reinterpret_cast<Bytef*>(params.output);
        strm.avail_out = static_cast<uInt>(params.outputCapacity);

        int windowBits = MAX_WBITS + 16;
        int ret = inflateInit2(&strm, windowBits);
        if (ret != Z_OK)
        {
            return false;
        }

        ret = inflate(&strm, Z_FINISH);
        inflateEnd(&strm);
        if (ret != Z_STREAM_END)
        {
            return false;
        }
        *params.outputSize = static_cast<usize>(strm.total_out);
        return true;
#else
        (void)params;
        return false;
#endif
    }
}



