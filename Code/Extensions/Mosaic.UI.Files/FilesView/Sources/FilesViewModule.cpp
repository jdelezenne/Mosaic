#include "FilesViewModule.hpp"
#include "FileService.hpp"
#include "FilesView.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/KeybindingProvider.hpp"
#include "Mosaic/UI/ViewProvider.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    String resolveViewId(CommandService& commandService, CommandArguments const& args)
    {
        CommandContext const& context = commandService.getCommandContext();
        if (commandService.hasCommandContext() && !context.isEmpty())
        {
            return context[0];
        }

        if (!args.isEmpty())
        {
            return args[0];
        }

        return String();
    }

    bool anyDirectorySelected(UI::IFileSystemView& view)
    {
        for (auto const& entry : view.getSelectedFiles())
        {
            String const& path = entry.path;
            if (path.isEmpty())
            {
                continue;
            }

            bool const isDirectory = view.getFileSystem()->isDirectory(path);
            if (isDirectory)
            {
                return true;
            }
        }

        return false;
    }

    bool anyRegularFileSelected(UI::IFileSystemView& view)
    {
        for (auto const& entry : view.getSelectedFiles())
        {
            String const& path = entry.path;
            if (path.isEmpty())
            {
                continue;
            }

            bool const isDirectory = view.getFileSystem()->isDirectory(path);
            if (!isDirectory)
            {
                return true;
            }
        }

        return false;
    }

    bool getSingleSelectedDirectoryPath(UI::IFileSystemView& view, String& outPath)
    {
        if (view.getSelectedFiles().getCount() != 1)
        {
            return false;
        }

        String const& path = view.getSelectedFiles()[0].path;
        bool const isDirectory = view.getSelectedFiles()[0].isDirectory();
        if (!path.isEmpty() && isDirectory)
        {
            outPath = path;
            return true;
        }

        return false;
    }

    bool hasAnySelectionInCurrentContext(CommandService& commandService)
    {
        CommandContext const& context = commandService.getCommandContext();
        if (context.getCount() != 1)
        {
            return false;
        }

        String const& viewId = context[0];
        if (viewId.isEmpty())
        {
            return false;
        }

        auto view = UI::getFileSystemView(viewId);
        if (view == nullptr)
        {
            return false;
        }

        return !view->getSelectedFiles().isEmpty();
    }

    bool isMixedSelection(UI::IFileSystemView& view)
    {
        return anyDirectorySelected(view) && anyRegularFileSelected(view);
    }

    bool containsOnlyFiles(UI::IFileSystemView& view)
    {
        return anyRegularFileSelected(view) && !anyDirectorySelected(view);
    }

    bool containsOnlyDirectories(UI::IFileSystemView& view)
    {
        return anyDirectorySelected(view) && !anyRegularFileSelected(view);
    }

    bool canOpenAsInCurrentContext(CommandService& commandService)
    {
        CommandContext const& context = commandService.getCommandContext();
        if (context.getCount() != 1)
        {
            return false;
        }

        String const& viewId = context[0];
        if (viewId.isEmpty())
        {
            return false;
        }

        auto view = UI::getFileSystemView(viewId);
        if (view == nullptr)
        {
            return false;
        }

        return containsOnlyFiles(*view);
    }

    void executeOpenAsForSelection(CommandService& commandService, String const& innerCommandId, CommandArguments const& args)
    {
        String const viewId = resolveViewId(commandService, args);
        if (viewId.isEmpty())
        {
            return;
        }

        auto view = UI::getFileSystemView(viewId);
        if (view == nullptr)
        {
            return;
        }

        for (auto const& entry : view->getSelectedFiles())
        {
            String const& path = entry.path;
            if (path.isEmpty())
            {
                continue;
            }

            bool const isDirectory = view->getFileSystem()->isDirectory(path);
            if (!isDirectory)
            {
                commandService.executeCommand(innerCommandId, {path});
            }
        }
    }

    bool FilesViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);
        MOSAIC_REQUIRE_SERVICE(commandService, CommandService);
        MOSAIC_REQUIRE_SERVICE(viewService, UI::ViewService);
        MOSAIC_REQUIRE_SERVICE(windowService, UI::IWindowService);

        UI::ToolViewInfo viewInfo{
            .id = "view->files",
            .title = "Files",
            .icon = "🗄️",
            .description = "Browse and manage files and folders",
            .closeAction = UI::CloseAction::Hide,
            .allowMultipleInstances = true,
            .createView = []()
            {
                return Mosaic::makeUnique<FilesView>();
            },
        };
        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);

        UI::KeybindingInfo keybinding{"views." + viewInfo.id, {UI::KeyCode::F3}, "Show Files"};
        providerService.registerProvider<UI::KeybindingProvider>(this, keybinding);

        Vector<CommandInfo> commands;
        Vector<CommandCategoryInfo> categories;

        CommandInfo openFilesView{
            .id = "view->open.files",
            .title = "Open File Browser",
            .category = "view",
            .icon = "📂",
            .handler = [&](CommandArguments const&)
            {
                String viewId = viewService.createView("view->files");

                if (!viewId.isEmpty())
                {
                    viewService.showView(viewId);
                    viewService.focusView(viewId);
                }
            },
        };
        commands.append(std::move(openFilesView));

        CommandInfo openFolderCommand{
            .id = "filesView.openFolder",
            .title = "Open",
            .category = "file",
            .icon = "📁",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                String dirPath;
                if (getSingleSelectedDirectoryPath(*view, dirPath))
                {
                    view->navigateToPath(dirPath);
                    viewService.focusView(viewId);
                }
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }
                String const& viewId = context[0];
                if (viewId.isEmpty())
                {
                    return false;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return false;
                }

                if (isMixedSelection(*view))
                {
                    return false;
                }

                String path;
                return getSingleSelectedDirectoryPath(*view, path);
            },
        };
        commands.append(std::move(openFolderCommand));

        CommandInfo openFileCommand{
            .id = "filesView.openFile",
            .title = "Open",
            .category = "file",
            .icon = "📄",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                for (auto const& entry : view->getSelectedFiles())
                {
                    String const& path = entry.path;

                    if (path.isEmpty())
                    {
                        continue;
                    }

                    bool const isDirectory = view->getFileSystem()->isDirectory(path);

                    if (!isDirectory)
                    {
                        commandService.executeCommand("file.open", {path});
                    }
                }
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                String const& viewId = context[0];
                if (viewId.isEmpty())
                {
                    return false;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return false;
                }

                if (isMixedSelection(*view))
                {
                    return false;
                }

                return containsOnlyFiles(*view);
            },
        };
        commands.append(std::move(openFileCommand));

        CommandInfo openFolderNewTabCommand{
            .id = "filesView.openInNewTab",
            .title = "Open in New Tab",
            .category = "file",
            .icon = "📁",
            .tooltip = "Open selected folder in a new Files tab",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                CommandContext const& context = commandService.getCommandContext();

                String viewId;
                if (commandService.hasCommandContext() && context.getCount() >= 1)
                {
                    viewId = context[0];
                }
                else if (args.getCount() >= 1)
                {
                    viewId = args[0];
                }

                if (viewId.isEmpty())
                {
                    return;
                }

                if (auto view = dynamic_cast<UI::IFileSystemView*>(viewService.getView(viewId)))
                {
                    auto const selected = view->getSelectedFiles();

                    if (selected.isEmpty())
                    {
                        return;
                    }

                    FileSystem* fileSystem = view->getFileSystem();
                    if (fileSystem == nullptr)
                    {
                        return;
                    }

                    for (auto const& entry : selected)
                    {
                        String const& path = entry.path;
                        if (path.isEmpty())
                        {
                            continue;
                        }

                        bool const isDirectory = fileSystem->isDirectory(path);
                        if (!isDirectory)
                        {
                            continue;
                        }

                        String const newViewId = viewService.createView("view->files");
                        if (newViewId.isEmpty())
                        {
                            continue;
                        }

                        if (auto newBase = viewService.getView(newViewId))
                        {
                            if (auto view = dynamic_cast<UI::IFileSystemView*>(newBase))
                            {
                                view->navigateToPath(path);
                                viewService.focusView(newViewId);
                            }
                        }
                    }
                }
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                String const& viewId = context[0];
                if (viewId.isEmpty())
                {
                    return false;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return false;
                }
                return containsOnlyDirectories(*view);
            },
        };
        commands.append(std::move(openFolderNewTabCommand));

        String textIcon;
        String binaryIcon;
        if (auto registry = commandService.getRegistry())
        {
            if (auto const command = registry->getCommand("document.openAs.text"))
            {
                textIcon = command->icon;
            }

            if (auto const command = registry->getCommand("document.openAs.binary"))
            {
                binaryIcon = command->icon;
            }
        }

        CommandInfo openAsTextCommand{
            .id = "fileView.openAs.text",
            .title = "Text",
            .category = "file",
            .icon = textIcon,
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                executeOpenAsForSelection(commandService, "document.openAs.text", args);
            },
            .visibleWhen = [&]()
            {
                return canOpenAsInCurrentContext(commandService);
            },
        };
        commands.append(std::move(openAsTextCommand));

        CommandInfo openAsBinaryCommand{
            .id = "fileView.openAs.binary",
            .title = "Binary",
            .category = "file",
            .icon = binaryIcon,
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                executeOpenAsForSelection(commandService, "document.openAs.binary", args);
            },
            .visibleWhen = [&]()
            {
                return canOpenAsInCurrentContext(commandService);
            },
        };
        commands.append(std::move(openAsBinaryCommand));

        String revealTitle;
        String terminalTitle;
        if (auto registry = commandService.getRegistry())
        {
            if (auto const command = registry->getCommand("file.revealInFileManager"))
            {
                revealTitle = command->title;
            }

            if (auto const command = registry->getCommand("file.openTerminal"))
            {
                terminalTitle = command->title;
            }
        }

        CommandInfo revealInFileManagerCommand{
            .id = "filesView.revealInFileManager",
            .title = revealTitle,
            .category = "platform",
            .icon = "$(browser)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                for (auto const& entry : view->getSelectedFiles())
                {
                    if (!entry.path.isEmpty())
                    {
                        commandService.executeCommand("file.revealInFileManager", {entry.path});
                    }
                }
            },
            .visibleWhen = [&]()
            {
                return hasAnySelectionInCurrentContext(commandService);
            },
        };
        commands.append(std::move(revealInFileManagerCommand));

        CommandInfo openTerminalCommand{
            .id = "filesView.openTerminal",
            .title = terminalTitle,
            .category = "platform",
            .icon = "$(terminal)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                // Deduplicate terminal targets by directory
                HashSet<String> uniqueDirs;
                auto const selected = view->getSelectedFiles();
                uniqueDirs.reserve(selected.getCount());
                for (auto const& entry : selected)
                {
                    String directoryPath;
                    bool const isDir = view->getFileSystem()->isDirectory(entry.path);
                    directoryPath = isDir ? entry.path : Path(entry.path).parentPath().string();

                    if (!directoryPath.isEmpty())
                    {
                        uniqueDirs.insert(directoryPath);
                    }
                }

                for (String const& dir : uniqueDirs)
                {
                    commandService.executeCommand("file.openTerminal", {dir});
                }
            },
            .visibleWhen = [&]()
            {
                return hasAnySelectionInCurrentContext(commandService);
            },
        };
        commands.append(std::move(openTerminalCommand));

        CommandInfo copyCommand{
            .id = "filesView.copy",
            .title = "Copy",
            .category = "file",
            .icon = "📋",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                CommandArguments out;
                for (auto const& entry : view->getSelectedFiles())
                {
                    if (!entry.path.isEmpty())
                    {
                        out.append(entry.path);
                    }
                }
                if (!out.isEmpty())
                {
                    commandService.executeCommand("file.copy", out);
                }
            },
            .visibleWhen = [&]()
            {
                return hasAnySelectionInCurrentContext(commandService);
            },
        };
        commands.append(std::move(copyCommand));

        CommandInfo copyPathCommand{
            .id = "filesView.copyPath",
            .title = "Copy Path",
            .category = "file",
            .icon = "$(copy)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                CommandArguments out;
                for (auto const& entry : view->getSelectedFiles())
                {
                    if (!entry.path.isEmpty())
                    {
                        out.append(entry.path);
                    }
                }

                if (!out.isEmpty())
                {
                    commandService.executeCommand("file.copyPath", out);
                }
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                auto view = UI::getFileSystemView(context[0]);
                if (view == nullptr)
                {
                    return false;
                }

                return !view->getSelectedFiles().isEmpty();
            },
        };
        commands.append(std::move(copyPathCommand));

        CommandInfo pasteCommand{
            .id = "filesView.paste",
            .title = "Paste",
            .category = "file",
            .icon = "📋",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                if (auto view = dynamic_cast<FilesView*>(viewService.getView(viewId)))
                {
                    if (view->canPaste())
                    {
                        view->pasteFiles();
                    }
                }
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                if (auto view = dynamic_cast<FilesView*>(viewService.getView(context[0])))
                {
                    return view->canPaste();
                }

                return false;
            },
        };
        commands.append(std::move(pasteCommand));

        CommandInfo newFolderCommand{
            .id = "filesView.newFolder",
            .title = "New Folder",
            .category = "file",
            .icon = "$(new-folder)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = dynamic_cast<FilesView*>(viewService.getView(viewId));
                if (view == nullptr)
                {
                    return;
                }

                // Only supported on platform file systems
                if (view->getFileSystemType() != FileSystemType::Platform)
                {
                    return;
                }

                String const baseDir = view->getCurrentPath();
                if (baseDir.isEmpty())
                {
                    return;
                }

                UI::InputBoxOptions options{
                    .title = "New Folder",
                    .prompt = "Folder name:",
                    .value = "Untitled Folder",
                    .modal = true,
                };

                auto thenable = windowService.showInputBox(options);
                if (!thenable)
                {
                    return;
                }

                thenable->onResolve(
                    [view, baseDir](String const& folderName)
                    {
                        if (folderName.isEmpty())
                        {
                            return;
                        }

                        Path target = Path(baseDir) / folderName;

                        // Resolve collisions by appending a numeric suffix
                        Path finalTarget = target;
                        int counter = 1;
                        while (FileUtilities::exists(finalTarget))
                        {
                            String newName = target.stem() + " (" + StringUtilities::toString(counter) + ")";
                            finalTarget = target.parentPath() / newName;
                            ++counter;
                        }

                        FileUtilities::createDirectories(finalTarget);
                        view->refresh();
                    });
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                auto filesView = dynamic_cast<FilesView*>(viewService.getView(context[0]));
                if (filesView == nullptr)
                {
                    return false;
                }

                return filesView->getFileSystemType() == FileSystemType::Platform;
            },
        };
        commands.append(std::move(newFolderCommand));

        CommandInfo renameUiCommand{
            .id = "filesView.rename",
            .title = "Rename...",
            .category = "file",
            .icon = "$(edit)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                auto selected = view->getSelectedFiles();
                if (selected.getCount() != 1)
                {
                    return;
                }

                String const& path = selected[0].path;
                if (path.isEmpty())
                {
                    return;
                }

                UI::InputBoxOptions options{
                    .title = "Rename",
                    .prompt = "New name:",
                    .value = Path(path).filename(),
                    .modal = true,
                };

                auto thenable = windowService.showInputBox(options);

                if (!thenable)
                {
                    return;
                }

                thenable->onResolve(
                    [&commandService, path](String const& newName)
                    {
                        if (!newName.isEmpty())
                        {
                            const_cast<CommandService&>(commandService).executeCommand("file.rename", {path, newName});
                            const_cast<CommandService&>(commandService).executeCommand("view.refresh");
                        }
                    });
            },
            .visibleWhen = [&]()
            {
                CommandContext const& context = commandService.getCommandContext();
                if (context.getCount() != 1)
                {
                    return false;
                }

                auto view = UI::getFileSystemView(context[0]);
                if (view == nullptr)
                {
                    return false;
                }

                return view->getSelectedFiles().getCount() == 1;
            },
        };
        commands.append(std::move(renameUiCommand));

        CommandInfo deleteUiCommand{
            .id = "filesView.delete",
            .title = "Delete",
            .category = "file",
            .icon = "$(trash)",
            .hidden = true,
            .handler = [&](CommandArguments const& args)
            {
                String const viewId = resolveViewId(commandService, args);
                if (viewId.isEmpty())
                {
                    return;
                }

                auto view = UI::getFileSystemView(viewId);
                if (view == nullptr)
                {
                    return;
                }

                auto selected = view->getSelectedFiles();
                if (selected.isEmpty())
                {
                    return;
                }

                size_t const count = selected.getCount();
                String const message = count == 1 ? ("Move '" + selected[0].name + "' to Trash?") : ("Move " + StringUtilities::toString(count) + " items to Trash?");

                auto thenable = windowService.showWarningMessage(message, {"Cancel", "Move to Trash"});
                if (!thenable)
                {
                    return;
                }

                thenable->onResolve(
                    [&commandService, selected](String const& choice)
                    {
                        if (choice == "Move to Trash")
                        {
                            CommandArguments out;
                            for (auto const& e : selected)
                            {
                                if (!e.path.isEmpty())
                                {
                                    out.append(e.path);
                                }
                            }

                            if (!out.isEmpty())
                            {
                                const_cast<CommandService&>(commandService).executeCommand("file.delete", out);
                                const_cast<CommandService&>(commandService).executeCommand("view.refresh");
                            }
                        }
                    });
            },
            .visibleWhen = [&]()
            {
                return hasAnySelectionInCurrentContext(commandService);
            },
        };
        commands.append(std::move(deleteUiCommand));

        auto provider = Mosaic::makeUnique<CommandProvider>(std::move(commands), std::move(categories));
        providerService.registerProvider(this, std::move(provider));

        return true;
    }

    void FilesViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::FilesViewModule, FilesViewModule)
