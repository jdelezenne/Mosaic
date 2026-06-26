#include "Mosaic/Application.hpp"
#include "Mosaic/BuiltinProviders.hpp"
#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/FileLogTarget.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/CategoryOrder.hpp"
#include "Mosaic/Graphics/AmbientVisualService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/LogService.hpp"
#include "Mosaic/Services/LogServiceTarget.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
// #include "Mosaic/Storage/DefaultDataAccessService.hpp"
#include "Mosaic/UI/Platform/Platform.hpp"
#include "Mosaic/UI/SettingOrder.hpp"

#include "Mosaic/UI/WindowService.hpp"

#include <cctype>
#include <cstring>
#include <filesystem>

namespace Mosaic
{
    Application::Application()
        : serviceContext(serviceContainer)
    {
    }

    Application::~Application()
    {
        finalize();
    }

    bool Application::initialize()
    {
        if (initialized)
        {
            return true;
        }

        MOSAIC_LOG_DEBUG("Application", "Initializing system service...");
        if (!initializeSystemService())
        {
            MOSAIC_LOG_ERROR("Application", "System service initialization failed");
            return false;
        }

        MOSAIC_LOG_DEBUG("Application", "Initializing logging service...");
        if (!initializeLogService())
        {
            MOSAIC_LOG_ERROR("Application", "Log service initialization failed");
            return false;
        }

        MOSAIC_LOG_INFO("Application", "Starting Mosaic application initialization...");

        // Early load of settings service to check splash window preference
        auto settingsServicePtr = std::make_unique<SettingsService>("Mosaic");
        settingsService = settingsServicePtr.get();
        serviceContainer.registerService(std::move(settingsServicePtr));

        // Register splash window setting before loading
        settingsService->registerSetting("ui/showSplashWindow", true);

        settingsService->load();

        // Get splash window preference early
        bool enableSplashWindow = settingsService->get<bool>("ui/showSplashWindow");

        mainWindow = std::make_unique<UI::MainWindow>(enableSplashWindow);
        if (!mainWindow->initialize1())
        {
            MOSAIC_LOG_ERROR("Application", "Failed to initialize main window");
            return false;
        }

        // Initialize splash progress (won't render yet, just stores initial state)
        mainWindow->updateSplashProgress(0.05f, "Starting initialization...");

        if (!UI::Platform::initialize())
        {
            MOSAIC_LOG_ERROR("Application", "Platform initialization failed");
            return false;
        }

        auto extensionServicePtr = std::make_unique<ExtensionService>();
        extensionService = extensionServicePtr.get();
        serviceContainer.registerService(std::move(extensionServicePtr));

        MOSAIC_LOG_DEBUG("Application", "Settings service already initialized");
        mainWindow->updateSplashProgress(0.50f, "Settings loaded...");

        String const settingsPath = settingsService->getFilePath();
        MOSAIC_LOG_DEBUG("Settings", "Settings file path: {}", settingsPath);
        MOSAIC_LOG_INFO("Settings", "Settings service ready");

        if (!applyLogSettings())
        {
            return false;
        }

        // Register WindowService
        auto windowService = std::make_unique<UI::WindowService>();
        serviceContainer.registerService<UI::IWindowService>(std::move(windowService));

        // Register HistoryService and load persisted recents from view settings store
        auto historyServicePtr = std::make_unique<HistoryService>();
        auto* historyService = historyServicePtr.get();
        serviceContainer.registerService(std::move(historyServicePtr));
        if (auto* vss = serviceContainer.getService<ViewSettingsService>())
        {
            if (auto* ss = vss->getStore())
            {
                historyService->loadSettings(ss);
            }
        }

        if (!mainWindow->initialize2())
        {
            MOSAIC_LOG_ERROR("Application", "Failed to initialize main window");
            return false;
        }

        mainWindow->updateSplashProgress(0.70f, "Initializing extension service...");
        if (!initializeExtensionService())
        {
            return false;
        }

        registerBuiltinProviders();
        registerExtensionSettings();

        // Register UI-related settings from MainWindow
        mainWindow->registerSettings();

        mainWindow->updateSplashProgress(0.80f, "Loading extensions...");

        auto* extensions = serviceContainer.getService<ExtensionService>();
        if (extensions != nullptr)
        {
            extensions->loadEnabledExtensions();
        }

        loadSettings();

        MOSAIC_LOG_INFO("Application", "✅ Mosaic application initialization completed successfully!");
        MOSAIC_LOG_DEBUG("Application", "All services initialized and ready");

        initialized = true;
        return true;
    }

