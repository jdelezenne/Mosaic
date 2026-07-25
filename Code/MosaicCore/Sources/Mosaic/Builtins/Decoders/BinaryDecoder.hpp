#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class BinaryDecoder final : public Data::Decoder
    {
    private:
        static constexpr usize smallFileThreshold = 100ULL * 1024ULL * 1024ULL;

        Vector<uint8> bytes;
        bool isLargeFile = false;
        SharedPtr<Stream> fileStream;
        int64 fileSize = 0;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        TypeId getTypeId() const override
        {
            return Mosaic::getTypeId<Vector<uint8>>();
        }

        void const* getData() const override
        {
            return &bytes;
        }

        Vector<uint8> const* getBytes() const
        {
            return &bytes;
        }

        bool isLargeFileMode() const
        {
            return isLargeFile;
        }

        int64 getFileSize() const
        {
            return fileSize;
        }

        usize readChunk(int64 offset, uint8* buffer, usize size) const;
    };
}

