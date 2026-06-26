#include "Mosaic/Shell/Application.hpp"
#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"

namespace Mosaic::Shell
{
    Application::Application()
    {
        Mosaic::Logging::Logger::get().addTarget(
            std::make_shared<Mosaic::Logging::ConsoleLogTarget>());
    }

    Application::~Application()
    {
        finalize();
    }

    bool Application::onInitializing()
    {
        SettingsService* settingsService = MOSAIC_SERVICE(SettingsService);
        ExtensionService* extensionService = MOSAIC_SERVICE(ExtensionService);

        ServiceContainer::get().registerService<MarketplaceService>(settingsService, extensionService);

        MOSAIC_LOG_INFO("Application", "NavigationService initialized successfully");

        // MOSAIC_ASSERT(false, "Application", "This is a test! {}", 42);

        return true;
    }
}
