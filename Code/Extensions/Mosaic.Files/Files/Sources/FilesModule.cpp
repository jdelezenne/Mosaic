#include "FilesModule.hpp"

#include "Mosaic/Commands/CommandArguments.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileStream.hpp"

#include <filesystem>

namespace Mosaic
{
    bool FilesModule::initialize()
    {
        Vector<CommandInfo> commands;
        Vector<CommandCategoryInfo> categories;

        categories.append({
            .id = "file",
            .title = "File",
            .icon = "📁",
        });

#if defined(MOSAIC_PLATFORM_WINDOWS)
        String revealTitle = "Reveal in Explorer";
#elif defined(MOSAIC_PLATFORM_MACOS)
        String revealTitle = "Reveal in Finder";
#else
        String revealTitle = "Reveal in File Manager";
#endif

        CommandInfo revealInFileManager{
            .id = "file.revealInFileManager",
            .title = revealTitle,
            .category = "file",
            .icon = "$(browser)",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }
                auto* systemService = MOSAIC_SERVICE(SystemService);

                systemService->showInFileExplorer(args[0]);
            },
        };
        commands.append(std::move(revealInFileManager));

        CommandInfo openTerminal{
            .id = "file.openTerminal",
            .title = "Open in Terminal",
            .category = "file",
            .icon = "$(terminal)",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }
                auto* systemService = MOSAIC_SERVICE(SystemService);

                systemService->openTerminalAt(args[0]);
            },
        };
        commands.append(std::move(openTerminal));

        CommandInfo copy{
            .id = "file.copy",
            .title = "Copy Files",
            .category = "file",
            .icon = "📋",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                auto* systemService = MOSAIC_SERVICE(SystemService);

                Vector<String> filePaths;
                for (String const& file : args)
                {
                    filePaths.append(file);
                }

                systemService->copyFilesToClipboard(filePaths);
            },
        };
        commands.append(std::move(copy));

        CommandInfo copyPath{
            .id = "file.copyPath",
            .title = "Copy Path",
            .category = "file",
            .icon = "$(copy)",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }

                String combined;
                combined.reserve(256);
                for (String const& path : args)
                {
                    if (path.isEmpty())
                    {
                        continue;
                    }

                    if (!combined.isEmpty())
                    {
                        combined += '\n';
                    }
                    combined += path;
                }

                if (!combined.isEmpty())
                {
                    MOSAIC_REQUIRE_SERVICE(systemService, SystemService);
                    systemService.copyToClipboard(combined);
                }
            },
        };
        commands.append(std::move(copyPath));

        CommandInfo renameCommand{
            .id = "file.rename",
            .title = "Rename",
            .category = "file",
            .icon = "$(edit)",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.getCount() < 2)
                {
                    return;
                }
                String const& sourcePath = args[0];
                String const& newName = args[1];
                if (sourcePath.isEmpty() || newName.isEmpty())
                {
                    return;
                }
                Path const src(sourcePath);
                Path const dst = src.parentPath() / newName;
                if (src != dst)
                {
                    FileUtilities::rename(src, dst);
                }
            },
        };
        commands.append(std::move(renameCommand));

        CommandInfo deleteCommand{
            .id = "file.delete",
            .title = "Delete",
            .category = "file",
            .icon = "$(trash)",
            .argumentRequirement = ArgumentRequirement::Required,
            .handler = [](CommandArguments const& args)
            {
                if (args.isEmpty())
                {
                    return;
                }
                auto* systemService = MOSAIC_SERVICE(SystemService);

                for (String const& path : args)
                {
                    if (!path.isEmpty())
                    {
                        systemService->moveToTrash(path);
                    }
                }
            },
        };
        commands.append(std::move(deleteCommand));

        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);
        auto provider = Mosaic::makeUnique<CommandProvider>(std::move(commands), std::move(categories));
        providerService.registerProvider(this, std::move(provider));

        return true;
    }

    void FilesModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::FilesModule, FilesModule)
