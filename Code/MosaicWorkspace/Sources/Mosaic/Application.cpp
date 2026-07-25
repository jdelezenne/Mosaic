#include "Mosaic/Application.hpp"

#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/FileLogTarget.hpp"
#include "Mosaic/Core/LogServiceTarget.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/LogService.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Services/ViewSettingsService.hpp"
#include "Mosaic/UI/Platform/Platform.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic
{
    using nlohmann::json;

    void registerAllLeafPaths(SettingsService* target, String const& basePath, json const& node)
    {
        if (target == nullptr)
        {
            return;
        }

        if (node.is_object())
        {
            for (auto const& [key, value] : node.items())
            {
                String const next = basePath.isEmpty() ? key : (basePath + "/" + String(key));
                registerAllLeafPaths(target, next, value);
            }

            return;
        }

        // Register leaf path without default
        target->registerSetting(basePath);
    }

    void writeJsonTree(SettingsService* target, String const& basePath, json const& node)
    {
        if (target == nullptr)
        {
            return;
        }

        if (node.is_object())
        {
            for (auto const& [key, value] : node.items())
            {
                String const next = basePath.isEmpty() ? key : (basePath + "/" + StringView(key).asPointer());
                writeJsonTree(target, next, value);
            }

            return;
        }

        // Leaf: store as string/int/bool/float/array<string> when possible
        if (node.is_boolean())
        {
            target->set<bool>(basePath, node.get<bool>());
        }
        else if (node.is_number_integer())
        {
            target->set<int>(basePath, node.get<int>());
        }
        else if (node.is_number_float())
        {
            target->set<float>(basePath, node.get<float>());
        }
        else if (node.is_string())
        {
            target->set<String>(basePath, node.get<String>());
        }
        else if (node.is_array())
        {
            // Try array<string>
            Vector<String> values;
            values.reserve(node.size());
            bool allStrings = true;

            for (auto const& v : node)
            {
                if (v.is_string())
                {
                    values.emplaceLast(v.get<String>());
                }
                else
                {
                    allStrings = false;
                    break;
                }
            }

            if (allStrings)
            {
                target->set<Vector<String>>(basePath, values);
            }
        }
    }
}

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

        MOSAIC_LOG_INFO("Application", "Starting application initialization...");

        MOSAIC_LOG_DEBUG("Application", "Initializing settings service...");

        auto settingsServicePtr = std::make_unique<SettingsService>(getName());
        settingsService = settingsServicePtr.get();
        serviceContainer.registerService(std::move(settingsServicePtr));

        String const settingsPath = settingsService->getFilePath();

        MOSAIC_LOG_DEBUG("Settings", "Settings file path: {}", settingsPath);

        settingsService->load();

        auto viewSettingsServicePtr = std::make_unique<ViewSettingsService>(getName());
        auto* viewSettingsService = viewSettingsServicePtr.get();
        serviceContainer.registerService(std::move(viewSettingsServicePtr));
        if (viewSettingsService != nullptr)
        {
            viewSettingsService->initialize();
        }

        settingsService->registerSetting("ui/showSplashWindow", true);
        bool enableSplashWindow = settingsService->get<bool>("ui/showSplashWindow");

        MOSAIC_LOG_DEBUG("Application", "Creating main window");

        mainWindow = createMainWindow();
        if (mainWindow == nullptr)
        {
            MOSAIC_LOG_ERROR("Application", "Failed to create main window");
            return false;
        }

        if (!mainWindow->initialize1())
        {
            MOSAIC_LOG_ERROR("Application", "Failed to initialize main window");
            return false;
        }

        mainWindow->updateSplashProgress(0.05f, "Starting initialization...");

        if (!UI::Platform::initialize())
        {
            MOSAIC_LOG_ERROR("Application", "Platform initialization failed");
            return false;
        }

        auto consoleService = std::make_unique<Console::ConsoleService>();
        consoleService->initialize();
        serviceContainer.registerService(std::move(consoleService));

        auto dataServicePtr = std::make_unique<Data::DataService>();
        serviceContainer.registerService(std::move(dataServicePtr));

        auto historyServicePtr = std::make_unique<HistoryService>();
        serviceContainer.registerService(std::move(historyServicePtr));

        auto selectionServicePtr = std::make_unique<SelectionService>();
        serviceContainer.registerService(std::move(selectionServicePtr));

        auto providerService = std::make_unique<ProviderService>();
        serviceContainer.registerService<ProviderService>(std::move(providerService));

        auto extensionServicePtr = std::make_unique<ExtensionService>(MOSAIC_SERVICE(ProviderService));
        extensionService = extensionServicePtr.get();
        serviceContainer.registerService(std::move(extensionServicePtr));

        if (!applyLogSettings())
        {
            return false;
        }

        if (!mainWindow->initialize2())
        {
            MOSAIC_LOG_ERROR("Application", "Failed to initialize main window");
            return false;
        }

        mainWindow->updateSplashProgress(0.60f, "Initializing extension service...");
        if (!initializeExtensionService())
        {
            return false;
        }

        mainWindow->updateSplashProgress(0.70f, "Initializing built-in providers...");
        registerBuiltinProviders();

        mainWindow->updateSplashProgress(0.80f, "Loading extensions...");

        auto& extensions = serviceContainer.getService<ExtensionService>();
        extensions.loadEnabledExtensions();

        MOSAIC_LOG_DEBUG("Application", "Initializing all registered services...");
        if (!serviceContainer.initializeServices())
        {
            MOSAIC_LOG_ERROR("Application", "Service initialization failed");
            return false;
        }

        MOSAIC_LOG_INFO("Application", "✅ Mosaic application initialization completed successfully!");
        MOSAIC_LOG_DEBUG("Application", "All services initialized and ready");

        if (!onInitializing())
        {
            MOSAIC_LOG_ERROR("Application", "Application-specific initialization (onInitializing) failed");
            return false;
        }

        initialized = true;
        return true;
    }

    void Application::finalize()
    {
        if (!initialized)
        {
            return;
        }

        MOSAIC_LOG_INFO("Application", "Beginning Mosaic application shutdown...");

        // Finalize all services implementing IService interface BEFORE destroying dependencies
        // This ensures proper cleanup order - services are finalized while all dependencies are still available
        serviceContainer.finalizeServices();

        // Now safe to destroy OpenGL context and window
        mainWindow->finalize();

        MOSAIC_LOG_INFO("Application", "Mosaic application shutdown complete");

        // Clear logger targets before destroying services to prevent dangling pointer access
        Logging::Logger::get().clearTargets();

        serviceContainer.clear();

        UI::Platform::finalize();

        initialized = false;
    }

    void Application::run()
    {
        if (!readyCallbackExecuted)
        {
            MOSAIC_LOG_DEBUG("Application", "Application ready - executing initialization complete callbacks");

            if (!mainWindow->callOnInitialized())
            {
                MOSAIC_LOG_ERROR("Application", "MainWindow onInitialized() failed");
                return;
            }

            if (!onInitialized())
            {
                MOSAIC_LOG_ERROR("Application", "Application onInitialized() failed");
                return;
            }

            readyCallbackExecuted = true;
            MOSAIC_LOG_DEBUG("Application", "Initialization complete callbacks executed successfully");
        }

        mainWindow->run();
    }

    bool Application::initializeSystemService()
    {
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
        MOSAIC_LOG_DEBUG("Extensions", "Initializing extension service...");

        auto builtins = getBuiltInExtensions();
        if (!builtins.isEmpty())
        {
            MOSAIC_LOG_INFO("Extensions", "Configuring {} app built-in extension(s)", builtins.getCount());
            extensionService->setBuiltInExtensions(std::move(builtins));
        }

        if (!extensionService->initialize())
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to initialize extension service");
            return false;
        }

        MOSAIC_LOG_INFO("Extensions", "Extension service initialized successfully");
        return true;
    }

    bool Application::initializeLogService()
    {
        String const appDataDirectory = systemService->getAppDataDirectory(getName());
        Path logDirectory = Path(appDataDirectory) / "logs";
        Path logFilePath = logDirectory / (getName() + String(".log"));

        if (!FileUtilities::createDirectories(logDirectory))
        {
            MOSAIC_LOG_WARNING("Application", "Failed to initialize file logging");
            return false;
        }

        // auto fileLogTarget = std::make_shared<Logging::FileLogTarget>(logFilePath);
        // fileLogTarget->setMaxBackupFiles(5);
        // Logging::Logger::get().addTarget(fileLogTarget);

        MOSAIC_LOG_INFO("Application", "File logging initialized: {}", logFilePath.string());

        auto logService = std::make_unique<LogService>();

        logService->setMinimumLevel(Logging::Level::Info);
        logService->setMaximumEntries(10000);

        auto logServiceTarget = std::make_shared<Logging::LogServiceTarget>(logService.get());
        Logging::Logger::get().addTarget(logServiceTarget);

        serviceContainer.registerService(std::move(logService));
        return true;
    }

    void Application::registerLogSettings()
    {
        SettingsCategory loggingCategory = {
            .id = "logging",
            .name = "Logging",
            .description = "Logging configuration",
        };

        SettingDefinition minimumLevel = {
            .id = "log/minimumLevel",
            .name = "Minimum Log Level",
            .description = "The minimum log level to display",
            .type = SettingType::Enum,
#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)
            .defaultValue = "debug",
#else
            .defaultValue = "info",
#endif
            .section = "Display",
            .enumValues = {"error", "warn", "info", "debug"},
            .enumLabels = {"Error", "Warning", "Info", "Debug"},
        };
        loggingCategory.settings.append(minimumLevel);

        SettingDefinition maxEntries = {
            .id = "log/maxEntries",
            .name = "Maximum Log Entries",
            .description = "The maximum number of log entries to keep in memory",
            .type = SettingType::Integer,
            .defaultValue = "1000",
            .section = "Display",
        };
        loggingCategory.settings.append(maxEntries);

        SettingDefinition enableColors = {
            .id = "log/console/enableColors",
            .name = "Enable Console Colors",
            .description = "Use ANSI colors in console output for different log levels",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "Console",
        };
        loggingCategory.settings.append(enableColors);

        SettingDefinition enableEmojis = {
            .id = "log/console/enableEmojis",
            .name = "Enable Console Emojis",
            .description = "Use emoji icons instead of text labels for log levels in console",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "Console",
        };
        loggingCategory.settings.append(enableEmojis);

        SettingDefinition colorScope = {
            .id = "log/console/colorScope",
            .name = "Console Color Scope",
            .description = "Determines what part of console log messages are colored",
            .type = SettingType::Enum,
            .defaultValue = "message",
            .section = "Console",
            .enumValues = {"level", "message"},
            .enumLabels = {"Level Only", "Entire Message"},
        };
        loggingCategory.settings.append(colorScope);

        extensionService->registerSettingsCategory(loggingCategory);
        // extensions/enabled setting is now registered by ExtensionService itself
    }

    bool Application::applyLogSettings()
    {
        registerLogSettings();

        auto logService = MOSAIC_SERVICE(LogService);

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)
        Logging::Level minimumLevel = Logging::Level::Debug;
