#pragma once

#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Services/Service.hpp"

#include <functional>
#include <type_traits>

namespace Mosaic::Console
{
    class ConsoleCommandBuilder;

    struct FlagDefinition final
    {
        char shortName = '\0';
        String longName;
        String description;
        bool takesValue = false;
        String defaultValue;
    };

    struct ArgumentDefinition final
    {
        String name;
        String description;
        bool required = false;
        bool variadic = false;
    };

    struct CommandContext final
    {
        Vector<String> positionals;
        SortedMap<String, String> flags; // FlagDefinition::longName -> value

        bool has(String const& name) const
        {
            return flags.contains(name);
        }

        bool getFlag(String const& name) const
        {
            auto iter = flags.find(name);
            if (iter == flags.end())
            {
                return false;
            }

            String const& v = iter->second;
            if (v.isEmpty())
            {
                return true;
            }

            String const lower = StringUtilities::toLower(v);
            return lower == "true" || lower == "1" || lower == "yes";
        }

        template <typename T>
        T get(String const& name, T const& defaultValue = {}) const
        {
            auto iter = flags.find(name);
            if (iter == flags.end())
            {
                return defaultValue;
            }

            String const& v = iter->second;

            if constexpr (std::is_same_v<T, String>)
            {
                return v;
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                return getFlag(name);
            }
            else if constexpr (std::is_same_v<T, int> || std::is_same_v<T, int32_t>)
            {
                if (auto parsed = StringUtilities::tryParseInt32(v))
                {
                    return *parsed;
                }
                return 0;
            }
            else if constexpr (std::is_same_v<T, long long>)
            {
                if (auto parsed = StringUtilities::tryParseInt64(v))
                {
                    return *parsed;
                }
                return 0;
            }
            else if constexpr (std::is_same_v<T, uint64_t>)
            {
                if (auto parsed = StringUtilities::tryParseUInt64(v))
                {
                    return *parsed;
                }
                return 0ULL;
            }
            else if constexpr (std::is_same_v<T, float>)
            {
                if (auto parsed = StringUtilities::tryParseFloat(v))
                {
                    return *parsed;
                }
                return 0.0f;
            }
            else if constexpr (std::is_same_v<T, double>)
            {
                if (auto parsed = StringUtilities::tryParseDouble(v))
                {
                    return *parsed;
                }
                return 0.0;
            }
            else
            {
                return T{};
            }
        }
    };

    struct CommandResult final
    {
        bool success = true;
        String output;
        String error;

        CommandResult(bool success, String const& output = "", String const& error = "")
            : success(success)
            , output(output)
            , error(error)
        {
        }

        static CommandResult makeSuccess(String const& output = "")
        {
            return CommandResult(true, output, "");
        }

        template <typename... Args>
        static CommandResult makeSuccess(std::format_string<Args...> const format, Args&&... args)
        {
            String formattedMessage = std::format(format, std::forward<Args>(args)...);
            return CommandResult(true, formattedMessage, "");
        }

        static CommandResult makeError(String const& error)
        {
            return CommandResult(false, "", error);
        }

        template <typename... Args>
        static CommandResult makeError(std::format_string<Args...> const format, Args&&... args)
        {
            String formattedMessage = std::format(format, std::forward<Args>(args)...);
            return CommandResult(false, "", formattedMessage);
        }
    };

    using StructuredHandler = std::function<CommandResult(CommandContext const&)>;

    struct CommandNode final
    {
        String name;
        String description;
        SortedMap<String, std::unique_ptr<CommandNode>> children;
        Vector<FlagDefinition> flags;
        Vector<ArgumentDefinition> args;
        StructuredHandler handler;
    };

    class ConsoleService final : public Service
    {
    private:
        bool initialized = false;
        bool scriptMode = false;
        CommandNode root;

    public:
        using ConsoleCommandHandler = std::function<CommandResult(Vector<String> const&)>;
        using ConsoleVariableGetter = std::function<String()>;
        using ConsoleVariableSetter = std::function<bool(String const&)>;

        struct RegisteredConsoleVariable
        {
            String name;
            String description;
            ConsoleVariableGetter getter;
            ConsoleVariableSetter setter;
            bool readOnly = false;
        };

    private:
        SortedMap<String, ConsoleCommandHandler> commands;
        SortedMap<String, RegisteredConsoleVariable> registeredVariables;
        SortedMap<String, String> customVariables;

    public:
        bool initialize() override;
        void finalize() override;

        bool isInitialized() const override
        {
            return initialized;
        }

        void registerCommand(String const& name, ConsoleCommandHandler handler);

