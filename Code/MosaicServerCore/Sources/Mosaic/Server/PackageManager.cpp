#include "Mosaic/Server/PackageManager.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Server/ServerConfig.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <regex>

#include <stb_image.h>

namespace Mosaic::Server
{
    PackageManager::PackageManager(const ServerConfig* config)
        : config(config)
    {
        if (config)
        {
            packagesPath = config->getResolvedPackagesPath();
            assetsPath = config->getResolvedAssetsPath();
            tempPath = config->getResolvedTempPath();
        }
    }

    PackageManager::~PackageManager()
    {
        shutdown();
    }

    bool PackageManager::initialize()
    {
        try
        {
            // Create required directories
            FileUtilities::createDirectories(packagesPath);
            FileUtilities::createDirectories(assetsPath);
            FileUtilities::createDirectories(tempPath);

            MOSAIC_LOG_INFO("PackageManager", "Package manager initialized");
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to initialize: {}", e.what());
            return false;
        }
    }

    void PackageManager::shutdown()
    {
        cleanupTempFiles();
        MOSAIC_LOG_INFO("PackageManager", "Package manager shutdown");
    }

    Optional<PackageInfo> PackageManager::extractPackage(String const& packagePath,
                                                         String const& extractPath,
                                                         ProgressCallback callback)
    {
        if (!isValidZipFile(packagePath))
        {
            logError("extractPackage", "Invalid ZIP file: " + packagePath);
            return nilOption;
        }

        String workingPath = extractPath;
        bool ownsTempDir = false;
        if (workingPath.isEmpty())
        {
            workingPath = generateTempPath("extract");
            ownsTempDir = true;
        }

        reportProgress(callback, "Extracting package", 0.1f);

        MOSAIC_LOG_INFO("PackageManager", "Attempting to extract ZIP to: {}", workingPath);
        if (!extractZipFile(packagePath, workingPath))
        {
            logError("extractPackage", "ZIP extraction failed for: " + packagePath + " to: " + workingPath);
            MOSAIC_LOG_ERROR("PackageManager", "ZIP EXTRACTION FAILED - Check if file is a valid ZIP archive");
            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        MOSAIC_LOG_INFO("PackageManager", "ZIP extraction successful, listing contents...");
        auto contents = listFiles(workingPath);
        for (const auto& file : contents)
        {
            MOSAIC_LOG_INFO("PackageManager", "Found file: {}", file);
        }

        reportProgress(callback, "Parsing manifests", 0.5f);

        // Look for marketplace.json (required manifest)
        String marketplaceManifest = workingPath + "/marketplace.json";
        MOSAIC_LOG_INFO("PackageManager", "Looking for marketplace.json at: {}", marketplaceManifest);

        if (!fileExists(marketplaceManifest))
        {
            logError("extractPackage", "marketplace.json not found at: " + marketplaceManifest);
            MOSAIC_LOG_ERROR("PackageManager", "MISSING marketplace.json - Your ZIP must contain marketplace.json at the root level");
            MOSAIC_LOG_ERROR("PackageManager", "Available files in ZIP:");

            for (const auto& file : contents)
            {
                MOSAIC_LOG_ERROR("PackageManager", "  - {}", file);
            }

            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        MOSAIC_LOG_INFO("PackageManager", "Found marketplace.json, attempting to read...");

        // Parse marketplace manifest
        std::ifstream mktFile{std::string(marketplaceManifest)};
        if (!mktFile.is_open())
        {
            logError("extractPackage", "Failed to open marketplace.json for reading: " + marketplaceManifest);
            MOSAIC_LOG_ERROR("PackageManager", "CANNOT READ marketplace.json - File permissions or corruption issue");
            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        String mktContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());
        MOSAIC_LOG_INFO("PackageManager", "Read marketplace.json content ({} bytes)", mktContent.getCount());

        if (mktContent.isEmpty())
        {
            logError("extractPackage", "marketplace.json is empty");
            MOSAIC_LOG_ERROR("PackageManager", "EMPTY marketplace.json - File has no content");
            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        MOSAIC_LOG_INFO("PackageManager", "Parsing marketplace.json manifest...");
        PackageInfo info = parseMarketplaceManifest(mktContent);

        if (info.name.isEmpty())
        {
            logError("extractPackage", "Failed to parse marketplace.json - no name found");
            MOSAIC_LOG_ERROR("PackageManager", "INVALID marketplace.json - Could not parse manifest or missing name field");
            MOSAIC_LOG_ERROR("PackageManager", "marketplace.json content preview: {}", mktContent.substring(0, 200));
            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        MOSAIC_LOG_INFO("PackageManager", "Successfully parsed marketplace.json for: {}", info.name);

        // Now patch extension.json with marketplace data
        reportProgress(callback, "Patching extension manifest", 0.6f);

        if (!patchExtensionManifest(workingPath, info))
        {
            logError("extractPackage", "Failed to patch extension.json with marketplace data");
            MOSAIC_LOG_ERROR("PackageManager", "PATCH FAILED - Could not merge marketplace data into extension.json");
            if (ownsTempDir)
            {
                deleteDirectory(workingPath);
            }

            return nilOption;
        }

        reportProgress(callback, "Processing images and icon", 0.7f);

        // Extract images and icon specified in metadata (only if marketplace.json was provided)
        extractPackageImages(workingPath, info);

        reportProgress(callback, "Completing extraction", 0.9f);

        reportProgress(callback, "Package extracted", 1.0f);

        if (ownsTempDir)
        {
            deleteDirectory(workingPath);
        }
        return info;
    }

    bool PackageManager::extractPackageFiles(String const& packagePath, String const& extractPath)
    {
        return extractZipFile(packagePath, extractPath);
    }

    ValidationResult PackageManager::validatePackage(String const& packagePath)
    {
        ValidationResult result;

        MOSAIC_LOG_INFO("PackageManager", "Validating package: {}", packagePath);

        if (!fileExists(packagePath))
        {
            logError("validatePackage", "Package file not found: " + packagePath);
            result.addError("Package file not found");
            return result;
        }

        MOSAIC_LOG_INFO("PackageManager", "Package file exists, size: {} bytes", getFileSize(packagePath));

        if (!isValidZipFile(packagePath))
        {
            logError("validatePackage", "Invalid package archive: " + packagePath);
            result.addError("Invalid package archive - file is corrupted or not a valid .mosaicpkg file");
            return result;
        }

        MOSAIC_LOG_INFO("PackageManager", "Package format validation passed");

        // Check file size
        size_t fileSize = getFileSize(packagePath);
        if (config && fileSize > config->getServices().marketplace.maxPackageSize)
        {
            result.addError("Package exceeds maximum size limit");
            return result;
        }

        // Extract and validate contents
        String tempExtractPath = generateTempPath("validate");
        auto packageInfo = extractPackage(packagePath, tempExtractPath);

        if (!packageInfo)
        {
            logError("validatePackage", "Failed to extract package contents from: " + packagePath);
            result.addError("Failed to extract package contents or parse manifests");
            return result;
        }

        // Validate extension manifest (technical fields only - marketplace.json overrides metadata)
        auto extValidation = validateExtensionManifest(tempExtractPath + "/extension.json");
        result.errors.insert(result.errors.end(), extValidation.errors.begin(), extValidation.errors.end());
        result.warnings.insert(result.warnings.end(), extValidation.warnings.begin(), extValidation.warnings.end());

        // Validate marketplace manifest (required - contains overriding metadata fields)
        if (fileExists(tempExtractPath + "/marketplace.json"))
        {
            auto mktValidation = validateMarketplaceManifest(tempExtractPath + "/marketplace.json");
            result.errors.insert(result.errors.end(), mktValidation.errors.begin(), mktValidation.errors.end());
            result.warnings.insert(result.warnings.end(), mktValidation.warnings.begin(), mktValidation.warnings.end());
        }
        else
        {
            result.addError("marketplace.json is required for publishing");
        }

        // Validate modules exist: ensure module directories are present in extracted content
        for (const auto& module : packageInfo->modules)
        {
            String moduleDir = tempExtractPath + "/" + module;
            if (!FileUtilities::exists(moduleDir) || !FileUtilities::isDirectory(moduleDir))
            {
                result.addError("Module directory not found: " + module);
            }
        }

        // Cleanup temp files
        deleteDirectory(tempExtractPath);

        result.isValid = result.errors.isEmpty();
        if (result.isValid)
        {
            result.message = "Package validation successful";
        }
        else
        {
            result.message = "Package validation failed with " + StringUtilities::toString(result.errors.getCount()) + " errors";
        }

        return result;
    }

    ValidationResult PackageManager::validateExtensionManifest(String const& manifestPath)
    {
        ValidationResult result;

        if (!fileExists(manifestPath))
        {
            result.addError("extension.json not found");
            return result;
        }

        std::ifstream file{std::string(manifestPath)};
        if (!file.is_open())
        {
            result.addError("Cannot read extension.json");
            return result;
        }

        String content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        if (content.isEmpty())
        {
            result.addError("extension.json is empty");
            return result;
        }

        try
        {
            auto json = nlohmann::json::parse(content);

            // Only validate technical fields - marketplace.json overrides name, version, etc.
            if (!json.contains("modules"))
                result.addError("Missing required field: modules");

            // Validate version format
            if (json.contains("version"))
            {
                String version = json["version"];
                if (!validateVersion(version))
                {
                    result.addWarning("Version format may not follow semantic versioning");
                }
            }

            // Validate modules array
            if (json.contains("modules") && json["modules"].is_array())
            {
                if (json["modules"].empty())
                {
                    result.addError("Extension must have at least one module");
                }
            }
        }
        catch (const std::exception& e)
        {
            result.addError("Invalid JSON format: " + String(e.what()));
        }

        result.isValid = result.errors.isEmpty();
        return result;
    }

    ValidationResult PackageManager::validateMarketplaceManifest(String const& manifestPath)
    {
        ValidationResult result;

        // Marketplace manifest is REQUIRED for publishing (contains overriding metadata)
        if (!fileExists(manifestPath))
        {
            result.addError("marketplace.json is required and not found");
            return result;
        }

        std::ifstream file{std::string(manifestPath)};
        if (!file.is_open())
        {
            result.addError("Cannot read marketplace.json");
            return result;
        }

        String content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        if (content.isEmpty())
        {
            result.addError("marketplace.json is empty");
            return result;
        }

        try
        {
            auto json = nlohmann::json::parse(content);

            // Validate required fields
            if (!json.contains("name"))
                result.addError("Missing required field: name");
            if (!json.contains("version"))
                result.addError("Missing required field: version");

            // Validate version format
            if (json.contains("version"))
            {
                String version = json["version"];
                if (!validateVersion(version))
                {
                    result.addWarning("Version format may not follow semantic versioning: " + version);
                }
            }

            // Validate optional fields have correct types
            if (json.contains("description") && !json["description"].is_string())
                result.addError("Description field must be a string");

            if (json.contains("author") && !json["author"].is_string())
                result.addError("Author field must be a string");

            if (json.contains("categories") && !json["categories"].is_array())
                result.addError("Categories field must be an array");

            if (json.contains("platforms") && !json["platforms"].is_array())
                result.addError("Platforms field must be an array");

            if (json.contains("tags") && !json["tags"].is_array())
                result.addError("Tags field must be an array");

            if (json.contains("images") && !json["images"].is_array())
                result.addError("Images field must be an array");

            if (json.contains("publisher") && !json["publisher"].is_object())
                result.addError("Publisher field must be an object");

            if (json.contains("marketplace") && !json["marketplace"].is_object())
                result.addError("Marketplace field must be an object");

            // Validate icon field and check if it's square
            if (json.contains("icon") && json["icon"].is_string())
            {
                String iconPath = json["icon"];
                if (!iconPath.isEmpty())
                {
                    // Get the directory containing the manifest to construct full path
                    Path manifestDir = Path(manifestPath).parentPath();
                    String fullIconPath = (manifestDir / iconPath).string();

                    if (!fileExists(fullIconPath))
                    {
                        result.addError("Icon file not found: " + iconPath);
                    }
                    else if (!validateIconIsSquare(fullIconPath))
                    {
                        result.addError("Icon must be square (width = height): " + iconPath);
                    }
                }
            }
        }
        catch (const std::exception& e)
        {
            result.addError("Invalid JSON format in marketplace.json: " + String(e.what()));
        }

        result.isValid = result.errors.isEmpty();
        return result;
    }

    ValidationResult PackageManager::validateModules(const Vector<String>& modulePaths)
    {
        ValidationResult result;

        for (const auto& modulePath : modulePaths)
        {
            if (!fileExists(modulePath))
            {
                result.addError("Module not found: " + modulePath);
            }
        }

        result.isValid = result.errors.isEmpty();
        return result;
    }

    String PackageManager::storePackage(String const& packagePath, const PackageInfo& info)
    {
        String storagePath = generatePackagePath(info.id, info.version);

        try
        {
            FileUtilities::createDirectories(Path(storagePath).parentPath());

            // Extract original upload
            String extractPath = generateTempPath("store_extract");
            if (!extractZipFile(packagePath, extractPath))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to extract uploaded package for repack: {}", packagePath);
                // Fallback: store original as-is
                FileUtilities::copyFile(packagePath, storagePath, true);
                return storagePath;
            }

            // Patch extension.json using marketplace.json if present
            String const marketplaceManifestPath = extractPath + "/marketplace.json";
            if (fileExists(marketplaceManifestPath))
            {
                try
                {
                    std::ifstream mktFile{std::string(marketplaceManifestPath)};
                    String marketplaceContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());
                    PackageInfo marketplaceInfo = parseMarketplaceManifest(marketplaceContent);

                    if (!marketplaceInfo.name.isEmpty())
                    {
                        (void)patchExtensionManifest(extractPath, marketplaceInfo);
                    }
                }
                catch (const std::exception& e)
                {
                    MOSAIC_LOG_WARNING("PackageManager", "Exception while patching extension.json during store: {}", e.what());
                }
            }

            // Collect top-level entries to package
            Vector<String> inputs;

            for (auto const& p : FileUtilities::listEntries(Path(extractPath), true, true))
            {
                inputs.append(p.string());
            }

            // Build final mosaicpkg at storagePath
            if (!createZipFile(storagePath, inputs))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to create final package at {}", storagePath);
                deleteDirectory(extractPath);
                return "";
            }

            deleteDirectory(extractPath);
            MOSAIC_LOG_INFO("PackageManager", "Package rebuilt and stored: {} -> {}", packagePath, storagePath);
            return storagePath;
        }
        catch (const std::exception& e)
        {
            logError("storePackage", e.what());
            return "";
        }
    }

    bool PackageManager::removePackage(String const& extensionId)
    {
        try
        {
            // Find and remove all versions of the package
            String extensionDir = packagesPath + "/" + extensionId;
            if (FileUtilities::exists(extensionDir))
            {
                std::filesystem::remove_all(std::string(extensionDir));
            }

            // Remove assets
            removeAssets(extensionId);

            MOSAIC_LOG_INFO("PackageManager", "Package removed: {}", extensionId);
            return true;
        }
        catch (const std::exception& e)
        {
            logError("removePackage", e.what());
            return false;
        }
    }

    String PackageManager::getPackagePath(String const& extensionId, String const& platform)
    {
        // For now, return the stored package path (platform-agnostic)
        return packagesPath + "/" + extensionId + "/" + extensionId + ".mosaicpkg";
    }

    String PackageManager::storeAsset(String const& assetPath, String const& extensionId, String const& assetType)
    {
        String storagePath = generateAssetPath(extensionId, assetType);

        try
        {
            FileUtilities::createDirectories(Path(storagePath).parentPath());
            FileUtilities::copyFile(assetPath, storagePath);
            return storagePath;
        }
        catch (const std::exception& e)
        {
            logError("storeAsset", e.what());
            return "";
        }
    }

    bool PackageManager::removeAssets(String const& extensionId)
    {
        try
        {
            String assetDir = assetsPath + "/" + extensionId;
            if (FileUtilities::exists(assetDir))
            {
                std::filesystem::remove_all(std::string(assetDir));
            }

            return true;
        }
        catch (const std::exception& e)
        {
            logError("removeAssets", e.what());
            return false;
        }
    }

    String PackageManager::getAssetPath(String const& extensionId, String const& assetName)
    {
        return assetsPath + "/" + extensionId + "/" + assetName;
    }

    Vector<String> PackageManager::getAssetUrls(String const& extensionId)
    {
        Vector<String> urls;

        try
        {
            String assetDir = assetsPath + "/" + extensionId;
            if (FileUtilities::exists(assetDir))
            {
                for (auto const& p : FileUtilities::listFiles(Path(assetDir)))
                {
                    String filename = p.filename();
                    urls.append("/api/v1/extensions/" + extensionId + "/assets/" + filename);
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("getAssetUrls", e.what());
        }

        return urls;
    }

    // File operations implementation
    bool PackageManager::copyFile(String const& source, String const& destination)
    {
        try
        {
            // Ensure destination directory exists
            FileUtilities::createDirectories(Path(destination).parentPath());

            // Copy the file
            FileUtilities::copyFile(source, destination, true);

            // Verify the copy succeeded
            bool success = FileUtilities::exists(destination);
            if (success)
            {
                MOSAIC_LOG_DEBUG("PackageManager", "File copied successfully: {} -> {}", source, destination);
            }
            else
            {
                MOSAIC_LOG_ERROR("PackageManager", "File copy failed (destination doesn't exist): {} -> {}", source, destination);
            }

            return success;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Exception during file copy: {} -> {} - {}", source, destination, e.what());
            return false;
        }
    }
    bool PackageManager::moveFile(String const& source, String const& destination)
    {
        try
        {
            FileUtilities::createDirectories(Path(destination).parentPath());
            FileUtilities::rename(source, destination);
            return FileUtilities::exists(destination) && !FileUtilities::exists(source);
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Exception during file move: {} -> {} - {}", source, destination, e.what());
            return false;
        }
    }
    bool PackageManager::deleteFile(String const& filePath)
    {
        try
        {
            if (FileUtilities::exists(filePath))
            {
                FileUtilities::remove(filePath);
            }

            return !FileUtilities::exists(filePath);
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Exception during file delete: {} - {}", filePath, e.what());
            return false;
        }
    }

    bool PackageManager::createDirectory(String const& dirPath)
    {
        try
        {
            FileUtilities::createDirectories(dirPath);
            return FileUtilities::exists(dirPath);
        }
        catch (const std::exception& e)
        {
            logError("createDirectory", "Failed to create directory " + dirPath + ": " + e.what());
            return false;
        }
    }

    bool PackageManager::deleteDirectory(String const& dirPath)
    {
        try
        {
            if (FileUtilities::exists(dirPath))
            {
                FileUtilities::removeAll(dirPath);
            }

            return !FileUtilities::exists(dirPath);
        }
        catch (const std::exception& e)
        {
            logError("deleteDirectory", "Failed to delete directory " + dirPath + ": " + e.what());
            return false;
        }
    }

    // Utility functions
    String PackageManager::calculateFileHash(String const& filePath)
    {
        return "";
    } // TODO

    size_t PackageManager::getFileSize(String const& filePath)
    {
        try
        {
            return FileUtilities::fileSize(filePath);
        }
        catch (...)
        {
            return 0;
        }
    }

    bool PackageManager::fileExists(String const& filePath)
    {
        return FileUtilities::exists(filePath);
    }

    Vector<String> PackageManager::listFiles(String const& directoryPath, String const& extension)
    {
        Vector<String> files;

        try
        {
            if (!FileUtilities::exists(directoryPath))
            {
                return files;
            }

            // Shallow files first
            for (auto const& p : FileUtilities::listFiles(Path(directoryPath)))
            {
                if (extension.isEmpty() || p.string().endsWith(extension))
                {
                    files.append(p.string());
                }
            }
            // Recurse into subdirectories
            for (auto const& d : FileUtilities::listDirectories(Path(directoryPath)))
            {
                auto sub = listFiles(d.string(), extension);
                files.insert(files.end(), sub.begin(), sub.end());
            }
        }
        catch (const std::exception& e)
        {
            logError("listFiles", "Failed to list files in " + directoryPath + ": " + e.what());
        }

        return files;
    }

    bool PackageManager::cleanupTempFiles()
    {
        try
        {
            if (FileUtilities::exists(tempPath))
            {
                for (auto const& p : FileUtilities::listEntries(Path(tempPath), true, true))
                {
                    FileUtilities::removeAll(p);
                }
            }

            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool PackageManager::cleanupOldPackages(int maxAge)
    {
        return true;
    } // TODO
    size_t PackageManager::getTotalStorageUsed()
    {
        return 0;
    } // TODO

    // Archive operations (simplified stubs for now)
    bool PackageManager::isValidZipFile(String const& zipPath)
    {
        MOSAIC_LOG_INFO("PackageManager", "Checking if file is valid Mosaic package: {}", zipPath);

        bool isValid = zipPath.endsWith(".mosaicpkg");

        MOSAIC_LOG_INFO("PackageManager", "Package validation result: {} (extension check)", isValid);
        return isValid;
    }

    Vector<String> PackageManager::listZipContents(String const& zipPath)
    {
        MOSAIC_LOG_ERROR("PackageManager", "ZIP LISTING NOT IMPLEMENTED - listZipContents is a stub");
        return {};
    }

    bool PackageManager::extractZipFile(String const& zipPath, String const& extractPath)
    {
        MOSAIC_LOG_INFO("PackageManager", "Extracting ZIP: {} -> {}", zipPath, extractPath);

        // Create extraction directory
        if (!createDirectory(extractPath))
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to create extraction directory: {}", extractPath);
            return false;
        }

        // Test if unzip command is available first
        int testResult = std::system("which unzip > /dev/null 2>&1");
        if (testResult != 0)
        {
            MOSAIC_LOG_ERROR("PackageManager", "UNZIP COMMAND NOT FOUND - 'unzip' is not available on this system");
            MOSAIC_LOG_ERROR("PackageManager", "Install unzip: brew install unzip (macOS) or apt-get install unzip (Linux)");
            return false;
        }

        MOSAIC_LOG_INFO("PackageManager", "unzip command found, proceeding with extraction");

        // Test if source file is readable
        std::ifstream testFile(std::string(zipPath), std::ios::binary);
        if (!testFile.is_open())
        {
            MOSAIC_LOG_ERROR("PackageManager", "Cannot read source file: {}", zipPath);
            return false;
        }
        testFile.close();

        MOSAIC_LOG_INFO("PackageManager", "Source file is readable, size: {} bytes", getFileSize(zipPath));

        // Use system unzip command with verbose output for debugging
        String command = "cd \"" + extractPath + "\" && unzip -o \"" + zipPath + "\" 2>&1";
        MOSAIC_LOG_INFO("PackageManager", "Running unzip command: {}", command);

        // Capture command output for debugging
        FILE* pipe = popen(command.asPointer(), "r");
        if (!pipe)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to execute unzip command");
            return false;
        }

        char buffer[256];
        String output;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
        {
            output += buffer;
        }

        int result = pclose(pipe);

        MOSAIC_LOG_INFO("PackageManager", "Unzip command output: {}", output);

        if (result == 0)
        {
            MOSAIC_LOG_INFO("PackageManager", "ZIP extraction successful");

            // List extracted files
            auto extractedFiles = listFiles(extractPath);
            MOSAIC_LOG_INFO("PackageManager", "Extracted {} files:", extractedFiles.getCount());

            for (const auto& file : extractedFiles)
            {
                MOSAIC_LOG_INFO("PackageManager", "  - {}", file);
            }

            return true;
        }
        else
        {
            MOSAIC_LOG_ERROR("PackageManager", "ZIP extraction failed with exit code: {}", result);
            MOSAIC_LOG_ERROR("PackageManager", "Command output: {}", output);

            // Try to determine the specific error
            if (output.findFirst("cannot find zipfile directory") != String::InvalidIndex)
            {
                MOSAIC_LOG_ERROR("PackageManager", "FILE IS NOT A VALID ZIP ARCHIVE");
            }
            else if (output.findFirst("bad zipfile offset") != String::InvalidIndex)
            {
                MOSAIC_LOG_ERROR("PackageManager", "ZIP FILE IS CORRUPTED");
            }
            else if (output.findFirst("cannot find or open") != String::InvalidIndex)
            {
                MOSAIC_LOG_ERROR("PackageManager", "CANNOT ACCESS ZIP FILE - Check file path and permissions");
            }

            return false;
        }
    }

    bool PackageManager::createZipFile(String const& zipPath, const Vector<String>& filePaths)
    {
        MOSAIC_LOG_INFO("PackageManager", "Creating ZIP: {} with {} files", zipPath, filePaths.getCount());

        if (filePaths.isEmpty())
        {
            MOSAIC_LOG_ERROR("PackageManager", "No files provided for ZIP creation");
            return false;
        }

        // Test if zip command is available first
        int testResult = std::system("which zip > /dev/null 2>&1");
        if (testResult != 0)
        {
            MOSAIC_LOG_ERROR("PackageManager", "ZIP COMMAND NOT FOUND - 'zip' is not available on this system");
            return false;
        }

        // Create parent directory for zip file
        Path zipDir = Path(zipPath).parentPath();
        if (!zipDir.isEmpty())
        {
            FileUtilities::createDirectories(zipDir);
        }

        // Build zip command - we need to cd to the common directory first
        String workingDir;
        if (!filePaths.isEmpty())
        {
            // Use parent directory of first file as working directory
            Path firstFilePath(filePaths[0]);
            workingDir = firstFilePath.parentPath().string();
            if (workingDir.isEmpty())
                workingDir = ".";
        }

        String command = "cd \"" + workingDir + "\" && zip -r \"" + zipPath + "\"";

        // Add each file/directory relative to working directory
        for (const auto& filePath : filePaths)
        {
            Path fullPath(filePath);
            Path relativePath = fullPath.relative(Path(workingDir));
            command += " \"" + relativePath.string() + "\"";
        }

        command += " 2>&1";

        MOSAIC_LOG_INFO("PackageManager", "Running zip command: {}", command);

        // Execute zip command and capture output
        FILE* pipe = popen(command.asPointer(), "r");
        if (!pipe)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to execute zip command");
            return false;
        }

        char buffer[256];
        String output;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
        {
            output += buffer;
        }

        int result = pclose(pipe);

        MOSAIC_LOG_INFO("PackageManager", "Zip command output: {}", output);

        if (result == 0)
        {
            MOSAIC_LOG_INFO("PackageManager", "ZIP creation successful: {}", zipPath);
            return true;
        }
        else
        {
            MOSAIC_LOG_ERROR("PackageManager", "ZIP creation failed with exit code: {}", result);
            MOSAIC_LOG_ERROR("PackageManager", "Command output: {}", output);
            return false;
        }
    }

    String PackageManager::createLeanPackage(String const& extensionId, String const& originalPackagePath)
    {
        MOSAIC_LOG_INFO("PackageManager", "Creating lean package for extension: {}", extensionId);

        // Create temporary directories
        String extractPath = generateTempPath("lean_extract");
        String buildPath = generateTempPath("lean_build");
        String leanPackagePath = generateTempPath("lean_package") + ".mosaicpkg";

        try
        {
            // Step 1: Extract original package
            if (!extractZipFile(originalPackagePath, extractPath))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to extract original package: {}", originalPackagePath);
                return "";
            }

            // Step 2: Parse marketplace manifest first (contains ID needed for patching)
            String extensionManifestPath = extractPath + "/extension.json";
            String marketplaceManifestPath = extractPath + "/marketplace.json";

            if (!fileExists(extensionManifestPath))
            {
                MOSAIC_LOG_ERROR("PackageManager", "extension.json not found in package");
                return "";
            }

            if (!fileExists(marketplaceManifestPath))
            {
                MOSAIC_LOG_ERROR("PackageManager", "marketplace.json not found in package");
                return "";
            }

            // Read and parse marketplace manifest first
            std::ifstream mktFile{std::string(marketplaceManifestPath)};
            String marketplaceContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());
            mktFile.close();

            PackageInfo marketplaceInfo = parseMarketplaceManifest(marketplaceContent);
            if (marketplaceInfo.id.isEmpty())
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to parse marketplace.json");
                return "";
            }

            MOSAIC_LOG_INFO("PackageManager", "Marketplace info loaded - ID: {}", marketplaceInfo.id);

            // Step 2.1: Patch extension.json with marketplace data BEFORE parsing it
            if (!patchExtensionManifest(extractPath, marketplaceInfo))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to patch extension.json with marketplace data");
                return "";
            }

