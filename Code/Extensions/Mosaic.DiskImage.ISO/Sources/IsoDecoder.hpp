#pragma once

#include "Mosaic/Data/DiskImageDecoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class IsoDecoder final : public DiskImageDecoder
    {
    private:
        mutable SharedPtr<Stream> sourceStream;

    public:
        ErrorResult<Data::DecoderError> decode() override;

        void close() override;

        Vector<Data::DiskTrack> getTracks() const override;

        SharedPtr<Stream> createTrackStream(uint32 trackNumber) const override;
    };
}
