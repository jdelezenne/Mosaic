#pragma once

#include "Mosaic/Core/Types.hpp"

namespace Mosaic::Pnm
{
    enum class MagicNumber : uint8
    {
        P1AsciiPbm = '1',
        P2AsciiPgm = '2',
        P3AsciiPpm = '3',
        P4BinaryPbm = '4',
        P5BinaryPgm = '5',
        P6BinaryPpm = '6',
        P7Pam = '7',
    };

    enum class FormatType
    {
        Unknown,
        Pbm,
        Pgm,
        Ppm,
        Pam,
    };

    inline bool isPnmSignature(uint8 const* data, usize size)
    {
        if (size < 2)
        {
            return false;
        }

        if (data[0] != 'P')
        {
            return false;
        }

        uint8 const magicDigit = data[1];
        return (magicDigit >= '1' && magicDigit <= '7');
    }

    inline FormatType getFormatType(uint8 magic)
    {
        switch (static_cast<MagicNumber>(magic))
        {
            case MagicNumber::P1AsciiPbm:
            case MagicNumber::P4BinaryPbm:
                return FormatType::Pbm;

            case MagicNumber::P2AsciiPgm:
            case MagicNumber::P5BinaryPgm:
                return FormatType::Pgm;

            case MagicNumber::P3AsciiPpm:
            case MagicNumber::P6BinaryPpm:
                return FormatType::Ppm;

            case MagicNumber::P7Pam:
                return FormatType::Pam;

            default:
                return FormatType::Unknown;
        }
    }

    inline bool isBinaryFormat(uint8 magic)
    {
        MagicNumber const magicNumber = static_cast<MagicNumber>(magic);
        return (magicNumber == MagicNumber::P4BinaryPbm ||
                magicNumber == MagicNumber::P5BinaryPgm ||
                magicNumber == MagicNumber::P6BinaryPpm ||
                magicNumber == MagicNumber::P7Pam);
    }

    inline constexpr usize maxLineLength = 1024;
}

