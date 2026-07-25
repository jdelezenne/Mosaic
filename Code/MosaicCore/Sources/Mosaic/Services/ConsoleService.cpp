#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Core/Logging.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringReader.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"

#include <cstdio>
#include <iostream>
#include <string>
#if defined(__APPLE__) || defined(__linux__)
#include <unistd.h>
#endif
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

namespace Mosaic::Console
{
    bool ConsoleService::initialize()
    {
        root.name = "";
        root.description = "Console commands";

        registerBuiltinCommands();
        registerBuiltinVariables();

        initialized = true;
        return true;
    }

    void ConsoleService::finalize()
    {
        initialized = false;
    }

    static String stripInlineComments(String const& line)
    {
        bool inQuotes = false;
        char quote = '\0';
        for (usize i = 0; i < line.getCount(); ++i)
        {
            char c = line[i];
            if (!inQuotes && (c == '"' || c == '\''))
            {
                inQuotes = true;
                quote = c;
                continue;
            }

            if (inQuotes && c == quote)
            {
                inQuotes = false;
                quote = '\0';
                continue;
            }

            if (!inQuotes && c == '#')
            {
                return StringUtilities::trim(line.substring(0, i));
            }
        }
        return StringUtilities::trim(line);
    }

    bool ConsoleService::runScript(String const& filePath)
    {
        bool previousScriptMode = scriptMode;
        scriptMode = true;
        FileStream stream;
        if (!stream.open(Path(filePath), FileMode::Read))
        {
            scriptMode = previousScriptMode;
            return false;
        }

        int64 length = stream.getLength();
        if (length < 0)
        {
            length = 0;
        }

        String content;
        content.resize(static_cast<usize>(length));
        if (length > 0)
        {
            stream.read(content.asPointer(), content.getCount());
        }

        StringReader reader(content);
        String rawLine;
        while (reader.readLine(rawLine))
        {
            String line = stripInlineComments(rawLine);
            if (line.isEmpty())
            {
                continue;
            }

            Console::writeLine(String("mosaic> ") + line);
            auto result = execute(line);
            if (!result.output.isEmpty())
            {
                Console::writeLine(result.output);
            }

            if (!result.error.isEmpty())
            {
                Console::writeLine(result.error);
            }
        }

        scriptMode = previousScriptMode;
        return true;
    }

    void ConsoleService::registerCommand(String const& name, ConsoleCommandHandler handler)
    {
        if (registeredVariables.find(name) != registeredVariables.end())
        {
            return;
        }

        commands[name] = handler;
    }

    void ConsoleService::registerVariable(
        String const& name,
        String const& description,
        ConsoleVariableGetter getter,
        ConsoleVariableSetter setter)
    {
        if (commands.find(name) != commands.end())
        {
            return;
        }

        RegisteredConsoleVariable variable;
        variable.name = name;
        variable.description = description;
        variable.getter = getter;
        variable.setter = setter;
        variable.readOnly = (setter == nullptr);
        registeredVariables[name] = variable;
    }

    auto ConsoleService::getAvailableCommands() const -> Vector<String>
    {
        Vector<String> result;

        for (auto const& [name, _] : commands)
        {
            result.append(name);
        }

        for (auto const& [name, _] : registeredVariables)
        {
            result.append(name + " (registered var)");
        }

        for (auto const& [name, _] : customVariables)
        {
            result.append(name + " (custom var)");
        }

        return result;
    }

    auto ConsoleService::getRegisteredVariables() const -> Vector<String>
    {
        Vector<String> out;

        for (auto const& [name, _] : registeredVariables)
        {
            out.append(name);
        }

        return out;
    }

    auto ConsoleService::getCustomVariables() const -> Vector<String>
    {
        Vector<String> out;

        for (auto const& [name, _] : customVariables)
        {
            out.append(name);
        }

        return out;
    }

    void ConsoleService::clearCustomVariables()
    {
        customVariables.removeAll();
    }

    auto ConsoleService::getCommandSuggestions(String const& partial) const -> Vector<String>
    {
        Vector<String> suggestions;

        if (partial.isEmpty())
        {
            return suggestions;
        }

        String lowerPartial = Mosaic::StringUtilities::toLower(partial);

        for (auto const& [name, _] : commands)
        {
            if (Mosaic::StringUtilities::toLower(name).startsWith(lowerPartial))
            {
                suggestions.append(name);
            }
        }

        for (auto const& [name, _] : registeredVariables)
        {
            if (Mosaic::StringUtilities::toLower(name).startsWith(lowerPartial))
            {
                suggestions.append(name);
            }
        }

        for (auto const& [name, _] : customVariables)
        {
            if (Mosaic::StringUtilities::toLower(name).startsWith(lowerPartial))
            {
                suggestions.append(name);
            }
        }

        return suggestions;
    }

