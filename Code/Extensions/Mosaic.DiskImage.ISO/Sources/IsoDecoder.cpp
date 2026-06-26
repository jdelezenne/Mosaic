#include "IsoDecoder.hpp"
#include "IsoStructures.hpp"

#include "Mosaic/Builtins/Data/DiskImage.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Storage/FileStream.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(IsoDecoder)

    ErrorResult<Data::DecoderError> IsoDecoder::decode()
    {
        auto& source = getSource();
        sourceStream = source.stream;
        if (sourceStream == nullptr)
        {
            return Data::DecoderError::InvalidData;
        }
        return makeSuccess<Data::DecoderError>();
    }

    void IsoDecoder::close()
    {
        sourceStream.reset();
    }

    Vector<Data::DiskTrack> IsoDecoder::getTracks() const
    {
        if (sourceStream == nullptr)
        {
            return {};
        }

        uint64 const fileSize = static_cast<uint64>(sourceStream->getLength());
        uint64 const sectors = fileSize / DiskImage::Iso9660::IsoSectorSize;

        return {
            Data::DiskTrack{
                .number = 1,
                .type = Data::DiskTrackType::Data,
                .sectorSize = DiskImage::Iso9660::IsoSectorSize,
                .sectorCount = sectors,
            },
        };
    }

    SharedPtr<Stream> IsoDecoder::createTrackStream(uint32 trackNumber) const
    {
        if (trackNumber != 1)
        {
            return nullptr;
        }

        return sourceStream;
    }
}
