#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/Platform/SharedLibrary.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Result.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/TypeInfo/TypeDescriptor.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Extensions/Module.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/Service.hpp"

#include <chrono>
#include <filesystem>

namespace Mosaic
{
    // Callback invoked when one or more extensions changed on disk (batched)
    using ExtensionDirectoryChangedCallback = std::function<void(Vector<ExtensionInfo> const&)>;
    // Extension manifest and module constants
    constexpr char ExtensionManifestFilename[] = "extension.json";
    constexpr char ModuleManifestFilename[] = "module.json";

    class ExtensionService final : public Service
    {
    public:
        /// App-declared built-in extension (folder name / display name).
        /// Built-ins are always loaded, excluded from extensions/enabled, and cannot be disabled.
        struct BuiltInExtension
        {
            String id;   // directory name under Extensions/
            String name; // extension name (usually same as id)
            bool required = true;
        };

    private:
        struct LoadedModule final
        {
            std::unique_ptr<Module> module;
            Platform::SharedLibraryHandle handle = nullptr;
            bool isStatic = false;
            bool isInitialized = false;
            ModuleInfo info;
        };

        bool initialized = false;

        ProviderService* providerService = nullptr;

        Vector<ExtensionInfo> extensions;             // loaded extensions
        Vector<ExtensionInfo> availableExtensions;    // discovered from disk (may not be loaded)
        HashMap<String, String> extensionNameToPath;  // name -> directory
        HashMap<String, LoadedModule> loadedModules;

        struct DeferredUnload final
        {
            String extensionId;
            String extensionName;
        };

        HashSet<String> unloadingExtensions;     // Track extensions being unloaded
        Vector<DeferredUnload> deferredUnloads;  // Extensions to unload on next update

        struct DeferredLoad final
        {
            String extensionName;
        };
        Vector<DeferredLoad> deferredLoads;  // Extensions to load on next update

        // Extension event callbacks
        Delegate<void(String const&)> extensionLoadedCallbacks;     // After load
        Delegate<void(String const&)> extensionUnloadingCallbacks;  // Before unload
        Delegate<void(String const&)> extensionUnloadedCallbacks;   // After unload
        Delegate<void()> availableExtensionsRefreshedCallbacks;     // After available extensions are refreshed

        // Declared module names from discovered extension manifests
        HashSet<String> declaredStaticModules;

        Vector<SettingsCategory> applicationSettingsCategories;
        Vector<ExtensionInfo> builtInExtensions;
        Vector<BuiltInExtension> configuredBuiltInExtensions;

        // Extension directory monitoring
        using DirectoryModificationTime = std::filesystem::file_time_type;
        mutable std::chrono::steady_clock::time_point lastExtensionCheck;
        mutable std::chrono::seconds extensionCheckInterval{30};  // Default 30 seconds
        mutable HashMap<String, DirectoryModificationTime> directoryModTimes;
        mutable bool autoRefreshEnabled = true;
        // Per-extension directory monitoring
        using ExtensionModificationTimes = HashMap<String, DirectoryModificationTime>;  // name -> aggregate mtime
        mutable ExtensionModificationTimes extensionDirectoryModTimes;

        // Extension monitoring callbacks
        mutable Delegate<void(Vector<ExtensionInfo> const&)> extensionDirectoryChangedCallbacks;

        // Per-module type tracking
        HashMap<String, HashSet<TypeId>> moduleTypeRegistrations;
        HashMap<TypeId, String> typeToModule;
        // Preserve descriptors for forced-unregister to re-register on reload
        HashMap<String, HashMap<TypeId, TypeDescriptor*>> stagedDescriptorsByModule;

    public:
        ExtensionService(ProviderService* providerService);
        ~ExtensionService();

        // Lifecycle
        bool initialize();
        void finalize();

        bool isInitialized() const
        {
            return initialized;
        }

        /// Configure which extensions are built-in for this app. Must be called before initialize().
        void setBuiltInExtensions(Vector<BuiltInExtension> builtins);

        Vector<BuiltInExtension> const& getConfiguredBuiltInExtensions() const
        {
            return configuredBuiltInExtensions;
        }

