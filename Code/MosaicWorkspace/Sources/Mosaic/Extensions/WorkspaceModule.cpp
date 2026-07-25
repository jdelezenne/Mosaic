#include "Mosaic/Extensions/WorkspaceModule.hpp"

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Services/NavigationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/Layout/LayoutManagerDialog.hpp"
#include "Mosaic/UI/Layout/LayoutManagerService.hpp"
#include "Mosaic/UI/MainWindow.hpp"
#include "Mosaic/UI/MenuService.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    WorkspaceModule::WorkspaceModule(UI::MainWindow* mainWindow)
        : mainWindow(mainWindow)
    {
    }

    WorkspaceModule::~WorkspaceModule() = default;

    bool WorkspaceModule::initialize()
    {
        MOSAIC_LOG_DEBUG("WorkspaceModule", "Contributing workspace providers...");

        auto settingsService = MOSAIC_SERVICE(SettingsService);

        // Ensure MarketplaceService carries auth header from persisted settings at startup
        auto marketplace = tryGetService<MarketplaceService>();
        if (marketplace != nullptr)
        {
            String const savedKey = settingsService->get<String>("account/userKey");
            if (!savedKey.isEmpty())
            {
                marketplace->setAuthUserKey(savedKey);
            }
        }

        // Initialize layout manager service
        layoutManagerService = std::make_unique<UI::LayoutManagerService>();
        if (!layoutManagerService->initialize())
        {
            MOSAIC_LOG_ERROR("WorkspaceModule", "Failed to initialize LayoutManagerService");
            return false;
        }

        // Initialize layout manager dialog
        layoutManagerDialog = std::make_unique<UI::LayoutManagerDialog>();
        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
        if (windowService != nullptr)
        {
            layoutManagerDialog->initialize(layoutManagerService.get(), windowService);
        }
        else
        {
            MOSAIC_LOG_WARNING("WorkspaceModule", "WindowService not available for dialog initialization");
        }

        // Set up dynamic view menu management
        auto viewService = MOSAIC_SERVICE(UI::ViewService);
        if (viewService != nullptr)
        {
            // Set up callbacks to listen for view registry changes
            viewService->setToolViewRegisteredCallback([this](UI::ToolViewInfo const& info)
                                                       {
                                                           onToolViewRegistered(info);
                                                       });

            viewService->setToolViewUnregisteredCallback([this](String const& viewId)
                                                         {
                                                             onToolViewUnregistered(viewId);
                                                         });

            // App built-ins may register tool views before WorkspaceModule initializes.
            // Adopt any already-registered views into the View menu.
            auto const& registry = viewService->getRegistry();
            auto allToolViews = registry.getAllToolViews();
            for (auto const& toolView : allToolViews)
            {
                onToolViewRegistered(toolView);
            }

            viewService->onViewCreatedCallback(
                [this](String const& viewId)
                {
                    onViewOpened(viewId);
                });

            viewClosedCallbackHandle = viewService->onViewClosedCallback(
                [this](String const& viewId)
                {
                    onViewClosed(viewId);
                });

            viewService->onViewShownCallback(
                [this](String const& viewId)
                {
                    onViewOpened(viewId);
                });

            // Connect NavigationService to ViewService events
            auto navigationService = MOSAIC_SERVICE(NavigationService);
            if (navigationService != nullptr)
            {
                viewService->onViewOpenedCallback(
                    [navigationService](String const& viewId)
                    {
                        navigationService->addEntry(viewId);
                    });

                viewService->onViewClosedCallback(
                    [navigationService](String const& viewId)
                    {
                        navigationService->removeEntry(viewId);
                    });

                viewService->onViewFocusedCallback(
                    [navigationService](String const& viewId)
                    {
                        navigationService->addEntry(viewId);
                    });
            }

            // Process any existing open views
            auto allViews = viewService->getAllViews();

            for (auto const& view : allViews)
            {
                if (view != nullptr)
                {
                    onViewOpened(view->getId());

                    // Add existing views to navigation history
                    if (navigationService != nullptr)
                    {
                        navigationService->addEntry(view->getId());
                    }
                }
            }

            MOSAIC_LOG_DEBUG("WorkspaceModule", "Set up dynamic view menu management with {} existing tool views and {} open views", allToolViews.getCount(), allViews.getCount());
        }

        initializeSettings();
        initializeCommands();

        return true;
    }

    void WorkspaceModule::finalize()
    {
        // Clear view callbacks first to prevent race conditions during cleanup
        auto viewService = MOSAIC_SERVICE(UI::ViewService);
        if (viewService != nullptr)
        {
            viewService->setToolViewRegisteredCallback(nullptr);
            viewService->setToolViewUnregisteredCallback(nullptr);
            viewService->removeCallback(viewClosedCallbackHandle);
        }

        // Clean up dynamic view commands and menu items
        auto commandService = MOSAIC_SERVICE(CommandService);
        auto menuService = MOSAIC_SERVICE(UI::MenuService);

        if (commandService != nullptr && menuService != nullptr)
        {
            auto commandRegistry = commandService->getRegistry();
            auto menuRegistry = menuService->getRegistry();

            if (commandRegistry != nullptr && menuRegistry != nullptr)
            {
                // Remove dynamic commands
                for (auto const& commandId : dynamicViewCommands)
                {
                    commandRegistry->unregisterCommand(commandId);
                }

                // Remove dynamic menu items
                for (auto const& itemId : dynamicMenuItems)
                {
                    menuRegistry->removeMenuItem("view", itemId);
                }

                // Remove dynamic window commands
                for (auto const& commandId : dynamicWindowCommands)
                {
                    commandRegistry->unregisterCommand(commandId);
                }

                // Remove dynamic window menu items
                for (auto const& itemId : dynamicWindowMenuItems)
                {
                    menuRegistry->removeMenuItem("windows", itemId);
                }
            }
        }

        dynamicViewCommands.removeAll();
        dynamicMenuItems.removeAll();
        dynamicWindowCommands.removeAll();
        dynamicWindowMenuItems.removeAll();
    }

    String WorkspaceModule::generateViewCommandId(String const& viewId) const
    {
        return "views." + viewId;
    }

    String WorkspaceModule::generateMenuItemId(String const& viewId) const
    {
        return "views." + viewId + ".item";
    }

    void WorkspaceModule::onToolViewRegistered(UI::ToolViewInfo const& viewInfo)
    {
        auto commandService = MOSAIC_SERVICE(CommandService);
        auto menuService = MOSAIC_SERVICE(UI::MenuService);

        if (commandService == nullptr || menuService == nullptr)
        {
            MOSAIC_LOG_ERROR("WorkspaceModule", "Required services not available for dynamic view menu");
            return;
        }

        auto commandRegistry = commandService->getRegistry();
        auto menuRegistry = menuService->getRegistry();

        if (commandRegistry == nullptr || menuRegistry == nullptr)
        {
            MOSAIC_LOG_ERROR("WorkspaceModule", "Required registries not available for dynamic view menu");
            return;
        }

        String const commandId = generateViewCommandId(viewInfo.id);
        String const menuItemId = generateMenuItemId(viewInfo.id);

        // Create dynamic command for this view
        Command command;
        command.id = commandId;
        command.title = viewInfo.title;
        command.category = "view";
        command.icon = viewInfo.icon;
        command.tooltip = viewInfo.description;
        command.paletteTitle = "Show " + viewInfo.title;
        command.handler = [viewId = viewInfo.id](CommandArguments const&)
        {
            auto viewService = MOSAIC_SERVICE(UI::ViewService);
            if (viewService)
            {
                viewService->openView(viewId);
            }
        };

        commandRegistry->registerCommand(command);
        dynamicViewCommands.insert(commandId);

        // Add menu item to view menu
        UI::MenuItem menuItem;
        menuItem.type = UI::MenuItemType::Command;
        menuItem.id = menuItemId;
        menuItem.commandId = commandId;
        menuItem.label = viewInfo.title;
        menuItem.icon = viewInfo.icon;
        menuRegistry->addMenuItem("view", menuItem);
        dynamicMenuItems.insert(menuItemId);

        MOSAIC_LOG_DEBUG("WorkspaceModule", "Created dynamic view menu item for: {} ({})", viewInfo.title, viewInfo.id);
    }

    void WorkspaceModule::onToolViewUnregistered(String const& viewId)
    {
        auto commandService = MOSAIC_SERVICE(CommandService);

        if (commandService == nullptr)
        {
            return;
        }

        auto commandRegistry = commandService->getRegistry();
        if (commandRegistry == nullptr)
        {
            return;
        }

        String const commandId = generateViewCommandId(viewId);
        String const menuItemId = generateMenuItemId(viewId);

        // Remove dynamic command
        auto commandIt = dynamicViewCommands.find(commandId);
        if (commandIt != dynamicViewCommands.end())
        {
            commandRegistry->unregisterCommand(commandId);
            dynamicViewCommands.remove(commandIt);
        }

        // Remove menu item
        auto itemIt = dynamicMenuItems.find(menuItemId);
        if (itemIt != dynamicMenuItems.end())
        {
            auto menuService = MOSAIC_SERVICE(UI::MenuService);
            if (menuService != nullptr)
            {
                auto menuRegistry = menuService->getRegistry();
                if (menuRegistry != nullptr)
                {
                    menuRegistry->removeMenuItem("view", menuItemId);
                }
            }
            dynamicMenuItems.remove(itemIt);
        }

        MOSAIC_LOG_DEBUG("WorkspaceModule", "Removed dynamic view menu item for: {}", viewId);
    }

    String WorkspaceModule::generateWindowCommandId(String const& viewId) const
    {
        return "windows." + viewId;
    }

    String WorkspaceModule::generateWindowMenuItemId(String const& viewId) const
    {
        return "windows." + viewId + ".item";
    }

    void WorkspaceModule::onViewOpened(String const& viewId)
    {
        auto commandService = MOSAIC_SERVICE(CommandService);
        auto menuService = MOSAIC_SERVICE(UI::MenuService);
        auto viewService = MOSAIC_SERVICE(UI::ViewService);

        if (commandService == nullptr || menuService == nullptr || viewService == nullptr)
        {
            MOSAIC_LOG_ERROR("WorkspaceModule", "Required services not available for dynamic windows menu");
            return;
        }

        auto commandRegistry = commandService->getRegistry();
        auto menuRegistry = menuService->getRegistry();

        if (commandRegistry == nullptr || menuRegistry == nullptr)
        {
            MOSAIC_LOG_ERROR("WorkspaceModule", "Required registries not available for dynamic windows menu");
            return;
        }

        // Get the view to get its display information
        auto view = viewService->getView(viewId);
        if (view == nullptr)
        {
            return;
        }

        String const menuItemId = generateWindowMenuItemId(viewId);
        // Add menu item to windows menu bound to shared command
        UI::MenuItem menuItem;
        menuItem.type = UI::MenuItemType::Command;
        menuItem.id = menuItemId;
        menuItem.commandId = "window.focus";
        menuItem.commandArgs = {viewId};
        // Use dynamic providers so label/icon reflect live view state
        menuItem.labelProvider = [viewService, viewId]() -> String
        {
            auto v = viewService->getView(viewId);
            if (v != nullptr)
            {
                return v->getTitle();
            }

            return String();
        };
        menuItem.iconProvider = [viewService, viewId]() -> String
        {
            auto v = viewService->getView(viewId);
            if (v != nullptr)
            {
                return v->getIcon();
            }

            return String();
        };
        menuRegistry->addMenuItem("windows", menuItem);
        dynamicWindowMenuItems.insert(menuItemId);

        MOSAIC_LOG_DEBUG("WorkspaceModule", "Created dynamic window menu item for: {} ({})", view->getTitle(), viewId);
    }

    void WorkspaceModule::onViewClosed(String const& viewId)
    {
        auto commandService = MOSAIC_SERVICE(CommandService);
        auto menuService = MOSAIC_SERVICE(UI::MenuService);

        if (commandService == nullptr || menuService == nullptr)
        {
            return;
        }

        auto commandRegistry = commandService->getRegistry();
        auto menuRegistry = menuService->getRegistry();

        if (commandRegistry == nullptr || menuRegistry == nullptr)
        {
            return;
        }

        String const menuItemId = generateWindowMenuItemId(viewId);

        // Remove menu item
        auto itemIt = dynamicWindowMenuItems.find(menuItemId);
        if (itemIt != dynamicWindowMenuItems.end())
        {
            menuRegistry->removeMenuItem("windows", menuItemId);
            dynamicWindowMenuItems.remove(itemIt);
        }

        MOSAIC_LOG_DEBUG("WorkspaceModule", "Removed dynamic window menu item for: {}", viewId);
    }

    void WorkspaceModule::showLayoutManagerDialog()
    {
        if (layoutManagerDialog && !layoutManagerDialog->getIsOpen())
        {
            layoutManagerDialog->show();
        }
    }

    void WorkspaceModule::saveCurrentLayoutDialog()
    {
        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
        if (windowService == nullptr || layoutManagerService == nullptr)
        {
            return;
        }

        UI::InputBoxOptions options;
        options.title = "Save Current Layout";
        options.prompt = "Enter a name for the current layout:";
        options.placeHolder = "Layout name";
        options.modal = true;

        // Add validation callback
        options.validation = [](String const& input) -> UI::InputValidationResult
        {
            // Check for empty or whitespace-only input
            String trimmed = StringUtilities::trim(input);

            if (trimmed.isEmpty())
            {
                return {false, "Layout name cannot be empty."};
            }

            return {true, ""};
        };

        auto thenable = windowService->showInputBox(options);
        thenable->onResolve(
            [this](String const& result)
            {
                if (result.isEmpty())
                {
                    return;
                }

                String trimmed = StringUtilities::trim(result);

                if (layoutManagerService->hasLayout(trimmed))
                {
                    // Layout already exists, ask for confirmation
                    auto windowService = MOSAIC_SERVICE(UI::IWindowService);

                    if (windowService != nullptr)
                    {
                        String message = "A layout named '" + trimmed + "' already exists. Do you want to replace it?";
                        Vector<String> items = {"Replace", "Cancel"};

                        auto confirmThenable = windowService->showWarningMessage(message, items);
                        confirmThenable->onResolve(
                            [this, trimmed](String const& confirmResult)
                            {
                                if (confirmResult == "Replace")
                                {
                                    if (layoutManagerService->saveLayout(trimmed))
                                    {
                                        layoutManagerService->setCurrentActiveLayout(trimmed); // Make it active
                                        MOSAIC_LOG_INFO("WorkspaceModule", "Layout '{}' saved and made active", trimmed);
                                    }
                                    else
                                    {
                                        MOSAIC_LOG_ERROR("WorkspaceModule", "Failed to save layout '{}'", trimmed);
                                        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                                        if (windowService != nullptr)
                                        {
                                            windowService->showErrorMessage("Failed to save layout '" + trimmed + "'.", {"OK"});
                                        }
                                    }
                                }
                                else if (confirmResult == "Cancel")
                                {
                                    // Return to input dialog
                                    saveCurrentLayoutDialog();
                                }
                            });
                    }
                }
                else
                {
                    if (layoutManagerService->saveLayout(trimmed))
                    {
                        layoutManagerService->setCurrentActiveLayout(trimmed); // Make it active
                        MOSAIC_LOG_INFO("WorkspaceModule", "Layout '{}' saved and made active", trimmed);
                    }
                    else
                    {
                        MOSAIC_LOG_ERROR("WorkspaceModule", "Failed to save layout '{}'", trimmed);
                        auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                        if (windowService != nullptr)
                        {
                            windowService->showErrorMessage("Failed to save layout '" + trimmed + "'.", {"OK"});
                        }
                    }
                }
            });
    }
}
