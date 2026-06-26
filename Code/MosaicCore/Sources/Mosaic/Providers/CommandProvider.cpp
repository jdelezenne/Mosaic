#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/TypeInfo/TypeInfo.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CommandProvider)
    MOSAIC_REGISTER_TYPE_INFO(CommandInfo)
    MOSAIC_REGISTER_TYPE_INFO(CommandCategoryInfo)
    CommandProvider::CommandProvider(Vector<CommandInfo> commands,
                                     Vector<CommandCategoryInfo> categories)
        : commands(std::move(commands))
        , categories(std::move(categories))
    {
    }

    void CommandProvider::registerContributions()
    {
        auto* commandService = MOSAIC_SERVICE(CommandService);
        if (commandService == nullptr)
        {
            MOSAIC_LOG_ERROR("CommandProvider", "CommandService not available for registration");
            return;
        }

        auto* registry = commandService->getRegistry();
        if (registry == nullptr)
        {
            MOSAIC_LOG_ERROR("CommandProvider", "CommandRegistry not available");
            return;
        }

        // Register categories first
        for (auto const& categoryInfo : categories)
        {
            CommandCategory category;
            category.id = categoryInfo.id;
            category.title = categoryInfo.title;
            category.icon = categoryInfo.icon;

            registry->registerCategory(category);
            MOSAIC_LOG_DEBUG("CommandProvider", "Registered command category: {}", category.id);
        }

        // Register commands
        for (auto const& commandInfo : commands)
        {
            Command command;
            command.id = commandInfo.id;
            command.title = commandInfo.title;
            command.category = commandInfo.category;
            command.icon = commandInfo.icon;
            command.tooltip = commandInfo.tooltip;
            command.paletteTitle = commandInfo.paletteTitle;
            command.hidden = commandInfo.hidden;
            command.argumentRequirement = commandInfo.argumentRequirement;
            command.handler = commandInfo.handler;
            command.enabledWhen = commandInfo.enabledWhen;
            command.visibleWhen = commandInfo.visibleWhen;

            registry->registerCommand(command);
            MOSAIC_LOG_DEBUG("CommandProvider", "Registered command: {}", command.id);
        }
    }

    void CommandProvider::unregisterContributions()
    {
        auto* commandService = MOSAIC_SERVICE(CommandService);
        if (commandService == nullptr)
        {
            return;
        }

        auto* registry = commandService->getRegistry();
        if (registry == nullptr)
        {
            return;
        }

        // Unregister commands (categories remain for other providers to use)
        for (auto const& commandInfo : commands)
        {
            registry->unregisterCommand(commandInfo.id);
            MOSAIC_LOG_DEBUG("CommandProvider", "Unregistered command: {}", commandInfo.id);
        }
    }
}
