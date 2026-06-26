#pragma once

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

namespace Mosaic::Data
{
    class FileExtension final
    {
    private:
        String extension; // without dot, lowercase

        static bool isValidChar(char c)
        {
            return (std::isalnum(static_cast<unsigned char>(c)) != 0) || c == '-' || c == '_';
        }

        static String normalize(String const& value)
        {
            String result;
            result.reserve(value.getCount());

            // Allow at most one leading dot, trim it
            usize i = 0;
            if (i < value.getCount() && value[i] == '.')
            {
                ++i;
                MOSAIC_ASSERT(!(i < value.getCount() && value[i] == '.'), "FileExtension", "Multiple leading dots not allowed in extension: '{}'", value);
            }

            for (; i < value.getCount(); ++i)
            {
                char ch = value[i];
                MOSAIC_ASSERT(!std::isspace(static_cast<unsigned char>(ch)), "FileExtension", "Whitespace not allowed in extension: '{}'", value);
                MOSAIC_ASSERT(ch != '.', "FileExtension", "Dots only allowed as first char and are trimmed: '{}'", value);
                MOSAIC_ASSERT(isValidChar(ch), "FileExtension", "Invalid character '{}' in extension '{}'", ch, value);
                result += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }

            // Must not be empty after normalization ("." or "" are invalid)
            MOSAIC_ASSERT(!result.isEmpty(), "FileExtension", "Empty extension not allowed (input '{}')", value);
            return result;
        }

    public:
        FileExtension() = default;

        template <usize N>
        FileExtension(char const (&value)[N])
            : extension(normalize(StringView(value, N - 1)))
        {
        }

        FileExtension(char const* value)
            : extension(normalize(value))
        {
        }

        FileExtension(String value)
            : extension(normalize(value))
        {
        }

        String const& getExtension() const
        {
            return extension;
        }

        bool isEmpty() const
        {
            return extension.isEmpty();
        }

        // Optimized comparisons: both sides are guaranteed normalized (no dot, lowercase)
        bool operator==(FileExtension const& other) const noexcept
        {
            return extension == other.extension;
        }

        bool operator!=(FileExtension const& other) const noexcept
        {
            return !(*this == other);
        }

        bool operator<(FileExtension const& other) const noexcept
        {
            return extension < other.extension;
        }
    };
}