    auto ConsoleService::lookupVariableValue(String const& name) const -> String
    {
        if (name.isEmpty())
        {
            return String();
        }

        auto iter = registeredVariables.find(name);
        if (iter != registeredVariables.end())
        {
            try
            {
                return iter->second.getter();
            }
            catch (...)
            {
                return String();
            }
        }

        auto custom = customVariables.find(name);
        if (custom != customVariables.end())
        {
            return custom->second;
        }

        return String();
    }

    auto ConsoleService::execute(String const& input) -> CommandResult
    {
        ConsoleWriter writer;
        ConsoleContext writerContext(&writer);

        auto finalize = [&](CommandResult result) -> CommandResult
        {
            if (result.output.isEmpty() && result.error.isEmpty() && !writer.isEmpty())
            {
                result.output = writer.takeString();
            }

            return result;
        };

        if (input.isEmpty())
        {
            return finalize({true, "", ""});
        }

        MOSAIC_LOG_INFO("console", "{}", String("exec: ") + input);

        bool structuredMatched = false;
        if (auto res = tryExecuteStructured(input, structuredMatched); structuredMatched)
        {
            return finalize(res);
        }

        auto [command, args] = parseCommandLine(input);
        if (command.isEmpty())
        {
            return finalize({false, "", "Invalid command"});
        }

        auto iter = commands.find(command);
        if (iter != commands.end())
        {
            try
            {
                auto expandedArgs = expandVariables(args);
                return finalize(iter->second(expandedArgs));
            }
            catch (std::exception const& e)
            {
                return finalize({false, "", String("Command failed: ") + e.what()});
            }
        }

        return finalize({false, "", String("unknown command \"") + command + "\""});
    }

    void ConsoleService::registerBuiltinCommands()
    {
        registerCommand("variables", [this](Vector<String> const& args)
                        {
                            return handleVariables(args);
                        });

        auto b = commandsRoot();
        b
            .subcommand("help", "Show help")
            .onInvoke(
                [this](CommandContext const& context) -> CommandResult
                {
                    StringBuilder out;

                    if (context.positionals.isEmpty())
                    {
                        renderHelpForNode(&root, "", out);
                        return {true, out.takeString(), ""};
                    }

                    // Special-cases for listings
                    if (context.positionals[0] == "commands")
                    {
                        String filter = (context.positionals.getCount() > 1) ? Mosaic::StringUtilities::toLower(context.positionals[1]) : String();
                        out.append("Available Console Commands");
                        if (!filter.isEmpty())
                        {
                            out.append(" (filtered by '");
                            out.append(filter);
                            out.append("')");
                        }

                        out.appendLine(":");
                        out.appendLine();

                        Vector<String> paths;
                        std::function<void(CommandNode const*, String const&)> collect;
                        collect = [&](CommandNode const* node, String const& path)
                        {
                            if (node == nullptr)
                            {
                                return;
                            }

                            if (node->handler)
                            {
                                paths.append(path);
                            }

                            for (auto const& [childName, childPtr] : node->children)
                            {
                                String next = path.isEmpty() ? childName : path + " " + childName;
                                collect(childPtr.get(), next);
                            }
                        };

                        collect(&root, "");

                        std::sort(paths.begin(), paths.end());
                        for (auto const& p : paths)
                        {
                            if (!filter.isEmpty())
                            {
                                String lower = Mosaic::StringUtilities::toLower(p);
                                if (lower.findFirstOf(filter) == String::InvalidIndex)
                                {
                                    continue;
                                }
                            }

                            out.append("  ");
                            out.append(p);
                            out.appendLine();
                        }

                        return {true, out.takeString(), ""};
                    }

                    if (context.positionals[0] == "actions")
                    {
                        Vector<String> empty;
                        return handleCommands(empty);
                    }

                    // Navigate the tree according to the positionals
                    CommandNode const* node = &root;
                    String path;

                    for (auto const& part : context.positionals)
                    {
                        auto iter = node->children.find(part);
                        if (iter == node->children.end())
                        {
                            return {false, "", String("Unknown command: ") + part};
                        }

                        node = iter->second.get();
                        if (!path.isEmpty())
                        {
                            path += " ";
                        }

                        path += part;
                    }

                    renderHelpForNode(node, path, out);
                    return {true, out.takeString(), ""};
                });
    }

