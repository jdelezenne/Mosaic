#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/FileLogTarget.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Server/ServerConfig.hpp"
#include "Mosaic/Server/ServerCore.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <print>
#include <thread>

using namespace Mosaic;

// Global server instance for signal handling
static std::unique_ptr<Mosaic::Server::ServerCore> g_server;
static std::atomic<bool> g_shutdown{false};

void signalHandler(int signal)
{
    std::println("\nReceived signal {}, shutting down gracefully...", signal);
    g_shutdown.store(true);

    if (g_server)
    {
        g_server->stop();
    }
}

void setupSignalHandlers()
{
    std::signal(SIGINT, signalHandler);  // Ctrl+C
    std::signal(SIGTERM, signalHandler); // Termination request

#ifndef _WIN32
    std::signal(SIGHUP, signalHandler);  // Terminal hangup (Unix only)
    std::signal(SIGQUIT, signalHandler); // Quit signal (Unix only)
#endif
}

void printUsage(const char* programName)
{
    std::println("Mosaic Extension Marketplace Server");
    std::println("");
    std::println("Usage: {} [OPTIONS]", programName);
    std::println("");
    std::println("Options:");
    std::println("  -c, --config FILE     Configuration file path (default: config.json)");
    std::println("  -p, --port PORT       Server port (overrides config)");
    std::println("  -h, --host HOST       Server host (overrides config)");
    std::println("  --version             Show version information");
    std::println("  --help                Show this help message");
    std::println("  --init                Initialize database and create directories");
    std::println("  --validate-config     Validate configuration file and exit");
    std::println("  --reset               Delete ALL server data after confirmation");
    std::println("");
    std::println("Examples:");
    std::println("  {}                                    # Run with default config", programName);
    std::println("  {} -c /path/to/config.json           # Use custom config", programName);
    std::println("  {} -p 9090 -h 0.0.0.0               # Override host and port", programName);
    std::println("  {} --init                            # Initialize server data", programName);
    std::println("  {} --reset                           # Reset (delete) all server data", programName);
}

void printVersion()
{
    std::println("Mosaic Server v1.0.0");
    std::println("Built on {} {}", __DATE__, __TIME__);
    std::println("Copyright (c) 2024 Mosaic Project");
}

bool initializeServer(String const& configPath)
{
    std::println("Initializing Mosaic Server...");

    auto systemService = Mosaic::SystemService::make();
    if (!systemService)
    {
        std::cerr << "Failed to create system service\n";
        return false;
    }

    Mosaic::Server::ServerConfig config;
    config.initialize(systemService.get());
    if (!config.loadFromFile(configPath))
    {
        std::cerr << "Failed to load configuration file: " << configPath << "\n";
        return false;
    }

    if (!config.createRequiredDirectories())
    {
        std::cerr << "Failed to create required directories\n";
        return false;
    }

    std::println("Data directory: {}", config.getResolvedDataRootPath());
    std::println("Server initialization completed.");
    return true;
}

bool validateConfig(String const& configPath)
{
    std::println("Validating configuration: {}", configPath);

    Server::ServerConfig config;
    if (!config.loadFromFile(configPath))
    {
        std::cerr << "Failed to load configuration file: " << configPath << "\n";
        return false;
    }

    if (!config.validate())
    {
        std::cerr << "Configuration validation failed:\n";
        auto errors = config.getValidationErrors();
        for (const auto& error : errors)
        {
            std::cerr << "  - " << error << "\n";
        }
        return false;
    }

    std::println("Configuration is valid.");
    return true;
}

bool setupLogging(String const& configPath)
{
    std::println("Setting up logging...");

    // Initialize system service for proper path resolution
    auto systemService = Mosaic::SystemService::make();
    if (!systemService)
    {
        std::cerr << "Failed to create system service for logging setup\n";
        return false;
    }

    // Load config to get log file path
    Server::ServerConfig config;
    config.initialize(systemService.get());

    if (!config.loadFromFile(configPath))
    {
        std::cerr << "Failed to load configuration for logging setup\n";
        return false;
    }

    auto& logger = Logging::Logger::get();

    try
    {
        // Set up console logging for immediate feedback
        auto consoleTarget = std::make_shared<Logging::ConsoleLogTarget>();
        consoleTarget->setMinimumLevel(Logging::Level::Debug); // Show all messages in console
        logger.addTarget(consoleTarget);

        // Set up file logging using resolved path that respects dataPath config
        String logFile = config.getResolvedLogPath();

        // Ensure log directory exists
        FileUtilities::ensureParentDirectory(Path(logFile));
        Path logPath(logFile);

        auto fileTarget = std::make_shared<Logging::FileLogTarget>(logPath);
        fileTarget->setMinimumLevel(Logging::Level::Debug); // Log everything to file
        // Apply retention and size from config
        fileTarget->setMaxFileSize(config.getLogging().maxFileSize);
        fileTarget->setMaxBackupFiles(static_cast<size_t>(config.getLogging().maxFiles));
        logger.addTarget(fileTarget);

        std::println("Logging configured - Console: Debug, File: {}", logFile);
        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Failed to setup logging: " << e.what() << "\n";
        return false;
    }
}

static bool isPathRootDirectory(const Path& path)
{
    return path == path.rootPath();
}

