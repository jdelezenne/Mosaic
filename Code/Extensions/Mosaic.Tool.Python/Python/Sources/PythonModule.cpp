#include "PythonModule.hpp"
#include "PythonRuntime.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <filesystem>

namespace Mosaic
{
    namespace
    {
        std::unique_ptr<PythonRuntime> gRuntime;
    }

    bool PythonModule::initialize()
    {
        MOSAIC_LOG_INFO("Python", "Initializing Python module");

        gRuntime = std::make_unique<PythonRuntime>();
        if (!gRuntime->initialize())
        {
            return false;
        }

        ServiceContainer::get().registerServiceRaw<PythonRuntime>(gRuntime.get());

        // Register sample command to test Python bridge
        if (auto* providerService = tryGetService<ProviderService>())
        {
            using Mosaic::ArgumentRequirement;
            using Mosaic::CommandCategoryInfo;
            using Mosaic::CommandInfo;

            Vector<CommandCategoryInfo> categories;
            categories.append(CommandCategoryInfo{
                .id = "python",
                .title = "Python",
                .icon = "🐍",
            });

            Vector<CommandInfo> commands;
            commands.append(CommandInfo{
                .id = "python.sample",
                .title = "Run Python Sample",
                .category = "python",
                .icon = "▶️",
                .tooltip = "Execute sample Python scripts in this extension",
                .paletteTitle = "Run Python Sample",
                .hidden = false,
                .argumentRequirement = ArgumentRequirement::None,
                .handler = [](CommandArguments const&)
                {
                    // Resolve from executable Extensions dir; ExtensionService helper is private, so use SystemService
                    if (auto* systemService = tryGetService<SystemService>())
                    {
                        Path contentDir = Path(systemService->getExecutableDirectory()) / "Extensions" / "Mosaic.Tool.Python" / "content";
                        if (FileUtilities::exists(contentDir) && FileUtilities::isDirectory(contentDir))
                        {
                            if (gRuntime != nullptr)
                            {
                                gRuntime->executeScriptsIn(contentDir.string());
                            }
                        }
                    }
                },
            });

            auto commandProvider = std::make_unique<CommandProvider>(std::move(commands), std::move(categories));
            providerService->registerProvider(this, std::move(commandProvider));
        }

        MOSAIC_LOG_INFO("Python", "Python module initialized");
        return true;
    }

    void PythonModule::finalize()
    {
        MOSAIC_LOG_INFO("Python", "Finalizing Python module");
        if (gRuntime != nullptr)
        {
            ServiceContainer::get().unregisterService<PythonRuntime>();
            gRuntime->finalize();
            gRuntime.reset();
        }
    }
}

MOSAIC_MODULE(Mosaic::PythonModule, PythonModule)