    void ConsoleService::registerBuiltinVariables()
    {
        registerVariable("console.version", "Console version", []()
                         {
                             return "1.0.0";
                         },
                         nullptr);

        static bool verbose = false;

        registerVariable("console.verbose", "Verbose output", []()
                         {
                             return verbose ? "true" : "false";
                         },
                         [](String const& v)
                         {
                             verbose = (v == "true" || v == "1" || v == "yes");
                             return true;
                         });
    }

    auto ConsoleService::handleHelp(Vector<String> const& args) -> CommandResult
    {
        StringBuilder out;

        String filter = args.isEmpty() ? String() : Mosaic::StringUtilities::toLower(args[0]);

        out.append("Available commands");
        if (!filter.isEmpty())
        {
            out.append(" (filtered by '");
            out.append(filter);
            out.append("')");
        }
        out.appendLine(":");
        out.appendLine();

        Vector<String> names;
        for (auto const& [name, _] : commands)
        {
            names.append(name);
        }

        std::sort(names.begin(), names.end());

        int shown = 0;
        for (auto const& name : names)
        {
            if (!filter.isEmpty())
            {
                String lower = Mosaic::StringUtilities::toLower(name);
                if (lower.findFirstOf(filter) == String::InvalidIndex)
                {
                    continue;
                }
            }

            out.append("  ");
            out.append(name);
            out.appendLine();
            ++shown;
        }

        if (shown == 0)
        {
            out.appendLine("  (none)");
        }

        return CommandResult::makeSuccess(out.takeString());
    }

    auto ConsoleService::handleSet(Vector<String> const& args) -> CommandResult
    {
        if (args.getCount() < 2)
        {
            return {false, "", "Usage: set <key> <value>"};
        }

        String key = args[0];
        String value = args[1];
        for (size_t i = 2; i < args.getCount(); ++i)
        {
            value += " " + args[i];
        }

        auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);
        if (settings == nullptr)
        {
            return {false, "", "Settings service not available"};
        }

        settings->registerSetting(key);
        if (value == "true" || value == "false")
        {
            settings->set<bool>(key, value == "true");
        }
        else
        {
            try
            {
                if (value.findFirstOf('.') != String::InvalidIndex || value.findFirstOf('e') != String::InvalidIndex || value.findFirstOf('E') != String::InvalidIndex)
                {
                    auto parsed = StringUtilities::tryParseFloat(value);

                    if (parsed.hasValue())
                    {
                        settings->set<float>(key, parsed.getValue());
                    }
                    else
                    {
                        settings->set<String>(key, value);
                    }
                }
                else
                {
                    if (auto parsed = StringUtilities::tryParseInt32(value))
                    {
                        settings->set<int>(key, *parsed);
                    }
                    else
                    {
                        settings->set<String>(key, value);
                    }
                }
            }
            catch (...)
            {
                settings->set<String>(key, value);
            }
        }