bool resetServerData(String const& configPath)
{
    std::println("Preparing to reset Mosaic Server data...");

    auto systemService = Mosaic::SystemService::make();
    if (!systemService)
    {
        std::cerr << "Failed to create system service for reset\n";
        return false;
    }

    Server::ServerConfig config;
    config.initialize(systemService.get());
    if (!config.loadFromFile(configPath))
    {
        std::cerr << "Failed to load configuration: " << configPath << "\n";
        return false;
    }

    String dataRoot = config.getResolvedDataRootPath();

    if (dataRoot.isEmpty())
    {
        std::cerr << "Resolved data directory is empty; aborting.\n";
        return false;
    }

    Path dataPath{std::string(dataRoot)};
    if (isPathRootDirectory(dataPath))
    {
        std::cerr << "Refusing to delete root directory: " << dataRoot << "\n";
        return false;
    }

    if (!FileUtilities::exists(Path(dataRoot)))
    {
        std::println("No data directory found at: {}", dataRoot);
        std::println("Nothing to delete.");
        return true;
    }

    std::println("This will permanently delete ALL data in:");
    std::println("  {}", dataRoot);
    std::print("Type 'yes' to confirm, or 'no' to cancel: ");

    std::string inputStr;
    std::getline(std::cin, inputStr);
    String input = StringUtilities::toLower(inputStr);

    if (input != "yes")
    {
        std::println("Reset cancelled.");
        return true;
    }

    bool const removed = FileUtilities::removeAll(Path(dataRoot));
    if (removed)
    {
        std::println("Deleted data under {}", dataRoot);
        return true;
    }

    std::cerr << "Failed to delete data directory" << "\n";
    return false;
}

int main(int argc, char* argv[])
{
    // Parse command line arguments
    String configPath = "config.json";
    String overrideHost;
    int overridePort = 0;
    bool shouldInit = false;
    bool shouldValidateConfig = false;
    bool shouldReset = false;

    for (int i = 1; i < argc; ++i)
    {
        String arg = argv[i];

        if (arg == "--help")
        {
            printUsage(argv[0]);
            return 0;
        }
        else if (arg == "--version")
        {
            printVersion();
            return 0;
        }
        else if (arg == "--init")
        {
            shouldInit = true;
        }
        else if (arg == "--validate-config")
        {
            shouldValidateConfig = true;
        }
        else if (arg == "--reset")
        {
            shouldReset = true;
        }
        else if ((arg == "-c" || arg == "--config") && i + 1 < argc)
        {
            configPath = argv[++i];
        }
        else if ((arg == "-p" || arg == "--port") && i + 1 < argc)
        {
            try
            {
                auto v = StringUtilities::tryParseInt32(argv[++i]);
                if (v.hasValue())
                {
                    overridePort = *v;
                }
            }
            catch (...)
            {
                std::println("Invalid port number: {}", argv[i]);
                return 1;
            }
        }
        else if ((arg == "-h" || arg == "--host") && i + 1 < argc)
        {
            overrideHost = argv[++i];
        }
        else
        {
            std::println("Unknown argument: {}", arg);
            printUsage(argv[0]);
            return 1;
        }
    }

    // Handle special modes
    if (shouldInit)
    {
        return initializeServer(configPath) ? 0 : 1;
    }

    if (shouldValidateConfig)
    {
        return validateConfig(configPath) ? 0 : 1;
    }

    if (shouldReset)
    {
        return resetServerData(configPath) ? 0 : 1;
    }

    // Setup logging system
    if (!setupLogging(configPath))
    {
        std::println("Failed to setup logging system. Continuing with minimal logging.");
    }

    MOSAIC_LOG_INFO("Server", "Starting Mosaic Server...");

    // Setup signal handlers
    setupSignalHandlers();

    try
    {
        // Create service container for server
        ServiceContainer serverContainer;
        ServiceContext serviceContext(serverContainer);

        // Create and initialize server
        g_server = std::make_unique<Server::ServerCore>();

        if (!g_server->initialize(configPath))
        {
            MOSAIC_LOG_ERROR("Server", "Failed to initialize server");
            std::println("Failed to initialize server. Check the configuration and logs.");
            return 1;
        }

        // Apply command line overrides
        if (!overrideHost.isEmpty() || overridePort > 0)
        {
            MOSAIC_LOG_INFO("Server", "Applying command line overrides");
            // Note: Would need to add methods to ServerCore to override config
        }

        if (!g_server->start())
        {
            MOSAIC_LOG_ERROR("Server", "Failed to start server");
            std::println("Failed to start server. Check if port is already in use.");
            return 1;
        }

        const auto& config = g_server->getConfig();
        const String dataRoot = config.getResolvedDataRootPath();
        std::println("Mosaic Server started successfully!");
        std::println("Listening on {}:{}", config.getServer().host, config.getServer().port);
        std::println("Data directory: {}", dataRoot);

        MOSAIC_LOG_INFO("Server", "Server started on {}:{}", config.getServer().host, config.getServer().port);
        MOSAIC_LOG_INFO("Server", "Data directory: {}", dataRoot);

        // Display startup summary
        g_server->printStartupSummary();

        std::println("Press Ctrl+C to stop the server.");

        // Main server loop
        while (!g_shutdown.load() && g_server->isRunning())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        std::println("Shutting down server...");
        g_server->shutdown();

        MOSAIC_LOG_INFO("Server", "Server shutdown completed");
        std::println("Server stopped.");
    }
    catch (const std::exception& e)
    {
        MOSAIC_LOG_ERROR("Server", "Server error: {}", e.what());
        std::println("Server error: {}", e.what());
        return 1;
    }
    catch (...)
    {
        MOSAIC_LOG_ERROR("Server", "Unknown server error");
        std::println("Unknown server error occurred.");
        return 1;
    }

    return 0;
}