    void Application::run()
    {
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");

        mainWindow->run();
    }

    void Application::finalize()
    {
        if (!initialized)
        {
            return;
        }

        MOSAIC_LOG_INFO("Application", "Beginning Mosaic application shutdown...");
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");

        mainWindow->finalize();

        MOSAIC_LOG_DEBUG("Application", "Saving application settings...");
        saveSettings();

        mainWindow->finalize();

        MOSAIC_LOG_INFO("Application", "Mosaic application shutdown complete");

        // Clear logger targets before destroying services to prevent dangling pointer access
        Logging::Logger::get().clearTargets();

        serviceContainer.removeAll();

        UI::Platform::finalize();

        initialized = false;
    }

    bool Application::initializeSystemService()
    {
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");

        auto systemServicePtr = SystemService::make();

        if (systemServicePtr == nullptr)
        {
            MOSAIC_LOG_ERROR("SystemService", "Failed to create platform-specific system service");
            return false;
        }

        systemService = systemServicePtr.get();
        serviceContainer.registerServiceAs<SystemService>(std::move(systemServicePtr));

        MOSAIC_LOG_INFO("SystemService", "System service initialized successfully");
        return true;
    }

    bool Application::initializeExtensionService()
    {
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");

        MOSAIC_LOG_DEBUG("Extensions", "Initializing extension service and loading extensions...");
        if (!extensionService->initialize())
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to initialize extension service - extension loading failed");
            return false;
        }

#if 0
        auto dataAccessService = std::make_unique<DefaultDataAccessService>(extensionService);
        serviceContainer.registerService(std::move(dataAccessService));
#endif

        // Register MarketplaceService
        auto marketplaceService = std::make_unique<MarketplaceService>(settingsService, extensionService);
        serviceContainer.registerService(std::move(marketplaceService));

        MOSAIC_LOG_INFO("Extensions", "Extension service initialized successfully");

