#pragma once

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Core/HashMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <functional>

namespace Mosaic
{
    enum class ArgumentRequirement
    {
        None,
        Optional,
        Required,
    };

    using Handler = std::function<void()>;
    using Predicate = std::function<bool()>;

    /// @brief Handler function types for commands
    using CommandHandler = std::function<void(CommandArguments const&)>;

    /// @brief Function types for dynamic checks
    using CommandEnabledCheck = std::function<bool(CommandArguments const&)>;
    using CommandVisibleCheck = std::function<bool(CommandArguments const&)>;

    struct Command final
    {
        String id;
        String title;
        String category;
        String icon;
        String tooltip;
        String paletteTitle;
        bool hidden = false;

        /// @brief Whether the command expects arguments from UI/palette
        ArgumentRequirement argumentRequirement = ArgumentRequirement::None;

        /// @brief Command handler (with optional arguments)
        CommandHandler handler;

        /// @brief Function to check if command should be enabled dynamically
        Predicate enabledWhen;

        /// @brief Function to check if command should be visible dynamically
        Predicate visibleWhen;

        /// @brief Check if command has a handler that can execute
        bool canExecute() const
        {
            return handler != nullptr;
        }

        /// @brief Check if command accepts arguments (all commands can accept optional arguments)
        bool acceptsArguments() const
        {
            return argumentRequirement != ArgumentRequirement::None;
        }
    };

    struct CommandCategory final
    {
        String id;
        String title;
        String icon;
        int priority = 0;
    };

    /// @brief Registry for managing application commands in a centralized way
    class CommandRegistry final
    {
    private:
        HashMap<String, Command> commands;
        HashMap<String, CommandCategory> categories;

    public:
        /// @brief Register a command category
        void registerCategory(CommandCategory const& category);

        /// @brief Register a command with the registry
        void registerCommand(Command const& command);

        /// @brief Register a command with a handler
        void registerCommand(
            String const& id,
            String const& title,
            String const& category,
            String const& icon,
            CommandHandler handler);

        /// @brief Unregister a command
        void unregisterCommand(String const& id);

        /// @brief Get a command by ID
        Command const* getCommand(String const& id) const;

        /// @brief Get all registered commands (excludes hidden commands)
        Vector<Command const*> getCommands() const;

        /// @brief Get all registered commands including hidden ones
        Vector<Command const*> getAllCommands() const;

        /// @brief Get commands in a specific category (excludes hidden commands)
        Vector<Command const*> getCommandsInCategory(String const& category) const;

        /// @brief Get all registered categories
        Vector<CommandCategory const*> getCategories() const;

        /// @brief Check if a command exists
        bool hasCommand(String const& id) const;

        /// @brief Get command display title with icon if available
        String getDisplayTitle(String const& id) const;

        /// @brief Clear all commands and categories
        void clear();
    };
}
