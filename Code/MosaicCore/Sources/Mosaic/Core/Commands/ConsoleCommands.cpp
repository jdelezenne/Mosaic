#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"

namespace Mosaic
{
    void registerConsoleCommands(Console::ConsoleService& console)
    {
        auto root = console.commandsRoot();

        root
            .subcommand("console", "Console utilities")
            .subcommand("run", "Run console script file (# comments supported)")
            .arg("file", "Path to script file", true, false)
            .onInvoke(
                [&console](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Usage: console run <file>");
                    }

                    String const path = context.positionals[0];
                    bool result = console.runScript(path);
                    return result ? Console::CommandResult::makeSuccess() : Console::CommandResult::makeError(String("Unable to open ") + path);
                });

        auto settingsCmd = root.subcommand("settings", "Settings management");

        settingsCmd
            .subcommand("list", "Show all registered settings")
            .flag('v', "values", "Include current values")
            .flag('c', "changed", "Only show settings changed from default")
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    bool showValues = context.get<bool>("values", false);
                    bool onlyChanged = context.get<bool>("changed", false);

                    Vector<String> keys = settings->getDefinedSettings();

                    StringBuilder out;
                    out.append("Registered Settings");

                    if (onlyChanged)
                    {
                        out.append(" (changed only)");
                    }
                    out.appendLine(":");
                    out.appendLine();

                    int count = 0;
                    for (auto const& key : keys)
                    {
                        // Determine if changed
                        bool isChanged = false;

                        bool hasValue = settings->hasExplicitValue(key);

                        nlohmann::json defaultJson;
                        bool hasDefault = false;
                        {
                            auto def = settings->getDefinition(key);
                            if (!def.defaultValue.isEmpty())
                            {
                                defaultJson = nlohmann::json::parse(std::string(def.defaultValue));
                                hasDefault = true;
                            }
                        }

                        if (hasValue)
                        {
                            isChanged = true; // explicit value always differs from default storage model
                        }
                        else
                        {
                            isChanged = false;
                        }

                        if (onlyChanged && !isChanged)
                        {
                            continue;
                        }

                        count++;
                        out.append("  ");
                        out.append(key);
                        if (showValues)
                        {
                            out.append(" = ");
                            if (hasValue)
                            {
                                // Prefer string form via typed get where possible
                                switch (settings->getSettingType(key))
                                {
                                    case SettingType::Boolean:
                                        out.append(StringUtilities::toString(settings->get<bool>(key)));
                                        break;
                                    case SettingType::Integer:
                                        out.append(StringUtilities::toString(settings->get<int>(key)));
                                        break;
                                    case SettingType::Float:
                                        out.append(StringUtilities::toString(settings->get<float>(key)));
                                        break;
                                    case SettingType::String:
                                        out.append('"');
                                        out.append(settings->get<String>(key));
                                        out.append('"');
                                        break;
                                    case SettingType::StringArray:
                                    {
                                        Vector<String> arr = settings->get<Vector<String>>(key);
                                        StringBuilder sb;
                                        sb.append('[');
                                        for (usize i = 0; i < arr.getCount(); ++i)
                                        {
                                            if (i > 0)
                                            {
                                                sb.append(',');
                                            }
                                            sb.append('"');
                                            sb.append(arr[i]);
                                            sb.append('"');
                                        }
                                        sb.append(']');
                                        out.append(sb.takeString());
                                        break;
                                    }
                                    case SettingType::Enum:
                                    case SettingType::Color:
                                        out.append('"');
                                        out.append(settings->get<String>(key));
                                        out.append('"');
                                        break;
                                    case SettingType::Unknown:
                                    default:
                                        out.append("<value>");
                                        break;
                                }
                            }
                            else if (hasDefault)
                            {
                                out.append(String(defaultJson.dump()));
                            }
                            else
                            {
                                out.append("<unset>");
                            }
                        }
                        out.appendLine();
                    }

