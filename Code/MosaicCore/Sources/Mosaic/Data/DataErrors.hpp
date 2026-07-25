#pragma once

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::Data
{
    enum class DecoderError
    {
        Unknown,
        UnsupportedFormat,
        NotSupported,
        InvalidData,
        IoError,
        NotSeekable,
        OutOfMemory,
    };

    enum class EncoderError
    {
        Unknown,
        InvalidInput,
        InvalidOption,
        IoError,
        NotSupported,
        OutOfMemory,
    };

    enum class DataServiceError
    {
        Unknown,
        FileNotFound,
        FailedToOpenFile,
        InvalidUrl,
        HttpError,
        NetworkError,
        DecoderNotFound,
        NoCompatibleDecoder,
        DecoderInitializationFailed,
        DecodingFailed,
        StreamNotFound,
        ResourceNotFound,
        InvalidResourceLocation,
        ArchiveEntryNotFound,
        DiskPartitionNotFound,
        UnsupportedResourceKind,
    };

    String dataServiceErrorToString(DataServiceError error);
}


