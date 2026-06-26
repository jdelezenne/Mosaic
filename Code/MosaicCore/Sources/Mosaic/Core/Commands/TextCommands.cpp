#include "TextCommands.hpp"

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Builtins/Decoders/TextDecoder.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    using Console::CommandContext;
    using Console::CommandResult;

    void registerTextCommands(Console::ConsoleCommandBuilder& data)
    {
        auto text = data.subcommand("text", "Text tools");

        text
            .subcommand("info", "Show text metadata")
            .arg("id", "Text resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data text info <id>");
                    }

                    auto idOption = StringUtilities::tryParseUInt64(context.positionals[0]);
                    if (!idOption.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    auto decoderOption = dataService.getResourceDecoder(*idOption);
                    if (!decoderOption.hasValue() || decoderOption.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }

                    auto const* textDecoder = dynamic_cast<TextDecoder const*>(decoderOption.getValue());
                    if (textDecoder == nullptr)
                    {
                        return CommandResult::makeError("Not a text resource");
                    }

                    auto const* txt = textDecoder->getText();
                    if (txt == nullptr)
                    {
                        return CommandResult::makeError("Text data not available");
                    }

                    Console::writeLine("Text Info:");
                    Console::IndentScope scope;
                    
                    Console::writeLine("Length: {} characters", txt->length);
                    Console::writeLine("Lines: {}", txt->lineCount);
                    Console::writeLine("Encoding: {}", txt->encoding.toString());

                    return CommandResult::makeSuccess();
                });

        text
            .subcommand("lines", "Show specific lines or line range")
            .arg("id", "Text resource id", true)
            .arg("start", "Start line (0-based)", false)
            .arg("end", "End line (exclusive, optional)", false)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data text lines <id> [start] [end]");
                    }

                    auto idOption = StringUtilities::tryParseUInt64(context.positionals[0]);
                    if (!idOption.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    auto decoderOption = dataService.getResourceDecoder(*idOption);
                    if (!decoderOption.hasValue() || decoderOption.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }

                    auto const* textDecoder = dynamic_cast<TextDecoder const*>(decoderOption.getValue());
                    if (textDecoder == nullptr)
                    {
                        return CommandResult::makeError("Not a text resource");
                    }

                    auto const* txt = textDecoder->getText();
                    if (txt == nullptr)
                    {
                        return CommandResult::makeError("Text data not available");
                    }

                    usize startLine = 0;
                    usize endLine = txt->lineCount;

                    if (context.positionals.getCount() > 1)
                    {
                        auto startOption = StringUtilities::tryParseUInt64(context.positionals[1]);
                        if (!startOption.hasValue())
                        {
                            return CommandResult::makeError("Invalid start line");
                        }
                        startLine = static_cast<usize>(*startOption);
                    }

                    if (context.positionals.getCount() > 2)
                    {
                        auto endOption = StringUtilities::tryParseUInt64(context.positionals[2]);
                        if (!endOption.hasValue())
                        {
                            return CommandResult::makeError("Invalid end line");
                        }
                        endLine = static_cast<usize>(*endOption);
                    }

                    if (startLine >= txt->lineCount)
                    {
                        return CommandResult::makeError("Start line out of range");
                    }

                    endLine = std::min(endLine, txt->lineCount);

                    Console::IndentScope scope;
                    for (usize i = startLine; i < endLine; ++i)
                    {
                        StringView line = textDecoder->getLine(i);
                        Console::writeLine("{}: {}", i, String(line));
                    }

                    return CommandResult::makeSuccess();
                });

        text
            .subcommand("preview", "Show first N lines of text")
            .arg("id", "Text resource id", true)
            .arg("count", "Number of lines to show (default: 10)", false)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data text preview <id> [count]");
                    }

                    auto idOption = StringUtilities::tryParseUInt64(context.positionals[0]);
                    if (!idOption.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    auto decoderOption = dataService.getResourceDecoder(*idOption);
                    if (!decoderOption.hasValue() || decoderOption.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }

                    auto const* textDecoder = dynamic_cast<TextDecoder const*>(decoderOption.getValue());
                    if (textDecoder == nullptr)
                    {
                        return CommandResult::makeError("Not a text resource");
                    }

                    auto const* txt = textDecoder->getText();
                    if (txt == nullptr)
                    {
                        return CommandResult::makeError("Text data not available");
                    }

                    usize lineCount = 10;
                    if (context.positionals.getCount() > 1)
                    {
                        auto countOption = StringUtilities::tryParseUInt64(context.positionals[1]);
                        if (!countOption.hasValue())
                        {
                            return CommandResult::makeError("Invalid count");
                        }
                        lineCount = static_cast<usize>(*countOption);
                    }

                    lineCount = std::min(lineCount, txt->lineCount);

                    Console::IndentScope scope;
                    for (usize i = 0; i < lineCount; ++i)
                    {
                        StringView line = textDecoder->getLine(i);
                        Console::writeLine(String(line));
                    }

                    if (txt->lineCount > lineCount)
                    {
                        Console::writeLine("... ({} more lines)", txt->lineCount - lineCount);
                    }

                    return CommandResult::makeSuccess();
                });
    }
}
