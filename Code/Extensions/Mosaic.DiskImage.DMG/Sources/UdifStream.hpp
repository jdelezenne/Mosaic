#pragma once

#include "Mosaic/Storage/Stream.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    class UdifStream final : public Stream
    {
    private:
        std::shared_ptr<Stream> base;
        int64 position = 0;

        struct Chunk
        {
            uint64 outOffset = 0;
            uint64 outLength = 0;
            uint32 type = 0;
            uint64 compOffset = 0;
            uint64 compLength = 0;
        };

        Vector<Chunk> chunks;
        uint64 totalLength = 0;

        bool readBlkxFromTail();
        bool buildMappingFromBlkxData(Vector<uint8> const& blkx);
        bool readAll(Vector<uint8>& out, uint64 offset, uint64 size);

    public:
        explicit UdifStream(std::shared_ptr<Stream> baseStream);

        static std::shared_ptr<Stream> createIfSupported(std::shared_ptr<Stream> const& baseStream);

        bool canRead() const override;
        bool canWrite() const override;
        bool canSeek() const override;
        usize read(void* buffer, usize size) override;
        usize write(void const* buffer, usize size) override;
        bool seek(int64 offset, StreamSeekOrigin origin) override;
        int64 getPosition() const override;
        int64 getLength() const override;
        void flush() override;
    };
}
