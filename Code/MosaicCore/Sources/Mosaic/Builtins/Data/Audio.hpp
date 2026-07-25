#pragma once

#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Data
{
    enum class SampleFormat
    {
        Unknown,
        Int8,
        Int16,
        Int24,
        Int32,
        Float32,
        Float64,
    };

    struct Audio final
    {
        int32 sampleRate = 0;
        int32 channelCount = 0;
        int64 frameCount = 0;
        int32 bitsPerSample = 0;
        SampleFormat sourceFormat = SampleFormat::Unknown;
        String channelLayout;
        uint32 channelMask = 0;
        int32 validBitsPerSample = 0;
        HashMap<String, String> metadata;

        bool getIsValid() const
        {
            return sampleRate > 0 &&
                   channelCount > 0 &&
                   bitsPerSample > 0 &&
                   sourceFormat != SampleFormat::Unknown;
        }

        double getDurationSeconds() const
        {
            return (sampleRate > 0 && frameCount >= 0) ? static_cast<double>(frameCount) / static_cast<double>(sampleRate) : 0.0;
        }

        MOSAIC_TYPE_INFO(Audio)
        MOSAIC_FIELD(sampleRate)
        MOSAIC_FIELD(channelCount)
        MOSAIC_FIELD(frameCount)
        MOSAIC_FIELD(bitsPerSample)
        MOSAIC_FIELD(sourceFormat)
        MOSAIC_FIELD(channelLayout)
        MOSAIC_FIELD(channelMask)
        MOSAIC_FIELD(validBitsPerSample)
        MOSAIC_FIELD(metadata)
    };
}