                    out.appendLine();
                    out.append("Total: ");
                    out.appendFormat("{}", count);
                    return Console::CommandResult::makeSuccess(out.takeString());
                });

        settingsCmd
            .subcommand("get", "Get a setting value")
            .arg("key", "Setting key", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Usage: settings get <key>");
                    }

                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    String key = context.positionals[0];

                    if (!settings->isDefined(key))
                    {
                        return Console::CommandResult::makeError(String("Setting '") + key + "' is not defined");
                    }

                    if (settings->hasExplicitValue(key))
                    {
                        switch (settings->getSettingType(key))
                        {
                            case SettingType::Boolean:
                                return Console::CommandResult::makeSuccess(key + " = " + StringUtilities::toString(settings->get<bool>(key)));
                            case SettingType::Integer:
                                return Console::CommandResult::makeSuccess(key + " = " + StringUtilities::toString(settings->get<int>(key)));
                            case SettingType::Float:
                                return Console::CommandResult::makeSuccess(key + " = " + StringUtilities::toString(settings->get<float>(key)));
                            case SettingType::String:
                                return Console::CommandResult::makeSuccess(key + " = \"" + settings->get<String>(key) + "\"");
                            case SettingType::StringArray:
                            {
                                Vector<String> arr = settings->get<Vector<String>>(key);
                                StringBuilder sb;
                                sb.append('[');
                                for (usize i = 0; i < arr.getCount(); ++i)
                                {
                                    if (i > 0)
                                    {
                                        sb.append(',');
                                    }
                                    sb.append('"');
                                    sb.append(arr[i]);
                                    sb.append('"');
                                }
                                sb.append(']');
                                return Console::CommandResult::makeSuccess(key + " = " + sb.takeString());
                            }
                            case SettingType::Enum:
                            case SettingType::Color:
                                return Console::CommandResult::makeSuccess(key + " = \"" + settings->get<String>(key) + "\"");
                            case SettingType::Unknown:
                            default:
                                return Console::CommandResult::makeError(String("Unknown setting type for '") + key + "'");
                        }
                    }

                    auto def = settings->getDefinition(key);

                    if (!def.defaultValue.isEmpty())
                    {
                        return Console::CommandResult::makeSuccess(key + " = " + String(def.defaultValue));
                    }
                    return Console::CommandResult::makeError(String("Setting '") + key + "' not found");
                });

        settingsCmd
            .subcommand("set", "Set a setting value")
            .arg("key", "Setting key", true, false)
            .arg("value", "Setting value", true, true)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.getCount() < 2)
                    {
                        return Console::CommandResult::makeError("Usage: settings set <key> <value>");
                    }

                    String key = context.positionals[0];
                    String value = context.positionals[1];
                    for (usize i = 2; i < context.positionals.getCount(); ++i)
                    {
                        value += " " + context.positionals[i];
                    }

                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    if (!settings->isDefined(key))
                    {
                        return Console::CommandResult::makeError(String("Setting '") + key + "' is not defined");
                    }

                    auto type = settings->getSettingType(key);
                    switch (type)
                    {
                        case SettingType::Boolean:
                        {
                            String lower = StringUtilities::toLower(value);
                            if (lower == "true" || lower == "1" || lower == "yes")
                            {
                                settings->set<bool>(key, true);
                                break;
                            }
                            if (lower == "false" || lower == "0" || lower == "no")
                            {
                                settings->set<bool>(key, false);
                                break;
                            }
                            return Console::CommandResult::makeError(String("Invalid boolean value for '") + key + "'");
                        }
                        case SettingType::Integer:
                        {
                            auto parsed = StringUtilities::tryParseInt32(value);
                            if (parsed.hasValue())
                            {
                                settings->set<int>(key, *parsed);
                                break;
                            }
                            return Console::CommandResult::makeError(String("Invalid integer value for '") + key + "'");
                        }
                        case SettingType::Float:
                        {
                            auto parsed = StringUtilities::tryParseFloat(value);
                            if (parsed.hasValue())
                            {
                                settings->set<float>(key, *parsed);
                                break;
                            }
                            return Console::CommandResult::makeError(String("Invalid float value for '") + key + "'");
                        }
                        case SettingType::String:
                        {
                            settings->set<String>(key, value);
                            break;
                        }
                        case SettingType::StringArray:
                        {
                            try
                            {
                                nlohmann::json j = nlohmann::json::parse(std::string(value));
                                if (!j.is_array())
                                {
                                    return Console::CommandResult::makeError(String("Value for '") + key + "' must be a JSON array");
                                }

                                Vector<String> arr;
                                for (auto const& it : j)
                                {
                                    arr.append(String(it.get<std::string>()));
                                }
                                settings->set<Vector<String>>(key, arr);
                                break;
                            }
                            catch (...)
                            {
                                return Console::CommandResult::makeError(String("Invalid JSON array for '") + key + "'");
                            }
                        }
                        case SettingType::Enum:
                        case SettingType::Color:
                        {
                            settings->set<String>(key, value);
                            break;
                        }
                        case SettingType::Unknown:
                        default:
                            return Console::CommandResult::makeError(String("Cannot set unknown-type setting '") + key + "'");
                    }

                    return Console::CommandResult::makeSuccess(String("Set ") + key + " = " + value);
                });

        settingsCmd
            .subcommand("reset", "Reset a setting to its default value")
            .arg("key", "Setting key", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Usage: settings reset <key>");
                    }

                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    String key = context.positionals[0];

                    if (!settings->isDefined(key))
                    {
                        return Console::CommandResult::makeError(String("Setting '") + key + "' is not defined");
                    }

                    settings->reset(key);
                    return Console::CommandResult::makeSuccess(String("Reset ") + key + " to default value");
                });

        settingsCmd
            .subcommand("has", "Check if a setting is defined")
            .arg("key", "Setting key", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Usage: settings has <key>");
                    }

                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    String key = context.positionals[0];

                    if (settings->isDefined(key))
                    {
                        return Console::CommandResult::makeSuccess(String("Setting '") + key + "' is defined");
                    }
                    return Console::CommandResult::makeError(String("Setting '") + key + "' is not defined");
                });

        settingsCmd
            .subcommand("reset-all", "Reset all settings to their default values")
            .onInvoke(
                [](Console::CommandContext const&) -> Console::CommandResult
                {
                    auto settings = MOSAIC_SERVICE(Mosaic::SettingsService);

                    if (settings == nullptr)
                    {
                        return Console::CommandResult::makeError("Settings service not available");
                    }

                    Vector<String> keys = settings->getDefinedSettings();
                    int resetCount = 0;
                    for (auto const& key : keys)
                    {
                        if (settings->hasExplicitValue(key))
                        {
                            settings->reset(key);
                            resetCount++;
                        }
                    }

                    return Console::CommandResult::makeSuccess(String("Reset ") + StringUtilities::toString(resetCount) + " setting(s) to default");
                });

        root
            .subcommand("run", "Run an application action by id")
            .arg("action", "Action id", true, false)
            .arg("args", "Arguments", false, true)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Usage: run <action> [args]");
                    }
                    String id = context.positionals[0];
                    Vector<String> forwardedArgs = (context.positionals.getCount() > 1)
                                                     ? Vector<String>(context.positionals.begin() + 1, context.positionals.end())
                                                     : Vector<String>();
                    auto commandService = MOSAIC_SERVICE(Mosaic::CommandService);

                    if (commandService == nullptr)
                    {
                        return Console::CommandResult::makeError("Command service not available");
                    }
                    Mosaic::CommandArguments commandArguments = forwardedArgs;
                    bool ok = commandService->executeCommand(id, commandArguments);

                    if (ok)
                    {
                        return Console::CommandResult::makeSuccess(String("Executed: ") + id);
                    }
                    return Console::CommandResult::makeError(String("Failed to execute command: ") + id);
                });

        root
            .subcommand("clear", "Clear the console output")
            .onInvoke(
                [&console](Console::CommandContext const&) -> Console::CommandResult
                {
                    return console.execute("clear");
                });

        root
            .subcommand("reset", "Clear the console history")
            .onInvoke(
                [&console](Console::CommandContext const&) -> Console::CommandResult
                {
                    return console.execute("reset");
                });

        root
            .subcommand("commands", "List console commands")
            .arg("filter", "Filter substring or 'flat'", false, false)
            .onInvoke(
                [&console](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return console.execute("help commands");
                    }
                    String arg = context.positionals[0];
                    return console.execute(String("help commands ") + arg);
                });

        root
            .subcommand("actions", "List application actions (optional filter)")
            .arg("filter", "Filter substring", false, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    auto service = MOSAIC_SERVICE(Mosaic::CommandService);

                    if (service == nullptr)
                    {
                        return Console::CommandResult::makeError("Command service not available");
                    }
                    auto registry = service->getRegistry();

                    if (registry == nullptr)
                    {
                        return Console::CommandResult::makeError("Command registry not available");
                    }

                    String filter = context.positionals.isEmpty() ? String() : StringUtilities::toLower(context.positionals[0]);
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
                            String lowerId = StringUtilities::toLower(c->id);
                            String lowerTitle = StringUtilities::toLower(c->title);
                            String lowerCat = StringUtilities::toLower(c->category);
                            if (lowerId.findFirstOf(filter) == String::InvalidIndex && lowerTitle.findFirstOf(filter) == String::InvalidIndex && lowerCat.findFirstOf(filter) == String::InvalidIndex)
                            {
                                continue;
                            }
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
                    return Console::CommandResult::makeSuccess(out.takeString());
                });

        root
            .subcommand("echo", "Echo text back")
            .arg("text", "Text to echo", false, true)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    StringBuilder out;
                    for (usize i = 0; i < context.positionals.getCount(); ++i)
                    {
                        if (i > 0)
                        {
                            out.append(' ');
                        }
                        out.append(context.positionals[i]);
                    }
                    return Console::CommandResult::makeSuccess(out.takeString());
                });
    }
}
