#include "Mosaic/Server/ServerConfig.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Platform/SystemService.hpp"

#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>

#include <nlohmann/json.hpp>

namespace Mosaic::Server
{
    bool ServerConfig::loadFromFile(String const& configPath)
    {
        if (!FileUtilities::exists(Path(configPath)))
        {
            MOSAIC_LOG_ERROR("ServerConfig", "Configuration file not found: {}", configPath);
            return false;
        }

        try
        {
            std::ifstream file{std::string(configPath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("ServerConfig", "Failed to open configuration file: {}", configPath);
                return false;
            }

            std::stringstream buffer;
            buffer << file.rdbuf();
            String jsonContent = buffer.str();

            if (!parseJsonConfig(jsonContent))
            {
                MOSAIC_LOG_ERROR("ServerConfig", "Failed to parse configuration file: {}", configPath);
                return false;
            }

            if (!validate())
            {
                MOSAIC_LOG_ERROR("ServerConfig", "Configuration validation failed");
                return false;
            }

            MOSAIC_LOG_INFO("ServerConfig", "Configuration loaded successfully from: {}", configPath);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("ServerConfig", "Exception loading configuration: {}", e.what());
            return false;
        }
    }

    bool ServerConfig::saveToFile(String const& configPath) const
    {
        try
        {
            String jsonContent = toJsonString();

            std::ofstream file{std::string(configPath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("ServerConfig", "Failed to open file for writing: {}", configPath);
                return false;
            }

            file << jsonContent;
            file.close();

            MOSAIC_LOG_INFO("ServerConfig", "Configuration saved to: {}", configPath);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("ServerConfig", "Exception saving configuration: {}", e.what());
            return false;
        }
    }

    bool ServerConfig::validate() const
    {
        auto errors = getValidationErrors();
        return errors.isEmpty();
    }

    Vector<String> ServerConfig::getValidationErrors() const
    {
        Vector<String> errors;

        // Validate server settings
        if (server.host.isEmpty())
        {
            errors.append("Server host cannot be empty");
        }

        if (server.port < 1 || server.port > 65535)
        {
            errors.append("Server port must be between 1 and 65535");
        }

        if (server.maxConnections < 1)
        {
            errors.append("Server maxConnections must be at least 1");
        }

        if (server.threadCount < 1)
        {
            errors.append("Server threadCount must be at least 1");
        }

        // Validate database settings
        if (database.path.isEmpty())
        {
            errors.append("Database path cannot be empty");
        }

        // Validate storage settings
        if (storage.packagesPath.isEmpty())
        {
            errors.append("Storage packagesPath cannot be empty");
        }

        if (storage.assetsPath.isEmpty())
        {
            errors.append("Storage assetsPath cannot be empty");
        }

        if (storage.tempPath.isEmpty())
        {
            errors.append("Storage tempPath cannot be empty");
        }

        // Validate marketplace settings
        if (services.marketplace.maxPackageSize > 1024 * 1024 * 1024) // 1GB limit
        {
            errors.append("Marketplace maxPackageSize cannot exceed 1GB");
        }

        return errors;
    }

    String ServerConfig::getDatabasePath() const
    {
        return getResolvedDatabasePath();
    }

    Vector<String> ServerConfig::getRequiredDirectories() const
    {
        return {
            Path(getResolvedDatabasePath()).parentPath().string(),
            getResolvedPackagesPath(),
            getResolvedAssetsPath(),
            getResolvedTempPath(),
            Path(getResolvedLogPath()).parentPath().string()};
    }

    bool ServerConfig::createRequiredDirectories() const
    {
        try
        {
            auto dirs = getRequiredDirectories();

            for (const auto& dir : dirs)
            {
                if (!dir.isEmpty() && !FileUtilities::exists(Path(dir)))
                {
                    if (FileUtilities::createDirectories(Path(dir)))
                    {
                        MOSAIC_LOG_INFO("ServerConfig", "Created directory: {}", dir);
                    }
                    else
                    {
                        MOSAIC_LOG_ERROR("ServerConfig", "Failed to create directory: {}", dir);
                        return false;
                    }
                }
            }

            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("ServerConfig", "Exception creating directories: {}", e.what());
            return false;
        }
    }

    void ServerConfig::setDefaults()
    {
        server = ServerSettings{};
        services = ServicesSettings{};
        database = DatabaseSettings{};
        storage = StorageSettings{};
        security = SecuritySettings{};
        logging = LoggingSettings{};
        directories = DirectorySettings{};
    }

    void ServerConfig::initialize(SystemService* sysService)
    {
        systemService = sysService;
    }

    void ServerConfig::setUseSystemDirectories(bool useSystem)
    {
        directories.useSystemDirectories = useSystem;
    }

    String ServerConfig::resolveDataPath(String const& relativePath) const
    {
        if (directories.useSystemDirectories && systemService)
        {
            String appDataDir = systemService->getAppDataDirectory("MosaicServer");
            return (Path(appDataDir) / relativePath).string();
        }
        else
        {
            // Use data path or current directory
            return (Path(directories.dataPath) / relativePath).string();
        }
    }

    String ServerConfig::getResolvedDataRootPath() const
    {
        if (directories.useSystemDirectories && systemService)
        {
            return Path(systemService->getAppDataDirectory("MosaicServer")).lexicallyNormal().string();
        }
        else
        {
            return Path(directories.dataPath).lexicallyNormal().string();
        }
    }

    String ServerConfig::getResolvedDatabasePath() const
    {
        return resolveDataPath(database.path);
    }

    String ServerConfig::getResolvedPackagesPath() const
    {
        return resolveDataPath(storage.packagesPath);
    }

    String ServerConfig::getResolvedAssetsPath() const
    {
        return resolveDataPath(storage.assetsPath);
    }

    String ServerConfig::getResolvedTempPath() const
    {
        return resolveDataPath(storage.tempPath);
    }

    String ServerConfig::getResolvedLogPath() const
    {
        return resolveDataPath(logging.file);
    }

    bool ServerConfig::parseJsonConfig(String const& jsonContent)
    {
        try
        {
            auto json = nlohmann::json::parse(jsonContent);

            // Parse server settings
            if (json.contains("server"))
            {
                const auto& serverJson = json["server"];
                if (serverJson.contains("host"))
                    server.host = serverJson["host"];
                if (serverJson.contains("port"))
                    server.port = serverJson["port"];
                if (serverJson.contains("maxConnections"))
                    server.maxConnections = serverJson["maxConnections"];
                if (serverJson.contains("threadCount"))
                    server.threadCount = serverJson["threadCount"];
                if (serverJson.contains("timeout"))
                    server.timeout = std::chrono::seconds(serverJson["timeout"].get<int>());
            }

            // Parse services settings
            if (json.contains("services"))
            {
                const auto& servicesJson = json["services"];

                // Marketplace
                if (servicesJson.contains("marketplace"))
                {
                    const auto& marketplaceJson = servicesJson["marketplace"];

                    if (marketplaceJson.contains("enabled"))
                        services.marketplace.enabled = marketplaceJson["enabled"];

                    if (marketplaceJson.contains("allowUploads"))
                        services.marketplace.allowUploads = marketplaceJson["allowUploads"];

                    if (marketplaceJson.contains("maxPackageSize"))
                        services.marketplace.maxPackageSize = parseSize(marketplaceJson["maxPackageSize"]);

                    if (marketplaceJson.contains("allowedExtensions"))
                        services.marketplace.allowedExtensions = marketplaceJson["allowedExtensions"];
                }

                // Updates
                if (servicesJson.contains("updates"))
                {
                    const auto& updatesJson = servicesJson["updates"];

                    if (updatesJson.contains("enabled"))
                        services.updates.enabled = updatesJson["enabled"];

                    if (updatesJson.contains("checkInterval"))
                        services.updates.checkInterval = std::chrono::hours(parseDuration(updatesJson["checkInterval"]).count() / 3600);
                }

                // Analytics
                if (servicesJson.contains("analytics"))
                {
                    const auto& analyticsJson = servicesJson["analytics"];

                    if (analyticsJson.contains("enabled"))
                        services.analytics.enabled = analyticsJson["enabled"];

                    if (analyticsJson.contains("anonymize"))
                        services.analytics.anonymize = analyticsJson["anonymize"];
                }

                // Auth
                if (servicesJson.contains("auth"))
                {
                    const auto& authJson = servicesJson["auth"];

                    if (authJson.contains("enabled"))
                        services.auth.enabled = authJson["enabled"];

                    if (authJson.contains("requireVerification"))
                        services.auth.requireVerification = authJson["requireVerification"];
                }

                // SMTP
                if (servicesJson.contains("smtp"))
                {
                    const auto& smtpJson = servicesJson["smtp"];

                    if (smtpJson.contains("enabled"))
                        services.smtp.enabled = smtpJson["enabled"];

                    if (smtpJson.contains("host"))
                        services.smtp.host = smtpJson["host"].get<String>();

                    if (smtpJson.contains("port"))
                        services.smtp.port = smtpJson["port"].get<int>();

                    if (smtpJson.contains("ssl"))
                        services.smtp.ssl = smtpJson["ssl"].get<bool>();

                    if (smtpJson.contains("username"))
                        services.smtp.username = smtpJson["username"].get<String>();

                    if (smtpJson.contains("password"))
                        services.smtp.password = smtpJson["password"].get<String>();

                    if (smtpJson.contains("from"))
                        services.smtp.from = smtpJson["from"].get<String>();
                }
            }

            // Parse database settings
            if (json.contains("database"))
            {
                const auto& dbJson = json["database"];
                if (dbJson.contains("path"))
                    database.path = dbJson["path"];
                if (dbJson.contains("backupInterval"))
                    database.backupInterval = std::chrono::hours(parseDuration(dbJson["backupInterval"]).count() / 3600);
                if (dbJson.contains("maxBackups"))
                    database.maxBackups = dbJson["maxBackups"];
            }

            // Parse storage settings
            if (json.contains("storage"))
            {
                const auto& storageJson = json["storage"];
                if (storageJson.contains("packagesPath"))
                    storage.packagesPath = storageJson["packagesPath"];
                if (storageJson.contains("assetsPath"))
                    storage.assetsPath = storageJson["assetsPath"];
                if (storageJson.contains("tempPath"))
                    storage.tempPath = storageJson["tempPath"];
                if (storageJson.contains("cleanupInterval"))
                    storage.cleanupInterval = std::chrono::hours(parseDuration(storageJson["cleanupInterval"]).count() / 3600);
            }

            // Parse security settings
            if (json.contains("security"))
            {
                const auto& securityJson = json["security"];
                if (securityJson.contains("allowedOrigins"))
                {
                    security.allowedOrigins = securityJson["allowedOrigins"];
                }
            }

            // Parse logging settings
            if (json.contains("logging"))
            {
                const auto& loggingJson = json["logging"];
                if (loggingJson.contains("level"))
                {
                    logging.level = loggingJson["level"];
                }
                if (loggingJson.contains("file"))
                {
                    logging.file = loggingJson["file"];
                }
                if (loggingJson.contains("maxFileSize"))
                {
                    logging.maxFileSize = parseSize(loggingJson["maxFileSize"]);
                }
                if (loggingJson.contains("maxFiles"))
                {
                    logging.maxFiles = loggingJson["maxFiles"];
                }
            }

            // Parse directory settings
            if (json.contains("directories"))
            {
                const auto& directoriesJson = json["directories"];
                if (directoriesJson.contains("useSystemDirectories"))
                    directories.useSystemDirectories = directoriesJson["useSystemDirectories"];
                if (directoriesJson.contains("dataPath"))
                    directories.dataPath = directoriesJson["dataPath"];
            }

            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("ServerConfig", "JSON parsing error: {}", e.what());
            return false;
        }
    }

    String ServerConfig::toJsonString() const
    {
        nlohmann::json json;

        // Server settings
        json["server"]["host"] = server.host;
        json["server"]["port"] = server.port;
        json["server"]["maxConnections"] = server.maxConnections;
        json["server"]["threadCount"] = server.threadCount;
        json["server"]["timeout"] = server.timeout.count();

        // Services settings
        json["services"]["marketplace"]["enabled"] = services.marketplace.enabled;
        json["services"]["marketplace"]["allowUploads"] = services.marketplace.allowUploads;
        json["services"]["marketplace"]["maxPackageSize"] = StringUtilities::toString(services.marketplace.maxPackageSize) + "B";
        json["services"]["marketplace"]["allowedExtensions"] = services.marketplace.allowedExtensions;

        json["services"]["updates"]["enabled"] = services.updates.enabled;
        json["services"]["updates"]["checkInterval"] = StringUtilities::toString(services.updates.checkInterval.count()) + "h";

        json["services"]["analytics"]["enabled"] = services.analytics.enabled;
        json["services"]["analytics"]["anonymize"] = services.analytics.anonymize;

        json["services"]["auth"]["enabled"] = services.auth.enabled;
        json["services"]["auth"]["requireVerification"] = services.auth.requireVerification;

        // Database settings
        json["database"]["path"] = database.path;
        json["database"]["backupInterval"] = StringUtilities::toString(database.backupInterval.count()) + "h";
        json["database"]["maxBackups"] = database.maxBackups;

        // Storage settings
        json["storage"]["packagesPath"] = storage.packagesPath;
        json["storage"]["assetsPath"] = storage.assetsPath;
        json["storage"]["tempPath"] = storage.tempPath;
        json["storage"]["cleanupInterval"] = StringUtilities::toString(storage.cleanupInterval.count()) + "h";

        // Security settings
        json["security"]["allowedOrigins"] = security.allowedOrigins;

        // Logging settings
        json["logging"]["level"] = logging.level;
        json["logging"]["file"] = logging.file;
        json["logging"]["maxFileSize"] = StringUtilities::toString(logging.maxFileSize) + "B";
        json["logging"]["maxFiles"] = logging.maxFiles;

        // Directory settings
        json["directories"]["useSystemDirectories"] = directories.useSystemDirectories;
        json["directories"]["dataPath"] = directories.dataPath;

        return json.dump(2);
    }

    std::chrono::seconds ServerConfig::parseDuration(String const& duration) const
    {
        std::regex durationRegex(R"((\d+)([smhd])?)");
        std::smatch matches;

        std::string const durationText(duration.asPointer(), duration.getLength());
        if (std::regex_match(durationText, matches, durationRegex))
        {
            int value = StringUtilities::tryParseInt32(matches[1].str()).getValueOr(0);
            String unit = matches[2].str();

            if (unit == "s" || unit.isEmpty())
                return std::chrono::seconds(value);
            else if (unit == "m")
                return std::chrono::seconds(value * 60);
            else if (unit == "h")
                return std::chrono::seconds(value * 3600);
            else if (unit == "d")
                return std::chrono::seconds(value * 86400);
        }

        // Default to seconds if parsing fails
        try
        {
            return std::chrono::seconds(StringUtilities::tryParseInt32(duration).getValueOr(0));
        }
        catch (...)
        {
            return std::chrono::seconds(0);
        }
    }

    size_t ServerConfig::parseSize(String const& size) const
    {
        std::regex sizeRegex(R"((\d+)\s*([KMGT]?B?))");
        std::smatch matches;

        std::string const sizeText(size.asPointer(), size.getLength());
        if (std::regex_match(sizeText, matches, sizeRegex))
        {
            auto parsed = StringUtilities::tryParseUInt64(matches[1].str());
            size_t value = static_cast<size_t>(parsed.getValueOr(0ULL));
            String unit = matches[2].str();

            std::transform(unit.begin(), unit.end(), unit.begin(), ::toupper);

            if (unit == "KB" || unit == "K")
                return value * 1024;
            else if (unit == "MB" || unit == "M")
                return value * 1024 * 1024;
            else if (unit == "GB" || unit == "G")
                return value * 1024 * 1024 * 1024;
            else if (unit == "TB" || unit == "T")
                return value * 1024ULL * 1024 * 1024 * 1024;
            else
                return value; // Assume bytes
        }

        // Try to parse as plain number
        try
        {
            auto parsed2 = StringUtilities::tryParseUInt64(size);
            return static_cast<size_t>(parsed2.getValueOr(0ULL));
        }
        catch (...)
        {
            return 0;
        }
    }
}
