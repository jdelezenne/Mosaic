#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include <functional>

namespace Mosaic::Riff
{
    using FourCC = uint32;

    constexpr usize chunkHeaderSize = 8;
    constexpr usize chunkHeaderWithTypeSize = 12;
    constexpr usize fourCCSize = 4;
    constexpr usize ds64ChunkDataSize = 28;

    struct Chunk
    {
        FourCC id = 0;
        uint32 size = 0;
        int64 dataOffset = 0;
        FourCC type = 0;
        bool hasType = false;
        bool hasSize64 = false;
        uint64 size64 = 0;
    };

    struct RiffRoot
    {
        Chunk chunk;
        bool isRf64 = false;
        bool hasRiffSize64 = false;
        uint64 riffSize64 = 0;
        int64 childrenStart = 0;
        int64 childrenEnd = 0;
    };

#pragma pack(push, 1)
    struct Ds64Chunk
    {
        uint64 riffSize;
        uint64 dataSize;
        uint64 sampleCount;
        uint32 tableLength;
    };
#pragma pack(pop)

    static_assert(sizeof(Ds64Chunk) == 28);

    constexpr FourCC makeFourCC(char a, char b, char c, char d)
    {
        return static_cast<FourCC>(
            static_cast<uint32>(static_cast<uint8>(a)) |
            (static_cast<uint32>(static_cast<uint8>(b)) << 8) |
            (static_cast<uint32>(static_cast<uint8>(c)) << 16) |
            (static_cast<uint32>(static_cast<uint8>(d)) << 24));
    }

    // Generic RIFF FourCC identifiers
    enum class FourCc : uint32
    {
        Riff = makeFourCC('R', 'I', 'F', 'F'),
        List = makeFourCC('L', 'I', 'S', 'T'),
        Ds64 = makeFourCC('d', 's', '6', '4'),
    };

    bool readChunkHeader(Stream& stream, int64 offset, Chunk& out);

    bool findChunk(Stream& stream, FourCC targetId, int64 startOffset, int64 endOffset, Chunk& out);

    bool findChunk(Stream& stream, FourCC targetId, Chunk const& parent, Chunk& out);

    usize readChunkData(Stream& stream, Chunk const& chunk, Vector<uint8>& out);

    String fourCCToString(FourCC cc);
    FourCC stringToFourCC(StringView s);

    bool readRiffRoot(Stream& stream, RiffRoot& out);

    /// @brief Callback for chunk enumeration inside a parent region
    using ChunkCallback = std::function<bool(Chunk const&)>;

    bool enumerateChildren(Stream& stream, int64 startOffset, int64 endOffset, ChunkCallback const& callback);
    bool enumerateChildren(Stream& stream, Chunk const& parent, ChunkCallback const& callback);
}
