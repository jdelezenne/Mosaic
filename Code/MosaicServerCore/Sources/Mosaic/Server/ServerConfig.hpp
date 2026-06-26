#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <chrono>

namespace Mosaic
{
    class SystemService;
}

namespace Mosaic::Server
{
    struct ServerSettings
    {
        String host = "127.0.0.1";
        int port = 8080;
        int maxConnections = 100;
        int threadCount = 4;
        std::chrono::seconds timeout{30};
    };

    struct MarketplaceSettings
    {
        bool enabled = true;
        bool allowUploads = true;
        size_t maxPackageSize = 100 * 1024 * 1024; // 100MB
        Vector<String> allowedExtensions = {".mosaicpkg"};
    };

    struct UpdateSettings
    {
        bool enabled = true;
        std::chrono::hours checkInterval{24};
    };

    struct AnalyticsSettings
    {
        bool enabled = false;
        bool anonymize = true;
    };

    struct AuthSettings
    {
        bool enabled = false;
        bool requireVerification = false;
    };

    struct ServicesSettings
    {
        MarketplaceSettings marketplace;
        UpdateSettings updates;
        AnalyticsSettings analytics;
        AuthSettings auth;
        struct SmtpSettings
        {
            bool enabled = true;
            String host = "127.0.0.1";
            int port = 1025;
            bool ssl = false;
            String username;
            String password;
            String from = "no-reply@mosaic.local";
        } smtp;
    };

    struct DatabaseSettings
    {
        String path = "database/mosaic.db";
        std::chrono::hours backupInterval{6};
        int maxBackups = 10;
    };

    struct StorageSettings
    {
        String packagesPath = "packages";
        String assetsPath = "assets";
        String tempPath = "temp";
        std::chrono::hours cleanupInterval{1};
    };

    struct RateLimitSettings
    {
        bool enabled = true;
        int requestsPerMinute = 60;
        int burstSize = 10;
    };

    struct UploadScanSettings
    {
        bool enabled = true;
        std::chrono::seconds maxScanTime{30};
    };

    struct SecuritySettings
    {
        Vector<String> allowedOrigins = {"*"};
        UploadScanSettings uploadScan;
    };

    struct LoggingSettings
    {
        String level = "info";
        String file = "logs/server.log";
        size_t maxFileSize = 10 * 1024 * 1024; // 10MB
        int maxFiles = 5;
    };

    struct DirectorySettings
    {
        bool useSystemDirectories = true;
        String dataPath = "./server-data";
    };

    class ServerConfig
    {
    private:
        ServerSettings server;
        ServicesSettings services;
        DatabaseSettings database;
        StorageSettings storage;
        SecuritySettings security;
        LoggingSettings logging;
        DirectorySettings directories;

    public:
        ServerConfig() = default;
        ~ServerConfig() = default;

        // Load configuration from file
        bool loadFromFile(String const& configPath);
        bool saveToFile(String const& configPath) const;

        // Initialize with SystemService for path resolution
        void initialize(SystemService* systemService);
        void setUseSystemDirectories(bool useSystem);

        // Validation
        bool validate() const;
        Vector<String> getValidationErrors() const;

        // Accessors
        const ServerSettings& getServer() const
        {
            return server;
        }
        const ServicesSettings& getServices() const
        {
            return services;
        }
        const DatabaseSettings& getDatabase() const
        {
            return database;
        }
        const StorageSettings& getStorage() const
        {
            return storage;
        }
        const SecuritySettings& getSecurity() const
        {
            return security;
        }
        const LoggingSettings& getLogging() const
        {
            return logging;
        }
        const DirectorySettings& getDirectories() const
        {
            return directories;
        }

        // Mutators (for testing or runtime changes)
        ServerSettings& getServer()
        {
            return server;
        }
        ServicesSettings& getServices()
        {
            return services;
        }
        DatabaseSettings& getDatabase()
        {
            return database;
        }
        StorageSettings& getStorage()
        {
            return storage;
        }
        SecuritySettings& getSecurity()
        {
            return security;
        }
        LoggingSettings& getLogging()
        {
            return logging;
        }
        DirectorySettings& getDirectories()
        {
            return directories;
        }

        // Helper methods
        String getDatabasePath() const;
        Vector<String> getRequiredDirectories() const;
        bool createRequiredDirectories() const;

        // Path resolution methods
        String getResolvedDataRootPath() const;
        String getResolvedDatabasePath() const;
        String getResolvedPackagesPath() const;
        String getResolvedAssetsPath() const;
        String getResolvedTempPath() const;
        String getResolvedLogPath() const;

    private:
        void setDefaults();
        bool parseJsonConfig(String const& jsonContent);
        String toJsonString() const;

        // Path resolution
        String resolveDataPath(String const& relativePath) const;
        SystemService* systemService = nullptr;

        // Parsing helpers
        std::chrono::seconds parseDuration(String const& duration) const;
        size_t parseSize(String const& size) const;
    };
}
