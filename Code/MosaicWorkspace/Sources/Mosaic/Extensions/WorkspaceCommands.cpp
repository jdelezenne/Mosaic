#include "Mosaic/Extensions/WorkspaceModule.hpp"

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/DataProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/Layout/LayoutManagerService.hpp"
#include "Mosaic/UI/MainWindow.hpp"

namespace Mosaic
{
    void WorkspaceModule::initializeCommands()
    {
        auto providerService = MOSAIC_SERVICE(ProviderService);

        Vector<CommandInfo> commands;
        Vector<CommandCategoryInfo> commandCategories;

        // Command categories
        commandCategories.append({
            .id = "extensions",
            .title = "Extensions",
            .icon = "$(extensions)",
        });

        // Windows category
        commandCategories.append({
            .id = "window",
            .title = "Window",
            .icon = "🪟",
        });

        // File commands
        commands.append({
            .id = "application.exit",
            .title = "Exit",
            .category = "file",
            .icon = "$(chrome-close)",
            .tooltip = "Exit the application",
            .paletteTitle = "Exit Application",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onApplicationExit();
            },
        });

        // Edit commands
        commands.append({
            .id = "edit.copy",
            .title = "Copy",
            .category = "edit",
            .icon = "$(copy)",
            .tooltip = "Copy selection to clipboard",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onEditCopy();
            },
        });

        commands.append({
            .id = "edit.paste",
            .title = "Paste",
            .category = "edit",
            .icon = "$(copy)",
            .tooltip = "Paste from clipboard",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onEditPaste();
            },
        });

        commands.append({
            .id = "document.close.current",
            .title = "Close Document",
            .category = "view",
            .icon = "$(close)",
            .tooltip = "Close the current document",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                    viewService->closeCurrentDocument();
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto focused = viewService->getFocusedView();
                return focused != nullptr && focused->getCategory() == UI::ViewCategory::Document;
            },
        });

        commands.append({
            .id = "document.close.all",
            .title = "Close All Documents",
            .category = "view",
            .icon = "🗑️",
            .tooltip = "Close all open documents",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                    viewService->closeAllDocuments();
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto views = viewService->getAllViews();
                return !views.isEmpty();
            },
        });

        commands.append({
            .id = "view.close.current",
            .title = "Close View",
            .category = "view",
            .icon = "$(close)",
            .tooltip = "Close the current view",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                    viewService->closeCurrentView();
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                return !viewService->getFocusedViewId().isEmpty();
            },
        });

        commands.append({
            .id = "view.close.all",
            .title = "Close All Views",
            .category = "view",
            .icon = "🗑️",
            .tooltip = "Close all views",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                    viewService->closeAllViews();
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto views = viewService->getAllViews();
                return !views.isEmpty();
            },
        });

        commands.append({
            .id = "layout.reset",
            .title = "Reset Layout",
            .category = "layout",
            .icon = "$(refresh)",
            .tooltip = "Reset the view layout to default positions, or to last saved layout if available",
            .handler = [this](CommandArguments const&)
            {
                // Smart reset behavior:
                // - If we have an active layout that exists, reload it
                // - If we're in undefined state (no active layout), use default reset
                // - If no saved layouts exist, use default reset
                if (layoutManagerService)
                {
                    bool hasActiveLayout = !layoutManagerService->isUndefinedState();
                    String activeLayoutName = layoutManagerService->getCurrentActiveLayoutName();

                    if (hasActiveLayout && layoutManagerService->hasLayout(activeLayoutName))
                    {
                        // We have an active layout and it exists, reload it
                        if (layoutManagerService->loadLayout(activeLayoutName))
                        {
                            MOSAIC_LOG_INFO("WorkspaceModule", "Reset to active layout '{}'", activeLayoutName);
                        }
                        else
                        {
                            MOSAIC_LOG_ERROR("WorkspaceModule", "Failed to reset to active layout '{}', using default reset", activeLayoutName);
                            auto viewService = MOSAIC_SERVICE(UI::ViewService);

                            if (viewService)
                                viewService->resetDockingLayout();
                        }
                    }
                    else
                    {
                        // Either undefined state or active layout was deleted, use default reset
                        MOSAIC_LOG_INFO("WorkspaceModule", "No active layout or active layout deleted, using default reset");
                        auto viewService = MOSAIC_SERVICE(UI::ViewService);
                        if (viewService)
                            viewService->resetDockingLayout();
                    }
                }
                else
                {
                    // No layout service, use default reset
                    auto viewService = MOSAIC_SERVICE(UI::ViewService);

                    if (viewService)
                        viewService->resetDockingLayout();
                }
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto views = viewService->getAllViews();
                return !views.isEmpty();
            },
        });

        commands.append({.id = "layout.save",
                         .title = "Save Layout",
                         .category = "layout",
                         .icon = "💾",
                         .tooltip = "Save the current workspace layout",
                         .handler = [this](CommandArguments const&)
                         {
                             if (layoutManagerService->isUndefinedState())
                             {
                                 // No active layout, ask for a new name
                                 saveCurrentLayoutDialog();
                             }
                             else
                             {
                                 // Save to the current active layout
                                 String activeLayoutName = layoutManagerService->getCurrentActiveLayoutName();
                                 if (layoutManagerService->saveLayout(activeLayoutName))
                                 {
                                     MOSAIC_LOG_INFO("WorkspaceModule", "Saved to active layout '{}'", activeLayoutName);
                                 }
                                 else
                                 {
                                     MOSAIC_LOG_ERROR("WorkspaceModule", "Failed to save to active layout '{}'", activeLayoutName);
                                     auto windowService = MOSAIC_SERVICE(UI::IWindowService);
                                     if (windowService)
                                     {
                                         windowService->showErrorMessage("Failed to save to active layout '" + activeLayoutName + "'.", {"OK"});
                                     }
                                 }
                             }
                         }});

        commands.append({.id = "layout.manage",
                         .title = "Manage Layouts",
                         .category = "layout",
                         .icon = "⚙️",
                         .tooltip = "Open the layout management dialog",
                         .handler = [this](CommandArguments const&)
                         {
                             showLayoutManagerDialog();
                         }});

        // Single parameterized command to focus a view by id (used by Windows menu)
        commands.append({
            .id = "window.focus",
            .title = "Focus Window",
            .category = "window",
            .icon = "",
            .tooltip = "Focus a view by ID",
            .hidden = true,
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                {
                    viewService->focusView(args[0]);
                }
            },
        });

        commands.append({
            .id = "view.reset",
            .title = "Reset Layout",
            .category = "view",
            .icon = "$(refresh)",
            .tooltip = "Reset the view layout",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                    viewService->resetDockingLayout();
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto views = viewService->getAllViews();
                return !views.isEmpty();
            },
        });

        commands.append({
            .id = "view.fullscreen.enter",
            .title = "Enter Full Screen",
            .category = "view",
            .icon = "🔲",
            .tooltip = "Enter fullscreen mode",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                if (systemService)
                {
                    if (systemService->enterFullScreen())
                    {
                        MOSAIC_LOG_INFO("Commands", "Entered fullscreen mode successfully");
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Commands", "Failed to enter fullscreen mode");
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("Commands", "SystemService not available for fullscreen");
                }
            },
            .visibleWhen = []()
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                return systemService && !systemService->isFullScreen();
            },
        });

        commands.append({
            .id = "view.zen.group.enter",
            .title = "Enter Zen Mode",
            .category = "view",
            .icon = "🧘",
            .tooltip = "Hide other tabs and go fullscreen",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                {
                    viewService->enterZenMode();
                }
                if (systemService && !systemService->isFullScreen())
                {
                    (void)systemService->enterFullScreen();
                }
            },
            .visibleWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                return viewService && !viewService->isZenMode();
            },
        });

        commands.append({
            .id = "view.zen.group.exit",
            .title = "Exit Zen Mode",
            .category = "view",
            .icon = "🧘",
            .tooltip = "Show all tabs and exit fullscreen",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (viewService)
                {
                    viewService->exitZenMode();
                }
                if (systemService && systemService->isFullScreen())
                {
                    (void)systemService->exitFullScreen();
                }
            },
            .visibleWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                return viewService && viewService->isZenMode();
            },
        });

        commands.append({
            .id = "view.fullscreen.exit",
            .title = "Exit Full Screen",
            .category = "view",
            .icon = "🔳",
            .tooltip = "Exit fullscreen mode",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                if (systemService)
                {
                    if (systemService->exitFullScreen())
                    {
                        MOSAIC_LOG_INFO("Commands", "Exited fullscreen mode successfully");
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Commands", "Failed to exit fullscreen mode");
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("Commands", "SystemService not available for fullscreen");
                }
            },
            .visibleWhen = []()
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                return systemService && systemService->isFullScreen();
            },
        });

        commands.append({
            .id = "view.fullscreen.toggle",
            .title = "Toggle Full Screen",
            .category = "view",
            .icon = "🖥️",
            .tooltip = "Toggle fullscreen mode",
            .handler = [](CommandArguments const&)
            {
                auto systemService = MOSAIC_SERVICE(SystemService);
                if (systemService)
                {
                    (void)systemService->toggleFullScreen();
                }
            },
        });

        // Navigation commands
        commands.append({
            .id = "navigation.back",
            .title = "Navigate Back",
            .category = "navigation",
            .icon = "$(arrow-left)",
            .tooltip = "Navigate to previous location",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onNavigateBack();
            },
            .enabledWhen = [mainWindow = this->mainWindow]()
            {
                return mainWindow ? mainWindow->onCanNavigateBack() : false;
            },
        });

        commands.append({
            .id = "navigation.forward",
            .title = "Navigate Forward",
            .category = "navigation",
            .icon = "$(arrow-right)",
            .tooltip = "Navigate to next location",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onNavigateForward();
            },
            .enabledWhen = [mainWindow = this->mainWindow]()
            {
                return mainWindow ? mainWindow->onCanNavigateForward() : false;
            },
        });

        // Notification commands
        commands.append({
            .id = "notification.openPanel",
            .title = "Open Notifications",
            .category = "notification",
            .icon = "🔔",
            .tooltip = "Open notification panel",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onNotificationPanelOpen();
            },
        });

        commands.append({
            .id = "notification.closePanel",
            .title = "Close Notifications",
            .category = "notification",
            .icon = "🔕",
            .tooltip = "Close notification panel",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onNotificationPanelClose();
            },
        });

        // Command palette
        commands.append({
            .id = "palette.open",
            .title = "Command Palette",
            .category = "application",
            .icon = "🔎",
            .tooltip = "Open command palette",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onOpenCommandPalette();
            },
        });

        // View commands
        commands.append({
            .id = "view.refresh",
            .title = "Refresh",
            .category = "view",
            .icon = "$(refresh)",
            .tooltip = "Refresh the focused view",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onViewRefresh();
            },
        });

        commands.append({
            .id = "view.search",
            .title = "Search in View",
            .category = "view",
            .icon = "$(search)",
            .tooltip = "Focus the search box in the active view",
            .handler = [](CommandArguments const&)
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return;
                auto view = viewService->getFocusedView();
                if (view != nullptr)
                {
                    view->focusSearchBox();
                }
            },
            .enabledWhen = []()
            {
                auto viewService = MOSAIC_SERVICE(UI::ViewService);
                if (!viewService)
                    return false;
                auto view = viewService->getFocusedView();
                return view != nullptr && view->hasSearchBox();
            },
        });

        // Help commands
        commands.append({
            .id = "application.keybindings",
            .title = "Keyboard Shortcuts",
            .category = "help",
            .icon = "$(keyboard)",
            .tooltip = "Show keyboard shortcuts",
            .hidden = true,
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onShowKeybindings();
            },
        });

        commands.append({
            .id = "application.about",
            .title = "About",
            .category = "help",
            .icon = "$(info)",
            .tooltip = "About this application",
            .handler = [mainWindow = this->mainWindow](CommandArguments const&)
            {
                mainWindow->onApplicationAbout();
            },
        });

        auto commandProvider = std::make_unique<CommandProvider>(std::move(commands), std::move(commandCategories));
        providerService->registerProvider(this, std::move(commandProvider));

        // 1b. Contribute Keybindings - Default keyboard shortcuts for commands
        Vector<UI::KeybindingInfo> keybindings;
        {
            keybindings.append({
                "file.openFileDialog",
                {UI::KeyCode::O, UI::PrimaryModifier},
                "Open file",
                "Workspace",
            });

            keybindings.append({
                "application.exit",
                {UI::KeyCode::Q, UI::PrimaryModifier},
                "Quit application",
                "Workspace",
            });

            keybindings.append({
                "edit.copy",
                {UI::KeyCode::C, UI::PrimaryModifier},
                "Copy selection",
                "Workspace",
            });

            keybindings.append({
                "edit.paste",
                {UI::KeyCode::V, UI::PrimaryModifier},
                "Paste from clipboard",
                "Workspace",
            });

            keybindings.append({
                "palette.open",
                {UI::KeyCode::P, UI::PrimaryModifier},
                "Open command palette",
                "Workspace",
            });

            keybindings.append({
                "application.keybindings",
                {UI::KeyCode::K, UI::PrimaryModifier | Mod::Shift},
                "Show keyboard shortcuts",
                "Workspace",
            });

            keybindings.append({
                "view.search",
                {UI::KeyCode::F, UI::PrimaryModifier},
                "Focus search in view",
                "Workspace",
            });

            keybindings.append({
                "view.refresh",
                {UI::KeyCode::F5, 0},
                "Refresh focused view",
                "Workspace",
            });

            keybindings.append({
                "navigation.back",
                {UI::KeyCode::Left, Mod::Alt},
                "Navigate back",
                "Workspace",
            });

            keybindings.append({
                "navigation.forward",
                {UI::KeyCode::Right, Mod::Alt},
                "Navigate forward",
                "Workspace",
            });

            keybindings.append({
                "document.close.current",
                {UI::KeyCode::F4, UI::PrimaryModifier},
                "Close current view",
                "Workspace",
            });

            keybindings.append({
                "document.close.all",
                {UI::KeyCode::F4, UI::PrimaryModifier | Mod::Shift},
                "Close all views",
                "Workspace",
            });

            keybindings.append({
                "view.reset",
                {UI::KeyCode::R, UI::PrimaryModifier | Mod::Shift},
                "Reset view layout",
                "Workspace",
            });

            // Layout commands with standard shortcuts
            keybindings.append({
                "view.close.current",
                {UI::KeyCode::W, UI::PrimaryModifier},
                "Close view",
                "Workspace",
            });

            keybindings.append({
                "view.close.all",
                {UI::KeyCode::W, UI::PrimaryModifier | Mod::Shift},
                "Close all views",
                "Workspace",
            });

            keybindings.append({
                "views.tool.extensions",
                {UI::KeyCode::F10},
                "Show extensions",
                "Workspace",
            });
        }

        auto keybindingProvider = std::make_unique<UI::KeybindingProvider>(std::move(keybindings));
        providerService->registerProvider(this, std::move(keybindingProvider));
    }
}
