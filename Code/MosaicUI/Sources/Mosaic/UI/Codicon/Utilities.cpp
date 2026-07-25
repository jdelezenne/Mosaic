#include "Mosaic/UI/Codicon/Utilities.hpp"

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/FontService.hpp"

#include <regex>

namespace Mosaic
{
    /// @brief Get codicon unicode character for a given codicon name
    /// @param name Name of the codicon (e.g., "save", "play", "stop")
    /// @return Unicode string for the codicon, or empty string if not found
    inline String getCodiconForName(StringView name)
    {
        // Use the official VS Code codicon mappings from the dedicated header
        auto iter = Mosaic::UI::Codicon::Mappings::codiconMap.find(name);
        return (iter != Mosaic::UI::Codicon::Mappings::codiconMap.end()) ? iter->second : String();
    }
}

namespace Mosaic::UI::Codicon
{
    Vector<TextSpan> parse(StringView text)
    {
        Vector<TextSpan> spans;
        String input(text);

        // Quick check: if there's no '$(' in the text, just return as normal text
        if (input.findFirst("$(") == String::InvalidIndex)
        {
            if (!input.isEmpty())
            {
                spans.appendMake(TextSpan::Type::Normal, input);
            }

            return spans;
        }

        // Regex to match $(codicon-name) pattern
        std::regex codiconPattern(R"(\$\(([a-zA-Z0-9\-_]+)\))");
        std::string const inputStd = std::string(input);
        std::sregex_iterator iter(inputStd.begin(), inputStd.end(), codiconPattern);
        std::sregex_iterator end;

        usize lastPos = 0;

        while (iter != end)
        {
            std::smatch match = *iter;

            // Add text before the match as normal text
            if (match.position() > static_cast<int>(lastPos))
            {
                String normalText = input.substring(lastPos, match.position() - lastPos);

                if (!normalText.isEmpty())
                {
                    spans.appendMake(TextSpan::Type::Normal, normalText);
                }
            }

            // Add codicon for the matched name
            String codiconName = match[1].str();
            String codiconChar = getCodiconForName(codiconName);

            if (!codiconChar.isEmpty())
            {
                spans.appendMake(TextSpan::Type::Codicon, codiconChar);
            }
            else
            {
                // If codicon not found, keep the original text
                spans.appendMake(TextSpan::Type::Normal, match.str());
            }

            lastPos = static_cast<usize>(match.position()) + static_cast<usize>(match.length());
            ++iter;
        }

        // Add remaining text
        if (lastPos < input.getCount())
        {
            String remainingText = input.substring(lastPos);
            if (!remainingText.isEmpty())
            {
                spans.appendMake(TextSpan::Type::Normal, remainingText);
            }
        }

        return spans;
    }

    String toText(StringView text)
    {
        // Quick check: if there's no '$(' in the text, return as-is
        if (text.findFirst("$(") == String::InvalidIndex)
        {
            return String(text);
        }

        // Only parse if codicons are present
        auto spans = parse(text);
        String result;

        for (const auto& span : spans)
        {
            result += span.text;
        }

        return result;
    }
}
