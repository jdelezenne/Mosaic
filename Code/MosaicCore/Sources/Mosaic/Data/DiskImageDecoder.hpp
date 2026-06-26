#pragma once

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class DiskImageDecoder : public Data::Decoder
    {
    public:
        virtual ~DiskImageDecoder() = default;

        virtual void close() = 0;

        virtual Vector<Data::DiskTrack> getTracks() const = 0;

        virtual SharedPtr<Stream> createTrackStream(uint32 trackNumber) const = 0;
    };
}