            // Step 2.2: Now read and parse the patched extension manifest
            std::ifstream extFile{std::string(extensionManifestPath)};
            String extensionContent((std::istreambuf_iterator<char>(extFile)), std::istreambuf_iterator<char>());
            extFile.close();

            MOSAIC_LOG_INFO("PackageManager", "Patched extension.json content ({} bytes): {}", extensionContent.getCount(), extensionContent.substring(0, 500));

            PackageInfo extensionInfo = parseExtensionManifest(extensionContent);
            if (extensionInfo.id.isEmpty())
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to parse patched extension.json - no ID found");
                MOSAIC_LOG_ERROR("PackageManager", "Extension content preview: {}", extensionContent.substring(0, 200));
                return "";
            }

            MOSAIC_LOG_INFO("PackageManager", "Parsed patched manifests - extension modules: {}", extensionInfo.modules.getCount());

            // Step 3: Create lean build directory
            if (!createDirectory(buildPath))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to create build directory: {}", buildPath);
                return "";
            }

            // Step 4: Create patched extension.json
            nlohmann::json patchedExtension;
            try
            {
                patchedExtension = nlohmann::json::parse(extensionContent);
            }
            catch (const std::exception& e)
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to parse extension.json JSON: {}", e.what());
                return "";
            }

            // Patch with marketplace data (name, author, version, categories, description)
            patchedExtension["name"] = marketplaceInfo.name;
            patchedExtension["author"] = marketplaceInfo.author;
            patchedExtension["version"] = marketplaceInfo.version;
            patchedExtension["categories"] = marketplaceInfo.categories;

            if (!marketplaceInfo.description.isEmpty())
            {
                patchedExtension["description"] = marketplaceInfo.description;
            }

            // Handle icon field - simplify path or remove if file doesn't exist
            if (!marketplaceInfo.icon.isEmpty())
            {
                String originalIconPath = extractPath + "/" + marketplaceInfo.icon;
                if (fileExists(originalIconPath))
                {
                    // Extract just the filename
                    size_t lastSlash = marketplaceInfo.icon.findLastOf('/');
                    String iconFilename = (lastSlash != String::InvalidIndex) ? String(marketplaceInfo.icon.substring(lastSlash + 1)) : String(marketplaceInfo.icon);

                    patchedExtension["icon"] = iconFilename;

                    // Copy icon to build directory
                    String targetIconPath = buildPath + "/" + iconFilename;

                    if (!copyFile(originalIconPath, targetIconPath))
                    {
                        MOSAIC_LOG_WARNING("PackageManager", "Failed to copy icon file: {}", originalIconPath);
                        patchedExtension.erase("icon");
                    }
                    else
                    {
                        MOSAIC_LOG_INFO("PackageManager", "Copied icon: {} -> {}", originalIconPath, targetIconPath);
                    }
                }
                else
                {
                    MOSAIC_LOG_WARNING("PackageManager", "Icon file not found: {}, removing from manifest", originalIconPath);
                    patchedExtension.erase("icon");
                }
            }
            else
            {
                // Remove icon field if it exists but is empty
                patchedExtension.erase("icon");
            }

            // Write patched extension.json
            String patchedManifestPath = buildPath + "/extension.json";
            std::ofstream patchedFile{std::string(patchedManifestPath)};
            patchedFile << patchedExtension.dump(2);
            patchedFile.close();

            MOSAIC_LOG_INFO("PackageManager", "Created patched extension.json");

            // Step 5: Copy module directories
            Vector<String> filesToPackage;
            filesToPackage.append(patchedManifestPath);

            for (const auto& moduleName : extensionInfo.modules)
            {
                String sourceModuleDir = extractPath + "/" + moduleName;
                String targetModuleDir = buildPath + "/" + moduleName;

                if (FileUtilities::exists(sourceModuleDir) && FileUtilities::isDirectory(sourceModuleDir))
                {
                    // Copy entire module directory
                    try
                    {
                        std::filesystem::copy(std::string(sourceModuleDir), std::string(targetModuleDir), std::filesystem::copy_options::recursive);
                        filesToPackage.append(targetModuleDir);
                        MOSAIC_LOG_INFO("PackageManager", "Copied module directory: {}", moduleName);
                    }
                    catch (const std::exception& e)
                    {
                        MOSAIC_LOG_ERROR("PackageManager", "Failed to copy module {}: {}", moduleName, e.what());
                    }
                }
                else
                {
                    MOSAIC_LOG_WARNING("PackageManager", "Module directory not found: {}", sourceModuleDir);
                }
            }

            // Step 6: Create lean package
            if (!createZipFile(leanPackagePath, filesToPackage))
            {
                MOSAIC_LOG_ERROR("PackageManager", "Failed to create lean package ZIP");
                return "";
            }

            MOSAIC_LOG_INFO("PackageManager", "Successfully created lean package: {}", leanPackagePath);

            // Cleanup extract directory (keep lean package for serving)
            deleteDirectory(extractPath);
            deleteDirectory(buildPath);

            return leanPackagePath;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Error creating lean package: {}", e.what());

            // Cleanup on error
            deleteDirectory(extractPath);
            deleteDirectory(buildPath);
            deleteFile(leanPackagePath);

            return "";
        }
    }

    PackageInfo PackageManager::parseExtensionManifest(String const& manifestContent)
    {
        PackageInfo info;

        try
        {
            MOSAIC_LOG_DEBUG("PackageManager", "Parsing extension manifest - content length: {}", manifestContent.getCount());
            auto json = nlohmann::json::parse(manifestContent);
            MOSAIC_LOG_DEBUG("PackageManager", "JSON parsed successfully, checking for id field...");

            if (json.contains("id"))
            {
                info.id = json["id"];
                MOSAIC_LOG_DEBUG("PackageManager", "Found id field: '{}'", info.id);
            }
            else
            {
                MOSAIC_LOG_ERROR("PackageManager", "extension.json missing 'id' field - available keys:");
                for (auto& [key, value] : json.items())
                {
                    MOSAIC_LOG_ERROR("PackageManager", "  - {}", key);
                }
            }

            if (json.contains("name"))
                info.name = json["name"];
            if (json.contains("version"))
                info.version = json["version"];
            if (json.contains("description"))
                info.description = json["description"];
            if (json.contains("author"))
                info.author = json["author"];
            if (json.contains("homepage"))
                info.homepage = json["homepage"];
            if (json.contains("license"))
                info.license = json["license"];

            if (json.contains("categories") && json["categories"].is_array())
            {
                for (const auto& cat : json["categories"])
                {
                    info.categories.append(cat);
                }
            }

            if (json.contains("modules") && json["modules"].is_array())
            {
                for (const auto& mod : json["modules"])
                {
                    info.modules.append(mod);
                }
            }

            if (json.contains("dependencies") && json["dependencies"].is_array())
            {
                for (const auto& dep : json["dependencies"])
                {
                    // dependencies removed from simplified schema
                    // info.dependencies.append(dep);
                }
            }
        }
        catch (const std::exception& e)
        {
            logError("parseExtensionManifest", e.what());
        }

        return info;
    }

    String PackageManager::fixupJsonContent(String const& jsonContent)
    {
        std::string fixed = std::string(jsonContent);

        // Fix 1: Remove trailing commas before closing braces/brackets
        // This handles cases like: "key": "value",} or "item",]
        std::regex trailingCommaRegex(R"(,\s*([}\]]))");
        fixed = std::regex_replace(fixed, trailingCommaRegex, "$1");

        // Fix 2: Remove JavaScript-style comments
        std::regex singleLineCommentRegex(R"(//[^\n\r]*)");
        fixed = std::regex_replace(fixed, singleLineCommentRegex, "");

        std::regex multiLineCommentRegex(R"(/\*.*?\*/)");
        fixed = std::regex_replace(fixed, multiLineCommentRegex, "");

        // Fix 3: Handle unquoted keys (simple cases)
        std::regex unquotedKeyRegex(R"((\n|\{|,)\s*([a-zA-Z_][a-zA-Z0-9_]*)\s*:)");
        fixed = std::regex_replace(fixed, unquotedKeyRegex, R"($1"$2":)");

        // Fix 4: Fix single quotes to double quotes
        // This is more complex and dangerous, so we'll be conservative
        // Only fix obvious string values, not keys
        std::regex singleQuoteRegex(R"(:\s*'([^']*)')");
        fixed = std::regex_replace(fixed, singleQuoteRegex, R"(: "$1")");

        return fixed;
    }

    PackageInfo PackageManager::parseMarketplaceManifest(String const& manifestContent)
    {
        PackageInfo info;

        try
        {
            // First attempt: Try parsing as-is, then with fixup if needed
            nlohmann::json json;
            String workingContent = manifestContent;
            bool wasFixed = false;

            try
            {
                json = nlohmann::json::parse(manifestContent);
            }
            catch (const nlohmann::json::parse_error& e)
            {
                MOSAIC_LOG_INFO("PackageManager", "JSON Parse Error detected, attempting automatic fixup...");
                MOSAIC_LOG_INFO("PackageManager", "  Original Error: {}", e.what());

                // Try to fix common JSON issues
                workingContent = fixupJsonContent(manifestContent);
                wasFixed = true;

                try
                {
                    json = nlohmann::json::parse(workingContent);
                    MOSAIC_LOG_INFO("PackageManager", "✅ JSON fixup successful! Automatically fixed syntax issues.");
                }
                catch (const nlohmann::json::parse_error& e2)
                {
                    MOSAIC_LOG_ERROR("PackageManager", "JSON Parse Error (after fixup attempt):");
                    MOSAIC_LOG_ERROR("PackageManager", "  Original Error: {}", e.what());
                    MOSAIC_LOG_ERROR("PackageManager", "  At byte: {}", e.byte);
                    MOSAIC_LOG_ERROR("PackageManager", "  After Fixup Error: {}", e2.what());

                    // Show context around the original error
                    size_t errorPos = e.byte;
                    size_t contextStart = (errorPos > 50) ? errorPos - 50 : 0;
                    size_t contextEnd = std::min(errorPos + 50, manifestContent.getCount());
                    String context = manifestContent.substring(contextStart, contextEnd - contextStart);

                    MOSAIC_LOG_ERROR("PackageManager", "  Context around original error: {}", context);
                    logError("parseMarketplaceManifest", "JSON syntax error (unfixable): " + String(e2.what()));
                    return info; // Return empty info
                }
            }

            // Validate required fields
            if (!json.contains("name") || !json["name"].is_string() || json["name"].get<String>().isEmpty())
            {
                MOSAIC_LOG_ERROR("PackageManager", "marketplace.json missing required 'name' field");
                logError("parseMarketplaceManifest", "Missing or invalid 'name' field in marketplace.json");
                return info;
            }

            if (!json.contains("version") || !json["version"].is_string() || json["version"].get<String>().isEmpty())
            {
                MOSAIC_LOG_ERROR("PackageManager", "marketplace.json missing required 'version' field");
                logError("parseMarketplaceManifest", "Missing or invalid 'version' field in marketplace.json");
                return info;
            }

            // Parse core fields safely
            info.name = json["name"].get<String>();
            if (json.contains("title") && json["title"].is_string())
                info.title = json["title"].get<String>();
            // Generate internal id from name (stable identifier)
            info.id = info.name;
            info.version = json["version"].get<String>();

            // Parse optional fields safely
            if (json.contains("description") && json["description"].is_string())
                info.description = json["description"].get<String>();
            if (json.contains("author") && json["author"].is_string())
                info.author = json["author"].get<String>();
            if (json.contains("icon") && json["icon"].is_string())
                info.icon = json["icon"].get<String>();

            // Parse arrays safely
            if (json.contains("categories") && json["categories"].is_array())
            {
                for (const auto& category : json["categories"])
                {
                    if (category.is_string())
                    {
                        info.categories.append(category.get<String>());
                    }
                }
            }

            if (json.contains("images") && json["images"].is_array())
            {
                for (const auto& image : json["images"])
                {
                    if (image.is_string())
                    {
                        info.images.append(image.get<String>());
                    }
                }
            }

            if (json.contains("platforms") && json["platforms"].is_array())
            {
                for (const auto& platform : json["platforms"])
                {
                    if (platform.is_string())
                    {
                        info.platforms.append(platform.get<String>());
                    }
                }
            }

            if (json.contains("tags") && json["tags"].is_array())
            {
                for (const auto& tag : json["tags"])
                {
                    if (tag.is_string())
                    {
                        info.tags.append(tag.get<String>());
                    }
                }
            }

            MOSAIC_LOG_INFO("PackageManager", "Successfully parsed marketplace.json for: {} v{}", info.name, info.version);

            if (wasFixed)
            {
                MOSAIC_LOG_INFO("PackageManager", "📝 Note: JSON was automatically corrected for common syntax issues (trailing commas, etc.)");
            }
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Unexpected error parsing marketplace.json: {}", e.what());
            logError("parseMarketplaceManifest", "Unexpected parsing error: " + String(e.what()));
        }

        return info;
    }

    bool PackageManager::patchExtensionManifest(String const& extractPath, const PackageInfo& marketplaceInfo)
    {
        String extensionManifestPath = extractPath + "/extension.json";

        // Check if extension.json exists
        if (!fileExists(extensionManifestPath))
        {
            logError("patchExtensionManifest", "extension.json not found at: " + extensionManifestPath);
            return false;
        }

        // Read existing extension.json
        std::ifstream extFile{std::string(extensionManifestPath)};
        if (!extFile.is_open())
        {
            logError("patchExtensionManifest", "Cannot read extension.json: " + extensionManifestPath);
            return false;
        }

        String extensionContent((std::istreambuf_iterator<char>(extFile)), std::istreambuf_iterator<char>());
        extFile.close();

        if (extensionContent.isEmpty())
        {
            logError("patchExtensionManifest", "extension.json is empty: " + extensionManifestPath);
            return false;
        }

        MOSAIC_LOG_INFO("PackageManager", "Patching extension.json with marketplace data for: {}", marketplaceInfo.id);

        try
        {
            // Parse existing extension.json
            nlohmann::json extensionJson = nlohmann::json::parse(extensionContent);

            // Patch with marketplace data - these fields override extension.json
            extensionJson["id"] = marketplaceInfo.id;
            extensionJson["name"] = marketplaceInfo.name;
            extensionJson["version"] = marketplaceInfo.version;
            extensionJson["description"] = marketplaceInfo.description;
            extensionJson["author"] = marketplaceInfo.author;

            if (!marketplaceInfo.categories.isEmpty())
            {
                extensionJson["categories"] = marketplaceInfo.categories;
            }

            if (!marketplaceInfo.icon.isEmpty())
            {
                // Handle icon field - simplify path or remove if file doesn't exist
                String originalIconPath = extractPath + "/" + marketplaceInfo.icon;
                if (fileExists(originalIconPath))
                {
                    // Extract just the filename for the extension.json
                    size_t lastSlash = marketplaceInfo.icon.findLastOf('/');
                    String iconFilename = (lastSlash != String::InvalidIndex) ? String(marketplaceInfo.icon.substring(lastSlash + 1)) : String(marketplaceInfo.icon);
                    extensionJson["icon"] = iconFilename;
                }
                else
                {
                    MOSAIC_LOG_WARNING("PackageManager", "Icon file not found: {}, removing from manifest", originalIconPath);
                    extensionJson.erase("icon");
                }
            }

            // Write the patched extension.json back to the file
            std::ofstream outFile{std::string(extensionManifestPath)};
            if (!outFile.is_open())
            {
                logError("patchExtensionManifest", "Cannot write to extension.json: " + extensionManifestPath);
                return false;
            }

            outFile << extensionJson.dump(2); // Pretty-printed JSON with 2-space indentation
            outFile.close();

            MOSAIC_LOG_INFO("PackageManager", "Successfully patched extension.json for: {}", marketplaceInfo.id);
            return true;
        }
        catch (const std::exception& e)
        {
            logError("patchExtensionManifest", "Failed to patch extension.json: " + String(e.what()));
            return false;
        }
    }

    void PackageManager::mergeManifestData(PackageInfo& extensionInfo, const PackageInfo& marketplaceInfo)
    {
        // Only merge marketplace-specific fields, not duplicates of extension.json fields
        if (!marketplaceInfo.shortDescription.isEmpty())
            extensionInfo.shortDescription = marketplaceInfo.shortDescription;
        if (!marketplaceInfo.longDescription.isEmpty())
            extensionInfo.longDescription = marketplaceInfo.longDescription;
        // isFeatured removed from simplified schema
        // if (marketplaceInfo.isFeatured)
        //     extensionInfo.isFeatured = marketplaceInfo.isFeatured;

        extensionInfo.keywords.insert(extensionInfo.keywords.end(),
                                      marketplaceInfo.keywords.begin(),
                                      marketplaceInfo.keywords.end());
        extensionInfo.images.insert(extensionInfo.images.end(),
                                    marketplaceInfo.images.begin(),
                                    marketplaceInfo.images.end());
    }

    String PackageManager::generatePackagePath(String const& extensionId, String const& version)
    {
        return packagesPath + "/" + extensionId + "/" + extensionId + "-" + version + ".mosaicpkg";
    }

    String PackageManager::generateAssetPath(String const& extensionId, String const& assetType)
    {
        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        return assetsPath + "/" + extensionId + "/" + assetType + "_" + StringUtilities::toString(timestamp);
    }

    String PackageManager::generateTempPath(String const& prefix)
    {
        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        return tempPath + "/" + prefix + "_" + StringUtilities::toString(timestamp);
    }

    String PackageManager::sanitizeFilename(String const& filename)
    {
        String sanitized = filename;
        std::replace_if(sanitized.begin(), sanitized.end(), [](char c)
                        {
                            return c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|';
                        },
                        '_');
        return sanitized;
    }

    bool PackageManager::validateManifestSchema(String const& manifestContent, bool isMarketplaceManifest)
    {
        return true;
    }

    bool PackageManager::validateVersion(String const& version)
    {
        return !version.isEmpty();
    }

    bool PackageManager::validateId(String const& id)
    {
        if (id.isEmpty())
        {
            return false;
        }

        // ID should follow reverse domain notation like com.company.extension
        // Allow alphanumeric, dots, hyphens, underscores
        for (char c : id)
        {
            if (!std::isalnum(c) && c != '.' && c != '-' && c != '_')
            {
                return false;
            }
        }

        // Should not start or end with a dot
        if (id.front() == '.' || id.back() == '.')
        {
            return false;
        }

        // Should not have consecutive dots
        if (id.findFirst("..") != String::InvalidIndex)
        {
            return false;
        }

        // Should have at least one dot (reverse domain format)
        if (id.findFirstOf('.') == String::InvalidIndex)
        {
            return false;
        }

        return true;
    }

    bool PackageManager::validateIconIsSquare(String const& iconPath)
    {
        if (iconPath.isEmpty() || !fileExists(iconPath))
        {
            return false;
        }

        // Use stb_image to get image dimensions without loading full pixel data
        int width, height, channels;
        int result = stbi_info(iconPath.asPointer(), &width, &height, &channels);

        if (result == 0)
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to read image info for: {} - {}", iconPath, stbi_failure_reason());
            return false;
        }

        bool isSquare = (width == height);
        if (!isSquare)
        {
            MOSAIC_LOG_INFO("PackageManager", "Icon is not square: {} ({}x{})", iconPath, width, height);
        }
        else
        {
            MOSAIC_LOG_DEBUG("PackageManager", "Icon is square: {} ({}x{})", iconPath, width, height);
        }

        return isSquare;
    }

    bool PackageManager::validatePlatforms(const Vector<String>& platforms)
    {
        return true;
    }

    bool PackageManager::validateCategories(const Vector<String>& categories)
    {
        return true;
    }

    void PackageManager::extractPackageImages(String const& extractPath, PackageInfo& info)
    {
        MOSAIC_LOG_INFO("PackageManager", "Extracting images and icon for extension: {}", info.id);
        MOSAIC_LOG_INFO("PackageManager", "Extract path: {}", extractPath);
        MOSAIC_LOG_INFO("PackageManager", "Assets path: {}", assetsPath);

        // Check if there are images or an icon to extract
        bool hasImages = !info.images.isEmpty();
        bool hasIcon = !info.icon.isEmpty();

        if (!hasImages && !hasIcon)
        {
            MOSAIC_LOG_INFO("PackageManager", "No image files or icon specified in metadata for {}", info.id);
            return;
        }

        // Create target directory for this extension's images
        String imageDir = assetsPath + "/images/" + info.id;
        MOSAIC_LOG_INFO("PackageManager", "Creating image directory: {}", imageDir);

        if (!createDirectory(imageDir))
        {
            MOSAIC_LOG_ERROR("PackageManager", "Failed to create image directory: {}", imageDir);
            return;
        }

        MOSAIC_LOG_INFO("PackageManager", "Image directory created successfully: {}", imageDir);

        // Extract icon if specified in marketplace.json
        if (hasIcon)
        {
            String iconSourcePath = extractPath + "/" + info.icon;
            MOSAIC_LOG_INFO("PackageManager", "Processing icon: source={}", iconSourcePath);

            if (fileExists(iconSourcePath))
            {
                // Extract filename from path
                size_t lastSlash = info.icon.findLastOf('/');
                String iconFilename = (lastSlash != String::InvalidIndex) ? String(info.icon.substring(lastSlash + 1)) : String(info.icon);

                String iconTargetPath = imageDir + "/" + iconFilename;
                MOSAIC_LOG_INFO("PackageManager", "Copying icon: {} -> {}", iconSourcePath, iconTargetPath);

                if (copyFile(iconSourcePath, iconTargetPath))
                {
                    // Verify the file was actually copied
                    if (fileExists(iconTargetPath))
                    {
                        // Update the icon path to the URL path that clients will use
                        String relativeIconUrl = "/api/v1/images/" + info.id + "/" + iconFilename;
                        info.icon = relativeIconUrl;
                        MOSAIC_LOG_INFO("PackageManager", "✅ Icon successfully copied and verified: {} -> {} (URL: {})", iconSourcePath, iconTargetPath, relativeIconUrl);
                    }
                    else
                    {
                        MOSAIC_LOG_ERROR("PackageManager", "❌ Icon copy claimed success but file doesn't exist: {}", iconTargetPath);
                        info.icon = ""; // Clear icon if verification failed
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("PackageManager", "❌ Failed to copy icon: {} -> {}", iconSourcePath, iconTargetPath);
                    info.icon = ""; // Clear icon if copy failed
                }
            }
            else
            {
                MOSAIC_LOG_ERROR("PackageManager", "❌ Icon source file not found: {}", iconSourcePath);
                info.icon = ""; // Clear icon if not found
            }
        }

        // Extract images if specified in marketplace.json
        Vector<String> validImages;
        for (const auto& imagePath : info.images)
        {
            String sourcePath = extractPath + "/" + imagePath;
            MOSAIC_LOG_INFO("PackageManager", "Processing image: source={}", sourcePath);

            if (fileExists(sourcePath))
            {
                // Extract filename from path
                size_t lastSlash = imagePath.findLastOf('/');
                String filename = (lastSlash != String::InvalidIndex) ? String(imagePath.substring(lastSlash + 1)) : String(imagePath);

                String targetPath = imageDir + "/" + filename;
                MOSAIC_LOG_INFO("PackageManager", "Copying image: {} -> {}", sourcePath, targetPath);

                if (copyFile(sourcePath, targetPath))
                {
                    // Verify the file was actually copied
                    if (fileExists(targetPath))
                    {
                        // Store URL path that clients will use
                        String relativeUrl = "/api/v1/images/" + info.id + "/" + filename;
                        validImages.append(relativeUrl);
                        MOSAIC_LOG_INFO("PackageManager", "✅ Image successfully copied and verified: {} -> {} (URL: {})", sourcePath, targetPath, relativeUrl);
                    }
                    else
                    {
                        MOSAIC_LOG_ERROR("PackageManager", "❌ Image copy claimed success but file doesn't exist: {}", targetPath);
                    }
                }
                else
                {
                    MOSAIC_LOG_ERROR("PackageManager", "❌ Failed to copy image: {} -> {}", sourcePath, targetPath);
                }
            }
            else
            {
                MOSAIC_LOG_ERROR("PackageManager", "❌ Image source file not found: {}", sourcePath);
            }
        }

        // Update info with only valid images
        info.images = validImages;

        MOSAIC_LOG_INFO("PackageManager", "Image and icon extraction complete for {}: images={}, icon={}", info.id, info.images.getCount(), info.icon.isEmpty() ? "none" : info.icon);
    }

    String PackageManager::detectFileType(String const& filePath)
    {
        return "";
    } // TODO
    bool PackageManager::isSupportedImageFormat(String const& filePath)
    {
        return true;
    } // TODO
    bool PackageManager::isSupportedArchiveFormat(String const& filePath)
    {
        return true;
    } // TODO

    void PackageManager::reportProgress(const ProgressCallback& callback, String const& operation, float progress)
    {
        if (callback)
        {
            callback(operation, progress);
        }
    }

    void PackageManager::logError(String const& operation, String const& error)
    {
        MOSAIC_LOG_ERROR("PackageManager", "{}: {}", operation, error);
    }

    void PackageManager::logWarning(String const& operation, String const& warning)
    {
        MOSAIC_LOG_WARNING("PackageManager", "{}: {}", operation, warning);
    }
}
