#include "Mosaic/Storage/TextUtilities.hpp"

#include "Ark/Strings/StringSlice.hpp"
#include "Ark/Strings/Utf8.hpp"

namespace Mosaic
{
    usize TextUtilities::getUtf8CharacterLength(unsigned char firstByte)
    {
        return Ark::Utf8::getSequenceLength(static_cast<uint8>(firstByte));
    }

    bool TextUtilities::isValidUtf8Sequence(char const* data, usize length, usize startPos)
    {
        return Ark::Utf8::isValidSequence(data, length, startPos);
    }

    bool TextUtilities::isValidUtf8(char const* data, usize length)
    {
        return Ark::Utf8::isValid(data, length);
    }

    static bool decodeNextUtf8(char const* data, usize& pos, usize length, uint32& outCodepoint)
    {
        auto const decoded = Ark::Utf8::decodeAt(Ark::StringSlice(data, length), pos);
        if (!decoded.hasValue())
        {
            return false;
        }

        outCodepoint = static_cast<uint32>(decoded.getValue().first);
        pos = decoded.getValue().second;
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
