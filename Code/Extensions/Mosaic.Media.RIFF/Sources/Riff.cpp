#include "Riff.hpp"

#include "Ark/Collections/ByteOrder.hpp"

namespace Mosaic::Riff
{
    bool readChunkHeader(Stream& stream, int64 offset, Chunk& out)
    {
        uint8 header[chunkHeaderSize] = {};
        if (!stream.seek(offset, StreamSeekOrigin::Begin))
        {
            return false;
        }
        if (stream.read(header, chunkHeaderSize) != chunkHeaderSize)
        {
            return false;
        }

        Ark::Collections::Slice<uint8 const> const headerBytes(header);
        out.id = Ark::ByteSwap::loadUInt32LE(headerBytes.subslice(0));
        out.size = Ark::ByteSwap::loadUInt32LE(headerBytes.subslice(4));
        out.dataOffset = offset + static_cast<int64>(chunkHeaderSize);
        out.hasType = false;
        out.type = 0;
        out.hasSize64 = false;
        out.size64 = out.size;

        if (out.id == makeFourCC('R', 'I', 'F', 'F') || out.id == makeFourCC('L', 'I', 'S', 'T'))
        {
            uint8 typeBytes[fourCCSize] = {};
            if (stream.read(typeBytes, fourCCSize) != fourCCSize)
            {
                return false;
            }
            out.hasType = true;
            out.type = Ark::ByteSwap::loadUInt32LE(Ark::Collections::Slice<uint8 const>(typeBytes));
            out.dataOffset = offset + static_cast<int64>(chunkHeaderWithTypeSize);
        }

        return true;
    }

    bool findChunk(Stream& stream, FourCC targetId, int64 startOffset, int64 endOffset, Chunk& out)
    {
        int64 cursor = startOffset;
        while (cursor + static_cast<int64>(chunkHeaderSize) <= endOffset)
        {
            Chunk c = {};
            if (readChunkHeader(stream, cursor, c) == false)
            {
                return false;
            }

            if (c.id == targetId)
            {
                out = c;
                return true;
            }

            int64 const chunkTotal = static_cast<int64>(chunkHeaderSize) + static_cast<int64>(c.size);
            int64 const padded = (chunkTotal % 2 == 0) ? chunkTotal : (chunkTotal + 1);
            cursor += padded;
        }

        return false;
    }

    usize readChunkData(Stream& stream, Chunk const& chunk, Vector<uint8>& out)
    {
        out.resize(chunk.size);
        if (!stream.seek(chunk.dataOffset, StreamSeekOrigin::Begin))
        {
            return 0;
        }

        usize const bytesRead = stream.read(out.asMutablePointer(), out.getCount());
        if (bytesRead != out.getCount())
        {
            return 0;
        }

        return bytesRead;
    }

    bool findChunk(Stream& stream, FourCC targetId, Chunk const& parent, Chunk& out)
    {
        int64 const end = parent.dataOffset + static_cast<int64>(parent.size) - (parent.hasType ? static_cast<int64>(fourCCSize) : 0);
        return findChunk(stream, targetId, parent.dataOffset, end, out);
    }

    String fourCCToString(FourCC cc)
    {
        char s[5] = {};
        s[0] = static_cast<char>(cc & 0xFF);
        s[1] = static_cast<char>((cc >> 8) & 0xFF);
        s[2] = static_cast<char>((cc >> 16) & 0xFF);
        s[3] = static_cast<char>((cc >> 24) & 0xFF);
        return String(s, s + 4);
    }

    FourCC stringToFourCC(StringView s)
    {
        char a = (s.getCount() > 0) ? static_cast<char>(s[0]) : static_cast<char>(0);
        char b = (s.getCount() > 1) ? static_cast<char>(s[1]) : static_cast<char>(0);
        char c = (s.getCount() > 2) ? static_cast<char>(s[2]) : static_cast<char>(0);
        char d = (s.getCount() > 3) ? static_cast<char>(s[3]) : static_cast<char>(0);
        return makeFourCC(a, b, c, d);
    }

    bool readRiffRoot(Stream& stream, RiffRoot& out)
    {
        Chunk riff = {};
        if (!readChunkHeader(stream, 0, riff))
        {
            return false;
        }

        if (riff.id != makeFourCC('R', 'I', 'F', 'F'))
        {
            return false;
        }

        out.chunk = riff;
        out.isRf64 = (riff.type == makeFourCC('R', 'F', '6', '4'));
        out.childrenStart = riff.dataOffset;
        out.childrenEnd = riff.dataOffset + static_cast<int64>(riff.size) - static_cast<int64>(fourCCSize);

        if (out.isRf64)
        {
            Chunk ds64 = {};
            if (findChunk(stream, makeFourCC('d', 's', '6', '4'), out.childrenStart, out.childrenEnd, ds64))
            {
                Vector<uint8> buf;
                if (readChunkData(stream, ds64, buf) >= ds64ChunkDataSize)
                {
                    Ark::Collections::Slice<uint8 const> const ds64Bytes(buf.asPointer(), buf.getCount());
                    uint64 riffSize = static_cast<uint64>(Ark::ByteSwap::loadUInt32LE(ds64Bytes.subslice(0))) |
                                      (static_cast<uint64>(Ark::ByteSwap::loadUInt32LE(ds64Bytes.subslice(4))) << 32);
                    out.hasRiffSize64 = true;
                    out.riffSize64 = riffSize;
                }
            }
        }

        return true;
    }

    bool enumerateChildren(Stream& stream, int64 startOffset, int64 endOffset, ChunkCallback const& callback)
    {
        int64 cursor = startOffset;
        while (cursor + static_cast<int64>(chunkHeaderSize) <= endOffset)
        {
            Chunk c = {};
            if (!readChunkHeader(stream, cursor, c))
            {
                return false;
            }

            if (!callback(c))
            {
                return true;
            }

            int64 const chunkTotal = static_cast<int64>(chunkHeaderSize) + static_cast<int64>(c.size);
            int64 const padded = (chunkTotal % 2 == 0) ? chunkTotal : (chunkTotal + 1);
            cursor += padded;
        }

        return true;
    }

    bool enumerateChildren(Stream& stream, Chunk const& parent, ChunkCallback const& callback)
    {
        int64 const start = parent.dataOffset;
        int64 const end = parent.dataOffset + static_cast<int64>(parent.size) - (parent.hasType ? static_cast<int64>(fourCCSize) : 0);
        return enumerateChildren(stream, start, end, callback);
    }
}
