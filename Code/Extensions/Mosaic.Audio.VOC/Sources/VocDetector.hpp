#pragma once

#include "VocStructures.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic::Voc
{
    inline Optional<Data::DataType> vocDetector(Data::DataSource& source)
    {
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return nilOption;
        }

        int64 const saved = source.stream->getPosition();
        
        VocHeader header;
        if (!source.stream->seek(0, StreamSeekOrigin::Begin) ||
            source.stream->read(&header, sizeof(header)) != sizeof(header))
        {
            if (source.stream->canSeek())
            {
                source.stream->seek(saved, StreamSeekOrigin::Begin);
            }
            return nilOption;
        }

        if (source.stream->canSeek())
        {
            source.stream->seek(saved, StreamSeekOrigin::Begin);
        }

        if (std::memcmp(header.magic, MagicString, MagicStringLength) != 0)
        {
            return nilOption;
        }

        uint16 const expectedCheck = static_cast<uint16>(~header.version + 0x1234);
        if (header.versionCheck != expectedCheck)
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = MOSAIC_TYPE_ID(Data::Audio),
            .extension = "voc",
            .mime = "audio/x-voc",
        };
    }
}
