#include "Mosaic/Storage/TextUtilities.hpp"

#include "Mosaic/Core/Vector.hpp"

#include <cmath>

namespace Mosaic
{
    usize TextUtilities::getUtf8CharacterLength(unsigned char firstByte)
    {
        if ((firstByte & 0x80) == 0x00)
        {
            return 1; // 0xxxxxxx - ASCII
        }

        if ((firstByte & 0xE0) == 0xC0)
        {
            return 2; // 110xxxxx - 2 bytes
        }

        if ((firstByte & 0xF0) == 0xE0)
        {
            return 3; // 1110xxxx - 3 bytes
        }

        if ((firstByte & 0xF8) == 0xF0)
        {
            return 4; // 11110xxx - 4 bytes
        }
        return 0; // Invalid UTF-8 start byte
    }

    bool TextUtilities::isValidUtf8Sequence(char const* data, usize length, usize startPos)
    {
        if (startPos >= length)
        {
            return false;
        }

        unsigned char const firstByte = static_cast<unsigned char>(data[startPos]);
        usize const charLength = getUtf8CharacterLength(firstByte);

        if (charLength == 0 || startPos + charLength > length)
        {
            return false;
        }

        // For single byte (ASCII), we're done
        if (charLength == 1)
        {
            return true;
        }

        // Validate continuation bytes (10xxxxxx)
        for (usize i = 1; i < charLength; ++i)
        {
            unsigned char const byte = static_cast<unsigned char>(data[startPos + i]);
            if ((byte & 0xC0) != 0x80) // Not a continuation byte
            {
                return false;
            }
        }

        if (charLength == 2)
        {
            if (firstByte < 0xC2)
            {
                return false;
            }

            return true;
        }

        if (charLength == 3)
        {
            unsigned char const b1 = static_cast<unsigned char>(data[startPos + 1]);
            if (firstByte == 0xE0 && b1 < 0xA0)
            {
                return false;
            }

            if (firstByte == 0xED && b1 > 0x9F)
            {
                return false;
            }

            return true;
        }

        if (charLength == 4)
        {
            unsigned char const b1 = static_cast<unsigned char>(data[startPos + 1]);
            if (firstByte == 0xF0 && b1 < 0x90)
            {
                return false;
            }

            if (firstByte == 0xF4 && b1 > 0x8F)
            {
                return false;
            }

            if (firstByte > 0xF4)
            {
                return false;
            }

            return true;
        }

        return false;
    }

    bool TextUtilities::isValidUtf8(char const* data, usize length)
    {
        usize pos = 0;
        while (pos < length)
        {
            if (!isValidUtf8Sequence(data, length, pos))
            {
                return false;
            }

            unsigned char const firstByte = static_cast<unsigned char>(data[pos]);
            usize const charLength = getUtf8CharacterLength(firstByte);
            pos += charLength;
        }
        return true;
    }

    static bool decodeNextUtf8(char const* data, usize& pos, usize length, uint32& outCodepoint)
    {
        if (pos >= length)
        {
            return false;
        }
        unsigned char const b0 = static_cast<unsigned char>(data[pos]);
        usize const need = TextUtilities::getUtf8CharacterLength(b0);
        if (need == 0 || pos + need > length)
        {
            return false;
        }

        if (!TextUtilities::isValidUtf8Sequence(data, length, pos))
        {
            return false;
        }
        // Decode
        if (need == 1)
        {
            outCodepoint = b0;
        }
        else if (need == 2)
        {
            unsigned char b1 = static_cast<unsigned char>(data[pos + 1]);
            outCodepoint = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
        }
        else if (need == 3)
        {
            unsigned char b1 = static_cast<unsigned char>(data[pos + 1]);
            unsigned char b2 = static_cast<unsigned char>(data[pos + 2]);
            outCodepoint = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
        }
        else // need == 4
        {
            unsigned char b1 = static_cast<unsigned char>(data[pos + 1]);
            unsigned char b2 = static_cast<unsigned char>(data[pos + 2]);
            unsigned char b3 = static_cast<unsigned char>(data[pos + 3]);
            outCodepoint = ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
        }

        if ((outCodepoint >= 0xD800u && outCodepoint <= 0xDFFFu) || outCodepoint > 0x10FFFFu)
        {
            return false;
        }
        pos += need;
        return true;
    }

    static bool isEmojiCodepoint(uint32 cp)
    {
        // Emoticons
        if (cp >= 0x1F600 && cp <= 0x1F64F)
        {
            return true;
        }
        // Misc Symbols and Pictographs
        if (cp >= 0x1F300 && cp <= 0x1F5FF)
        {
            return true;
        }
        // Transport and Map
        if (cp >= 0x1F680 && cp <= 0x1F6FF)
        {
            return true;
        }
        // Flags (Regional Indicator Symbols)
        if (cp >= 0x1F1E0 && cp <= 0x1F1FF)
        {
            return true;
        }
        // Numbers and symbols commonly used as emoji (basic set)
        if (cp == 0x0023 || cp == 0x002A || (cp >= 0x0030 && cp <= 0x0039))
        {
            return true; // # * 0-9
        }
        // Keycap combining sequences use U+20E3, allow base as emoji-like
        if (cp == 0x20E3)
        {
            return true;
        }
        return false;
    }

