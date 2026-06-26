#include "Mosaic/Core/StringUtilities.hpp"

#include <algorithm>
#include <charconv>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace Mosaic::StringUtilities
{
    bool equalsIgnoreCase(StringView const& str1, StringView const& str2)
    {
        if (str1.getCount() != str2.getCount())
        {
            return false;
        }

        return std::equal(
            str1.begin(), str1.end(), str2.begin(), str2.end(), [](char a, char b)
            {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
    }

    bool containsIgnoreCase(StringView const& haystack, StringView const& needle)
    {
        if (needle.isEmpty())
        {
            return true;
        }

        auto const found = std::search(
            haystack.begin(), haystack.end(), needle.begin(), needle.end(), [](char a, char b)
            {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });

        return found != haystack.end();
    }

    int compareIgnoreCase(StringView const& str1, StringView const& str2)
    {
        auto const result = std::lexicographical_compare_three_way(
            str1.begin(), str1.end(), str2.begin(), str2.end(), [](char a, char b)
            {
                unsigned char const ua = static_cast<unsigned char>(a);
                unsigned char const ub = static_cast<unsigned char>(b);
                char lowerA = static_cast<char>(std::tolower(ua));
                char lowerB = static_cast<char>(std::tolower(ub));
                return lowerA <=> lowerB;
            });

        if (result < 0)
        {
            return -1;
        }

        if (result > 0)
        {
            return 1;
        }

        return 0;
    }

    String toLower(String const& str)
    {
        String result = str;
        std::transform(
            result.begin(), result.end(), result.begin(), [](char c)
            {
                return std::tolower(static_cast<unsigned char>(c));
            });
        return result;
    }

    String toUpper(String const& str)
    {
        String result = str;
        std::transform(
            result.begin(), result.end(), result.begin(), [](char c)
            {
                return std::toupper(static_cast<unsigned char>(c));
            });
        return result;
    }

    String trim(String const& str)
    {
        return trimRight(trimLeft(str));
    }

    String trimLeft(String const& str)
    {
        auto const start = std::find_if(
            str.begin(), str.end(), [](char c)
            {
                return !std::isspace(static_cast<unsigned char>(c));
            });

        return String(start, str.end());
    }

    String trimRight(String const& str)
    {
        auto const end = std::find_if(
                             str.rbegin(), str.rend(), [](char c)
                             {
                                 return !std::isspace(static_cast<unsigned char>(c));
                             })
                             .base();

        return String(str.begin(), end);
    }

    bool isEmpty(char const* str)
    {
        return str == nullptr || str[0] == '\0';
    }

    usize length(char const* str)
    {
        return str != nullptr ? std::strlen(str) : 0;
    }

    void safeCopy(char* dest, char const* src, usize destSize)
    {
        if (dest == nullptr || destSize == 0)
        {
            return;
        }

        if (src == nullptr)
        {
            dest[0] = '\0';
            return;
        }

        std::strncpy(dest, src, destSize - 1);
        dest[destSize - 1] = '\0';
    }

    int compare(char const* str1, char const* str2)
    {
        if (str1 == nullptr && str2 == nullptr)
        {
            return 0;
        }
        if (str1 == nullptr)
        {
            return -1;
        }
        if (str2 == nullptr)
        {
            return 1;
        }
        return std::strcmp(str1, str2);
    }

    int toInt(String const& str, int defaultValue)
    {
        if (str.isEmpty())
        {
            return defaultValue;
        }

        try
        {
            auto parsed = tryParseInt32(str);
            if (parsed.hasValue())
            {
                return parsed.getValue();
            }
            return defaultValue;
        }
        catch (std::invalid_argument const&)
        {
            return defaultValue;
        }
        catch (std::out_of_range const&)
        {
            return defaultValue;
        }
    }

    double toDouble(String const& str, double defaultValue)
    {
        if (str.isEmpty())
        {
            return defaultValue;
        }

        try
        {
            return std::stod(str.asPointer());
        }
        catch (std::invalid_argument const&)
        {
            return defaultValue;
        }
        catch (std::out_of_range const&)
        {
            return defaultValue;
        }
    }

    String format(char const* format, ...)
    {
        std::va_list args;
        va_start(args, format);

        // Determine required buffer size
        std::va_list argsCopy;
        va_copy(argsCopy, args);
        int size = std::vsnprintf(nullptr, 0, format, argsCopy);
        va_end(argsCopy);

        if (size <= 0)
        {
            va_end(args);
            return "";
        }

        // Create buffer and format string
        String result(static_cast<usize>(size), '\0');
        std::vsnprintf(result.asMutablePointer(), static_cast<usize>(size) + 1, format, args);
        va_end(args);

        return result;
    }

    void safeFormat(char* buffer, usize bufferSize, char const* format, ...)
    {
        if (buffer == nullptr || bufferSize == 0)
        {
            return;
        }

        std::va_list args;
        va_start(args, format);

        int result = std::vsnprintf(buffer, bufferSize, format, args);
        va_end(args);

        // Ensure null termination even if truncated
        if (result >= 0 && static_cast<usize>(result) >= bufferSize)
        {
            buffer[bufferSize - 1] = '\0';
        }
    }

    String toDisplayName(String const& str)
    {
        if (str.isEmpty())
        {
            return str;
        }

        String result;
        result.reserve(str.getCount() + 10); // Reserve some extra space for inserted spaces

        // Always include the first character
        result += str[0];

        for (usize i = 1; i < str.getCount(); ++i)
        {
            char current = str[i];
            char previous = str[i - 1];

            // Insert space before uppercase letter if:
            // 1. Previous character is lowercase, or
            // 2. Previous character is uppercase but next character (if exists) is lowercase (handles acronyms like "XMLParser" -> "XML Parser")
            if (std::isupper(static_cast<unsigned char>(current)))
            {
                if (std::islower(static_cast<unsigned char>(previous)) ||
                    (std::isupper(static_cast<unsigned char>(previous)) &&
                     i + 1 < str.getCount() &&
                     std::islower(static_cast<unsigned char>(str[i + 1]))))
                {
                    result += ' ';
                }
            }

            result += current;
        }

        return result;
    }

    uint64 parseOctal(char const* data, usize length)
    {
        if (data == nullptr || length == 0)
        {
            return 0;
        }
        uint64 v = 0;
        for (usize i = 0; i < length; ++i)
        {
            char c = data[i];
            if (c == '\0' || c == ' ')
            {
                break;
            }

            if (c < '0' || c > '7')
            {
                break;
            }
            v = (v << 3) + static_cast<uint64>(c - '0');
        }
        return v;
    }

    uint64 parseDecimal(char const* data, usize length)
    {
        if (data == nullptr || length == 0)
        {
            return 0;
        }
        uint64 v = 0;
        for (usize i = 0; i < length; ++i)
        {
            char c = data[i];
            if (c < '0' || c > '9')
            {
                break;
            }
            v = v * 10u + static_cast<uint64>(c - '0');
        }
        return v;
    }

    String toString(int value)
    {
        return String(std::to_string(value));
    }

    String toString(long value)
    {
        return String(std::to_string(value));
    }

    String toString(long long value)
    {
        return String(std::to_string(value));
    }

    String toString(unsigned int value)
    {
        return String(std::to_string(value));
    }

    String toString(unsigned long value)
    {
        return String(std::to_string(value));
    }

    String toString(unsigned long long value)
    {
        return String(std::to_string(value));
    }

    String toString(float value)
    {
        return String(std::to_string(value));
    }

    String toString(double value)
    {
        return String(std::to_string(value));
    }

    String toString(bool value)
    {
        return value ? "true" : "false";
    }

    // Helper for from_chars on integral types
    template <typename T>
    static Optional<T> parseIntegral(StringView s)
    {
        T out{};
        auto const* first = s.asPointer();
        auto const* last = first + s.getCount();
        std::from_chars_result res = std::from_chars(first, last, out);
        if (res.ec == std::errc() && res.ptr == last)
        {
            return out;
        }
        return {};
    }

    static Optional<float> parseFloatImpl(StringView s)
    {
        try
        {
            usize consumed = 0;
            float v = std::stof(s.asPointer(), &consumed);
            if (consumed == s.getCount())
            {
                return v;
            }
        }
        catch (...)
        {
        }
        return {};
    }

    static Optional<double> parseDoubleImpl(StringView s)
    {
        try
        {
            usize consumed = 0;
            double v = std::stod(s.asPointer(), &consumed);
            if (consumed == s.getCount())
            {
                return v;
            }
        }
        catch (...)
        {
        }
        return {};
    }

    Optional<int32> tryParseInt32(StringView s)
    {
        return parseIntegral<int32>(s);
    }

    Optional<int64> tryParseInt64(StringView s)
    {
        return parseIntegral<int64>(s);
    }

    Optional<uint32> tryParseUInt32(StringView s)
    {
        return parseIntegral<uint32>(s);
    }

    Optional<uint32> tryParseUInt32(StringView s, int base)
    {
        if (s.isEmpty())
        {
            return {};
        }
        if (base == 10)
        {
            return parseIntegral<uint32>(s);
        }
        if (base < 2 || base > 36)
        {
            return {};
        }
        uint32 out = 0;
        auto const* first = s.asPointer();
        auto const* last = first + s.getCount();
        std::from_chars_result res = std::from_chars(first, last, out, base);
        if (res.ec == std::errc() && res.ptr == last)
        {
            return out;
        }
        return {};
    }

    Optional<uint64> tryParseUInt64(StringView s)
    {
        return parseIntegral<uint64>(s);
    }

    Optional<uint64> tryParseUInt64(StringView s, int base)
    {
        if (s.isEmpty())
        {
            return {};
        }

        if (base == 10)
        {
            return parseIntegral<uint64>(s);
        }

        if (base < 2 || base > 36)
        {
            return {};
        }

        uint64 out = 0;
        auto const* first = s.asPointer();
        auto const* last = first + s.getCount();
        std::from_chars_result res = std::from_chars(first, last, out, base);

        if (res.ec == std::errc() && res.ptr == last)
        {
            return out;
        }

        return {};
    }

    Optional<float> tryParseFloat(StringView s)
    {
        return parseFloatImpl(s);
    }

    Optional<double> tryParseDouble(StringView s)
    {
        return parseDoubleImpl(s);
    }

    static bool isSpace(unsigned char c)
    {
        return std::isspace(c) != 0;
    }

    void trimLeft(String& s)
    {
        if (s.isEmpty())
        {
            return;
        }
        usize i = 0;
        while (i < s.getCount() && isSpace(static_cast<unsigned char>(s[i])))
        {
            ++i;
        }
        if (i != 0)
        {
            s.removeRange(0, i);
        }
    }

    void trimRight(String& s)
    {
        if (s.isEmpty())
        {
            return;
        }
        usize i = s.getCount();
        while (i > 0 && isSpace(static_cast<unsigned char>(s[i - 1])))
        {
            --i;
        }
        if (i < s.getCount())
        {
            s.removeRange(i);
        }
    }

    void trim(String& s)
    {
        trimRight(s);
        trimLeft(s);
    }

    String trimmed(String const& s)
    {
        String r = s;
        trim(r);
        return r;
    }
}
