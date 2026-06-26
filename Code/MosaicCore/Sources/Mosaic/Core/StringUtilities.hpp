#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/StringView.hpp"
#include "Mosaic/Core/Types.hpp"

namespace Mosaic::StringUtilities
{
    bool equalsIgnoreCase(StringView const& str1, StringView const& str2);

    bool containsIgnoreCase(StringView const& haystack, StringView const& needle);

    int compareIgnoreCase(StringView const& str1, StringView const& str2);

    String toLower(String const& str);

    String toUpper(String const& str);

    String trim(String const& str);

    String trimLeft(String const& str);

    String trimRight(String const& str);

    bool isEmpty(char const* str);
    size_t length(char const* str);
    void safeCopy(char* dest, char const* src, size_t destSize);
    int compare(char const* str1, char const* str2);

    // Numeric conversion utilities
    int toInt(String const& str, int defaultValue = 0);
    double toDouble(String const& str, double defaultValue = 0.0);

    // Safe formatting utilities
    String format(char const* format, ...);
    void safeFormat(char* buffer, size_t bufferSize, char const* format, ...);

    String toDisplayName(String const& str);

    uint64 parseOctal(char const* data, size_t length);

    uint64 parseDecimal(char const* data, size_t length);

    // Conversions to string
    String toString(int value);
    String toString(long value);
    String toString(long long value);
    String toString(unsigned int value);
    String toString(unsigned long value);
    String toString(unsigned long long value);
    String toString(float value);
    String toString(double value);
    String toString(bool value);

    // Parsing from strings (explicit bit-width)
    Optional<int32> tryParseInt32(StringView s);
    Optional<int64> tryParseInt64(StringView s);
    Optional<uint32> tryParseUInt32(StringView s);
    /** Parse uint32 with explicit base (2-36). Returns empty on failure. */
    Optional<uint32> tryParseUInt32(StringView s, int base);
    Optional<uint64> tryParseUInt64(StringView s);
    /** Parse uint64 with explicit base (2-36). Returns empty on failure. */
    Optional<uint64> tryParseUInt64(StringView s, int base);
    Optional<float> tryParseFloat(StringView s);
    Optional<double> tryParseDouble(StringView s);

    // Whitespace trimming (std::isspace-based)
    void trimLeft(String& s);
    void trimRight(String& s);
    void trim(String& s);
    String trimmed(String const& s);
}