        void registerVariable(
            String const& name,
            String const& description,
            ConsoleVariableGetter getter,
            ConsoleVariableSetter setter = nullptr);

        Vector<String> getAvailableCommands() const;
        Vector<String> getRegisteredVariables() const;
        Vector<String> getCustomVariables() const;
        void clearCustomVariables();

        // Return command and variable suggestions matching the given prefix (case-insensitive)
        Vector<String> getCommandSuggestions(String const& partial) const;

        // Return the current value of a registered or custom variable (empty if not found)
        String lookupVariableValue(String const& name) const;

        CommandResult execute(String const& line);

        // Execute commands from a script file. Returns false if the file cannot be opened.
        bool runScript(String const& filePath);

        // Interactive/script behavior
        bool isScriptMode() const { return scriptMode; }
        void setScriptMode(bool value) { scriptMode = value; }
        String readLine();
        bool confirm(String const& prompt, bool defaultNo = true);

        ConsoleCommandBuilder commandsRoot();

    private:
        void registerBuiltinCommands();
        void registerBuiltinVariables();

        CommandResult handleHelp(Vector<String> const& args);
        CommandResult handleSet(Vector<String> const& args);
        CommandResult handleGet(Vector<String> const& args);
        CommandResult handleSettings(Vector<String> const& args);
        CommandResult handleHas(Vector<String> const& args);
        CommandResult handleRun(Vector<String> const& args);
        CommandResult handleClear(Vector<String> const& args);
        CommandResult handleClearHistory(Vector<String> const& args);
        CommandResult handleVariables(Vector<String> const& args);
        CommandResult handleCommands(Vector<String> const& args);
        CommandResult handleEcho(Vector<String> const& args);
        CommandResult handleReset(Vector<String> const& args);

        std::pair<String, Vector<String>> parseCommandLine(String const& input) const;
        std::pair<String, String> parseConsoleVariableAccess(String const& input) const;
        bool isConsoleVariableAccess(String const& input) const;
        CommandResult handleConsoleVariable(String const& name, String const& value);

        Vector<String> expandVariables(Vector<String> const& args) const;
        String getVariableValue(String const& name) const;

        CommandResult tryExecuteStructured(String const& input, bool& matched) const;
        static std::pair<String, Vector<String>> tokenize(String const& input);
        static bool parseFlagsAndArgs(CommandNode const* node, Vector<String> const& tokens, CommandContext& out, String& error);
        static void renderHelpForNode(CommandNode const* node, String const& fullPath, StringBuilder& out);
    };

    class ConsoleCommandBuilder final
    {
    private:
        ConsoleService* service;
        CommandNode* node;

    public:
        ConsoleCommandBuilder(ConsoleService* service, CommandNode* node)
            : service(service)
            , node(node)
        {
        }

        ConsoleCommandBuilder describe(String const& text)
        {
            if (node != nullptr)
            {
                node->description = text;
            }

            return *this;
        }

        ConsoleCommandBuilder flag(char shortName, String const& longName, String const& description, bool takesValue = false, String const& defaultValue = "")
        {
            if (node != nullptr)
            {
                FlagDefinition flag;
                flag.shortName = shortName;
                flag.longName = longName;
                flag.description = description;
                flag.takesValue = takesValue;
                flag.defaultValue = defaultValue;
                node->flags.append(flag);
            }

            return *this;
        }

        ConsoleCommandBuilder arg(String const& name, String const& description, bool required = false, bool variadic = false)
        {
            if (node != nullptr)
            {
                ArgumentDefinition arg;
                arg.name = name;
                arg.description = description;
                arg.required = required;
                arg.variadic = variadic;
                node->args.append(arg);
            }

            return *this;
        }

        ConsoleCommandBuilder subcommand(String const& name, String const& description = "")
        {
            if (node == nullptr)
            {
                return *this;
            }

            auto iter = node->children.find(name);
            if (iter == node->children.end())
            {
                auto child = std::make_unique<CommandNode>();
                child->name = name;
                child->description = description;

                auto* ptr = child.get();
                node->children[name] = std::move(child);
                return ConsoleCommandBuilder(service, ptr);
            }

            if (!description.isEmpty())
            {
                iter->second->description = description;
            }

            return ConsoleCommandBuilder(service, iter->second.get());
        }

        ConsoleCommandBuilder onInvoke(StructuredHandler handler)
        {
            if (node != nullptr)
            {
                node->handler = std::move(handler);
            }

            return *this;
        }

        CommandNode* get() const
        {
            return node;
        }
    };
}
