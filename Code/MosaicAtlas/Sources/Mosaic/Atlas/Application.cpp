#include "Mosaic/Atlas/Application.hpp"
#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"

namespace Mosaic::Atlas
{
    namespace
    {
        ExtensionService::BuiltInExtension builtIn(String const& name, bool required = true)
        {
            return ExtensionService::BuiltInExtension{.id = name, .name = name, .required = required};
        }
    }

    Application::Application()
    {
        Mosaic::Logging::Logger::get().addTarget(
            std::make_shared<Mosaic::Logging::ConsoleLogTarget>());
    }

    Application::~Application()
    {
        finalize();
    }

    Vector<ExtensionService::BuiltInExtension> Application::getBuiltInExtensions() const
    {
        // Core Atlas shell + file browser. Closed set: builtins may only depend on builtins.
        // Mosaic.UI.Files -> Mosaic.Files -> Mosaic.UI.Text, Mosaic.UI.Binary
        return {
            builtIn("Mosaic.UI.Extensions"),
            builtIn("Mosaic.UI.Settings"),
            builtIn("Mosaic.UI.Log"),
            builtIn("Mosaic.UI.Files"),
            builtIn("Mosaic.Files"),
            builtIn("Mosaic.UI.Text"),
            builtIn("Mosaic.UI.Binary"),
        };
    }

    bool Application::onInitializing()
    {
        SettingsService* settingsService = MOSAIC_SERVICE(SettingsService);
        ExtensionService* extensionService = MOSAIC_SERVICE(ExtensionService);

        ServiceContainer::get().registerService<MarketplaceService>(settingsService, extensionService);

        return true;
    }
}
