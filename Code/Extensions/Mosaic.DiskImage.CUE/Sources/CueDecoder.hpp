#pragma once

#include "Mosaic/Data/DiskImageDecoder.hpp"

namespace Mosaic
{
    class CueDecoder final : public DiskImageDecoder
    {
    private:
        mutable String cueOrImagePath;
        mutable String resolvedImagePath;
        mutable uint64 dataTrackOffsetBytes = 0;
        mutable uint32 dataSectorSize = 2048;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        void close() override;

        Vector<Data::DiskTrack> getTracks() const override;

        SharedPtr<Stream> createTrackStream(uint32 trackNumber) const override;
    };
}