#else
        Logging::Level minimumLevel = Logging::Level::Info;
#endif

        String minLevelStr = settingsService->get<String>("log/minimumLevel");
        if (!minLevelStr.isEmpty())
        {
            minimumLevel = LogService::stringToLevel(minLevelStr);
        }
        logService->setMinimumLevel(minimumLevel);

        size_t maxEntries = static_cast<size_t>(settingsService->get<int>("log/maxEntries"));
        logService->setMaximumEntries(maxEntries);

        auto& logger = Logging::Logger::get();

        Logging::ConsoleLogTarget::Settings settings;
        settings.enableColors = settingsService->get<bool>("log/console/enableColors");
        settings.enableEmojis = settingsService->get<bool>("log/console/enableEmojis");

        String colorScopeStr = settingsService->get<String>("log/console/colorScope");
        settings.colorScope = Logging::ConsoleLogTarget::stringToColorScope(colorScopeStr);

        auto targets = logger.getTargets();
        for (auto& target : targets)
        {
            if (target)
            {
                target->setMinimumLevel(minimumLevel);

                auto consoleTarget = std::dynamic_pointer_cast<Logging::ConsoleLogTarget>(target);
                if (consoleTarget)
                {
                    consoleTarget->setSettings(settings);
                }
            }
        }

        return true;
    }

    void Application::registerBuiltinProviders()
    {
        MOSAIC_LOG_DEBUG("Providers", "Initializing built-in workspace module...");

        if (mainWindow != nullptr)
        {
            mainWindow->initializeBuiltinModule();
        }
    }
}
