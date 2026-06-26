#pragma once

#include "Mosaic/Core/Array.hpp"
#include "Mosaic/Core/String.hpp"

namespace Mosaic
{
    class MD5 final
    {
    public:
        using Digest = Array<uint8, 16>;

    private:
        uint32 a;
        uint32 b;
        uint32 c;
        uint32 d;

        uint64 totalBits;
        uint8 buffer[64];
        usize bufferSize;
        bool finalized;
        Digest result;

        MD5();

        void reset();
        void update(void const* data, usize length);
        void update(String const& data);
        void finalize();

        Digest digest() const;
        String hexDigest() const;

        static Digest compute(void const* data, usize length);
        static Digest compute(String const& data);
        static String hex(String const& data);

    private:
        void processBlock(uint8 const block[64]);
    };
}
