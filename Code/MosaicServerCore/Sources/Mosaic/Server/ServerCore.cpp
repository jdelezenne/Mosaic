#include "Mosaic/Server/ServerCore.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Server/BrowserUiHandler.hpp"
#include "Mosaic/Server/HttpServer.hpp"
#include "Mosaic/Server/MarketplaceService.hpp"
#include "Mosaic/Server/PackageManager.hpp"
#include "Mosaic/Server/RestApiHandler.hpp"
#include "Mosaic/Server/ServerConfig.hpp"
#include "Mosaic/Server/SmtpServer.hpp"
#include "Mosaic/Server/SqliteDatabase.hpp"

#include <csignal>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <print>

using namespace Mosaic::Server;

ServerCore::ServerCore()
{
}

ServerCore::~ServerCore()
{
    shutdown();
}

bool ServerCore::initialize(String const& configPath, bool useSystemDirectories)
{
    if (initialized.load())
        return true;

    MOSAIC_LOG_INFO("ServerCore", "Initializing server...");

    // Initialize system service for path resolution
    if (!initializeSystemService())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize system service");
        return false;
    }

    // Load configuration
    config = std::make_unique<ServerConfig>();
    config->initialize(systemService.get());
    config->setUseSystemDirectories(useSystemDirectories);

    if (!config->loadFromFile(configPath))
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to load configuration: {}", configPath);
        return false;
    }

    // Create required directories
    if (!config->createRequiredDirectories())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to create required directories");
        return false;
    }

    // Initialize database
    if (!initializeDatabase())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize database");
        return false;
    }

    // Initialize services
    if (!initializeServices())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize services");
        return false;
    }

    // Initialize HTTP server
    if (!initializeHttpServer())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize HTTP server");
        return false;
    }

    // Register API routes
    registerRoutes();

    // Setup signal handlers
    setupSignalHandlers();

    initialized.store(true);
    MOSAIC_LOG_INFO("ServerCore", "Server initialized successfully");
    return true;
}

bool ServerCore::start()
{
    if (!initialized.load())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Server not initialized");
        return false;
    }

    if (running.load())
    {
        MOSAIC_LOG_WARNING("ServerCore", "Server already running");
        return true;
    }

    MOSAIC_LOG_INFO("ServerCore", "Starting server...");

    // Start HTTP server
    if (!httpServer || !httpServer->start())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to start HTTP server");
        return false;
    }

    running.store(true);

    const auto& serverConfig = config->getServer();
    MOSAIC_LOG_INFO("ServerCore", "Server started on {}:{}", serverConfig.host, serverConfig.port);
    return true;
}

void ServerCore::stop()
{
    if (!running.load())
        return;

    MOSAIC_LOG_INFO("ServerCore", "Stopping server...");

    running.store(false);

    // Stop HTTP server
    if (httpServer)
    {
        httpServer->stop();
    }

    // Stop SMTP server
    if (smtpServer)
    {
        smtpServer->stop();
        smtpServer.reset();
    }

    MOSAIC_LOG_INFO("ServerCore", "Server stopped");
}

void ServerCore::shutdown()
{
    stop();

    MOSAIC_LOG_INFO("ServerCore", "Shutting down server...");

    // Cleanup services in reverse order
    apiHandler.reset();
    httpServer.reset();
    packageManager.reset();
    marketplaceService.reset();
    database.reset();
    config.reset();
    systemService.reset();

    initialized.store(false);
    MOSAIC_LOG_INFO("ServerCore", "Server shutdown complete");
}

bool ServerCore::reloadConfig(String const& configPath)
{
    String path = configPath.isEmpty() ? "config.json" : configPath;

    auto newConfig = std::make_unique<ServerConfig>();
    if (!newConfig->loadFromFile(path))
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to reload configuration: {}", path);
        return false;
    }

    // Initialize the new config with system service
    newConfig->initialize(systemService.get());

    // For now, just replace the config
    // In a full implementation, we'd need to carefully update running services
    config = std::move(newConfig);

    MOSAIC_LOG_INFO("ServerCore", "Configuration reloaded");
    return true;
}

bool ServerCore::initializeSystemService()
{
    systemService = Mosaic::SystemService::make();
    if (!systemService)
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to create system service");
        return false;
    }

    MOSAIC_LOG_INFO("ServerCore", "System service initialized");
    return true;
}

