#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

namespace Mosaic::UI::Codicon
{
    /// @brief Represents a span of text with formatting information
    struct TextSpan final
    {
        enum class Type
        {
            Normal,   // Regular text
            Codicon,  // Codicon
        };

        Type type = Type::Normal;
        String text;

        TextSpan(Type t, StringView content)
            : type(t)
            , text(content)
        {
        }
    };

    /// @brief Parse text containing $(codicon-name) syntax into text spans
    /// @param text Input text with potential $(codicon-name) tokens
    /// @return Vector of text spans with formatting information
    Vector<TextSpan> parse(StringView text);

    /// @brief Convert text with codicons to plain text with Unicode characters
    /// @param text Input text with potential $(codicon-name) tokens
    /// @return Plain text string with codicons converted to Unicode characters
    String toText(StringView text);
}