        bool isConfiguredAsBuiltIn(String const& extensionName) const;

        // Extension management
        bool loadExtensionFromPath(String const& extensionDirectory);
        enum class LoadExtensionError
        {
            NotFound,
            AlreadyLoaded,
            Failed,
        };

        Result<std::monostate, LoadExtensionError> loadExtensionByName(String const& extensionName);
        void unloadExtensionByName(String const& extensionName);

        // High-level extension management with automatic persistence
        bool enableExtension(String const& extensionName);
        bool disableExtension(String const& extensionName);
        void loadEnabledExtensions();
        Vector<String> getEnabledExtensionNames() const;

        Vector<ExtensionInfo> getExtensions() const
        {
            Vector<ExtensionInfo> allExtensions = extensions;
            // Include built-in extensions in the list
            allExtensions.insert(allExtensions.end(), builtInExtensions.begin(), builtInExtensions.end());
            return allExtensions;
        }

        ExtensionInfo* getExtensionById(Ark::UUID const& extensionId);
        ExtensionInfo* getExtensionByName(String const& extensionName);

        // Discovery
        Vector<ExtensionInfo> getAvailableExtensions() const
        {
            Vector<ExtensionInfo> allAvailable = availableExtensions;
            // Include built-in extensions in the available list
            allAvailable.insert(allAvailable.end(), builtInExtensions.begin(), builtInExtensions.end());
            return allAvailable;
        }

        // Extension validation
        struct ValidationError
        {
            enum class Type
            {
                InvalidManifest,
                MissingModule,
                MissingDependency,
                Other,
                libMosai
            };

            Type type;
            String message;
            String details;
        };

        struct ValidationResult
        {
            bool isValid = true;
            Vector<ValidationError> errors;
        };

        ValidationResult validateExtensionHealth(String const& extensionId) const;
        ValidationResult validateAvailableExtension(ExtensionInfo const& extension) const;
        bool hasValidationErrors(String const& extensionId) const;

        // Dependency checking
        bool hasActiveDependents(String const& extensionId) const;
        Vector<String> getActiveDependents(String const& extensionId) const;

        // User extension management
        String importExtension(String const& sourcePath);  // Returns extension ID on success, empty on failure
        bool removeUserExtension(String const& extensionId);
        Vector<ExtensionInfo> getUserExtensions();
        String getUserExtensionsDirectory() const;

        // Module management
        bool loadModule(String const& modulePath);
        bool loadStaticModule(String const& moduleName);
        void unloadModule(String const& moduleName);
        Vector<String> getLoadedModules() const;
        ModuleInfo getModuleInfo(String const& moduleName) const;
        Module* getModule(String const& moduleName) const;

        // Provider service access
        ProviderService* getProviderService() const;

        // Auto-discovery
        void refreshAvailableExtensions();
        void loadDeclaredStaticModules();

        // Extension directory monitoring
        void checkForExtensionChanges() const;
        void setAutoRefreshEnabled(bool enabled);
        bool isAutoRefreshEnabled() const;
        void setExtensionCheckInterval(std::chrono::seconds interval);
        std::chrono::seconds getExtensionCheckInterval() const;

        // Extension directory change notifications (per extension)
        CallbackHandle addExtensionDirectoryChangedCallback(ExtensionDirectoryChangedCallback callback);
        void removeExtensionDirectoryChangedCallback(CallbackHandle handle);

        // Deferred unloading
        void processDeferredUnloads();
        void requestDeferredUnload(String const& extensionName);

        // Deferred loading
        void processDeferredLoads();
        void requestDeferredLoad(String const& extensionName);

        // Settings management
        Vector<SettingsCategory> getAllSettingsCategories() const;
        SettingsCategory* getSettingsCategory(String const& categoryId);
        ExtensionInfo* getExtensionForSettingsCategory(String const& categoryId);

        // Application settings registration (for built-in app settings)
        void registerSettingsCategory(SettingsCategory const& category);
        void unregisterSettingsCategory(String const& categoryId);