        return true;
    }

    bool Application::initializeLogService()
    {
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");

        auto logService = std::make_unique<LogService>();

        logService->setMinimumLevel(Logging::Level::Info);
        logService->setMaximumEntries(10000);

        auto logServiceTarget = std::make_shared<Logging::LogServiceTarget>(logService.get());
        Logging::Logger::get().addTarget(logServiceTarget);

        /*String const appDataDir = systemService->getAppDataDirectory("Mosaic");
        std::filesystem::path logFilePath = std::filesystem::path(appDataDir) / "Mosaic.log";

        try
        {
            auto fileLogTarget = std::make_shared<Logging::FileLogTarget>(logFilePath);
            Logging::Logger::get().addTarget(fileLogTarget);
            MOSAIC_LOG_INFO("Application", "File logging initialized: {}", logFilePath.string());
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Application", "Failed to initialize file logging: {}", e.what());
        }*/

        // Register service
        serviceContainer.registerService(std::move(logService));
        return true;
    }

    void Application::registerBuiltinProviders()
    {
        MOSAIC_DEBUG_FUNCTION_ENTRY("Application");
        MOSAIC_LOG_DEBUG("Providers", "Registering built-in view providers...");

        ViewRegistry& registry = MOSAIC_SERVICE(ViewService)->getRegistry();

#if 0
        auto settingsProvider = std::make_unique<SettingsViewProvider>(this, settingsService, extensionService);
        registry.registerProvider(std::move(settingsProvider));
#endif

        mainWindow->registerBuiltinProviders();
    }

    void Application::setSettings(ApplicationSettings const& value)
    {
        settings = value;
    }

    void Application::loadSettings()
    {
        settings = ApplicationSettings{};

        settings.recentPaths = settingsService->get<Vector<String>>("history/recentPaths");
        settings.bookmarks = settingsService->get<Vector<String>>("history/bookmarks");

        mainWindow->loadSettings();
    }

    void Application::saveSettings()
    {
        mainWindow->saveSettings();

        settingsService->set<Vector<String>>("history/recentPaths", settings.recentPaths);
        settingsService->set<Vector<String>>("history/bookmarks", settings.bookmarks);

        // Extensions now handle their own persistence automatically

        // Ensure all updated settings are flushed to disk
        if (settingsService != nullptr)
        {
            settingsService->save();
        }
    }

    void Application::registerExtensionSettings()
    {
        if (extensionService == nullptr || settingsService == nullptr)
        {
            return;
        }

        // Register remaining application settings
        settingsService->registerSetting("history/recentPaths", Vector<String>{});
        settingsService->registerSetting("history/bookmarks", Vector<String>{});

        // Register UI settings
        settingsService->registerSetting("ui/extensions/categories", Vector<String>{});

        // Set up core category ordering
        CategoryOrder::setCoreOrder({
            "general",
            "appearance",
        });

        // Appearance/Theme settings category
        SettingsCategory appearanceCategory = {
            .id = "appearance",
            .name = "Appearance",
            .description = "Theme and visual appearance settings",
        };

        appearanceCategory.settings.append({
            .id = "ui/theme",
            .name = "Theme",
            .description = "Choose the visual theme for the application",
            .type = SettingType::Enum,
            .defaultValue = "Dark",
            .enumValues = {"Dark", "Light", "High Contrast"},
            .header = "Visual Theme",
        });

        appearanceCategory.settings.append({
            .id = "ui/accentColor",
            .name = "Accent Color",
            .description = "Choose the accent color for UI elements and effects",
            .type = SettingType::Enum,
            .defaultValue = "system",
            .enumValues = Mosaic::AccentColorUtilities::getEnumValueStrings(),
            .rendererId = "ui.accentColorPalette",
            .header = "Visual Theme",
        });

        // Ambient visuals settings are provided by the Mosaic.Visuals extension
        // Audio settings are provided by the Mosaic.UI.Audio extension

        // Register appearance category
        extensionService->registerApplicationSettingsCategory(appearanceCategory);
    }

    bool Application::applyLogSettings()
    {
        auto logService = MOSAIC_SERVICE(LogService);

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)
        Logging::Level minLevel = Logging::Level::Debug;
#else
        Logging::Level minLevel = Logging::Level::Info;
#endif

        minLevel = settingsService->get<Logging::Level>("log/minLevel");
        logService->setMinimumLevel(minLevel);

        size_t maxEntries = static_cast<size_t>(settingsService->get<int>("log/maxEntries"));
        logService->setMaximumEntries(maxEntries);

        // Apply settings to all log targets, including console targets
        auto& logger = Logging::Logger::get();

    auto targets = logger.getTargets();
    for (auto& target : targets)
    {
        if (target != nullptr)
        {
            target->setMinimumLevel(minLevel);

            auto consoleTarget = std::dynamic_pointer_cast<Logging::ConsoleLogTarget>(target);
            if (consoleTarget != nullptr)
            {
                    Logging::ConsoleLogTarget::Settings settings;
                    settings.enableColors = settingsService->isSettingDefined("log/console/enableColors") ? settingsService->get("log/console/enableColors", true) : true;
                    settings.enableEmojis = settingsService->isSettingDefined("log/console/enableEmojis") ? settingsService->get("log/console/enableEmojis", true) : true;

                    String colorScopeStr = settingsService->get<String>("log/console/colorScope");
                    settings.colorScope = Logging::ConsoleLogTarget::stringToColorScope(colorScopeStr);

                    consoleTarget->setSettings(settings);
                }
            }
        }

        return true;
    }

    void Application::openPath(String const& path)
    {
        mainWindow->openPath(path);
    }
}
