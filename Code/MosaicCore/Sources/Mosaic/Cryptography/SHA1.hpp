#pragma once

#include "Mosaic/Core/Array.hpp"
#include "Mosaic/Core/String.hpp"

namespace Mosaic
{
    class SHA1 final
    {
    public:
        using Digest = Array<uint8, 20>;

    private:
        uint32 h0;
        uint32 h1;
        uint32 h2;
        uint32 h3;
        uint32 h4;

        uint64 totalBits;
        uint8 buffer[64];
        usize bufferSize;
        bool finalized;
        Digest result;

    public:
        SHA1();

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
