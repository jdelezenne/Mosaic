#pragma once

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    inline Data::Detector makeZipDetector()
    {
        return [](Data::DataSource& src) -> Result<Optional<Data::DataType>, String>
        {
            if (!src.stream || !src.stream->canRead())
            {
                return Result<Optional<Data::DataType>, String>::success(nilOption);
            }
            auto pos = src.stream->getPosition();
            uint8 sig[4] = {0};
            usize r = src.stream->read(sig, sizeof(sig));
            if (src.stream->canSeek())
            {
                src.stream->seek(pos, StreamSeekOrigin::Begin);
            }

            if (r == 4 && sig[0] == 0x50 && sig[1] == 0x4B && sig[2] == 0x03 && sig[3] == 0x04)
            {
                return Result<Optional<Data::DataType>, String>::success(Optional<Data::DataType>{Data::DataType{getTypeId<Data::Archive>(), Data::FileExtension{"zip"}}});
            }
            return Result<Optional<Data::DataType>, String>::success(nilOption);
        };
    }
}
