#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Storage/Stream.hpp"

namespace Mosaic
{
    class TextUtilities
    {
    public:
        // UTF-8 utilities
        static bool isValidUtf8(char const* data, size_t length);
        static size_t getUtf8CharacterLength(unsigned char firstByte);
        static bool isValidUtf8Sequence(char const* data, size_t length, size_t startPos);

        // Returns true if the entire string is composed only of emoji codepoints
        // in common ranges (emoticons, symbols/pictographs, transport/map, flags).
        static bool isEmojiString(String const& text);

        // Heuristics and helpers for text/binary detection
        static bool hasUtfBom(uint8 const* data, size_t length);
        static bool looksLikeUtf16WithoutBom(uint8 const* data, size_t length);
        static bool isPrintableText(uint8 const* data, size_t length, size_t sampleSize = 8192);
    };
}
