#include "Mosaic/Commands/CommandRegistry.hpp"

#include <algorithm>

namespace Mosaic
{
    void CommandRegistry::registerCategory(CommandCategory const& category)
    {
        categories[category.id] = category;
    }

    void CommandRegistry::registerCommand(Command const& command)
    {
        commands[command.id] = command;
    }

    void CommandRegistry::registerCommand(
        String const& id,
        String const& title,
        String const& category,
        String const& icon,
        CommandHandler handler)
    {
        Command command;
        command.id = id;
        command.title = title;
        command.category = category;
        command.icon = icon;
        command.handler = std::move(handler);

        registerCommand(command);
    }

    void CommandRegistry::unregisterCommand(String const& id)
    {
        commands.remove(id);
    }

    Command const* CommandRegistry::getCommand(String const& id) const
    {
        auto iter = commands.find(id);
        return (iter != commands.end()) ? &iter->second : nullptr;
    }

    Vector<Command const*> CommandRegistry::getCommands() const
    {
        Vector<Command const*> result;
        result.reserve(commands.getCount());

        for (auto const& [id, command] : commands)
        {
            if (!command.hidden)
            {
                result.append(&command);
            }
        }

        // Sort by category, then by title
        std::sort(result.begin(), result.end(), [](Command const* a, Command const* b)
                  {
                      if (a->category != b->category)
                      {
                          return a->category < b->category;
                      }
                      return a->title < b->title;
                  });

        return result;
    }

    Vector<Command const*> CommandRegistry::getAllCommands() const
    {
        Vector<Command const*> result;
        result.reserve(commands.getCount());

        for (auto const& [id, command] : commands)
        {
            result.append(&command);
        }

        // Sort by category, then by title
        std::sort(result.begin(), result.end(), [](Command const* a, Command const* b)
                  {
                      if (a->category != b->category)
                      {
                          return a->category < b->category;
                      }
                      return a->title < b->title;
                  });

        return result;
    }

    Vector<Command const*> CommandRegistry::getCommandsInCategory(String const& category) const
    {
        Vector<Command const*> result;

        for (auto const& [id, command] : commands)
        {
            if (command.category == category && !command.hidden)
            {
                result.append(&command);
            }
        }

        // Sort by title within category
        std::sort(result.begin(), result.end(), [](Command const* a, Command const* b)
                  {
                      return a->title < b->title;
                  });

        return result;
    }

    Vector<CommandCategory const*> CommandRegistry::getCategories() const
    {
        Vector<CommandCategory const*> result;
        result.reserve(categories.getCount());

        for (auto const& [id, category] : categories)
        {
            result.append(&category);
        }

        // Sort by priority, then by title
        std::sort(result.begin(), result.end(), [](CommandCategory const* a, CommandCategory const* b)
                  {
                      if (a->priority != b->priority)
                      {
                          return a->priority < b->priority;
                      }
                      return a->title < b->title;
                  });

        return result;
    }

    bool CommandRegistry::hasCommand(String const& id) const
    {
        return commands.find(id) != commands.end();
    }

    String CommandRegistry::getDisplayTitle(String const& id) const
    {
        auto const* command = getCommand(id);
        if (!command)
        {
            return "";
        }

        if (command->icon.isEmpty())
        {
            return command->title;
        }

        return command->icon + " " + command->title;
    }

    void CommandRegistry::clear()
    {
        commands.removeAll();
        categories.removeAll();
    }
}
