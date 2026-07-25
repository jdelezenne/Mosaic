#pragma once

#include "Mosaic/Commands/CommandRegistry.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Providers/Provider.hpp"

namespace Mosaic
{
    /// @brief Information structure for contributing commands
    /// Used to create CommandProvider instances that register commands with CommandService
    struct CommandInfo final
    {
        MOSAIC_TYPE_INFO(CommandInfo)

    public:
        String id;
        String title;
        String category;
        String icon;
        String tooltip;
        String paletteTitle;
        bool hidden = false;
        ArgumentRequirement argumentRequirement = ArgumentRequirement::None;
        CommandHandler handler;
        Predicate enabledWhen;
        Predicate visibleWhen;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(category)
        MOSAIC_FIELD(icon)
        MOSAIC_FIELD(tooltip)
        MOSAIC_FIELD(paletteTitle)
        MOSAIC_FIELD(hidden)
        MOSAIC_FIELD(argumentRequirement)
        MOSAIC_FIELD(handler)
        MOSAIC_FIELD(enabledWhen)
        MOSAIC_FIELD(visibleWhen)
    };

    /// @brief Information structure for contributing command categories
    struct CommandCategoryInfo final
    {
        MOSAIC_TYPE_INFO(CommandCategoryInfo)

    public:
        String id;
        String title;
        String icon;

        MOSAIC_FIELD(id)
        MOSAIC_FIELD(title)
        MOSAIC_FIELD(icon)
    };

    /// @brief Provider that contributes commands to the command system
    /// Created by extension modules with CommandInfo and CommandCategoryInfo structures
    class CommandProvider final : public Provider
    {
    private:
        Vector<CommandInfo> commands;
        Vector<CommandCategoryInfo> categories;

    public:
        /// @brief Create a command provider with commands and categories
        CommandProvider(Vector<CommandInfo> commands,
                        Vector<CommandCategoryInfo> categories = {});

        void registerContributions() override;
        void unregisterContributions() override;
    };
}