    bool TextUtilities::isEmojiString(String const& text)
    {
        if (text.isEmpty())
        {
            return false;
        }
        char const* data = text.asPointer();
        usize const length = text.getCount();
        usize pos = 0;
        while (pos < length)
        {
            uint32 cp = 0;
            usize before = pos;
            if (!decodeNextUtf8(data, pos, length, cp))
            {
                return false;
            }

            if (!isEmojiCodepoint(cp))
            {
                return false;
            }
            // Optionally accept variation selector-16 (U+FE0F) following emoji
            if (pos < length)
            {
                usize tmp = pos;
                uint32 next = 0;
                if (decodeNextUtf8(data, tmp, length, next) && (next == 0xFE0F || next == 0x200D))
                {
                    // consume FE0F or ZWJ to allow sequences like emoji ZWJ emoji
                    pos = tmp;
                }
            }

            if (pos == before)
            {
                return false;
            }
        }
        return true;
    }

    namespace
    {
        struct MagicPrefix
        {
            const uint8* bytes;
            usize length;
        };

        bool hasZeroByte(uint8 const* data, usize length)
        {
            usize const n = length < 8192u ? length : 8192u;

            for (usize i = 0; i < n; ++i)
            {
                if (data[i] == 0u)
                {
                    return true;
                }
            }

            return false;
        }

        bool isNonCharacterCodepoint(uint32 cp)
        {
            if (cp >= 0xFDD0u && cp <= 0xFDEFu)
            {
                return true;
            }
            uint32 const low = cp & 0xFFFFu;
            if (low == 0xFFFEu || low == 0xFFFFu)
            {
                return true;
            }

            return false;
        }

        double computeShannonEntropy(uint8 const* data, usize length)
        {
            if (length == 0u)
            {
                return 0.0;
            }
            usize const n = length < 8192u ? length : 8192u;
            double histogram[256] = {0.0};

            for (usize i = 0; i < n; ++i)
            {
                histogram[data[i]] += 1.0;
            }
            double entropy = 0.0;
            double const invN = 1.0 / static_cast<double>(n);

            for (int i = 0; i < 256; ++i)
            {
                double const count = histogram[i];
                if (count > 0.0)
                {
                    double const p = count * invN;
                    entropy -= p * std::log2(p);
                }
            }

            return entropy;
        }
    }

    bool TextUtilities::hasUtfBom(uint8 const* data, usize length)
    {
        if (length >= 3u && data[0] == 0xEFu && data[1] == 0xBBu && data[2] == 0xBFu)
        {
            return true;
        }

        if (length >= 2u)
        {
            if ((data[0] == 0xFFu && data[1] == 0xFEu) || (data[0] == 0xFEu && data[1] == 0xFFu))
            {
                return true;
            }
        }

        if (length >= 4u)
        {
            if ((data[0] == 0xFFu && data[1] == 0xFEu && data[2] == 0x00u && data[3] == 0x00u) ||
                (data[0] == 0x00u && data[1] == 0x00u && data[2] == 0xFEu && data[3] == 0xFFu))
            {
                return true;
            }
        }
        return false;
    }

    bool TextUtilities::looksLikeUtf16WithoutBom(uint8 const* data, usize length)
    {
        usize const n = length < 512u ? length : 512u;
        if (n < 4u)
        {
            return false;
        }
        usize zerosEven = 0u;
        usize zerosOdd = 0u;
        for (usize i = 0u; i < n; ++i)
        {
            if (data[i] == 0u)
            {
                if ((i & 1u) == 0u)
                {
                    zerosEven++;
                }
                else
                {
                    zerosOdd++;
                }
            }
        }
        usize const half = n / 2u;
        return (zerosEven > half / 4u) || (zerosOdd > half / 4u);
    }

    bool TextUtilities::isPrintableText(uint8 const* data, usize length, usize sampleSize)
    {
        if (length == 0)
        {
            return true;
        }

        usize const n = length < sampleSize ? length : sampleSize;

        if (hasUtfBom(data, n))
        {
            return true;
        }

        usize i = 0;
        while (i < n)
        {
            uint8 const b = data[i];

            if (b == '\n' || b == '\r' || b == '\t')
            {
                ++i;
                continue;
            }

            if (b >= 0x20 && b <= 0x7E)
            {
                ++i;
                continue;
            }

            if (b >= 0x80)
            {
                usize const seqLen = getUtf8CharacterLength(b);
                if (seqLen == 0 || i + seqLen > n)
                {
                    return false;
                }

                if (!isValidUtf8Sequence(reinterpret_cast<char const*>(data), n, i))
                {
                    return false;
                }

                i += seqLen;
                continue;
            }

            return false;
        }

        return true;
    }
}
