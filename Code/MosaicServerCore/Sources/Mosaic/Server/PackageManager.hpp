#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <functional>
#include <optional>

namespace Mosaic::Server
{

    class ServerConfig;

    struct PackageInfo
    {
        String id;    // internal server id (defaults to name)
        String name;  // identifier used by clients
        String title; // display name
        String version;
        String description;
        String author;
        String homepage;
        String license;
        Vector<String> categories;
        Vector<String> platforms;
        Vector<String> modules;
        SortedMap<String, String> settings;

        // Marketplace-specific metadata
        String shortDescription;
        String longDescription;
        Vector<String> keywords;
        Vector<String> images;
        String icon;
        Vector<String> tags;
    };

    struct ValidationResult
    {
        bool isValid = false;
        Vector<String> errors;
        Vector<String> warnings;
        String message;

        void addError(String const& error)
        {
            errors.append(error);
            isValid = false;
        }
        void addWarning(String const& warning)
        {
            warnings.append(warning);
        }
        bool hasErrors() const
        {
            return !errors.isEmpty();
        }
        bool hasWarnings() const
        {
            return !warnings.isEmpty();
        }
    };

    using ProgressCallback = std::function<void(String const&, float)>; // operation, progress (0.0-1.0)

    class PackageManager
    {
    private:
        const ServerConfig* config = nullptr;
        String packagesPath;
        String assetsPath;
        String tempPath;

    public:
        explicit PackageManager(const ServerConfig* config);
        ~PackageManager();

        MOSAIC_NON_COPYABLE_NON_MOVABLE(PackageManager)

        // Initialization
        bool initialize();
        void shutdown();

        // Package extraction
        Optional<PackageInfo> extractPackage(String const& packagePath,
                                             String const& extractPath = "",
                                             ProgressCallback callback = nullptr);
        bool extractPackageFiles(String const& packagePath, String const& extractPath);

        // Package validation
        ValidationResult validatePackage(String const& packagePath);
        ValidationResult validateExtensionManifest(String const& manifestPath);
        ValidationResult validateMarketplaceManifest(String const& manifestPath);
        ValidationResult validateModules(const Vector<String>& modulePaths);

        // Package storage
        String storePackage(String const& packagePath, const PackageInfo& info);
        bool removePackage(String const& extensionId);
        String getPackagePath(String const& extensionId, String const& platform = "");
        String generatePackagePath(String const& extensionId, String const& version);

        // Asset management
        String storeAsset(String const& assetPath, String const& extensionId, String const& assetType);
        bool removeAssets(String const& extensionId);
        String getAssetPath(String const& extensionId, String const& assetName);
        Vector<String> getAssetUrls(String const& extensionId);

        // Image and icon processing
        void extractPackageImages(String const& extractPath, PackageInfo& info);

        // File operations
        bool copyFile(String const& source, String const& destination);
        bool moveFile(String const& source, String const& destination);
        bool deleteFile(String const& filePath);
        bool createDirectory(String const& dirPath);
        bool deleteDirectory(String const& dirPath);

        // Utilities
        String calculateFileHash(String const& filePath);
        size_t getFileSize(String const& filePath);
        bool fileExists(String const& filePath);
        Vector<String> listFiles(String const& directoryPath, String const& extension = "");

        // Cleanup
        bool cleanupTempFiles();
        bool cleanupOldPackages(int maxAge = 30); // days
        size_t getTotalStorageUsed();

        // Archive operations (ZIP handling)
        bool isValidZipFile(String const& zipPath);
        Vector<String> listZipContents(String const& zipPath);
        bool extractZipFile(String const& zipPath, String const& extractPath);
        bool createZipFile(String const& zipPath, const Vector<String>& filePaths);

        // Lean package creation
        String createLeanPackage(String const& extensionId, String const& originalPackagePath);

    private:
        // Manifest parsing
        PackageInfo parseExtensionManifest(String const& manifestContent);
        PackageInfo parseMarketplaceManifest(String const& manifestContent);
        void mergeManifestData(PackageInfo& extensionInfo, const PackageInfo& marketplaceInfo);

        // Extension manifest patching
        bool patchExtensionManifest(String const& extractPath, const PackageInfo& marketplaceInfo);

        // JSON processing helpers
        String fixupJsonContent(String const& jsonContent);

        // Path helpers
        String generateAssetPath(String const& extensionId, String const& assetType);
        String generateTempPath(String const& prefix = "package");
        String sanitizeFilename(String const& filename);

        // Validation helpers
        bool validateManifestSchema(String const& manifestContent, bool isMarketplaceManifest);
        bool validateVersion(String const& version);
        bool validateId(String const& id);
        bool validatePlatforms(const Vector<String>& platforms);
        bool validateCategories(const Vector<String>& categories);
        bool validateIconIsSquare(String const& iconPath);

        // File type detection
        String detectFileType(String const& filePath);
        bool isSupportedImageFormat(String const& filePath);
        bool isSupportedArchiveFormat(String const& filePath);

        // Progress reporting
        void reportProgress(const ProgressCallback& callback, String const& operation, float progress);

        // Error handling
        void logError(String const& operation, String const& error);
        void logWarning(String const& operation, String const& warning);
    };
}
