#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <atomic>

namespace Mosaic
{
    class SystemService;
}

namespace Mosaic::Server
{

    class HttpServer;
    class MarketplaceService;
    class SqliteDatabase;
    class PackageManager;
    class RestApiHandler;
    class BrowserUiHandler;
    class ServerConfig;

    class ServerCore
    {
    private:
        std::unique_ptr<ServerConfig> config;
        std::unique_ptr<HttpServer> httpServer;
        std::unique_ptr<SqliteDatabase> database;
        std::unique_ptr<MarketplaceService> marketplaceService;
        std::unique_ptr<PackageManager> packageManager;
        std::unique_ptr<RestApiHandler> apiHandler;
        std::unique_ptr<BrowserUiHandler> browserUiHandler;
        std::unique_ptr<class SmtpServer> smtpServer;
        std::unique_ptr<Mosaic::SystemService> systemService;

        std::atomic<bool> running{false};
        std::atomic<bool> initialized{false};

    public:
        ServerCore();
        ~ServerCore();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(ServerCore)

        // Lifecycle management
        bool initialize(String const& configPath = "config.json", bool useSystemDirectories = true);
        bool start();
        void stop();
        void shutdown();

        // Status
        bool isRunning() const
        {
            return running.load();
        }
        bool isInitialized() const
        {
            return initialized.load();
        }

        // Configuration
        const ServerConfig& getConfig() const
        {
            return *config;
        }
        bool reloadConfig(String const& configPath = "");

        // Service access
        MarketplaceService* getMarketplaceService() const
        {
            return marketplaceService.get();
        }
        SqliteDatabase* getDatabase() const
        {
            return database.get();
        }
        PackageManager* getPackageManager() const
        {
            return packageManager.get();
        }

        // Server information
        void printStartupSummary() const;

    private:
        bool initializeSystemService();
        bool initializeDatabase();
        bool initializeServices();
        bool initializeHttpServer();
        void registerRoutes();
        void setupSignalHandlers();

        // Cleanup
        void cleanupTempFiles();
        void performMaintenance();
    };
}