        // Extension event callbacks
        CallbackHandle addExtensionLoadedCallback(std::function<void(String const&)> callback);  // After load
        void removeExtensionLoadedCallback(CallbackHandle handle);
        CallbackHandle addExtensionUnloadingCallback(std::function<void(String const&)> callback);  // Before unload
        void removeExtensionUnloadingCallback(CallbackHandle handle);
        CallbackHandle addExtensionUnloadedCallback(std::function<void(String const&)> callback);  // After unload
        void removeExtensionUnloadedCallback(CallbackHandle handle);

        // Available extensions refresh callbacks
        // Alias for callbacks invoked when available extensions are refreshed
        using AvailableExtensionsRefreshedCallbackType = std::function<void()>;  // Callback invoked after refreshAvailableExtensions()
        CallbackHandle addAvailableExtensionsRefreshedCallback(AvailableExtensionsRefreshedCallbackType callback);
        void removeAvailableExtensionsRefreshedCallback(CallbackHandle handle);

        // Extension path access
        String getExtensionPath(String const& extensionId) const;

        // Built-in extension management
        void registerBuiltInExtension(ExtensionInfo const& extensionInfo);
        Vector<ExtensionInfo> getBuiltInExtensions() const;
        bool loadAllBuiltInExtensions();  // Returns false if any required builtin fails to load

        // Lookup helpers
        /// \brief Return the owning ExtensionInfo for a given registered type id, or nullptr if not found
        ExtensionInfo* getExtensionForType(TypeId typeId) const;

        // Per-module type tracking
        HashSet<TypeId> getTypesForModule(String const& moduleName) const;
        Optional<String> getModuleForType(TypeId typeId) const;
        void registerTypeForModule(TypeId typeId, String const& moduleName);

    private:
        // Extension loading
        bool parseExtensionManifest(String const& manifestPath, ExtensionInfo& info, bool registerSettings = false);
        bool validateExtension(ExtensionInfo const& info);
        void loadExtensionModules(ExtensionInfo const& info);
        void registerBuiltInCommands();

        // User extension helpers
        bool validateUserExtension(String const& sourcePath);
        bool copyExtensionWithFiltering(String const& sourcePath, String const& destPath);
        bool shouldIncludeModule(String const& modulePath) const;

        // Module loading helpers
        bool loadDynamicModule(String const& modulePath);
        void unloadDynamicModule(String const& moduleName);
        bool resolveDependencies(Vector<String> const& dependencies);
        bool loadExtensionDependencies(String const& extensionId, Vector<String> const& dependencies);

        // Helper method for safe module cleanup
        void finalizeLoadedModule(LoadedModule& loadedModule, String const& moduleName);

        // Platform compatibility helper
        bool shouldSkipPlatformSpecificModule(String const& moduleName) const;

        // Provider management
        void initializeProviders();

        // Settings parsing helpers
        static SettingType parseSettingType(String const& typeStr);
        void finalizeProviders();
        bool isExtensionSupported(String const& extension, Vector<String> const& supportedExtensions) const;

        // Built-in extension registration
        bool registerBuiltInExtensions();  // Returns false if any required builtin is missing

        // Extension directory monitoring helpers
        void updateDirectoryModificationTimes() const;
        bool hasDirectoryChanged(String const& dirPath, DirectoryModificationTime& lastModTime) const;
        Vector<String> getExtensionDirectories() const;
        void registerMonitoringSettings();
        DirectoryModificationTime getExtensionAggregateWriteTime(ExtensionInfo const& ext) const;

        // Extension persistence helpers
        void persistEnabledExtensions();

        // Per-module type tracking helpers
        void unregisterTypesForModule(String const& moduleName);
        void logTypeRegistrationSummary() const;

        Platform::SharedLibraryHandle loadDynamicLibrary(String const& path);

        // Built-in dependency validation
        bool validateBuiltInDependencyIsolation() const;

        // Global load ordering
        bool computeGlobalLoadOrderForEnabled(Vector<String> const& enabledNames, Vector<String>& outOrderedNames) const;
    };

    // Global module loading context functions for type registration tracking
    void setCurrentLoadingModule(String const& moduleName);
    void clearCurrentLoadingModule();
    String const* getCurrentLoadingModule();
    void notifyExtensionServiceTypeRegistration(TypeId typeId, String const& moduleName);
}