bool ServerCore::initializeDatabase()
{
    const String dbPath = config->getResolvedDatabasePath();

    database = std::make_unique<SqliteDatabase>(dbPath);
    if (!database->initialize())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize database");
        return false;
    }

    MOSAIC_LOG_INFO("ServerCore", "Database initialized: {}", dbPath);
    return true;
}

bool ServerCore::initializeServices()
{
    // Initialize package manager
    packageManager = std::make_unique<PackageManager>(config.get());
    if (!packageManager->initialize())
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize package manager");
        return false;
    }

    // Initialize marketplace service with the package manager
    marketplaceService = std::make_unique<MarketplaceService>(config.get());
    if (!marketplaceService->initialize(config->getResolvedDatabasePath(), packageManager.get()))
    {
        MOSAIC_LOG_ERROR("ServerCore", "Failed to initialize marketplace service");
        return false;
    }

    MOSAIC_LOG_INFO("ServerCore", "Services initialized");
    return true;
}

bool ServerCore::initializeHttpServer()
{
    const auto& serverConfig = config->getServer();

    httpServer = std::make_unique<HttpServer>(
        serverConfig.host,
        serverConfig.port,
        serverConfig.maxConnections,
        serverConfig.threadCount);

    // Initialize API handler
    apiHandler = std::make_unique<RestApiHandler>(marketplaceService.get(), config.get(), database.get());
    browserUiHandler = std::make_unique<BrowserUiHandler>();

    // Start SMTP dev server only when not using direct-to-MX
    auto const& smtpCfg = config->getServices().smtp;
    if (smtpCfg.enabled && !smtpCfg.host.isEmpty() && smtpCfg.host != "direct")
    {
        smtpServer = std::make_unique<SmtpServer>();
        smtpServer->setEndpoint(smtpCfg.host, smtpCfg.port);
        smtpServer->start();
    }

    MOSAIC_LOG_INFO("ServerCore", "HTTP server initialized");
    return true;
}