        return {true, "Set " + key + " = " + value, ""};
    }

    auto ConsoleService::handleGet(Vector<String> const& args) -> CommandResult
    {
        if (args.isEmpty())
            return {false, "", "Usage: get <key>"};
        auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);
        if (settings == nullptr)
            return {false, "", "Settings service not available"};
        String key = args[0];
        if (!settings->contains(key))
            return {false, "", "Setting '" + key + "' not found"};
        try
        {
            String value = settings->get<String>(key);
            return {true, key + " = \"" + value + "\"", ""};
        }
        catch (...)
        {
            return {true, key + " = <non-string>", ""};
        }
    }

    auto ConsoleService::handleSettings(Vector<String> const& args) -> CommandResult
    {
        auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);
        if (settings == nullptr)
            return {false, "", "Settings service not available"};
        String filter;
        if (!args.isEmpty())
            filter = Mosaic::StringUtilities::toLower(args[0]);
        auto const& data = settings->data();
        Vector<String> keys;
        std::function<void(nlohmann::json const&, String const&)> collect;
        collect = [&](nlohmann::json const& node, String const& prefix)
        {
            for (auto const& [k, v] : node.items())
            {
                String full = prefix.isEmpty() ? String(k) : prefix + "/" + String(k);
                if (v.is_object())
                    collect(v, full);
                else
                    keys.append(full);
            }
        };
        collect(data, "");
        std::sort(keys.begin(), keys.end());
        StringBuilder out;
        out.append("Configuration Settings");
        if (!filter.isEmpty())
        {
            out.append(" (filtered by: ");
            out.append(filter);
            out.append(")");
        }
        out.appendLine(":");
        out.appendLine();
        int count = 0;
        for (auto const& k : keys)
        {
            if (!filter.isEmpty() && Mosaic::StringUtilities::toLower(k).findFirstOf(filter) == String::InvalidIndex)
                continue;
            count++;
            out.append("  ");
            out.append(k);
            out.appendLine();
        }
        out.appendLine();
        out.append("Total: ");
        out.appendFormat("{}", count);
        return {true, out.takeString(), ""};
    }

    auto ConsoleService::handleHas(Vector<String> const& args) -> CommandResult
    {
        if (args.isEmpty())
            return {false, "", "Usage: has <key>"};
        String key = args[0];
        if (registeredVariables.find(key) != registeredVariables.end())
            return {true, "Registered console variable '" + key + "' exists", ""};
        if (customVariables.find(key) != customVariables.end())
            return {true, "Custom console variable '" + key + "' exists", ""};
        auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);
        if (settings != nullptr && settings->contains(key))
            return {true, "Setting '" + key + "' exists", ""};
        return {false, "", "Neither setting nor variable '" + key + "' found"};
    }

    auto ConsoleService::handleRun(Vector<String> const& args) -> CommandResult
    {
        if (args.isEmpty())
            return {false, "", "Usage: run <command> [args]"};
        String id = args[0];
        Vector<String> forwardedArgs(args.begin() + 1, args.end());
        auto commandService = MOSAIC_SERVICE(Mosaic::CommandService);
        if (commandService == nullptr)
            return {false, "", "Command service not available"};
        Mosaic::CommandArguments commandArguments = forwardedArgs;
        bool ok = commandService->executeCommand(id, commandArguments);
        String out;
        out += "mosaic> run ";
        out += id;
        for (auto const& a : forwardedArgs)
        {
            out += " ";
            out += a;
        }
        out += "\n";
        if (ok)
        {
            out += String("Executed: ") + id;
            return {true, out, ""};
        }
        return {false, "", String("Failed to execute command: ") + id};
    }

    auto ConsoleService::handleClear(Vector<String> const&) -> CommandResult
    {
        return {true, "__CLEAR__", ""};
    }
    auto ConsoleService::handleClearHistory(Vector<String> const&) -> CommandResult
    {
        return {true, "__CLEAR_HISTORY__", ""};
    }

    auto ConsoleService::handleVariables(Vector<String> const&) -> CommandResult
    {
        StringBuilder out;
        if (!registeredVariables.isEmpty())
        {
            out.appendLine("Registered Variables:");

            for (auto const& [name, variable] : registeredVariables)
            {
                String value = "?";
                try
                {
                    value = variable.getter();
                }
                catch (...)
                {
                    value = "";
                }
                out.append("  ");
                out.append(name);
                out.append(" = ");
                out.append(value);
                if (variable.readOnly)
                {
                    out.append(" (read-only)");
                }
                out.append(" - ");
                out.append(variable.description);
                out.appendLine();
            }
        }

        if (!customVariables.isEmpty())
        {
            if (!registeredVariables.isEmpty())
                out.appendLine();
            out.appendLine("Custom Variables:");

            for (auto const& [name, value] : customVariables)
            {
                out.append("  ");
                out.append(name);
                out.append(" = ");
                out.append(value);
                out.appendLine(" (custom)");
            }
        }

        if (registeredVariables.isEmpty() && customVariables.isEmpty())
            out.append("No console variables defined");
        return {true, out.takeString(), ""};
    }

    auto ConsoleService::handleCommands(Vector<String> const& args) -> CommandResult
    {
        auto service = MOSAIC_SERVICE(Mosaic::CommandService);
        if (service == nullptr)
            return {false, "", "Command service not available"};
        auto registry = service->getRegistry();
        if (registry == nullptr)
            return {false, "", "Command registry not available"};
        String filter = args.isEmpty() ? String() : Mosaic::StringUtilities::toLower(args[0]);
        auto cmds = registry->getCommands();
        StringBuilder out;
        out.append("Available System Commands");
        if (!filter.isEmpty())
        {
            out.append(" (filtered by '");
            out.append(filter);
            out.append("')");
        }
        out.appendLine(":");
        out.appendLine();
        for (auto const* c : cmds)
        {
            if (!filter.isEmpty())
            {
                String lowerId = Mosaic::StringUtilities::toLower(c->id);
                String lowerTitle = Mosaic::StringUtilities::toLower(c->title);
                String lowerCat = Mosaic::StringUtilities::toLower(c->category);
                if (lowerId.findFirstOf(filter) == String::InvalidIndex && lowerTitle.findFirstOf(filter) == String::InvalidIndex && lowerCat.findFirstOf(filter) == String::InvalidIndex)
                    continue;
            }
            out.append("  ");
            out.append(c->id);
            if (!c->tooltip.isEmpty())
            {
                out.append(" ");
                out.append(c->tooltip);
            }
            out.appendLine();
        }
        return {true, out.takeString(), ""};
    }

    auto ConsoleService::handleEcho(Vector<String> const& args) -> CommandResult
    {
        StringBuilder out;
        for (size_t i = 0; i < args.getCount(); ++i)
        {
            if (i > 0)
            {
                out.append(' ');
            }
            out.append(args[i]);
        }
        return {true, out.takeString(), ""};
    }

    auto ConsoleService::handleReset(Vector<String> const& args) -> CommandResult
    {
        if (args.isEmpty())
            return {false, "", "Usage: reset <key>"};
        auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);
        if (settings == nullptr)
            return {false, "", "Settings service not available"};
        String key = args[0];
        if (!settings->contains(key))
            return {false, "", "Setting '" + key + "' not found"};
        try
        {
            settings->reset(key);
            return {true, "Reset " + key + " to default value", ""};
        }
        catch (...)
        {
            return {false, "", "Failed to reset setting '" + key + "'"};
        }
    }

    auto ConsoleService::parseCommandLine(String const& input) const -> std::pair<String, Vector<String>>
    {
        String trimmed = Mosaic::StringUtilities::trim(input);
        Vector<String> tokens;
        String currentToken;
        bool inQuotes = false;
        char quoteChar = '"';
        for (char c : trimmed)
        {
            if (!inQuotes && (c == '"' || c == '\''))
            {
                inQuotes = true;
                quoteChar = c;
            }
            else if (inQuotes && c == quoteChar)
            {
                inQuotes = false;
                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else if (!inQuotes && (std::isspace(static_cast<unsigned char>(c)) != 0))
            {
                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else
            {
                currentToken += c;
            }
        }

        if (!currentToken.isEmpty())
            tokens.append(currentToken);
        if (tokens.isEmpty())
            return {"", {}};
        String command = tokens[0];
        Vector<String> args(tokens.begin() + 1, tokens.end());
        return {command, args};
    }

    auto ConsoleService::commandsRoot() -> ConsoleCommandBuilder
    {
        return ConsoleCommandBuilder(this, &root);
    }

    static bool isInputInteractive()
    {
#if defined(__APPLE__) || defined(__linux__)
        return isatty(STDIN_FILENO) != 0;
#elif defined(_WIN32)
        return _isatty(_fileno(stdin)) != 0;
#else
        return false;
#endif
    }

    bool ConsoleService::confirm(String const& prompt, bool defaultNo)
    {
        if (scriptMode)
        {
            return !defaultNo;
        }

        if (!isInputInteractive())
        {
            return !defaultNo;
        }

        String suffix = defaultNo ? "[y/N] " : "[Y/n] ";
        std::cout << std::string(prompt) << " " << std::string(suffix);
        std::cout.flush();

        String line;
        {
            std::string tmp;
            if (!std::getline(std::cin, tmp))
            {
                return !defaultNo;
            }
            line = String(tmp);
        }
        // Trim and lowercase
        String response = line;
        StringUtilities::trim(response);
        String lower = StringUtilities::toLower(response);

        if (lower.isEmpty())
        {
            return !defaultNo;
        }
        if (lower == "y" || lower == "yes")
        {
            return true;
        }
        if (lower == "n" || lower == "no")
        {
            return false;
        }

        return false;
    }

    String ConsoleService::readLine()
    {
        std::string tmp;
        if (!std::getline(std::cin, tmp))
        {
            return String();
        }
        return String(tmp);
    }

    auto ConsoleService::tryExecuteStructured(String const& input, bool& matched) const -> CommandResult
    {
        matched = false;

        auto [firstToken, argTokens] = tokenize(input);
        Vector<String> tokens;
        if (!firstToken.isEmpty())
        {
            tokens.append(firstToken);
        }

        for (auto const& t : argTokens)
        {
            tokens.append(t);
        }

        if (tokens.isEmpty())
        {
            return CommandResult::makeSuccess();
        }

        CommandNode const* node = &root;

        usize index = 0;
        for (; index < tokens.getCount(); ++index)
        {
            auto iter = node->children.find(tokens[index]);
            if (iter == node->children.end())
            {
                break;
            }

            node = iter->second.get();
        }

        if (node == &root && index == 0)
        {
            return CommandResult::makeSuccess();
        }

        if (node->handler)
        {
            CommandContext context;
            String error;
            Vector<String> rest(tokens.begin() + static_cast<long>(index), tokens.end());
            if (!parseFlagsAndArgs(node, rest, context, error))
            {
                matched = true;

                StringBuilder out;
                if (!error.isEmpty())
                {
                    out.appendLine(error);
                    out.appendLine();
                }

                String path;
                for (usize i = 0; i < index; ++i)
                {
                    if (!path.isEmpty())
                    {
                        path += " ";
                    }
                    path += tokens[i];
                }

                renderHelpForNode(node, path, out);
                return {false, "", out.takeString()};
            }

            matched = true;
            {
                // Duplicate log removed; top-level execute() logs the command already
            }
            return node->handler(context);
        }

        if (index == tokens.getCount())
        {
            matched = true;
            StringBuilder out;
            String path;
            for (usize i = 0; i < index; ++i)
            {
                if (!path.isEmpty())
                {
                    path += " ";
                }

                path += tokens[i];
            }

            renderHelpForNode(node, path, out);
            return {true, out.takeString(), ""};
        }

        if (index < tokens.getCount())
        {
            if (index > 0)
            {
                matched = true;
                String parent;
                for (usize i = 0; i < index; ++i)
                {
                    if (!parent.isEmpty())
                    {
                        parent += " ";
                    }

                    parent += tokens[i];
                }

                return {false, "", String("unknown command \"") + tokens[index] + "\" for \"" + parent + "\""};
            }
        }

        return CommandResult::makeSuccess();
    }

    auto ConsoleService::tokenize(String const& input) -> std::pair<String, Vector<String>>
    {
        String trimmed = Mosaic::StringUtilities::trim(input);

        Vector<String> tokens;
        String currentToken;
        bool inQuotes = false;
        char quoteChar = '"';

        for (char c : trimmed)
        {
            if (!inQuotes && (c == '"' || c == '\''))
            {
                inQuotes = true;
                quoteChar = c;
            }
            else if (inQuotes && c == quoteChar)
            {
                inQuotes = false;

                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else if (!inQuotes && (std::isspace(static_cast<unsigned char>(c)) != 0))
            {
                if (!currentToken.isEmpty())
                {
                    tokens.append(currentToken);
                    currentToken.removeAll();
                }
            }
            else
            {
                currentToken += c;
            }
        }

        if (!currentToken.isEmpty())
        {
            tokens.append(currentToken);
        }

        if (tokens.isEmpty())
        {
            return {"", {}};
        }

        String first = tokens[0];
        Vector<String> args(tokens.begin() + 1, tokens.end());
        return {first, args};
    }

    bool ConsoleService::parseFlagsAndArgs(CommandNode const* node, Vector<String> const& tokens, CommandContext& out, String& error)
    {
        SortedMap<String, String> longToValue;
        SortedMap<char, String> shortToLong;
        SortedMap<String, bool> expectsValue;

        for (auto const& flag : node->flags)
        {
            if (flag.shortName != '\0')
            {
                shortToLong[flag.shortName] = flag.longName;
            }

            if (!flag.defaultValue.isEmpty() || flag.takesValue)
            {
                longToValue[flag.longName] = flag.defaultValue;
            }

            expectsValue[flag.longName] = flag.takesValue;
        }

        Vector<String> positionals;
        for (usize i = 0; i < tokens.getCount(); ++i)
        {
            String token = tokens[i];
            if (token.getCount() >= 2 && token[0] == '-' && token[1] == '-')
            {
                String name;
                String value;
                usize equalPos = token.findFirstOf('=');

                if (equalPos != String::InvalidIndex)
                {
                    name = token.substring(2, equalPos - 2);
                    value = token.substring(equalPos + 1);
                }
                else
                {
                    name = token.substring(2);
                }

                if (expectsValue.find(name) == expectsValue.end())
                {
                    error = String("Unknown flag: --") + name;
                    return false;
                }

                if (expectsValue[name])
                {
                    if (value.isEmpty())
                    {
                        if (i + 1 >= tokens.getCount())
                        {
                            error = String("Flag --") + name + " requires a value";
                            return false;
                        }

                        value = tokens[++i];
                    }

                    longToValue[name] = value;
                }
                else
                {
                    longToValue[name] = "true";
                }
            }
            else if (token.getCount() >= 2 && token[0] == '-')
            {
                for (usize k = 1; k < token.getCount(); ++k)
                {
                    char c = token[k];

                    if (shortToLong.find(c) == shortToLong.end())
                    {
                        error = String("Unknown flag: -") + String(1, c);
                        return false;
                    }

                    String longName = shortToLong[c];

                    if (expectsValue[longName])
                    {
                        String value;
                        if (k + 1 < token.getCount())
                        {
                            value = token.substring(k + 1);
                            k = token.getCount();
                        }
                        else
                        {
                            if (i + 1 >= tokens.getCount())
                            {
                                error = String("Flag -") + String(1, c) + " requires a value";
                                return false;
                            }

                            value = tokens[++i];
                        }

                        longToValue[longName] = value;
                        break;
                    }
                    else
                    {
                        longToValue[longName] = "true";
                    }
                }
            }
            else
            {
                positionals.append(token);
            }
        }

        // Validate positional args against ArgumentDefinition
        usize requiredCount = 0;
        bool hasVariadic = false;
        for (auto const& a : node->args)
        {
            if (a.required)
            {
                requiredCount++;
            }

            if (a.variadic)
            {
                hasVariadic = true;
            }
        }

        if (positionals.getCount() < requiredCount)
        {
            error = "Missing required arguments";
            return false;
        }

        if (!hasVariadic && positionals.getCount() > node->args.getCount())
        {
            error = "Too many arguments";
            return false;
        }

        out.positionals = std::move(positionals);
        out.flags = std::move(longToValue);
        return true;
    }

    void ConsoleService::renderHelpForNode(CommandNode const* node, String const& fullPath, StringBuilder& out)
    {
        if (node == nullptr)
        {
            return;
        }

        bool useColors = true;
        if (auto settings = MOSAIC_SERVICE(Mosaic::SettingsService))
        {
            useColors = settings->tryGet<bool>("console/useColors", true);
        }

        if (!fullPath.isEmpty())
        {
            out.appendLine(fullPath);
        }

        if (!node->description.isEmpty())
        {
            if (useColors)
            {
                out.append("\x1b[36m");
                out.append(node->description);
                out.appendLine("\x1b[0m");
            }
            else
            {
                out.appendLine(node->description);
            }
        }

        if (!node->args.isEmpty())
        {
            out.appendLine();
            out.appendLine("Arguments:");

            for (auto const& a : node->args)
            {
                out.append("  ");
                out.append(a.name);

                if (a.required)
                {
                    out.append(" (required)");
                }

                if (a.variadic)
                {
                    out.append(" (variadic)");
                }

                if (!a.description.isEmpty())
                {
                    out.append(" - ");
                    out.append(a.description);
                }

                out.appendLine();
            }
        }

        if (!node->flags.isEmpty())
        {
            out.appendLine();
            out.appendLine("Flags:");

            for (auto const& flag : node->flags)
            {
                out.append("  ");

                if (flag.shortName != '\0')
                {
                    out.append("-");
                    out.append(String(1, flag.shortName));
                    out.append(", ");
                }

                out.append("--");
                out.append(flag.longName);

                if (flag.takesValue)
                {
                    out.append(" <value>");
                }

                if (!flag.description.isEmpty())
                {
                    out.append(" - ");
                    out.append(flag.description);
                }

                if (!flag.defaultValue.isEmpty())
                {
                    out.append(" (default: ");
                    out.append(flag.defaultValue);
                    out.append(")");
                }

                out.appendLine();
            }
        }

        if (!node->children.isEmpty())
        {
            out.appendLine();
            out.appendLine("Subcommands:");

            for (auto const& [name, child] : node->children)
            {
                out.append("  ");
                out.append(name);

                if (!child->description.isEmpty())
                {
                    out.append(" - ");

                    if (useColors)
                    {
                        out.append("\x1b[36m");
                        out.append(child->description);
                        out.append("\x1b[0m");
                    }
                    else
                    {
                        out.append(child->description);
                    }
                }

                out.appendLine();
            }
        }
    }

    auto ConsoleService::parseConsoleVariableAccess(String const& input) const -> std::pair<String, String>
    {
        String trimmed = Mosaic::StringUtilities::trim(input);
        size_t spacePos = trimmed.findFirstOf(' ');
        if (spacePos == String::InvalidIndex)
        {
            return {trimmed, ""};
        }
        String varName = trimmed.substring(0, spacePos);
        String varValue = Mosaic::StringUtilities::trim(trimmed.substring(spacePos + 1));
        if (varValue.getCount() >= 2 && ((varValue.front() == '"' && varValue.back() == '"') || (varValue.front() == '\'' && varValue.back() == '\'')))
        {
            varValue = varValue.substring(1, varValue.getCount() - 2);
        }
        return {varName, varValue};
    }

    bool ConsoleService::isConsoleVariableAccess(String const& input) const
    {
        String trimmed = Mosaic::StringUtilities::trim(input);
        if (trimmed.isEmpty())
        {
            return false;
        }

        auto [potentialCommand, _] = parseCommandLine(trimmed);
        if (commands.find(potentialCommand) != commands.end())

        {
            return false;
        }

        size_t spacePos = trimmed.findFirstOf(' ');
        String firstWord = (spacePos != String::InvalidIndex) ? String(trimmed.substring(0, spacePos)) : String(trimmed);

        if (firstWord.isEmpty() || ((std::isalpha(static_cast<unsigned char>(firstWord[0])) == 0) && firstWord[0] != '_'))
        {
            return false;
        }

        for (char c : firstWord)
        {
            if ((std::isalnum(static_cast<unsigned char>(c)) == 0) && c != '_')
            {
                return false;
            }
        }

        return true;
    }

    auto ConsoleService::handleConsoleVariable(String const& name, String const& value) -> CommandResult
    {
        auto iter = registeredVariables.find(name);
        if (iter != registeredVariables.end())
        {
            if (value.isEmpty())
            {
                try
                {
                    return {true, iter->second.getter(), ""};
                }
                catch (std::exception const& e)
                {
                    return {false, "", String("Failed to get registered variable '") + name + "': " + e.what()};
                }
            }
            else
            {
                if (iter->second.readOnly)
                {
                    return {false, "", String("Registered variable '") + name + "' is read-only"};
                }

                if (!iter->second.setter)
                {
                    return {false, "", String("Registered variable '") + name + "' has no setter"};
                }

                try
                {
                    bool ok = iter->second.setter(value);
                    return ok ? CommandResult{true, "Set registered " + name + " = " + value, ""} : CommandResult{false, "", String("Failed to set registered variable '") + name + "'"};
                }
                catch (std::exception const& e)
                {
                    return {false, "", String("Error setting registered variable '") + name + "': " + e.what()};
                }
            }
        }

        if (value.isEmpty())
        {
            auto varIter = customVariables.find(name);
            if (varIter != customVariables.end())
            {
                return {true, varIter->second, ""};
            }

            return {false, "", String("Console variable '") + name + "' not found"};
        }
        else
        {
            customVariables[name] = value;
            return {true, "Set custom " + name + " = " + value, ""};
        }
    }

    auto ConsoleService::expandVariables(Vector<String> const& args) const -> Vector<String>
    {
        Vector<String> expanded;

        for (auto const& arg : args)
        {
            if (arg.getCount() > 1 && arg[0] == '$')
            {
                String varName;
                if (arg.getCount() > 2 && arg[1] == '{')
                {
                    size_t closePos = arg.findFirstOf('}', 2);

                    if (closePos != String::InvalidIndex)
                    {
                        varName = arg.substring(2, closePos - 2);
                    }
                    else
                    {
                        expanded.append(arg);
                        continue;
                    }
                }
                else
                {
                    varName = arg.substring(1);
                }

                String varValue = getVariableValue(varName);
                expanded.append(varValue.isEmpty() ? arg : varValue);
            }
            else
            {
                String expandedArg = arg;
                size_t pos = 0;

                while ((pos = expandedArg.findFirstOf('$', pos)) != String::InvalidIndex)
                {
                    String varName;
                    size_t startPos = pos + 1;
                    size_t endPos = startPos;

                    if ((startPos < expandedArg.getCount()) && (expandedArg[startPos] == '{'))
                    {
                        size_t closePos = expandedArg.findFirstOf('}', startPos + 1);
                        if (closePos != String::InvalidIndex)
                        {
                            varName = expandedArg.substring(startPos + 1, closePos - startPos - 1);
                            endPos = closePos + 1;
                        }
                        else
                        {
                            pos = startPos;
                            continue;
                        }
                    }
                    else
                    {
                        while ((endPos < expandedArg.getCount()) && ((std::isalnum(static_cast<unsigned char>(expandedArg[endPos])) != 0) || expandedArg[endPos] == '_' || expandedArg[endPos] == '.'))
                        {
                            endPos++;
                        }

                        varName = expandedArg.substring(startPos, endPos - startPos);
                    }

                    if (!varName.isEmpty())
                    {
                        String varValue = getVariableValue(varName);
                        if (!varValue.isEmpty())
                        {
                            expandedArg.replaceAll(pos, endPos - pos, varValue);
                            pos += varValue.getCount();
                        }
                        else
                        {
                            pos = endPos;
                        }
                    }
                    else
                    {
                        pos = endPos;
                    }
                }

                expanded.append(expandedArg);
            }
        }

        return expanded;
    }

    String ConsoleService::getVariableValue(String const& name) const
    {
        auto iter = registeredVariables.find(name);
        if (iter != registeredVariables.end())
        {
            try
            {
                return iter->second.getter();
            }
            catch (...)
            {
                return "";
            }
        }

        auto custom = customVariables.find(name);
        if (custom != customVariables.end())
        {
            return custom->second;
        }

        return "";
    }
}
