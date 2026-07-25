#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"

namespace Mosaic::Data
{
    enum class TextEncodingType
    {
        Unknown,
        ASCII,
        UTF8,
        UTF16LE,
        UTF16BE,
        UTF32LE,
        UTF32BE,
        Latin1,
        Windows1252,
    };

    struct TextEncoding final
    {
        TextEncodingType type = TextEncodingType::UTF8;
        bool hasBOM = false;

        String toString() const
        {
            switch (type)
            {
                case TextEncodingType::ASCII:
                    return "ASCII";
                case TextEncodingType::UTF8:
                    return "UTF-8";
                case TextEncodingType::UTF16LE:
                    return hasBOM ? "UTF-16LE (BOM)" : "UTF-16LE";
                case TextEncodingType::UTF16BE:
                    return hasBOM ? "UTF-16BE (BOM)" : "UTF-16BE";
                case TextEncodingType::UTF32LE:
                    return hasBOM ? "UTF-32LE (BOM)" : "UTF-32LE";
                case TextEncodingType::UTF32BE:
                    return hasBOM ? "UTF-32BE (BOM)" : "UTF-32BE";
                case TextEncodingType::Latin1:
                    return "Latin1";
                case TextEncodingType::Windows1252:
                    return "Windows-1252";
                default:
                    return "Unknown";
            }
        }

        bool isValid() const
        {
            return type != TextEncodingType::Unknown;
        }

        MOSAIC_TYPE_INFO(TextEncoding)
        MOSAIC_FIELD(type)
        MOSAIC_FIELD(hasBOM)
        MOSAIC_PROPERTY_READONLY(toString)
    };

    struct Text final
    {
        usize length = 0;
        usize lineCount = 0;
        TextEncoding encoding;

        MOSAIC_TYPE_INFO(Text)
        MOSAIC_FIELD(length)
        MOSAIC_FIELD(lineCount)
        MOSAIC_FIELD(encoding)
    };

    MOSAIC_ENUM_TYPE(TextEncodingType)
    MOSAIC_ENUM_VALUE(TextEncodingType, Unknown)
    MOSAIC_ENUM_VALUE(TextEncodingType, ASCII)
    MOSAIC_ENUM_VALUE(TextEncodingType, UTF8)
    MOSAIC_ENUM_VALUE(TextEncodingType, UTF16LE)
    MOSAIC_ENUM_VALUE(TextEncodingType, UTF16BE)
    MOSAIC_ENUM_VALUE(TextEncodingType, UTF32LE)
    MOSAIC_ENUM_VALUE(TextEncodingType, UTF32BE)
    MOSAIC_ENUM_VALUE(TextEncodingType, Latin1)
    MOSAIC_ENUM_VALUE(TextEncodingType, Windows1252)
}