void ServerCore::registerRoutes()
{
    if (!httpServer || !apiHandler)
        return;

    // Register API routes
    apiHandler->registerRoutes(httpServer.get());
    // Register browser UI routes
    browserUiHandler->registerRoutes(httpServer.get());

    // Add global middleware for CORS and logging
    httpServer->use(
        [this](HttpRequest& request, HttpResponse& response) -> bool
        {
            // Log all requests
            MOSAIC_LOG_INFO("ServerCore", "Request: {} {}", request.method, request.path);

            // Add CORS headers for all responses
            if (config)
            {
                response.setCors(config->getSecurity().allowedOrigins);
            }

            return true; // Continue processing
        });

    // Add response logging middleware
    httpServer->use(
        [](HttpRequest& request, HttpResponse& response) -> bool
        {
            // This runs after the request is processed
            MOSAIC_LOG_INFO("ServerCore", "Response: {} {} -> {}", request.method, request.path, response.statusCode);
            return true;
        });

    // Root endpoint redirects to browser UI home
    httpServer->get(
        "/",
        [](HttpRequest const&) -> HttpResponse
        {
            HttpResponse response;
            response.statusCode = 302;
            response.statusMessage = "Found";
            response.contentType = "text/html; charset=utf-8";
            response.setHeader("Location", "/browser/marketplace");
            response.body = "<html><head><meta http-equiv=\"refresh\" content=\"0;url=/browser/marketplace\"></head><body>Redirecting...</body></html>";
            return response;
        });

    // API info endpoint (previous root payload)
    httpServer->get(
        "/api",
        [](HttpRequest const&) -> HttpResponse
        {
            HttpResponse response;
            response.statusCode = 200;
            response.contentType = "application/json";
            response.body = R"({
            "name": "Mosaic Extension Marketplace",
            "version": "1.0.0",
            "api": {
                "version": "v1",
                "baseUrl": "/api/v1"
            },
            "endpoints": {
                "health": "/api/v1/health",
                "info": "/api/v1/info",
                "extensions": "/api/v1/extensions",
                "categories": "/api/v1/categories",
                "search": "/api/v1/search"
            }
        })";
            return response;
        });

    // Favicon handler - serve Content/favicon.ico next to the binary if present
    httpServer->get(
        "/favicon.ico",
        [this](HttpRequest const& request) -> HttpResponse
        {
            HttpResponse response;
            String exeDir = systemService ? systemService->getExecutableDirectory() : "";
            String faviconPath = exeDir + "/Content/favicon.ico";
            if (FileUtilities::exists(faviconPath))
            {
                std::ifstream file(std::string(faviconPath), std::ios::binary);
                String content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                response.statusCode = 200;
                response.contentType = "image/x-icon";
                response.body = std::move(content);
                response.setHeader("Cache-Control", "public, max-age=86400");
                return response;
            }
            response.statusCode = 204; // No Content fallback
            return response;
        });

    // Serve Content/Images files first (more specific route)
    httpServer->get(
        "/Content/Images/{file}",
        [this](HttpRequest const& request) -> HttpResponse
        {
            HttpResponse response;
            String exeDir = systemService ? systemService->getExecutableDirectory() : "";
            String file = request.getPathParam("file");
            if (file.findFirst("..") != String::InvalidIndex)
            {
                response.statusCode = 400;
                response.setJson(R"({"error":"Invalid path"})");
                return response;
            }
            Path full = Path(exeDir) / "Content" / "Images" / file;
            if (!FileUtilities::exists(full) || FileUtilities::isDirectory(full))
            {
                response.statusCode = 404;
                response.setJson(R"({"error":"Not found"})");
                return response;
            }
            std::ifstream f(std::string(full.string()), std::ios::binary);
            String content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            response.statusCode = 200;
            String lower = full.string();
            for (char& c : lower)
                c = (char)std::tolower((unsigned char)c);
            if (lower.endsWith(".png"))
                response.contentType = "image/png";
            else if (lower.endsWith(".ico"))
                response.contentType = "image/x-icon";
            else
                response.contentType = "application/octet-stream";
            response.body = std::move(content);
            response.setHeader("Cache-Control", "public, max-age=86400");
            return response;
        });

    // Serve Content root files (after images)
    httpServer->get(
        "/Content/{file}",
        [this](HttpRequest const& request) -> HttpResponse
        {
            HttpResponse response;
            String exeDir = systemService ? systemService->getExecutableDirectory() : "";
            String file = request.getPathParam("file");
            if (file.findFirst("..") != String::InvalidIndex)
            {
                response.statusCode = 400;
                response.setJson(R"({"error":"Invalid path"})");
                return response;
            }
            Path full = Path(exeDir) / "Content" / file;
            if (!FileUtilities::exists(full) || FileUtilities::isDirectory(full))
            {
                response.statusCode = 404;
                response.setJson(R"({"error":"Not found"})");
                return response;
            }
            std::ifstream f(std::string(full.string()), std::ios::binary);
            String content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            response.statusCode = 200;
            String lower = full.string();
            for (char& c : lower)
                c = (char)std::tolower((unsigned char)c);
            if (lower.endsWith(".png"))
                response.contentType = "image/png";
            else if (lower.endsWith(".ico"))
                response.contentType = "image/x-icon";
            else if (lower.endsWith(".jpg") || lower.endsWith(".jpeg"))
                response.contentType = "image/jpeg";
            else
                response.contentType = "application/octet-stream";
            response.body = std::move(content);
            response.setHeader("Cache-Control", "public, max-age=86400");
            return response;
        });

    MOSAIC_LOG_INFO("ServerCore", "Routes registered");
}

void ServerCore::setupSignalHandlers()
{
    // Note: Signal handlers are typically set up in main(), not here
    // This is just a placeholder for any server-specific signal handling
    MOSAIC_LOG_DEBUG("ServerCore", "Signal handlers setup complete");
}

void ServerCore::cleanupTempFiles()
{
    if (packageManager)
    {
        packageManager->cleanupTempFiles();
    }
}

void ServerCore::performMaintenance()
{
    MOSAIC_LOG_INFO("ServerCore", "Performing maintenance...");

    if (marketplaceService)
    {
        marketplaceService->performMaintenance();
    }

    cleanupTempFiles();

    MOSAIC_LOG_INFO("ServerCore", "Maintenance complete");
}

