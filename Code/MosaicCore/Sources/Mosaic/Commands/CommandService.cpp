#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Commands/CommandArguments.hpp"

namespace Mosaic
{
    CommandService::CommandService()
        : registry(std::make_unique<CommandRegistry>())
    {
    }

    CommandService::~CommandService() = default;

    CommandRegistry* CommandService::getRegistry() const
    {
        return registry.get();
    }

    bool CommandService::executeCommand(String const& id)
    {
        return executeCommand(id, CommandArguments{});
    }

    bool CommandService::executeCommand(String const& id, CommandArguments const& args)
    {
        auto const* command = registry->getCommand(id);
        if (!command)
        {
            return false;
        }

        // Check dynamic enabled state with arguments
        if (command->enabledWhen && !command->enabledWhen())
        {
            return false;
        }

        // Execute handler with arguments (all commands use the same handler type)
        if (command->handler)
        {
            command->handler(args);
            return true;
        }

        return false;
    }

    bool CommandService::canExecuteCommand(String const& id) const
    {
        auto const* command = registry->getCommand(id);
        if (!command)
        {
            return false;
        }

        // Check dynamic enabled state with arguments
        if (command->enabledWhen && !command->enabledWhen())
        {
            return false;
        }

        return command->canExecute();
    }

    String CommandService::getCommandTitle(String const& id) const
    {
        auto const* command = registry->getCommand(id);
        return command ? command->title : "";
    }

    String CommandService::getCommandIcon(String const& id) const
    {
        auto const* command = registry->getCommand(id);
        return command ? command->icon : "";
    }

    String CommandService::getCommandDisplayTitle(String const& id) const
    {
        return registry->getDisplayTitle(id);
    }

    bool CommandService::isCommandVisible(String const& id) const
    {
        auto const* command = registry->getCommand(id);
        if (!command)
        {
            return false;
        }

        // Check dynamic visibility with empty arguments
        if (command->visibleWhen)
        {
            return command->visibleWhen();
        }

        return true;
    }

    bool CommandService::isCommandEnabled(String const& id) const
    {
        auto const* command = registry->getCommand(id);
        if (!command)
        {
            return false;
        }

        // If command has an enabledWhen function, use it exclusively
        if (command->enabledWhen)
        {
            return command->enabledWhen();
        }

        return true;
    }

    void CommandService::setCommandContext(CommandContext const& context)
    {
        currentContext = context;
        hasContext = true;
    }

    void CommandService::clearCommandContext()
    {
        currentContext.removeAll();
        hasContext = false;
    }

    CommandContext const& CommandService::getCommandContext() const
    {
        return currentContext;
    }

    bool CommandService::hasCommandContext() const
    {
        return hasContext;
    }
}
