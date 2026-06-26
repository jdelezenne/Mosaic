#include "Mosaic/Core/Commands/Commands.hpp"

#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    void registerExtensionCommands(Console::ConsoleService& console)
    {
        auto root = console.commandsRoot();
        auto extension = root.subcommand("extension", "Manage extensions");

        extension
            .subcommand("list", "List extensions")
            .flag('e', "enabled", "List only enabled/loaded extensions", false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    auto* extensionService = MOSAIC_SERVICE(ExtensionService);

                    if (extensionService == nullptr)
                    {
                        return Console::CommandResult::makeError("Extension service not available");
                    }

                    bool onlyEnabled = context.getFlag("enabled");

                    StringBuilder out;

                    if (onlyEnabled)
                    {
                        auto loaded = extensionService->getExtensions();

                        Console::writeLine("Enabled Extensions:");

                        if (loaded.isEmpty())
                        {
                            Console::write("(none)");
                        }
                        else
                        {
                            Console::IndentScope scope;
                            for (auto const& info : loaded)
                            {
                                Console::writeLine(info.name);
                            }
                        }
                    }
                    else
                    {
                        extensionService->refreshAvailableExtensions();
                        auto allExtensions = extensionService->getAvailableExtensions();
                        auto loadedExtensions = extensionService->getExtensions();

                        Console::writeLine("Available Extensions:");

                        if (allExtensions.isEmpty())
                        {
                            Console::writeLine("(none)");
                        }
                        else
                        {
                            Console::IndentScope scope;

                            for (auto const& extension : allExtensions)
                            {
                                bool isLoaded = false;
                                for (auto const& loadedExtension : loadedExtensions)
                                {
                                    if (loadedExtension.name == extension.name)
                                    {
                                        isLoaded = true;
                                        break;
                                    }
                                }

                                Console::write(extension.name);

                                if (isLoaded)
                                {
                                    Console::write(" *");
                                }

                                Console::writeLine();
                            }
                        }
                    }

                    return Console::CommandResult::makeSuccess();
                });

        extension
            .subcommand("load", "Load an extension by name")
            .arg("name", "Extension name", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Missing required argument: name");
                    }

                    String const name = context.positionals[0];
                    auto* extensionService = MOSAIC_SERVICE(ExtensionService);

                    if (extensionService == nullptr)
                    {
                        return Console::CommandResult::makeError("Extension service not available");
                    }

                    auto r = extensionService->loadExtensionByName(name);

                    if (r.hasValue())
                    {
                        return Console::CommandResult::makeSuccess(String("Loaded ") + name);
                    }

                    switch (r.getError())
                    {
                        case ExtensionService::LoadExtensionError::AlreadyLoaded:
                            return Console::CommandResult::makeSuccess(String("Already loaded ") + name);
                        case ExtensionService::LoadExtensionError::NotFound:
                            return Console::CommandResult::makeError(String("Extension not found: ") + name);
                        case ExtensionService::LoadExtensionError::Failed:
                        default:
                            return Console::CommandResult::makeError(String("Failed to load ") + name);
                    }
                });

        extension
            .subcommand("unload", "Unload an extension by name")
            .arg("name", "Extension name", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Missing required argument: name");
                    }

                    String const idOrName = context.positionals[0];
                    auto* extensionService = MOSAIC_SERVICE(ExtensionService);

                    if (extensionService == nullptr)
                    {
                        return Console::CommandResult::makeError("Extension service not available");
                    }

                    String extensionName = idOrName;

                    auto info = extensionService->getExtensionByName(idOrName);
                    if (info != nullptr)
                    {
                        extensionName = info->name;
                    }

                    extensionService->requestDeferredUnload(extensionName);
                    return Console::CommandResult::makeSuccess(String("Requested unload of ") + extensionName);
                });

        extension
            .subcommand("reload", "Reload an extension by name")
            .arg("name", "Extension name", true, false)
            .onInvoke(
                [](Console::CommandContext const& context) -> Console::CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return Console::CommandResult::makeError("Missing required argument: name");
                    }

                    String const idOrName = context.positionals[0];
                    auto* extensionService = MOSAIC_SERVICE(ExtensionService);

                    if (extensionService == nullptr)
                    {
                        return Console::CommandResult::makeError("Extension service not available");
                    }

                    String extensionName = idOrName;

                    auto info = extensionService->getExtensionByName(idOrName);
                    if (info != nullptr)
                    {
                        extensionName = info->name;
                    }

                    extensionService->requestDeferredUnload(extensionName);
                    auto r = extensionService->loadExtensionByName(extensionName);

                    if (r.hasValue())
                    {
                        return Console::CommandResult::makeSuccess(String("Reloaded ") + extensionName);
                    }
                    return Console::CommandResult::makeError(String("Failed to reload ") + extensionName);
                });
    }
}
