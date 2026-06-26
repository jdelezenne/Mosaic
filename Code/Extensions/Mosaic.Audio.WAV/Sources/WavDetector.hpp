#pragma once

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Data/DataSource.hpp"
#include "Mosaic/Data/DataType.hpp"
#include "Mosaic/Storage/Stream.hpp"

#include "Riff.hpp"

namespace Mosaic::Wav
{
    inline bool isRiffWav(Stream& s)
    {
        Riff::Chunk riff = {};
        if (Riff::readChunkHeader(s, 0, riff) == false)
        {
            return false;
        }

        if (riff.id != Riff::makeFourCC('R', 'I', 'F', 'F'))
        {
            return false;
        }

        return riff.hasType && riff.type == Riff::makeFourCC('W', 'A', 'V', 'E');
    }

    inline Optional<Data::DataType> wavDetector(Data::DataSource& source)
    {
        if (source.stream == nullptr || !source.stream->canRead())
        {
            return nilOption;
        }

        int64 const saved = source.stream->getPosition();
        bool const ok = isRiffWav(*source.stream);
        if (source.stream->canSeek())
        {
            source.stream->seek(saved, StreamSeekOrigin::Begin);
        }

        if (!ok)
        {
            return nilOption;
        }

        return Data::DataType{
            .typeId = MOSAIC_TYPE_ID(Data::Audio),
            .extension = "wav",
            .mime = "audio/wav",
            .uti = "public.wav-audio",
        };
    }
}

