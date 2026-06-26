#pragma once

#include "Mosaic/Commands/CommandRegistry.hpp"
#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic
{
    /// @brief Service for managing and executing commands
    class CommandService final
    {
    private:
        std::unique_ptr<CommandRegistry> registry;
        CommandContext currentContext;
        bool hasContext = false;

    public:
        CommandService();
        ~CommandService();

        /// @brief Get the command registry
        CommandRegistry* getRegistry() const;

        /// @brief Execute a command by ID
        bool executeCommand(String const& id);

        /// @brief Execute a command with arguments
        bool executeCommand(String const& id, CommandArguments const& args);

        /// @brief Check if a command can be executed (exists and is enabled)
        bool canExecuteCommand(String const& id) const;

        /// @brief Get command title for display in menus/UI
        String getCommandTitle(String const& id) const;

        /// @brief Get command icon
        String getCommandIcon(String const& id) const;

        /// @brief Get command display title (icon + title)
        String getCommandDisplayTitle(String const& id) const;

        /// @brief Check if command should be visible in UI
        bool isCommandVisible(String const& id) const;

        /// @brief Check if command should be enabled in UI
        bool isCommandEnabled(String const& id) const;

        /// @brief Set the transient command context for subsequent checks/execution
        void setCommandContext(CommandContext const& context);

        /// @brief Clear any previously set command context
        void clearCommandContext();

        /// @brief Get the current command context (empty when none is set)
        CommandContext const& getCommandContext() const;

        /// @brief Returns true when a command context is currently set
        bool hasCommandContext() const;
    };
}