void ServerCore::printStartupSummary() const
{
    if (!initialized.load() || !database)
    {
        MOSAIC_LOG_INFO("ServerCore", "Cannot generate startup summary - server not fully initialized");
        return;
    }

    try
    {
        std::println("\n{}", String(60, '='));
        std::println("          🏪 MOSAIC MARKETPLACE SERVER SUMMARY");
        std::println("{}", String(60, '='));
        std::println("");

        // Extension Statistics
        auto extensions = database->getExtensions();
        std::println("📦 EXTENSIONS:");
        std::println("   Total Extensions: {}", extensions.getCount());

        if (!extensions.isEmpty())
        {
            // Count by categories
            SortedMap<String, int> categoryCount;
            SortedMap<String, int> platformCount;
            int totalDownloads = 0;

            for (const auto& ext : extensions)
            {
                for (const auto& category : ext.categories)
                {
                    categoryCount[category]++;
                }
                for (const auto& platform : ext.platforms)
                {
                    platformCount[platform]++;
                }
                totalDownloads += ext.downloadCount;
            }

            std::println("   Total Downloads: {}", totalDownloads);

            if (!categoryCount.isEmpty())
            {
                std::print("   By Category: ");
                bool first = true;
                for (const auto& [category, count] : categoryCount)
                {
                    if (!first)
                    {
                        std::print(", ");
                    }
                    std::print("{} ({})", category, count);
                    first = false;
                }
                std::println("");
            }

            if (!platformCount.isEmpty())
            {
                std::print("   By Platform: ");
                bool first = true;
                for (const auto& [platform, count] : platformCount)
                {
                    if (!first)
                    {
                        std::print(", ");
                    }
                    std::print("{} ({})", platform, count);
                    first = false;
                }
                std::println("");
            }
        }

        // User Statistics
        std::println("\n👤 USERS:");
        {
            auto users = database->getUsers();
            std::println("   Total users: {}", users.getCount());
        }

        // Storage Information
        std::println("\n💾 STORAGE:");
        const String packagesDir = config->getResolvedPackagesPath();
        const String assetsDir = config->getResolvedAssetsPath();
        const String dbFile = config->getResolvedDatabasePath();

        // Check package directory
        if (FileUtilities::exists(packagesDir))
        {
            size_t totalSize = 0;
            int fileCount = 0;

            // Use FileUtilities to traverse recursively
            FileUtilities::forEachEntry(Path(packagesDir), false, true, [&](Path const& p, bool /*isDir*/)
                                        {
                                            totalSize += FileUtilities::fileSize(p);
                                            fileCount++;
                                        });

            std::println("   Packages dir: {}", packagesDir);
            std::println("   Package Files: {} ({} MB)", fileCount, (totalSize / 1024.0 / 1024.0));
        }

        // Check assets directory
        if (FileUtilities::exists(assetsDir))
        {
            size_t totalSize = 0;
            int fileCount = 0;

            // Use FileUtilities to traverse recursively
            FileUtilities::forEachEntry(Path(assetsDir), false, true, [&](Path const& p, bool /*isDir*/)
                                        {
                                            totalSize += FileUtilities::fileSize(p);
                                            fileCount++;
                                        });

            std::println("   Assets dir: {}", assetsDir);
            std::println("   Asset Files: {} ({} MB)", fileCount, (totalSize / 1024.0 / 1024.0));
        }

        // Database Information
        std::println("\n🗄️  DATABASE:");
        if (FileUtilities::exists(dbFile))
        {
            auto dbSize = FileUtilities::fileSize(dbFile);
            std::println("   Database Size: {} MB", (dbSize / 1024.0 / 1024.0));
            std::println("   Location: {}", dbFile);
        }

        // Server Configuration
        std::println("\n⚙️  CONFIGURATION:");
        const auto& serverConfig = config->getServer();
        std::println("   Host: {}", serverConfig.host);
        std::println("   Port: {}", serverConfig.port);
        std::println("   Max Connections: {}", serverConfig.maxConnections);
        std::println("   Thread Count: {}", serverConfig.threadCount);

        std::println("\n{}", String(60, '='));
        std::println("🚀 Server ready to serve extensions!");
        std::println("{}", String(60, '='));
        std::println("");

        MOSAIC_LOG_INFO("ServerCore", "Startup summary: {} extensions, {} total downloads", extensions.getCount(), extensions.isEmpty() ? 0 : std::accumulate(extensions.begin(), extensions.end(), 0, [](int sum, const auto& ext)
                                                                                                                                                              {
                                                                                                                                                                  return sum + ext.downloadCount;
                                                                                                                                                              }));
    }
    catch (const std::exception& e)
    {
        MOSAIC_LOG_ERROR("ServerCore", "Error generating startup summary: {}", e.what());
        std::println("❌ Could not generate startup summary: {}", e.what());
        std::println("");
    }
}
