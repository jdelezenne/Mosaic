#include "Mosaic/Extensions/ExtensionService.hpp"

#include "Ark/Cryptography/Sha1.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Extensions/CategoryOrder.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/Storage/TextUtilities.hpp"

#include <algorithm>
#include <deque>
#include <fstream>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    MOSAIC_ENUM_TYPE(SettingType)
    MOSAIC_ENUM_VALUE(SettingType, Unknown)
    MOSAIC_ENUM_VALUE(SettingType, Boolean)
    MOSAIC_ENUM_VALUE(SettingType, Integer)
    MOSAIC_ENUM_VALUE(SettingType, Float)
    MOSAIC_ENUM_VALUE(SettingType, String)
    MOSAIC_ENUM_VALUE(SettingType, StringArray)
    MOSAIC_ENUM_VALUE(SettingType, Enum)
    MOSAIC_ENUM_VALUE(SettingType, Color)

    // Global context to track currently loading module for type registration
    static thread_local String* g_currentLoadingModule = nullptr;

    ExtensionService::ExtensionService(ProviderService* providerService)
        : providerService(providerService)
    {
    }

    ExtensionService::~ExtensionService()
    {
        finalize();
    }

    void ExtensionService::setBuiltInExtensions(Vector<BuiltInExtension> builtins)
    {
        if (initialized)
        {
            MOSAIC_LOG_WARNING("Extensions", "setBuiltInExtensions ignored: ExtensionService already initialized");
            return;
        }

        configuredBuiltInExtensions = std::move(builtins);
    }

    bool ExtensionService::isConfiguredAsBuiltIn(String const& extensionName) const
    {
        return std::find_if(
                   configuredBuiltInExtensions.begin(), configuredBuiltInExtensions.end(), [&extensionName](BuiltInExtension const& builtin)
                   {
                       return builtin.name == extensionName || builtin.id == extensionName;
                   }) != configuredBuiltInExtensions.end();
    }

    bool ExtensionService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        initializeProviders();

        // First, enumerate the built-in extensions, validate and load them
        // This ensures built-in extensions are prioritized and loaded before any others
        if (!registerBuiltInExtensions())
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to register required built-in extensions");
            return false;
        }

        // Validate built-in dependency isolation (no built-in depends on non built-in)
        if (!validateBuiltInDependencyIsolation())
        {
            MOSAIC_LOG_ERROR("Extensions", "Built-in dependency validation failed");
            return false;
        }

        // Load all built-in extensions
        if (!loadAllBuiltInExtensions())
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to load required built-in extensions");
            return false;
        }

        // Discover additional extensions from disk
        refreshAvailableExtensions();

        // Initialize directory modification times for monitoring
        updateDirectoryModificationTimes();

        // Register extension monitoring settings
        registerMonitoringSettings();

        // Load statically linked modules explicitly declared by discovered manifests
        // loadDeclaredStaticModules();

        initialized = true;

        // TEST: Log type registration summary for testing/debugging
        logTypeRegistrationSummary();

        return true;
    }

    void ExtensionService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        // Finalize callback managers BEFORE unloading extensions to avoid destroying
        // function targets from modules after those modules have been unloaded
        extensionLoadedCallbacks.finalize();
        extensionUnloadingCallbacks.finalize();
        extensionUnloadedCallbacks.finalize();
        availableExtensionsRefreshedCallbacks.finalize();

        // Unload all extensions
        Vector<String> extensionNames;
        for (auto const& extension : extensions)
        {
            extensionNames.append(extension.name);
        }

        for (auto const& extensionName : extensionNames)
        {
            unloadExtensionByName(extensionName);
        }

        loadedModules.removeAll();
        extensions.removeAll();
        availableExtensions.removeAll();
        extensionNameToPath.removeAll();
        unloadingExtensions.removeAll();

        initialized = false;
    }

    void ExtensionService::finalizeLoadedModule(LoadedModule& loadedModule, String const& moduleName)
    {
        // Force-unregister mapped types; preserve descriptors for reload
        auto mapped = getTypesForModule(moduleName);

        if (!mapped.isEmpty())
        {
            MOSAIC_LOG_INFO("Extensions", "Force-unregistering {} types for module '{}'", mapped.getCount(), moduleName);

            auto& staged = stagedDescriptorsByModule[moduleName];

            for (auto const typeId : mapped)
            {
                auto const* td = TypeRegistry::get().findType(typeId);
                if (td != nullptr)
                {
                    staged[typeId] = const_cast<TypeDescriptor*>(td);
                }
                // Remove from registry indices without releasing descriptor
                TypeRegistry::get().unregisterType(typeId, /*releaseDescriptor*/ false);
            }
        }

        unregisterTypesForModule(moduleName);

        // Automatically cleanup any providers registered by this module
        if (loadedModule.module != nullptr)
        {
            auto& providerService = getService<ProviderService>();
            providerService.unregisterProvidersForModule(loadedModule.module.get());

            MOSAIC_LOG_DEBUG("Extensions", "Automatic provider cleanup completed for module: {}", moduleName);
        }

        // Finalize module for any custom cleanup
        if (loadedModule.module != nullptr)
        {
            loadedModule.module->finalize();
        }

        // Clear the module pointer before freeing the library to prevent use-after-free
        loadedModule.module.reset();

        // Free dynamic library if not static
        if (loadedModule.handle != nullptr && !loadedModule.isStatic)
        {
            Platform::freeSharedLibrary(loadedModule.handle);
            loadedModule.handle = nullptr;
        }
    }

    bool ExtensionService::shouldSkipPlatformSpecificModule(String const& moduleName) const
    {
        Vector<String> const platformNames = {"Windows", "macOS", "Linux"};

#if defined(MOSAIC_PLATFORM_WINDOWS)
        String const currentPlatform = platformNames[0];
#elif defined(MOSAIC_PLATFORM_MACOS)
        String const currentPlatform = platformNames[1];
#elif defined(__linux__)
        String const currentPlatform = platformNames[2];
#endif

        for (String const& platformName : platformNames)
        {
            if (platformName != currentPlatform && moduleName == platformName)
            {
                return true;
            }
        }

        return false;
    }

    CallbackHandle ExtensionService::addExtensionLoadedCallback(std::function<void(String const&)> callback)
    {
        CallbackHandle handle = extensionLoadedCallbacks.add(callback);
        MOSAIC_LOG_DEBUG("Extensions", "Registered extension loaded callback with handle: {}", handle);
        return handle;
    }

    void ExtensionService::removeExtensionLoadedCallback(CallbackHandle handle)
    {
        if (extensionLoadedCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("Extensions", "Unregistered extension loaded callback with handle: {}", handle);
        }
        else
        {
            MOSAIC_LOG_WARNING("Extensions", "Failed to unregister extension loaded callback - handle {} not found", handle);
        }
    }

    CallbackHandle ExtensionService::addExtensionUnloadingCallback(std::function<void(String const&)> callback)
    {
        CallbackHandle handle = extensionUnloadingCallbacks.add(callback);
        MOSAIC_LOG_DEBUG("Extensions", "Registered extension unloading callback with handle: {}", handle);
        return handle;
    }

    void ExtensionService::removeExtensionUnloadingCallback(CallbackHandle handle)
    {
        if (extensionUnloadingCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("Extensions", "Unregistered extension unloading callback with handle: {}", handle);
        }
        else
        {
            MOSAIC_LOG_WARNING("Extensions", "Failed to unregister extension unloading callback - handle {} not found", handle);
        }
    }

    CallbackHandle ExtensionService::addExtensionUnloadedCallback(std::function<void(String const&)> callback)
    {
        CallbackHandle handle = extensionUnloadedCallbacks.add(callback);
        MOSAIC_LOG_DEBUG("Extensions", "Registered extension unloaded callback with handle: {}", handle);
        return handle;
    }

    void ExtensionService::removeExtensionUnloadedCallback(CallbackHandle handle)
    {
        if (extensionUnloadedCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("Extensions", "Unregistered extension unloaded callback with handle: {}", handle);
        }
        else
        {
            MOSAIC_LOG_WARNING("Extensions", "Failed to unregister extension unloaded callback - handle {} not found", handle);
        }
    }

    CallbackHandle ExtensionService::addAvailableExtensionsRefreshedCallback(AvailableExtensionsRefreshedCallbackType callback)
    {
        CallbackHandle handle = availableExtensionsRefreshedCallbacks.add(callback);
        MOSAIC_LOG_DEBUG("Extensions", "Registered available extensions refreshed callback with handle: {}", handle);
        return handle;
    }

    void ExtensionService::removeAvailableExtensionsRefreshedCallback(CallbackHandle handle)
    {
        if (availableExtensionsRefreshedCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("Extensions", "Unregistered available extensions refreshed callback with handle: {}", handle);
        }
        else
        {
            MOSAIC_LOG_WARNING("Extensions", "Failed to unregister available extensions refreshed callback - handle {} not found", handle);
        }
    }

    String ExtensionService::getExtensionPath(String const& extensionName) const
    {
        return extensionNameToPath.getOrDefault(extensionName);
    }

    bool ExtensionService::loadExtensionFromPath(String const& extensionDirectory)
    {
        String const manifestPathJson = (Path(extensionDirectory) / ExtensionManifestFilename).string();
        String const manifestPathMosaic = (Path(extensionDirectory) / ExtensionManifestFilename).string();
        String const manifestPath = FileUtilities::exists(Path(manifestPathMosaic)) ? manifestPathMosaic : manifestPathJson;

        ExtensionInfo info;

        // Set ID from directory name BEFORE parsing so settings registration works
        info.name = Path(extensionDirectory).filename();
        info.id = Ark::Cryptography::uuidFromName(info.name.asPointer(), info.name.getCount());

        MOSAIC_LOG_INFO("Extensions", "Loading extension {} from path: '{}'", info.name, extensionDirectory);

        if (!parseExtensionManifest(manifestPath, info, true))
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to parse extension manifest: {}", manifestPath);
            return false;
        }

        info.path = extensionDirectory;

        if (!validateExtension(info))
        {
            MOSAIC_LOG_ERROR("Extensions", "Extension validation failed: {}", info.name);
            return false;
        }

        // Check if extension is already loaded
        auto const iter = std::find_if(extensions.begin(), extensions.end(), [&info](ExtensionInfo const& extension)
                                       {
                                           return extension.id == info.id;
                                       });

        if (iter != extensions.end())
        {
            MOSAIC_LOG_WARNING("Extensions", "Extension already loaded: {}", info.name);
            return false;
        }

        // Load extension dependencies first - all must succeed
        if (!loadExtensionDependencies(info.name, info.dependencies))
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to load dependencies for extension: {}", info.name);
            return false;
        }

        // Remember declared modules from this extension (for static builds)
        for (auto const& m : info.modules)
        {
            declaredStaticModules.insert(m.name);
        }

        // App determines builtin status - NEVER trust the manifest
        info.isBuiltIn = isConfiguredAsBuiltIn(info.name);

        // Load dynamic modules (if any are built as shared and present in Extensions folder)
        loadExtensionModules(info);

        extensions.append(info);

        // Trigger extension loaded callbacks AFTER extension is loaded and modules initialized
        MOSAIC_LOG_DEBUG("Extensions", "Triggering loaded callbacks for extension: {}", info.name);
        extensionLoadedCallbacks.trigger(info.name);

        return true;
    }

    void ExtensionService::unloadExtensionByName(String const& extensionName)
    {
        auto iter = std::find_if(
            extensions.cbegin(), extensions.cend(), [&extensionName](ExtensionInfo const& extension)
            {
                return extension.name == extensionName;
            });

        if (iter == extensions.end())
        {
            return;
        }

        ExtensionInfo const& info = *iter;

        // Check if extension is already being unloaded
        if (unloadingExtensions.find(info.name) != unloadingExtensions.end())
        {
            MOSAIC_LOG_WARNING("Extensions", "Extension {} already being unloaded", extensionName);
            return;
        }

        // Mark as being unloaded to prevent double-unload
        unloadingExtensions.insert(info.name);

        MOSAIC_LOG_INFO("Extensions", "Unloading extension: {}", extensionName);

        // Notify callbacks BEFORE unloading modules
        extensionUnloadingCallbacks.trigger(info.name);

        // Unload all modules for this extension
        // Use cached library names from validation - never compute here
        for (auto const& module : info.modules)
        {
            if (shouldSkipPlatformSpecificModule(module.name))
            {
                continue; // Skip unloading for platform-specific modules not for current platform
            }

            // Try the module name as-is first (for static modules)
            if (loadedModules.find(module.name) != loadedModules.end())
            {
                unloadModule(module.name);
            }
            else if (!module.path.isEmpty())
            {
                // For dynamic modules, use the cached library path from validation
                Path libraryPath(module.path);
                String const moduleKey = libraryPath.stem();

                if (loadedModules.find(moduleKey) != loadedModules.end())
                {
                    unloadModule(moduleKey);
                }
                else
                {
                    MOSAIC_LOG_WARNING("Extensions", "Module not found for unloading: {} (moduleKey: {})", module.name, moduleKey);
                }
            }
            else
            {
                // This should never happen if validation worked correctly
                assert(false && "Module has no library path cached - validation bug");
            }
        }

        // Notify callbacks about extension unload
        extensionUnloadedCallbacks.trigger(info.name);

        // Remove from unloading tracking
        unloadingExtensions.remove(info.name);

        extensions.removeAt(iter);
    }

    bool ExtensionService::enableExtension(String const& extensionName)
    {
        auto const result = loadExtensionByName(extensionName);
        bool const success = result.hasValue() || (result.isError() && result.getError() == LoadExtensionError::AlreadyLoaded);
        if (success)
        {
            persistEnabledExtensions();
        }
        return success;
    }

    bool ExtensionService::disableExtension(String const& extensionName)
    {
        if (isConfiguredAsBuiltIn(extensionName))
        {
            MOSAIC_LOG_WARNING("Extensions", "Cannot disable built-in extension: {}", extensionName);
            return false;
        }

        // Check if extension is currently loaded
        auto iter = std::find_if(extensions.begin(), extensions.end(), [&extensionName](ExtensionInfo const& extension)
                                 {
                                     return extension.name == extensionName;
                                 });

        if (iter != extensions.end())
        {
            if (iter->isBuiltIn)
            {
                MOSAIC_LOG_WARNING("Extensions", "Cannot disable built-in extension: {}", extensionName);
                return false;
            }

            unloadExtensionByName(extensionName);
            persistEnabledExtensions();
            return true;
        }

        return false; // Extension was not loaded
    }

    void ExtensionService::loadEnabledExtensions()
    {
        auto& settingsService = getService<SettingsService>();

        Vector<String> const enabled = settingsService.get<Vector<String>>("extensions/enabled");

        // Compute a global topological order across all enabled extensions
        Vector<String> ordered;
        if (computeGlobalLoadOrderForEnabled(enabled, ordered))
        {
            for (auto const& name : ordered)
            {
                loadExtensionByName(name);
            }
        }
        else
        {
            // Fallback: preserve the original order if topo sort failed (cycles or missing info)
            for (auto const& name : enabled)
            {
                loadExtensionByName(name);
            }
        }
    }

    // Ensure built-ins do not depend on non built-ins
    bool ExtensionService::validateBuiltInDependencyIsolation() const
    {
        // Build a set of built-in names for fast lookup
        HashSet<String> builtinNames;
        builtinNames.reserve(builtInExtensions.getCount());
        for (auto const& ext : builtInExtensions)
        {
            builtinNames.insert(ext.name);
        }

        bool ok = true;
        for (auto const& ext : builtInExtensions)
        {
            for (auto const& dep : ext.dependencies)
            {
                if (builtinNames.find(dep) == builtinNames.end())
                {
                    MOSAIC_LOG_ERROR("Extensions", "Built-in extension '{}' depends on non built-in '{}'", ext.name, dep);
                    ok = false;
                }
            }
        }
        return ok;
    }

    // Build a global topological order for enabled extensions based on their declared dependencies.
    // Only consider edges among enabled extensions; transitive non-enabled deps are handled by per-extension loader.
    bool ExtensionService::computeGlobalLoadOrderForEnabled(Vector<String> const& enabledNames, Vector<String>& outOrderedNames) const
    {
        outOrderedNames.removeAll();
        if (enabledNames.isEmpty())
        {
            return true;
        }

        // Map extension name -> ExtensionInfo (from available + built-ins)
        HashMap<String, const ExtensionInfo*> nameToInfo;
        for (auto const& e : availableExtensions)
        {
            nameToInfo[e.name] = &e;
        }
        for (auto const& e : builtInExtensions)
        {
            nameToInfo[e.name] = &e;
        }

        // Build adjacency and in-degree only among enabled set
        HashSet<String> enabledSet(enabledNames.begin(), enabledNames.end());
        HashMap<String, int> indegree;
        HashMap<String, Vector<String>> graph; // dep -> [dependents]

        for (auto const& name : enabledNames)
        {
            indegree[name] = 0;
        }

        for (auto const& name : enabledNames)
        {
            auto it = nameToInfo.find(name);
            if (it == nameToInfo.end() || it->second == nullptr)
            {
                // Unknown extension; allow loader to handle missing via existing path
                continue;
            }
            auto const& deps = it->second->dependencies;

            for (auto const& dep : deps)
            {
                if (enabledSet.find(dep) == enabledSet.end())
                {
                    // Ignore edges to non-enabled; they will be loaded on demand as dependencies
                    continue;
                }
                graph[dep].append(name);
                indegree[name] += 1;
            }
        }

        // Kahn's algorithm
        std::deque<String> q;
        for (auto const& kv : indegree)
        {
            if (kv.second == 0)
            {
                q.push_back(kv.first);
            }
        }

        while (!q.empty())
        {
            String u = q.front();
            q.pop_front();
            outOrderedNames.append(u);
            auto git = graph.find(u);
            if (git != graph.end())
            {
                for (auto const& v : git->second)
                {
                    auto idit = indegree.find(v);

                    if (idit != indegree.end())
                    {
                        idit->second -= 1;
                        if (idit->second == 0)
                        {
                            q.push_back(v);
                        }
                    }
                }
            }
        }

        // If not all nodes processed, there is a cycle among enabled extensions
        if (outOrderedNames.getCount() != indegree.getCount())
        {
            MOSAIC_LOG_WARNING("Extensions", "Detected cycle while computing global load order for enabled extensions; falling back to original order");
            outOrderedNames.removeAll();
            return false;
        }

        return true;
    }

    Vector<String> ExtensionService::getEnabledExtensionNames() const
    {
        Vector<String> extensionNames;
        extensionNames.reserve(extensions.getCount());

        for (auto const& extension : extensions)
        {
            // Only include non-builtin extensions
            if (!extension.isBuiltIn)
            {
                extensionNames.append(extension.name);
            }
        }

        return extensionNames;
    }

    void ExtensionService::persistEnabledExtensions()
    {
        auto settingsService = ServiceContainer::get().tryGetService<SettingsService>();
        if (settingsService != nullptr)
        {
            Vector<String> const enabledNames = getEnabledExtensionNames();
            settingsService->set<Vector<String>>("extensions/enabled", enabledNames);
            settingsService->save();
        }
    }

    ExtensionInfo* ExtensionService::getExtensionById(Ark::UUID const& extensionName)
    {
        // First check regular extensions
        auto iter = std::find_if(extensions.begin(), extensions.end(), [&extensionName](ExtensionInfo const& extension)
                                 {
                                     return extension.id == extensionName;
                                 });

        if (iter != extensions.end())
        {
            return &(*iter);
        }

        // Then check built-in extensions
        auto builtInIter = std::find_if(builtInExtensions.begin(), builtInExtensions.end(), [&extensionName](ExtensionInfo const& extension)
                                        {
                                            return extension.id == extensionName;
                                        });

        return (builtInIter != builtInExtensions.end()) ? &(*builtInIter) : nullptr;
    }

    ExtensionInfo* ExtensionService::getExtensionByName(String const& extensionName)
    {
        // First check regular extensions
        auto iter = std::find_if(extensions.begin(), extensions.end(), [&extensionName](ExtensionInfo const& extension)
                                 {
                                     return extension.name == extensionName;
                                 });

        if (iter != extensions.end())
        {
            return &(*iter);
        }

        // Then check built-in extensions
        auto builtInIter = std::find_if(
            builtInExtensions.begin(), builtInExtensions.end(), [&extensionName](ExtensionInfo const& extension)
            {
                return extension.name == extensionName;
            });

        return (builtInIter != builtInExtensions.end()) ? &(*builtInIter) : nullptr;
    }

    bool ExtensionService::loadModule(String const& modulePath)
    {
        Path const path(modulePath);
        String const moduleName = path.stem();

        // Check if already loaded
        if (loadedModules.find(moduleName) != loadedModules.end())
        {
            return true;
        }

        return loadDynamicModule(modulePath);
    }

    bool ExtensionService::loadStaticModule(String const& moduleName)
    {
        // Check if already loaded
        if (loadedModules.find(moduleName) != loadedModules.end())
        {
            return true;
        }

        // Snapshot types before load for diff-based association
        HashSet<TypeId> preLoadTypes;
        for (auto const* td : TypeRegistry::get().getAllTypes())
        {
            preLoadTypes.insert(td->typeId);
        }

        StaticModuleRegistry& registry = StaticModuleRegistry::get();

        Module* module = registry.createModule(moduleName);
        if (module == nullptr)
        {
            // Diff post-load to map new types to this module
            HashSet<TypeId> postLoadTypes;

            for (auto const* td : TypeRegistry::get().getAllTypes())
            {
                postLoadTypes.insert(td->typeId);
            }
            for (auto const& typeId : postLoadTypes)
            {
                if (preLoadTypes.find(typeId) == preLoadTypes.end())
                {
                    registerTypeForModule(typeId, moduleName);
                }
            }
            MOSAIC_LOG_ERROR("Extensions", "Failed to create static module: {}", moduleName);
            return false;
        }

        // Initialize the module
        if (!module->initialize())
        {
            // No-op
            MOSAIC_LOG_ERROR("Extensions", "Failed to initialize static module: {}", moduleName);
            return false;
        }

        // Clear module loading context after initialization
        clearCurrentLoadingModule();
        TypeRegistry::get().clearCurrentModuleContext();

        MOSAIC_LOG_INFO(moduleName, "Module initialized successfully");

        // Store the loaded module
        LoadedModule loadedModule;
        loadedModule.module = std::unique_ptr<Module>(module);
        loadedModule.info = {
            .id = Ark::Cryptography::uuidFromName(moduleName.asPointer(), moduleName.getCount()),
            .name = moduleName,
        };
        loadedModule.isStatic = true;
        loadedModule.isInitialized = true;

        loadedModules[moduleName] = std::move(loadedModule);

        return true;
    }

    void ExtensionService::unloadModule(String const& moduleName)
    {
        auto iter = loadedModules.find(moduleName);
        if (iter == loadedModules.end())
        {
            return;
        }

        LoadedModule& loadedModule = iter->second;

        // Check if already being unloaded to prevent double-unload
        if (!loadedModule.isInitialized)
        {
            MOSAIC_LOG_WARNING("Extensions", "Module {} already being unloaded", moduleName);
            return;
        }

        MOSAIC_LOG_INFO(moduleName, "Module unloading");

        // Mark as no longer initialized to prevent double-unload
        loadedModule.isInitialized = false;

        // Use shared cleanup logic
        finalizeLoadedModule(loadedModule, moduleName);

        // Now safe to erase from map
        loadedModules.remove(iter);
    }

    Vector<String> ExtensionService::getLoadedModules() const
    {
        Vector<String> moduleNames;
        moduleNames.reserve(loadedModules.getCount());

        for (auto const& pair : loadedModules)
        {
            moduleNames.append(pair.first);
        }

        return moduleNames;
    }

    ModuleInfo ExtensionService::getModuleInfo(String const& moduleName) const
    {
        auto const iter = loadedModules.find(moduleName);
        if (iter != loadedModules.end())
        {
            return iter->second.info;
        }

        return ModuleInfo{};
    }

    Module* ExtensionService::getModule(String const& moduleName) const
    {
        auto const iter = loadedModules.find(moduleName);
        if (iter != loadedModules.end())
        {
            return iter->second.module.get();
        }

        return nullptr;
    }

    void ExtensionService::refreshAvailableExtensions()
    {
        // Get the base directory for extension searches
        String baseDir;
        auto systemService = MOSAIC_SERVICE(SystemService);
        if (systemService != nullptr)
        {
            baseDir = systemService->getExecutableDirectory();
        }
        else
        {
            // Fallback to current working directory if SystemService not available yet
            baseDir = FileUtilities::currentPath().string();
        }

        Vector<String> baseSearchPaths;

        // Add user extensions directory first (highest priority)
        String const userExtensionsDir = getUserExtensionsDirectory();
        if (!userExtensionsDir.isEmpty())
        {
            baseSearchPaths.append(userExtensionsDir);
        }

// For macOS bundles, check both the MacOS directory and the Resources directory
#if defined(MOSAIC_MACOS_BUNDLE) && defined(MOSAIC_PLATFORM_MACOS)
        // Check if we're in a bundle structure (path contains .app/Contents/MacOS)
        if (baseDir.contains(".app/Contents/MacOS"))
        {
            // We're in a bundle - look in Resources directory first
            Path bundleDir = Path(baseDir).parentPath();
            Path resourcesDir = bundleDir / "Resources";

            MOSAIC_LOG_INFO("Extensions", "Detected macOS bundle, searching in Resources directory: {}", resourcesDir.string());

            baseSearchPaths.append((resourcesDir / "Extensions").string());
            baseSearchPaths.append((resourcesDir / "Plugins").string());

            // Also check the MacOS directory (for backward compatibility/fallback)
            baseSearchPaths.append((Path(baseDir) / "Extensions").string());
            baseSearchPaths.append((Path(baseDir) / "Plugins").string());
        }
        else
        {
            // Not in a bundle or development build - use executable directory
            baseSearchPaths.append((Path(baseDir) / "Extensions").string());
            baseSearchPaths.append((Path(baseDir) / "Plugins").string());
        }
#else
        // On other platforms, use executable directory
        baseSearchPaths.append((Path(baseDir) / "Extensions").string());
        baseSearchPaths.append((Path(baseDir) / "Plugins").string());
#endif

        availableExtensions.removeAll();
        extensionNameToPath.removeAll();
        HashSet<String> addedAvailableNames;
        for (String const& searchPath : baseSearchPaths)
        {
            if (!FileUtilities::exists(Path(searchPath)) || !FileUtilities::isDirectory(Path(searchPath)))
            {
                continue;
            }

            try
            {
                for (auto const& extensionDir : FileUtilities::listDirectories(Path(searchPath)))
                {
                    String const manifestMosaic = (extensionDir / ExtensionManifestFilename).string();
                    String const manifestJson = (extensionDir / ExtensionManifestFilename).string();
                    String const manifest = FileUtilities::exists(Path(manifestMosaic)) ? manifestMosaic : manifestJson;
                    ExtensionInfo info;

                    Path const extensionPath(extensionDir.string());
                    info.name = extensionPath.filename();
                    info.id = Ark::Cryptography::uuidFromName(info.name.asPointer(), info.name.getCount());

                    if (parseExtensionManifest(manifest, info))
                    {
                        info.path = extensionDir.string();
                        String const marketplaceManifestPath = (extensionDir / "marketplace.json").string();
                        info.hasMarketplaceManifest = FileUtilities::exists(Path(marketplaceManifestPath));

                        bool const isBuiltIn = isConfiguredAsBuiltIn(info.name);

                        if (extensionNameToPath.find(info.name) == extensionNameToPath.end())
                        {
                            extensionNameToPath[info.name] = info.path;
                        }

                        if (!isBuiltIn)
                        {
                            if (addedAvailableNames.find(info.name) == addedAvailableNames.end())
                            {
                                availableExtensions.append(info);
                                addedAvailableNames.insert(info.name);
                            }
                        }

                        for (auto const& m : info.modules)
                        {
                            declaredStaticModules.insert(m.name);
                        }
                    }
                }
            }
            catch (std::exception const& e)
            {
                MOSAIC_LOG_ERROR("Extensions", "Error scanning extension directory {}: {}", searchPath, e.what());
            }
        }

        // Also scan under Binaries/*/*/Extensions for manifests copied next to the app
        String const binariesDir = (Path(baseDir) / "Binaries").string();
        if (FileUtilities::exists(Path(binariesDir)) && FileUtilities::isDirectory(Path(binariesDir)))
        {
            try
            {
                for (auto const& osDir : FileUtilities::listDirectories(Path(binariesDir)))
                {
                    for (auto const& cfgDir : FileUtilities::listDirectories(osDir))
                    {
                        Path const extRoot = cfgDir / "Extensions";
                        if (!FileUtilities::exists(extRoot) || !FileUtilities::isDirectory(extRoot))
                            continue;
                        for (auto const& extDir : FileUtilities::listDirectories(extRoot))
                        {
                            String const manifestMosaic = (extDir / ExtensionManifestFilename).string();
                            String const manifestJson = (extDir / ExtensionManifestFilename).string();
                            String const manifest = FileUtilities::exists(Path(manifestMosaic)) ? manifestMosaic : manifestJson;
                            ExtensionInfo info;

                            Path extensionPath(extDir.string());
                            info.name = extensionPath.filename();
                            info.id = Ark::Cryptography::uuidFromName(info.name.asPointer(), info.name.getCount());

                            if (parseExtensionManifest(manifest, info))
                            {
                                info.path = extDir.string();
                                String const marketplaceManifestPath = (extDir / "marketplace.json").string();
                                info.hasMarketplaceManifest = FileUtilities::exists(Path(marketplaceManifestPath));
                                if (extensionNameToPath.find(info.name) == extensionNameToPath.end())
                                {
                                    extensionNameToPath[info.name] = info.path;
                                }
                                if (addedAvailableNames.find(info.name) == addedAvailableNames.end())
                                {
                                    availableExtensions.append(info);
                                    addedAvailableNames.insert(info.name);
                                }
                                for (auto const& m : info.modules)
                                {
                                    declaredStaticModules.insert(m.name);
                                }
                            }
                        }
                    }
                }
            }
            catch (std::exception const& e)
            {
                MOSAIC_LOG_ERROR("Extensions", "Error scanning Binaries for extensions: {}", e.what());
            }
        }

        // Notify listeners that available extensions list has been refreshed
        availableExtensionsRefreshedCallbacks.trigger();
    }

    Result<std::monostate, ExtensionService::LoadExtensionError> ExtensionService::loadExtensionByName(String const& extensionName)
    {
        auto alreadyLoaded = std::find_if(
                                 extensions.begin(), extensions.end(), [&extensionName](ExtensionInfo const& ext)
                                 {
                                     return ext.name == extensionName;
                                 }) != extensions.end();

        if (alreadyLoaded)
        {
            return makeError<std::monostate>(LoadExtensionError::AlreadyLoaded);
        }

        auto iter = extensionNameToPath.find(extensionName);
        if (iter == extensionNameToPath.end())
        {
            return makeError<std::monostate>(LoadExtensionError::NotFound);
        }

        bool const ok = loadExtensionFromPath(iter->second);
        if (!ok)
        {
            return makeError<std::monostate>(LoadExtensionError::Failed);
        }

        return Result<std::monostate, LoadExtensionError>::success(std::monostate{});
    }

    void ExtensionService::loadDeclaredStaticModules()
    {
        if (declaredStaticModules.isEmpty())
        {
            return;
        }

        StaticModuleRegistry& registry = StaticModuleRegistry::get();
        for (String const& moduleName : declaredStaticModules)
        {
            // Only attempt load if present in the registry (i.e., linked statically in this build)
            Vector<String> names = registry.getModuleNames();
            if (std::find(names.begin(), names.end(), moduleName) != names.end())
            {
                loadStaticModule(moduleName);
            }
        }
    }

    bool ExtensionService::parseExtensionManifest(String const& manifestPath, ExtensionInfo& info, bool registerSettings)
    {
        if (!FileUtilities::exists(Path(manifestPath)))
        {
            return false;
        }

        std::ifstream file(manifestPath.stdString());
        if (!file.is_open())
        {
            return false;
        }

        try
        {
            nlohmann::json j;
            file >> j;

            // Preserve the ID that was set before parsing
            Ark::UUID const preservedId = info.id;

            info = ExtensionInfo{};
            info.id = preservedId;

            Path const baseDir = Path(manifestPath).parentPath();
            info.path = baseDir.string();
            if (j.contains("name"))
                info.name = j.at("name").get<String>();
            if (j.contains("title"))
                info.title = j.at("title").get<String>();
            if (j.contains("version"))
                info.version = j.at("version").get<String>();
            if (j.contains("description"))
                info.description = j.at("description").get<String>();
            if (j.contains("author"))
                info.author = j.at("author").get<String>();
            if (j.contains("kit"))
                info.kit = j.at("kit").get<String>();
            if (j.contains("categories"))
            {
                for (auto const& category : j.at("categories"))
                {
                    String categoryStr = category.get<String>();
                    // Filter out "Other" category as iter's reserved for extensions without categories
                    if (categoryStr != "Other")
                    {
                        info.categories.append(categoryStr);
                    }
                }
            }

            {
                try
                {
                    if (j.contains("icon"))
                    {
                        String const iconField = j.at("icon").get<String>();
                        if (!iconField.isEmpty())
                        {
                            // Accept emoji or a file name (no path components)
                            if (TextUtilities::isEmojiString(iconField))
                            {
                                info.iconEmoji = iconField;
                            }
                            else
                            {
                                // Validate: must be a filename only (no directory separators, no .., not absolute)
                                Path const p(iconField);
                                bool const hasParentTraversal = iconField.contains("..");
                                bool const hasSlash = iconField.contains('/') || iconField.contains('\\');
                                bool const isAbsolute = p.isAbsolute();
                                bool const isFilenameOnly = !p.filename().isEmpty() && p.parentPath().string().isEmpty();

                                if (!hasParentTraversal && !hasSlash && !isAbsolute && isFilenameOnly)
                                {
                                    Path const explicitIcon = Path(baseDir) / p.filename();
                                    if (FileUtilities::exists(Path(explicitIcon.string())))
                                    {
                                        info.iconPath = explicitIcon.string();
                                    }
                                }
                                // If validation fails or file not found, leave both fields empty
                            }
                        }
                    }
                }
                catch (...)
                {
                    // Ignore malformed icon entries gracefully
                }
            }

            if (j.contains("modules"))
            {
                for (auto const& m : j.at("modules"))
                {
                    ModuleInfo mi;
                    mi.name = m.get<String>();
                    info.modules.append(mi);
                }
            }

            if (j.contains("dependencies"))
            {
                for (auto const& dep : j.at("dependencies"))
                {
                    info.dependencies.append(dep.get<String>());
                }
            }

            // Parse settings categories
            if (j.contains("settings"))
            {
                auto const& settingsJson = j.at("settings");
                if (settingsJson.contains("categories"))
                {
                    for (auto const& categoryJson : settingsJson.at("categories"))
                    {
                        SettingsCategory category;
                        if (categoryJson.contains("id"))
                            category.id = categoryJson.at("id").get<String>();
                        if (categoryJson.contains("name"))
                            category.name = categoryJson.at("name").get<String>();
                        if (categoryJson.contains("description"))
                            category.description = categoryJson.at("description").get<String>();
                        if (categoryJson.contains("priority"))
                            category.priority = categoryJson.at("priority").get<int>();

                        // Parse "after" dependency for new ordering system
                        if (categoryJson.contains("after"))
                        {
                            String const afterCategory = categoryJson.at("after").get<String>();

                            if (!afterCategory.isEmpty() && !category.id.isEmpty())
                            {
                                CategoryOrder::setAfterDependency(category.id, afterCategory);
                            }
                        }

                        // Handle icon for settings category: relative file only (no emoji support here yet)
                        if (categoryJson.contains("icon"))
                        {
                            String const iconFile = categoryJson.at("icon").get<String>();

                            if (!iconFile.isEmpty())
                            {
                                Path const iconCandidate(iconFile);
                                bool const hasParentTraversal = iconFile.contains("..");
                                bool const hasSlash = iconFile.contains('/') || iconFile.contains('\\');
                                bool const isAbsolute = iconCandidate.isAbsolute();
                                bool const isFilenameOnly = !iconCandidate.filename().isEmpty() && iconCandidate.parentPath().string().isEmpty();

                                if (!hasParentTraversal && !hasSlash && !isAbsolute && isFilenameOnly)
                                {
                                    Path const iconPath = Path(baseDir) / iconCandidate.filename();

                                    if (FileUtilities::exists(Path(iconPath.string())))
                                    {
                                        category.iconPath = iconPath.string();
                                    }
                                }
                            }
                        }

                        // Parse settings definitions
                        if (categoryJson.contains("settings"))
                        {
                            for (auto const& settingJson : categoryJson.at("settings"))
                            {
                                SettingDefinition setting;

                                if (settingJson.contains("id"))
                                {
                                    setting.id = settingJson.at("id").get<String>();
                                }

                                if (settingJson.contains("name"))
                                {
                                    setting.name = settingJson.at("name").get<String>();
                                }

                                if (settingJson.contains("description"))
                                {
                                    setting.description = settingJson.at("description").get<String>();
                                }

                                if (settingJson.contains("header"))
                                {
                                    setting.header = settingJson.at("header").get<String>();
                                }

                                if (settingJson.contains("section"))
                                {
                                    setting.section = settingJson.at("section").get<String>();
                                }

                                if (settingJson.contains("defaultValue"))
                                {
                                    auto const& dv = settingJson.at("defaultValue");
                                    if (dv.is_string())
                                    {
                                        setting.defaultValue = dv.get<String>();
                                    }
                                    else
                                    {
                                        setting.defaultValue = dv.dump();
                                    }
                                }

                                // Optional custom renderer information
                                if (settingJson.contains("rendererId"))
                                {
                                    setting.rendererId = settingJson.at("rendererId").get<String>();
                                }

                                if (settingJson.contains("rendererParams"))
                                {
                                    auto const& params = settingJson.at("rendererParams");
                                    if (params.is_string())
                                    {
                                        setting.rendererParams = params.get<String>();
                                    }
                                    else
                                    {
                                        setting.rendererParams = params.dump();
                                    }
                                }

                                // Optional dependency information
                                if (settingJson.contains("dependsOn"))
                                {
                                    setting.dependsOn = settingJson.at("dependsOn").get<String>();
                                }

                                if (settingJson.contains("dependsOnValue"))
                                {
                                    auto const& depVal = settingJson.at("dependsOnValue");
                                    if (depVal.is_string())
                                    {
                                        setting.dependsOnValue = depVal.get<String>();
                                    }
                                    else
                                    {
                                        setting.dependsOnValue = depVal.dump();
                                    }
                                }

                                if (settingJson.contains("dependsOnOperator"))
                                {
                                    String opStr = settingJson.at("dependsOnOperator").get<String>();
                                    opStr = StringUtilities::toLower(opStr);

                                    if (opStr == "eq" || opStr == "equal" || opStr == "=" || opStr == "==")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::Equal;
                                    }
                                    else if (opStr == "ne" || opStr == "notequal" || opStr == "!" || opStr == "!=")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::NotEqual;
                                    }
                                    else if (opStr == "gt" || opStr == "greaterthan" || opStr == ">")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::GreaterThan;
                                    }
                                    else if (opStr == "ge" || opStr == "greaterorequal" || opStr == ">=")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::GreaterOrEqual;
                                    }
                                    else if (opStr == "lt" || opStr == "lessthan" || opStr == "<")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::LessThan;
                                    }
                                    else if (opStr == "le" || opStr == "lessorequal" || opStr == "<=")
                                    {
                                        setting.dependsOnOperator = DependencyOperator::LessOrEqual;
                                    }
                                }

                                // Optional hidden flag (for debug-only settings)
                                if (settingJson.contains("hidden"))
                                {
                                    setting.hidden = settingJson.at("hidden").get<bool>();
                                }

                                // Parse type
                                if (settingJson.contains("type"))
                                {
                                    String const typeStr = settingJson.at("type").get<String>();
                                    setting.type = parseSettingType(typeStr);
                                }

                                // Parse numeric constraints
                                if (settingJson.contains("min"))
                                {
                                    auto const& minVal = settingJson.at("min");
                                    if (minVal.is_string())
                                    {
                                        setting.minValue = minVal.get<String>();
                                    }
                                    else
                                    {
                                        setting.minValue = minVal.dump();
                                    }
                                }

                                if (settingJson.contains("max"))
                                {
                                    auto const& maxVal = settingJson.at("max");
                                    if (maxVal.is_string())
                                    {
                                        setting.maxValue = maxVal.get<String>();
                                    }
                                    else
                                    {
                                        setting.maxValue = maxVal.dump();
                                    }
                                }

                                // Parse enum values
                                if (settingJson.contains("values") && setting.type == SettingType::Enum)
                                {
                                    for (auto const& valueJson : settingJson.at("values"))
                                    {
                                        if (valueJson.is_string())
                                        {
                                            setting.enumValues.append(valueJson.get<String>());
                                        }
                                        else
                                        {
                                            setting.enumValues.append(valueJson.dump());
                                        }
                                    }
                                }
                                if (settingJson.contains("labels") && setting.type == SettingType::Enum)
                                {
                                    for (auto const& labelJson : settingJson.at("labels"))
                                    {
                                        if (labelJson.is_string())
                                        {
                                            setting.enumLabels.append(labelJson.get<String>());
                                        }
                                        else
                                        {
                                            setting.enumLabels.append(labelJson.dump());
                                        }
                                    }
                                }

                                if (!setting.id.isEmpty() && !setting.name.isEmpty())
                                {
                                    category.settings.append(setting);
                                }
                            }
                        }

                        auto settingsService = MOSAIC_SERVICE(SettingsService);

                        if (!category.id.isEmpty() && !category.name.isEmpty())
                        {
                            if (registerSettings)
                            {
                                for (SettingDefinition const& setting : category.settings)
                                {
                                    String const namespacedSettingId = (Path(info.name) / setting.id).string();

                                    switch (setting.type)
                                    {
                                        case SettingType::Boolean:
                                            settingsService->registerSetting(namespacedSettingId, setting.defaultValue == "true");
                                            break;

                                        case SettingType::Integer:
                                        {
                                            int defaultVal = 0;
                                            try
                                            {
                                                auto v = StringUtilities::tryParseInt32(setting.defaultValue);
                                                if (v.hasValue())
                                                {
                                                    defaultVal = *v;
                                                }
                                            }
                                            catch (...)
                                            {
                                            }
                                            settingsService->registerSetting(namespacedSettingId, defaultVal);
                                            break;
                                        }

                                        case SettingType::Float:
                                        {
                                            float defaultVal = 0.0f;
                                            try
                                            {
                                                auto v = StringUtilities::tryParseFloat(setting.defaultValue);
                                                if (v.hasValue())
                                                {
                                                    defaultVal = *v;
                                                }
                                            }
                                            catch (...)
                                            {
                                            }
                                            settingsService->registerSetting(namespacedSettingId, defaultVal);
                                            break;
                                        }

                                        case SettingType::String:
                                        case SettingType::Enum:
                                        case SettingType::Color:
                                            settingsService->registerSetting(namespacedSettingId, setting.defaultValue);
                                            break;

                                        case SettingType::StringArray:
                                        {
                                            Vector<String> defaults;
                                            try
                                            {
                                                if (!setting.defaultValue.isEmpty())
                                                {
                                                    auto jsonVal = nlohmann::json::parse(setting.defaultValue);
                                                    if (jsonVal.is_array())
                                                    {
                                                        for (auto const& v : jsonVal)
                                                        {
                                                            if (v.is_string())
                                                            {
                                                                defaults.append(v.get<String>());
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                            catch (...)
                                            {
                                            }
                                            settingsService->registerSetting(namespacedSettingId, defaults);
                                            break;
                                        }

                                        case SettingType::Unknown:
                                        default:
                                            MOSAIC_ASSERT_ALWAYS("ExtensionService", "Unknown setting type for setting {} in extension {}", setting.id, info.name);
                                            break;
                                    }
                                }
                            }

                            info.settingsCategories.append(category);
                        }
                    }
                }
            }

            return !info.name.isEmpty();
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to parse extension manifest '{}': {}", manifestPath, e.what());
            return false;
        }
    }

    bool ExtensionService::validateExtension(ExtensionInfo const& info)
    {
        if (info.name.isEmpty())
        {
            return false;
        }

        // Discover and cache actual library paths for modules during validation
        StaticModuleRegistry& registry = StaticModuleRegistry::get();
        Vector<String> const staticNames = registry.getModuleNames();
        Path const basePath(info.path);
        String const extensionFileExtension = Platform::getSharedLibraryExtension();

        for (ModuleInfo& module : const_cast<Vector<ModuleInfo>&>(info.modules))
        {
            if (shouldSkipPlatformSpecificModule(module.name))
            {
                continue;
            }

            // Check if it's a static module
            bool const isStaticAvailable = std::find(staticNames.begin(), staticNames.end(), module.name) != staticNames.end();
            if (isStaticAvailable)
            {
                module.path = "";
                continue;
            }

            // For dynamic modules, find and cache the actual library file
            auto makeLibraryName = [&](String const& baseName) -> String
            {
#if defined(MOSAIC_PLATFORM_WINDOWS)
                return baseName + extensionFileExtension;
#else
                return "lib" + baseName + extensionFileExtension;
#endif
            };

            String const rootLibraryName = makeLibraryName(info.name);
            String const fullLibraryName = makeLibraryName(info.name + "." + module.name);

            String const rootPath = (basePath / rootLibraryName).string();
            String const fullPath = (basePath / fullLibraryName).string();

            // Cache the first library file found (priority: root, then full)
            if (FileUtilities::exists(Path(rootPath)))
            {
                module.path = rootPath;
            }
            else if (FileUtilities::exists(Path(fullPath)))
            {
                module.path = fullPath;
            }
            else
            {
                MOSAIC_LOG_ERROR("Extensions", "Required module missing: {} (extension: {}) - checked: {}, {}", module.name, info.name, rootPath, fullPath);
                return false;
            }
        }

        return true;
    }

    void ExtensionService::loadExtensionModules(ExtensionInfo const& info)
    {
        for (ModuleInfo const& module : info.modules)
        {
            if (shouldSkipPlatformSpecificModule(module.name))
            {
                continue;
            }

            if (!module.path.isEmpty())
            {
                loadModule(module.path);
            }
        }

        // Initialize any newly-registered providers
        initializeProviders();
    }

    bool ExtensionService::loadDynamicModule(String const& modulePath)
    {
        Platform::SharedLibraryHandle handle = loadDynamicLibrary(modulePath);
        return handle != nullptr;
    }

    void ExtensionService::unloadDynamicModule(String const& moduleName)
    {
        auto iter = loadedModules.find(moduleName);
        if (iter != loadedModules.end() && !iter->second.isStatic)
        {
            unloadModule(moduleName);
        }
    }

    bool ExtensionService::resolveDependencies(Vector<String> const& dependencies)
    {
        for (String const& dependency : dependencies)
        {
            if (loadedModules.find(dependency) == loadedModules.end())
            {
                // Try to load the dependency
                if (!loadStaticModule(dependency))
                {
                    MOSAIC_LOG_ERROR("Extensions", "Failed to resolve dependency: {}", dependency);
                    return false;
                }
            }
        }

        return true;
    }

    bool ExtensionService::loadExtensionDependencies(String const& extensionName, Vector<String> const& dependencies)
    {
        static thread_local HashSet<String> loadingStack;

        // Prevent circular dependencies
        if (loadingStack.find(extensionName) != loadingStack.end())
        {
            MOSAIC_LOG_WARNING("Extensions", "Circular dependency detected for extension: {}", extensionName);
            return true; // Allow circular dependencies to prevent deadlock
        }

        // Add current extension to loading stack
        loadingStack.insert(extensionName);

        bool allDependenciesLoaded = true;

        for (String const& dependencyName : dependencies)
        {
            if (dependencyName.isEmpty())
            {
                continue;
            }

            // Check if dependency is already loaded
            bool dependencyLoaded = false;

            // Check in regular loaded extensions
            for (auto const& loadedExt : extensions)
            {
                if (loadedExt.name == dependencyName)
                {
                    dependencyLoaded = true;
                    break;
                }
            }

            // Check in built-in extensions if not found in regular extensions
            if (!dependencyLoaded)
            {
                for (auto const& builtinExt : builtInExtensions)
                {
                    if (builtinExt.name == dependencyName)
                    {
                        dependencyLoaded = true;
                        break;
                    }
                }
            }

            if (!dependencyLoaded)
            {
                MOSAIC_LOG_INFO("Extensions", "Loading dependency '{}' for extension '{}'", dependencyName, extensionName);

                // Try to load the dependency extension
                auto const dep = loadExtensionByName(dependencyName);
                if (dep.hasValue() || (dep.isError() && dep.getError() == LoadExtensionError::AlreadyLoaded))
                {
                    // Dependency loaded successfully or was already loaded
                }
                else
                {
                    MOSAIC_LOG_ERROR("Extensions", "Failed to load dependency '{}' for extension '{}'", dependencyName, extensionName);
                    allDependenciesLoaded = false;
                    break;
                }
            }
        }

        // Remove from loading stack
        loadingStack.remove(extensionName);

        return allDependenciesLoaded;
    }

    void ExtensionService::initializeProviders()
    {
        auto providerService = MOSAIC_SERVICE(ProviderService);
        if (providerService != nullptr)
        {
            // Map loaded modules back to their owning extension UUIDs
            // Regular extensions
            for (ExtensionInfo const& ext : extensions)
            {
                for (ModuleInfo const& mod : ext.modules)
                {
                    auto it = loadedModules.find(mod.name);

                    if (it != loadedModules.end() && it->second.module)
                    {
                        providerService->setModuleOwner(it->second.module.get(), ext.id);
                    }
                }
            }

            // Built-in extensions
            for (ExtensionInfo const& ext : builtInExtensions)
            {
                for (ModuleInfo const& mod : ext.modules)
                {
                    auto it = loadedModules.find(mod.name);

                    if (it != loadedModules.end() && it->second.module)
                    {
                        providerService->setModuleOwner(it->second.module.get(), ext.id);
                    }
                }
            }
        }
    }

    void ExtensionService::finalizeProviders()
    {
        auto service = MOSAIC_SERVICE(ProviderService);
        if (service != nullptr)
        {
            service->finalize();
        }
    }

    bool ExtensionService::isExtensionSupported(String const& extension, Vector<String> const& supportedExtensions) const
    {
        return std::any_of(supportedExtensions.begin(), supportedExtensions.end(), [&extension](String const& supported)
                           {
                               return StringUtilities::equalsIgnoreCase(extension, supported);
                           });
    }

    Vector<SettingsCategory> ExtensionService::getAllSettingsCategories() const
    {
        Vector<SettingsCategory> allCategories;
        HashSet<String> seenCategoryIds;

        // Add application-registered settings categories first
        for (SettingsCategory const& category : applicationSettingsCategories)
        {
            if (seenCategoryIds.find(category.id) != seenCategoryIds.end())
            {
                MOSAIC_LOG_WARNING("Extensions", "Duplicate settings category ID '{}' found in application settings.", category.id);
            }
            seenCategoryIds.insert(category.id);
            allCategories.append(category);
        }

        // Add built-in extension settings categories
        for (ExtensionInfo const& extension : builtInExtensions)
        {
            for (SettingsCategory const& category : extension.settingsCategories)
            {
                // Create a copy with prefixed ID to avoid conflicts between extensions
                SettingsCategory prefixedCategory = category;
                prefixedCategory.id = extension.name + "." + category.id;

                if (seenCategoryIds.find(prefixedCategory.id) != seenCategoryIds.end())
                {
                    MOSAIC_LOG_WARNING("Extensions", "Built-in extension '{}' attempted to register settings category '{}' that already exists.", extension.name, prefixedCategory.id);
                }
                seenCategoryIds.insert(prefixedCategory.id);
                allCategories.append(prefixedCategory);
            }
        }

        // Add extension settings categories
        for (ExtensionInfo const& extension : extensions)
        {
            for (SettingsCategory const& category : extension.settingsCategories)
            {
                // Create a copy with prefixed ID to avoid conflicts between extensions
                SettingsCategory prefixedCategory = category;
                prefixedCategory.id = extension.name + "." + category.id;

                if (seenCategoryIds.find(prefixedCategory.id) != seenCategoryIds.end())
                {
                    MOSAIC_LOG_WARNING("Extensions", "Extension '{}' attempted to register settings category '{}' that already exists.", extension.name, prefixedCategory.id);
                }
                seenCategoryIds.insert(prefixedCategory.id);
                allCategories.append(prefixedCategory);
            }
        }

        // Check for duplicate setting IDs within each category
        for (SettingsCategory const& category : allCategories)
        {
            HashSet<String> categorySettingIds;

            for (SettingDefinition const& setting : category.settings)
            {
                if (categorySettingIds.find(setting.id) != categorySettingIds.end())
                {
                    MOSAIC_LOG_WARNING("Extensions", "Duplicate setting ID '{}' found within category '{}'.", setting.id, category.id);
                }
                categorySettingIds.insert(setting.id);
            }
        }

        // Sort categories using CategoryOrder system instead of numeric priorities
        Vector<String> categoryIds;
        categoryIds.reserve(allCategories.getCount());
        for (SettingsCategory const& category : allCategories)
        {
            categoryIds.append(category.id);
        }

        // Sort using CategoryOrder system
        Vector<String> sortedIds = CategoryOrder::sortCategories(
            categoryIds,
            [this](String const& categoryId) -> bool
            {
                // Check if this category belongs to an extension (built-in or regular)
                // Category IDs are now prefixed with extension.id + "." + category.id

                // Check built-in extensions
                for (ExtensionInfo const& extension : builtInExtensions)
                {
                    for (SettingsCategory const& category : extension.settingsCategories)
                    {
                        String prefixedId = extension.name + "." + category.id;
                        if (prefixedId == categoryId)
                        {
                            return true; // Extension category
                        }
                    }
                }

                // Check regular extensions
                for (ExtensionInfo const& extension : extensions)
                {
                    for (SettingsCategory const& category : extension.settingsCategories)
                    {
                        String prefixedId = extension.name + "." + category.id;
                        if (prefixedId == categoryId)
                        {
                            return true; // Extension category
                        }
                    }
                }
                return false; // Core category
            });

        // Reorder allCategories based on sorted IDs
        Vector<SettingsCategory> sortedCategories;
        sortedCategories.reserve(allCategories.getCount());

        for (String const& categoryId : sortedIds)
        {
            auto iter = std::find_if(
                allCategories.begin(), allCategories.end(), [&categoryId](SettingsCategory const& category)
                {
                    return category.id == categoryId;
                });

            if (iter != allCategories.end())
            {
                sortedCategories.append(*iter);
            }
        }

        allCategories = std::move(sortedCategories);

        return allCategories;
    }

    SettingsCategory* ExtensionService::getSettingsCategory(String const& categoryId)
    {
        // Check application settings categories first
        for (SettingsCategory& category : applicationSettingsCategories)
        {
            if (category.id == categoryId)
            {
                return &category;
            }
        }

        // Check extension settings categories (with prefixed IDs)
        for (ExtensionInfo& extension : extensions)
        {
            if (extension.settingsCategories.isEmpty())
            {
                continue;
            }

            if (extension.name == categoryId)
            {
                return &extension.settingsCategories.front();
            }

            for (SettingsCategory& category : extension.settingsCategories)
            {
                String prefixedId = extension.name + "." + category.id;
                if (prefixedId == categoryId)
                {
                    return &category;
                }
            }
        }
        return nullptr;
    }

    ExtensionInfo* ExtensionService::getExtensionForSettingsCategory(String const& categoryId)
    {
        // Check application settings first - they don't belong to any extension
        for (SettingsCategory const& category : applicationSettingsCategories)
        {
            if (category.id == categoryId)
            {
                return nullptr;
            }
        }

        // Check built-in extension settings first - they take priority
        for (ExtensionInfo& extension : builtInExtensions)
        {
            for (SettingsCategory const& category : extension.settingsCategories)
            {
                String prefixedId = extension.name + "." + category.id;
                if (prefixedId == categoryId)
                {
                    return &extension;
                }
                // Also check original ID for backward compatibility
                if (category.id == categoryId)
                {
                    return &extension;
                }
            }
        }

        // Check regular extension settings
        for (ExtensionInfo& extension : extensions)
        {
            for (SettingsCategory const& category : extension.settingsCategories)
            {
                String prefixedId = extension.name + "." + category.id;
                if (prefixedId == categoryId)
                {
                    return &extension;
                }
                // Also check original ID for backward compatibility
                if (category.id == categoryId)
                {
                    return &extension;
                }
            }
        }

        return nullptr;
    }

    SettingType ExtensionService::parseSettingType(String const& typeStr)
    {
        if (typeStr == "bool" || typeStr == "boolean")
            return SettingType::Boolean;
        else if (typeStr == "int" || typeStr == "integer")
            return SettingType::Integer;
        else if (typeStr == "float" || typeStr == "number")
            return SettingType::Float;
        else if (typeStr == "string" || typeStr == "text")
            return SettingType::String;
        else if (typeStr == "enum" || typeStr == "select")
            return SettingType::Enum;
        else if (typeStr == "color")
            return SettingType::Color;
        else if (typeStr == "stringArray" || typeStr == "array" || typeStr == "list" || typeStr == "string_list")
            return SettingType::StringArray;
        else
            return SettingType::String; // Default fallback
    }

    Platform::SharedLibraryHandle ExtensionService::loadDynamicLibrary(String const& path)
    {
        Path modulePath(path);
        String moduleName = modulePath.stem();

        // Snapshot types before load for diff-based association
        HashSet<TypeId> preLoadTypes;
        for (auto const* td : TypeRegistry::get().getAllTypes())
        {
            preLoadTypes.insert(td->typeId);
        }

        // Capture registry names BEFORE loading the shared library so we can detect new registrars
        StaticModuleRegistry& registry = StaticModuleRegistry::get();
        Vector<String> preRegistryNames = registry.getModuleNames();

        Platform::SharedLibraryHandle const handle = Platform::loadSharedLibrary(path);
        if (handle == nullptr)
        {
            // No-op
            return nullptr;
        }

        try
        {
            // Prefer static registry auto-registration executed at shared library load time
            // Determine which registry entry was added by this shared library
            Vector<String> postNamesVec = registry.getModuleNames();

            HashSet<String> preNames;
            for (auto const& n : preRegistryNames)
            {
                preNames.insert(n);
            }

            Vector<String> newNames;
            for (auto const& n : postNamesVec)
            {
                if (preNames.find(n) == preNames.end())
                {
                    newNames.append(n);
                }
            }

            String registryModuleName;
            if (!newNames.isEmpty())
            {
                if (newNames.getCount() == 1)
                {
                    registryModuleName = newNames[0];
                }
                else
                {
                    // Heuristic: prefer name matching library stem if present
                    auto it = std::find(newNames.begin(), newNames.end(), moduleName);
                    registryModuleName = (it != newNames.end()) ? *it : newNames[0];
                }
            }
            else
            {
                // No new names detected; try library stem as registry key as a fallback
                registryModuleName = moduleName;
            }

            std::unique_ptr<Module> module(registry.createModule(registryModuleName));

            if (module == nullptr)
            {
                // Diff post-load to map new types to this module
                HashSet<TypeId> postLoadTypes;

                for (auto const* td : TypeRegistry::get().getAllTypes())
                {
                    postLoadTypes.insert(td->typeId);
                }
                for (auto const& typeId : postLoadTypes)
                {
                    if (preLoadTypes.find(typeId) == preLoadTypes.end())
                    {
                        registerTypeForModule(typeId, moduleName);
                    }
                }
                MOSAIC_LOG_ERROR("Extensions", "Failed to create module: {}", path);
                Platform::freeSharedLibrary(handle);
                return nullptr;
            }

            // Initialize the module
            if (!module->initialize())
            {
                MOSAIC_LOG_ERROR("Extensions", "Failed to initialize module: {}", path);
                Platform::freeSharedLibrary(handle);
                return nullptr;
            }

            // Diff post-load to map new types to this module
            {
                HashSet<TypeId> postLoadTypes;
                for (auto const* td : TypeRegistry::get().getAllTypes())
                {
                    postLoadTypes.insert(td->typeId);
                }
                for (auto const& typeId : postLoadTypes)
                {
                    if (preLoadTypes.find(typeId) == preLoadTypes.end())
                    {
                        registerTypeForModule(typeId, moduleName);
                    }
                }
            }

            MOSAIC_LOG_INFO("Dynamic", "Module initialized successfully");

            ModuleInfo info = {
                .id = Ark::Cryptography::uuidFromName(moduleName.asPointer(), moduleName.getCount()),
                .name = moduleName,
                .path = path,
            };

            // Store the loaded module
            LoadedModule loadedModule;
            loadedModule.module = std::move(module);
            loadedModule.handle = handle;
            loadedModule.isStatic = false;
            loadedModule.isInitialized = true;
            loadedModule.info = info;

            loadedModules[info.name] = std::move(loadedModule);

            MOSAIC_LOG_INFO("Extensions", "Loaded dynamic module: {}", info.name);

            // If we have staged descriptors from a prior forced-unload, re-register them now
            auto stagedIt = stagedDescriptorsByModule.find(moduleName);
            if (stagedIt != stagedDescriptorsByModule.end())
            {
                for (auto const& [typeId, descriptor] : stagedIt->second)
                {
                    if (descriptor != nullptr)
                    {
                        TypeRegistry::get().registerType(descriptor);
                        registerTypeForModule(typeId, moduleName);
                    }
                }
                stagedDescriptorsByModule.remove(stagedIt);
            }

            return handle;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Extensions", "Exception loading module {}: {}", path, e.what());
            Platform::freeSharedLibrary(handle);
            return nullptr;
        }
    }

    void ExtensionService::registerSettingsCategory(SettingsCategory const& category)
    {
        // Check for duplicate category IDs
        for (SettingsCategory const& existingCategory : applicationSettingsCategories)
        {
            if (existingCategory.id == category.id)
            {
                MOSAIC_LOG_WARNING("Extensions", "Attempted to register duplicate settings category '{}'.", category.id);
                return;
            }
        }

        // Check for duplicate setting IDs within the new category
        HashSet<String> seenSettingIds;
        for (SettingDefinition const& setting : category.settings)
        {
            if (seenSettingIds.find(setting.id) != seenSettingIds.end())
            {
                MOSAIC_LOG_WARNING("Extensions", "Settings category '{}' contains duplicate setting ID '{}'.", category.id, setting.id);
            }
            seenSettingIds.insert(setting.id);
        }

        // Register each setting definition with SettingsService for validation
        if (auto settingsService = ServiceContainer::get().tryGetService<SettingsService>())
        {
            for (SettingDefinition const& setting : category.settings)
            {
                switch (setting.type)
                {
                    case SettingType::Boolean:
                        settingsService->registerSetting(setting.id, setting.defaultValue == "true");
                        break;

                    case SettingType::Integer:
                    {
                        int defaultVal = 0;
                        try
                        {
                            if (auto v = StringUtilities::tryParseInt32(setting.defaultValue))
                            {
                                defaultVal = *v;
                            }
                        }
                        catch (...)
                        {
                        }
                        settingsService->registerSetting(setting.id, defaultVal);
                        break;
                    }

                    case SettingType::Float:
                    {
                        float defaultVal = 0.0f;
                        try
                        {
                            if (auto v = StringUtilities::tryParseFloat(setting.defaultValue))
                            {
                                defaultVal = *v;
                            }
                        }
                        catch (...)
                        {
                        }
                        settingsService->registerSetting(setting.id, defaultVal);
                        break;
                    }

                    case SettingType::String:
                    case SettingType::Enum:
                    case SettingType::Color:
                        settingsService->registerSetting(setting.id, setting.defaultValue);
                        break;

                    case SettingType::StringArray:
                    {
                        Vector<String> defaults;
                        try
                        {
                            if (!setting.defaultValue.isEmpty())
                            {
                                auto jsonVal = nlohmann::json::parse(setting.defaultValue);
                                if (jsonVal.is_array())
                                {
                                    for (auto const& v : jsonVal)
                                    {
                                        if (v.is_string())
                                        {
                                            defaults.append(v.get<String>());
                                        }
                                    }
                                }
                            }
                        }
                        catch (...)
                        {
                        }
                        settingsService->registerSetting(setting.id, defaults);
                        break;
                    }

                    case SettingType::Unknown:
                    default:
                        MOSAIC_ASSERT_ALWAYS("Extensions", "Unknown setting type for setting {} in category {}", setting.id, category.id);
                        break;
                }
            }
        }

        applicationSettingsCategories.append(category);
    }

    void ExtensionService::unregisterSettingsCategory(String const& categoryId)
    {
        auto iter = std::remove_if(
            applicationSettingsCategories.begin(), applicationSettingsCategories.end(), [&categoryId](SettingsCategory const& category)
            {
                return category.id == categoryId;
            });

        if (iter != applicationSettingsCategories.end())
        {
            applicationSettingsCategories.removeRange(iter, applicationSettingsCategories.end());
            MOSAIC_LOG_DEBUG("Extensions", "Unregistered application settings category: '{}'", categoryId);
        }
    }

    void ExtensionService::registerBuiltInExtension(ExtensionInfo const& extensionInfo)
    {
        // Check if this extension is already loaded as a regular extension
        auto regularExtIter = std::find_if(
            extensions.begin(), extensions.end(), [&extensionInfo](ExtensionInfo& extension)
            {
                return extension.name == extensionInfo.name;
            });

        if (regularExtIter != extensions.end())
        {
            // Mark the existing regular extension as built-in instead of creating a duplicate
            regularExtIter->isBuiltIn = true;
            return;
        }

        // Check if this extension is already discovered in availableExtensions
        auto availableExtIter = std::find_if(
            availableExtensions.cbegin(), availableExtensions.cend(), [&extensionInfo](ExtensionInfo const& extension)
            {
                return extension.name == extensionInfo.name;
            });

        if (availableExtIter != availableExtensions.end())
        {
            // Mark the existing available extension as built-in and remove iter from availableExtensions
            // to avoid duplication when getAvailableExtensions() combines both lists
            ExtensionInfo builtInExt = *availableExtIter;
            builtInExt.isBuiltIn = true;
            builtInExtensions.append(builtInExt);
            availableExtensions.removeAt(availableExtIter);
            return;
        }

        // Make a copy and mark iter as built-in
        ExtensionInfo builtInExt = extensionInfo;
        builtInExt.isBuiltIn = true;

        // Register each setting definition with SettingsService for validation
        // Extension settings are accessed with the pattern: {ExtensionID}/{SettingID}

        if (auto settingsService = ServiceContainer::get().tryGetService<SettingsService>(); settingsService)
        {
            for (SettingsCategory const& category : builtInExt.settingsCategories)
            {
                for (SettingDefinition const& setting : category.settings)
                {
                    String const namespacedSettingId = (Path(builtInExt.name) / setting.id).string();

                    switch (setting.type)
                    {
                        case SettingType::Boolean:
                            settingsService->registerSetting(namespacedSettingId, setting.defaultValue == "true");
                            break;

                        case SettingType::Integer:
                        {
                            int defaultVal = 0;
                            try
                            {
                                if (auto v = StringUtilities::tryParseInt32(setting.defaultValue))
                                {
                                    defaultVal = *v;
                                }
                            }
                            catch (...)
                            {
                            }
                            settingsService->registerSetting(namespacedSettingId, defaultVal);
                            break;
                        }

                        case SettingType::Float:
                        {
                            float defaultVal = 0.0f;
                            try
                            {
                                if (auto v = StringUtilities::tryParseFloat(setting.defaultValue))
                                {
                                    defaultVal = *v;
                                }
                            }
                            catch (...)
                            {
                            }
                            settingsService->registerSetting(namespacedSettingId, defaultVal);
                            break;
                        }

                        case SettingType::String:
                        case SettingType::Enum:
                        case SettingType::Color:
                            settingsService->registerSetting(namespacedSettingId, setting.defaultValue);
                            break;

                        case SettingType::StringArray:
                        {
                            Vector<String> defaults;
                            try
                            {
                                if (!setting.defaultValue.isEmpty())
                                {
                                    auto jsonVal = nlohmann::json::parse(setting.defaultValue);
                                    if (jsonVal.is_array())
                                    {
                                        for (auto const& v : jsonVal)
                                        {
                                            if (v.is_string())
                                            {
                                                defaults.append(v.get<String>());
                                            }
                                        }
                                    }
                                }
                            }
                            catch (...)
                            {
                            }
                            settingsService->registerSetting(namespacedSettingId, defaults);
                            break;
                        }

                        case SettingType::Unknown:
                        default:
                            MOSAIC_ASSERT_ALWAYS("Extensions", "Unknown setting type for setting {} in category {}", setting.id, category.id);
                            break;
                    }
                }
            }
        }

        builtInExtensions.append(builtInExt);
    }

    Vector<ExtensionInfo> ExtensionService::getBuiltInExtensions() const
    {
        return builtInExtensions;
    }

    bool ExtensionService::loadAllBuiltInExtensions()
    {
        MOSAIC_LOG_INFO("Extensions", "Loading built-in extensions...");
        bool allRequiredLoaded = true;

        for (auto const& builtInExt : builtInExtensions)
        {
            // Check if already loaded as a regular extension
            auto regularExtIter = std::find_if(extensions.begin(), extensions.end(), [&builtInExt](ExtensionInfo& extension)
                                               {
                                                   return extension.name == builtInExt.name;
                                               });

            if (regularExtIter != extensions.end())
            {
                // Extension already loaded, just mark iter as built-in
                regularExtIter->isBuiltIn = true;
                MOSAIC_LOG_INFO("Extensions", "Marked already loaded extension as built-in: {}", builtInExt.name);
                continue;
            }

            // Load the built-in extension
            if (!builtInExt.path.isEmpty() && FileUtilities::exists(Path(builtInExt.path)))
            {
                if (loadExtensionFromPath(builtInExt.path))
                {
                    // Find the just-loaded extension and mark iter as built-in
                    auto loadedExtIter = std::find_if(
                        extensions.begin(),
                        extensions.end(),
                        [&builtInExt](ExtensionInfo& extension)
                        {
                            return extension.name == builtInExt.name;
                        });

                    if (loadedExtIter != extensions.end())
                    {
                        loadedExtIter->isBuiltIn = true;
                        MOSAIC_LOG_INFO("Extensions", "Loaded built-in extension: {}", builtInExt.name);
                    }
                }
                else
                {
                    // Find if this extension is marked as required
                    auto builtinExt = std::find_if(
                        configuredBuiltInExtensions.begin(), configuredBuiltInExtensions.end(), [&builtInExt](BuiltInExtension const& builtin)
                        {
                            return builtin.name == builtInExt.name;
                        });

                    if (builtinExt != configuredBuiltInExtensions.end() && builtinExt->required)
                    {
                        MOSAIC_LOG_ERROR("Extensions", "Failed to load required built-in extension: {} from path: {}", builtInExt.name, builtInExt.path);
                        allRequiredLoaded = false;
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Extensions", "Failed to load optional built-in extension: {} from path: {}", builtInExt.name, builtInExt.path);
                    }
                }
            }
            else
            {
                // For built-in extensions without a valid path, just add them to loaded extensions
                ExtensionInfo loadedBuiltIn = builtInExt;
                loadedBuiltIn.isBuiltIn = true;
                extensions.append(loadedBuiltIn);
                MOSAIC_LOG_INFO("Extensions", "Registered built-in extension without modules: {}", builtInExt.name);

                // Trigger extension loaded callbacks for built-in extensions
                MOSAIC_LOG_DEBUG("Extensions", "Triggering loaded callbacks for built-in extension: {}", loadedBuiltIn.name);
                extensionLoadedCallbacks.trigger(loadedBuiltIn.name);
            }
        }

        if (allRequiredLoaded)
        {
            MOSAIC_LOG_INFO("Extensions", "Finished loading built-in extensions");
        }
        else
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to load one or more required built-in extensions");
        }

        return allRequiredLoaded;
    }

    bool ExtensionService::registerBuiltInExtensions()
    {
        bool allRequiredFound = true;

        MOSAIC_LOG_INFO("Extensions", "Registering built-in extensions...");

        // Determine base directories to search for built-in extension manifests
        String baseDir;
        if (auto systemService = MOSAIC_SERVICE(SystemService))
        {
            baseDir = systemService->getExecutableDirectory();
        }
        else
        {
            baseDir = FileUtilities::currentPath().string();
        }

        Vector<String> baseSearchPaths;

        // Mirror search strategy used by refreshAvailableExtensions()
#if defined(MOSAIC_MACOS_BUNDLE) && defined(MOSAIC_PLATFORM_MACOS)
        if (baseDir.contains(".app/Contents/MacOS"))
        {
            Path bundleDir = Path(baseDir).parentPath();
            Path resourcesDir = bundleDir / "Resources";
            MOSAIC_LOG_INFO("Extensions", "Detected macOS bundle, registering from Resources: {}", resourcesDir.string());
            baseSearchPaths.append((resourcesDir / "Extensions").string());
            baseSearchPaths.append((resourcesDir / "Plugins").string());
            // Fallback to MacOS dir for backward compatibility
            baseSearchPaths.append((Path(baseDir) / "Extensions").string());
            baseSearchPaths.append((Path(baseDir) / "Plugins").string());
        }
        else
        {
            baseSearchPaths.append((Path(baseDir) / "Extensions").string());
            baseSearchPaths.append((Path(baseDir) / "Plugins").string());
        }
#else
        baseSearchPaths.append((Path(baseDir) / "Extensions").string());
        baseSearchPaths.append((Path(baseDir) / "Plugins").string());
#endif

        for (auto const& builtinExt : configuredBuiltInExtensions)
        {
            bool found = false;
            String resolvedManifestPath;

            for (String const& searchRoot : baseSearchPaths)
            {
                Path mosaicPath = Path(searchRoot) / builtinExt.id / ExtensionManifestFilename;
                Path jsonPath = Path(searchRoot) / builtinExt.id / ExtensionManifestFilename;

                if (FileUtilities::exists(mosaicPath))
                {
                    resolvedManifestPath = mosaicPath.string();
                    found = true;
                    break;
                }
                if (FileUtilities::exists(jsonPath))
                {
                    resolvedManifestPath = jsonPath.string();
                    found = true;
                    break;
                }
            }

            if (found)
            {
                ExtensionInfo info;
                info.name = builtinExt.name;
                if (parseExtensionManifest(resolvedManifestPath, info, true))
                {
                    registerBuiltInExtension(info);
                    MOSAIC_LOG_INFO("Extensions", "Registered built-in extension: {} (internal: {})", info.name, builtinExt.id);
                }
                else
                {
                    if (builtinExt.required)
                    {
                        MOSAIC_LOG_ERROR("Extensions", "Failed to parse required built-in extension manifest: {}", resolvedManifestPath);
                        allRequiredFound = false;
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Extensions", "Failed to parse optional built-in extension manifest: {}", resolvedManifestPath);
                    }
                }
            }
            else
            {
                // Keep a helpful example path in the log for troubleshooting
                String const examplePath = (Path(baseSearchPaths.isEmpty() ? baseDir : baseSearchPaths.front()) / builtinExt.id / ExtensionManifestFilename).string();
                if (builtinExt.required)
                {
                    MOSAIC_LOG_ERROR("Extensions", "Required built-in extension manifest not found: {}", examplePath);
                    allRequiredFound = false;
                }
                else
                {
                    MOSAIC_LOG_WARNING("Extensions", "Optional built-in extension manifest not found: {}", examplePath);
                }
            }
        }

        if (allRequiredFound)
        {
            MOSAIC_LOG_INFO("Extensions", "All required built-in extensions found and registered");
        }
        else
        {
            MOSAIC_LOG_ERROR("Extensions", "One or more required built-in extensions are missing");
        }

        return allRequiredFound;
    }

    // User extension management implementation

    String ExtensionService::getUserExtensionsDirectory() const
    {
        if (auto settingsService = MOSAIC_SERVICE(SettingsService))
        {
            return DirectoryUtilities::getAppDataSubdirectory("Extensions", settingsService->getAppName());
        }

        return "";
    }

    bool ExtensionService::validateUserExtension(String const& sourcePath)
    {
        if (!FileUtilities::exists(Path(sourcePath)) || !FileUtilities::isDirectory(Path(sourcePath)))
        {
            MOSAIC_LOG_ERROR("Extensions", "Source path is not a valid directory: {}", sourcePath);
            return false;
        }

        // Check for extension manifest
        String const manifestMosaic = (Path(sourcePath) / ExtensionManifestFilename).string();
        String const manifestJson = (Path(sourcePath) / ExtensionManifestFilename).string();
        if (!FileUtilities::exists(Path(manifestMosaic)) && !FileUtilities::exists(Path(manifestJson)))
        {
            MOSAIC_LOG_ERROR("Extensions", "Extension manifest not found in: {}", sourcePath);
            return false;
        }

        // Try to parse the manifest to ensure iter's valid
        ExtensionInfo tempInfo;
        String const manifest = FileUtilities::exists(Path(manifestMosaic)) ? manifestMosaic : manifestJson;
        if (!parseExtensionManifest(manifest, tempInfo, false))
        {
            MOSAIC_LOG_ERROR("Extensions", "Invalid extension manifest: {}", manifest);
            return false;
        }

        return true;
    }

    bool ExtensionService::shouldIncludeModule(String const& modulePath) const
    {
        String const moduleManifest = (Path(modulePath) / ModuleManifestFilename).string();
        if (!FileUtilities::exists(Path(moduleManifest)))
        {
            // No module manifest means no platform restrictions
            return true;
        }

        try
        {
            std::ifstream file(moduleManifest.stdString());
            if (!file.is_open())
            {
                return true; // Default to include if we can't read
            }

            nlohmann::json moduleJson;
            file >> moduleJson;

            if (!moduleJson.contains("platforms"))
            {
                return true; // No platform restrictions
            }

            // Get current platform
            String currentPlatform;
#if defined(MOSAIC_PLATFORM_MACOS)
            currentPlatform = "macOS";
#elif defined(MOSAIC_PLATFORM_WINDOWS)
            currentPlatform = "Windows";
#elif defined(__linux__)
            currentPlatform = "Linux";
#endif

            if (currentPlatform.isEmpty())
            {
                return true; // Unknown platform, include by default
            }

            auto const& platforms = moduleJson.at("platforms");

            for (auto const& platform : platforms)
            {
                if (platform.get<String>() == currentPlatform)
                {
                    return true;
                }
            }

            MOSAIC_LOG_INFO("Extensions", "Filtering out module {} (platform {} not supported)", Path(modulePath).filename(), currentPlatform);
            return false;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Extensions", "Error reading module manifest {}: {}", moduleManifest, e.what());
            return true; // Default to include if parsing fails
        }
    }

    bool ExtensionService::copyExtensionWithFiltering(String const& sourcePath, String const& destPath)
    {
        try
        {
            // Create destination directory
            FileUtilities::createDirectories(Path(destPath));

            // Copy extension manifest
            String const srcManifestMosaic = (Path(sourcePath) / ExtensionManifestFilename).string();
            String const srcManifestJson = (Path(sourcePath) / ExtensionManifestFilename).string();
            String const srcManifest = FileUtilities::exists(Path(srcManifestMosaic)) ? srcManifestMosaic : srcManifestJson;

            String const destManifest = (Path(destPath) / Path(srcManifest).filename()).string();

            // Read and filter the extension manifest
            ExtensionInfo extensionInfo;
            if (!parseExtensionManifest(srcManifest, extensionInfo, false))
            {
                return false;
            }

            // Filter modules based on platform compatibility
            Vector<ModuleInfo> filteredModules;

            for (auto const& module : extensionInfo.modules)
            {
                String const modulePath = (Path(sourcePath) / module.name).string();
                if (shouldIncludeModule(modulePath))
                {
                    filteredModules.append(module);

                    // Copy the compatible module directory
                    String const srcModulePath = (Path(sourcePath) / module.name).string();
                    String const destModulePath = (Path(destPath) / module.name).string();

                    if (FileUtilities::exists(Path(srcModulePath)))
                    {
                        FileUtilities::copyDirectoryRecursively(Path(srcModulePath), Path(destModulePath), true);
                    }
                }
            }

            // Create filtered manifest JSON
            nlohmann::json filteredJson;
            std::ifstream srcFile(srcManifest.stdString());
            srcFile >> filteredJson;

            // Update modules array with filtered list
            nlohmann::json modulesArray = nlohmann::json::array();

            for (auto const& module : filteredModules)
            {
                modulesArray.push_back(module.name);
            }
            filteredJson["modules"] = modulesArray;

            // Write filtered manifest
            std::ofstream destFile(destManifest.stdString());
            destFile << filteredJson.dump(4);
            destFile.close();

            // Copy other extension files (icons, etc.)
            for (auto const& entryPath : FileUtilities::listFiles(Path(sourcePath)))
            {
                String const filename = entryPath.filename();
                if (filename != ExtensionManifestFilename && filename != ExtensionManifestFilename)
                {
                    String const destFilePath = (Path(destPath) / filename).string();
                    FileUtilities::copyFile(entryPath, Path(destFilePath), true);
                }
            }

            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to copy extension: {}", e.what());
            return false;
        }
    }

    String ExtensionService::importExtension(String const& sourcePath)
    {
        if (!validateUserExtension(sourcePath))
        {
            return "";
        }

        // Parse source extension to get its info
        String const srcManifestMosaic = (Path(sourcePath) / ExtensionManifestFilename).string();
        String const srcManifestJson = (Path(sourcePath) / ExtensionManifestFilename).string();
        String const srcManifest = FileUtilities::exists(Path(srcManifestMosaic)) ? srcManifestMosaic : srcManifestJson;

        ExtensionInfo sourceInfo;
        if (!parseExtensionManifest(srcManifest, sourceInfo, false))
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to parse source extension manifest");
            return "";
        }

        String extensionName = sourceInfo.name.isEmpty() ? Path(sourcePath).filename() : sourceInfo.name;

        // Check if extension with this ID already exists
        String const userExtensionsDir = getUserExtensionsDirectory();
        String const destPath = (Path(userExtensionsDir) / extensionName).string();

        if (FileUtilities::exists(Path(destPath)))
        {
            MOSAIC_LOG_WARNING("Extensions", "Extension with Name '{}' already exists. Overwriting.", extensionName);
            FileUtilities::removeAll(Path(destPath));
        }

        // Copy extension with platform filtering
        if (!copyExtensionWithFiltering(sourcePath, destPath))
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to copy extension to user directory");
            return "";
        }

        MOSAIC_LOG_INFO("Extensions", "Successfully imported user extension: {} ({})", sourceInfo.name, extensionName);

        // Refresh available extensions to include the new one
        refreshAvailableExtensions();

        return extensionName;
    }

    bool ExtensionService::removeUserExtension(String const& extensionName)
    {
        String const userExtensionsDir = getUserExtensionsDirectory();
        String const extensionPath = (Path(userExtensionsDir) / extensionName).string();

        if (!FileUtilities::exists(Path(extensionPath)))
        {
            MOSAIC_LOG_ERROR("Extensions", "User extension not found: {}", extensionName);
            return false;
        }

        try
        {
            unloadExtensionByName(extensionName);

            // Remove the extension directory
            FileUtilities::removeAll(Path(extensionPath));

            MOSAIC_LOG_INFO("Extensions", "Successfully removed user extension: {}", extensionName);

            refreshAvailableExtensions();

            return true;
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Extensions", "Failed to remove user extension {}: {}", extensionName, e.what());
            return false;
        }
    }

    Vector<ExtensionInfo> ExtensionService::getUserExtensions()
    {
        Vector<ExtensionInfo> userExtensions;
        String const userExtensionsDir = getUserExtensionsDirectory();

        if (!FileUtilities::exists(Path(userExtensionsDir)))
        {
            return userExtensions;
        }

        try
        {
            for (auto const& extDir : FileUtilities::listDirectories(Path(userExtensionsDir)))
            {
                String const manifestMosaic = (extDir / ExtensionManifestFilename).string();
                String const manifestJson = (extDir / ExtensionManifestFilename).string();
                String const manifest = FileUtilities::exists(Path(manifestMosaic)) ? manifestMosaic : manifestJson;

                ExtensionInfo info;
                info.name = extDir.filename();
                info.id = Ark::Cryptography::uuidFromName(info.name.asPointer(), info.name.getCount());

                if (parseExtensionManifest(manifest, info, false))
                {
                    info.path = extDir.string();
                    userExtensions.append(info);
                }
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_ERROR("Extensions", "Error scanning user extensions: {}", e.what());
        }

        return userExtensions;
    }

    // Extension validation implementation
    ExtensionService::ValidationResult ExtensionService::validateExtensionHealth(String const& extensionName) const
    {
        ValidationResult result;

        // First check if extension exists (loaded or available)
        ExtensionInfo const* extension = nullptr;

        // Check loaded extensions first
        auto loadedIter = std::find_if(
            extensions.begin(), extensions.end(), [&extensionName](ExtensionInfo const& extension)
            {
                return extension.name == extensionName;
            });

        if (loadedIter != extensions.end())
        {
            extension = &(*loadedIter);
        }
        else
        {
            // Check available extensions
            auto availableIter = std::find_if(
                availableExtensions.begin(), availableExtensions.end(), [&extensionName](ExtensionInfo const& extension)
                {
                    return extension.name == extensionName;
                });

            if (availableIter != availableExtensions.end())
            {
                extension = &(*availableIter);
            }
            else
            {
                // Check built-in extensions
                auto builtinIter = std::find_if(builtInExtensions.begin(), builtInExtensions.end(), [&extensionName](ExtensionInfo const& extension)
                                                {
                                                    return extension.name == extensionName;
                                                });

                if (builtinIter != builtInExtensions.end())
                {
                    extension = &(*builtinIter);
                }
            }
        }

        if (!extension)
        {
            result.isValid = false;
            result.errors.append({ValidationError::Type::Other,
                                  "Extension not found",
                                  extensionName});
            return result;
        }

        return validateAvailableExtension(*extension);
    }

    ExtensionService::ValidationResult ExtensionService::validateAvailableExtension(ExtensionInfo const& extension) const
    {
        ValidationResult result;

        // Check if required modules exist
        for (ModuleInfo const& module : extension.modules)
        {
            if (shouldSkipPlatformSpecificModule(module.name))
            {
                continue; // Skip validation for platform-specific modules not for current platform
            }

            Path const basePath(extension.path);
            String const extensionFileExtension = Platform::getSharedLibraryExtension();

            // Check for simplified naming first, then full naming (same order as loadExtensionModules)
            String rootLibraryName;
#if defined(MOSAIC_PLATFORM_WINDOWS)
            rootLibraryName = extension.id + extensionFileExtension;
#else
            rootLibraryName = "lib" + extension.name + extensionFileExtension;
#endif

            String fullLibraryName;
#if defined(MOSAIC_PLATFORM_WINDOWS)
            fullLibraryName = extension.id + "." + module.name + extensionFileExtension;
#else
            fullLibraryName = "lib" + extension.name + "." + module.name + extensionFileExtension;
#endif

            // Check for library files (all dylibs are flat in extension root directory)
            String const rootPath = (basePath / rootLibraryName).string();
            String const fullPath = (basePath / fullLibraryName).string();

            bool const dynamicExists = FileUtilities::exists(Path(rootPath)) ||
                                       FileUtilities::exists(Path(fullPath));

            // Also check static modules (same as validateExtension)
            StaticModuleRegistry& registry = StaticModuleRegistry::get();
            Vector<String> const staticNames = registry.getModuleNames();
            bool const isStaticAvailable = std::find(staticNames.begin(), staticNames.end(), module.name) != staticNames.end();

            if (!dynamicExists && !isStaticAvailable)
            {
                result.isValid = false;
                result.errors.append({ValidationError::Type::MissingModule,
                                      "Required module missing: " + module.name,
                                      "Paths checked: " + rootPath + ", " + fullPath});
            }
        }

        // Check if required dependencies exist and are valid (recursive validation)
        for (String const& dependency : extension.dependencies)
        {
            if (dependency.isEmpty())
            {
                continue;
            }

            ExtensionInfo const* dependencyExt = nullptr;

            // Find the dependency extension
            auto loadedIter = std::find_if(extensions.begin(), extensions.end(), [&dependency](ExtensionInfo const& extension)
                                           {
                                               return extension.name == dependency;
                                           });

            if (loadedIter != extensions.end())
            {
                dependencyExt = &(*loadedIter);
            }
            else
            {
                auto availableIter = std::find_if(availableExtensions.begin(), availableExtensions.end(), [&dependency](ExtensionInfo const& extension)
                                                  {
                                                      return extension.name == dependency;
                                                  });

                if (availableIter != availableExtensions.end())
                {
                    dependencyExt = &(*availableIter);
                }
                else
                {
                    auto builtinIter = std::find_if(builtInExtensions.begin(), builtInExtensions.end(), [&dependency](ExtensionInfo const& extension)
                                                    {
                                                        return extension.name == dependency;
                                                    });

                    if (builtinIter != builtInExtensions.end())
                    {
                        dependencyExt = &(*builtinIter);
                    }
                }
            }

            if (!dependencyExt)
            {
                result.isValid = false;
                result.errors.append({ValidationError::Type::MissingDependency,
                                      "Required dependency not found: " + dependency,
                                      String("Extension '") + extension.name + "' depends on extension '" + dependency + "' which is not available"});
            }
            else
            {
                // Recursively validate the dependency (but avoid infinite recursion for circular dependencies)
                static thread_local HashSet<String> validationStack;

                if (validationStack.find(dependency) == validationStack.end())
                {
                    validationStack.insert(dependency);
                    ValidationResult depResult = validateAvailableExtension(*dependencyExt);
                    validationStack.remove(dependency);

                    if (!depResult.isValid)
                    {
                        result.isValid = false;
                        result.errors.append({ValidationError::Type::MissingDependency,
                                              "Dependency has validation errors: " + dependency,
                                              String("Extension '") + extension.name + "' depends on extension '" + dependency + "' which has its own validation errors"});
                    }
                }
                // If dependency is in validation stack, iter's a circular dependency - we'll let iter pass to avoid infinite recursion
                // The circular dependency itself should be caught elsewhere if needed
            }
        }

        return result;
    }

    bool ExtensionService::hasValidationErrors(String const& extensionName) const
    {
        ValidationResult result = validateExtensionHealth(extensionName);
        return !result.isValid;
    }

    bool ExtensionService::hasActiveDependents(String const& extensionName) const
    {
        return !getActiveDependents(extensionName).isEmpty();
    }

    Vector<String> ExtensionService::getActiveDependents(String const& extensionName) const
    {
        Vector<String> dependents;

        // Check all loaded extensions (including built-in ones)
        for (auto const& loadedExt : extensions)
        {
            for (auto const& dependency : loadedExt.dependencies)
            {
                if (dependency == extensionName)
                {
                    dependents.append(loadedExt.name);
                    break;
                }
            }
        }

        // Also check built-in extensions
        for (auto const& builtinExt : builtInExtensions)
        {
            // Skip if this builtin extension is also in the loaded extensions (already checked above)
            bool alreadyChecked = false;

            for (auto const& loadedExt : extensions)
            {
                if (loadedExt.id == builtinExt.id)
                {
                    alreadyChecked = true;
                    break;
                }
            }

            if (!alreadyChecked)
            {
                for (auto const& dependency : builtinExt.dependencies)
                {
                    if (dependency == extensionName)
                    {
                        dependents.append(builtinExt.name);
                        break;
                    }
                }
            }
        }

        return dependents;
    }

    // Extension directory monitoring implementation
    void ExtensionService::checkForExtensionChanges() const
    {
        if (!initialized)
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        if (now - lastExtensionCheck < extensionCheckInterval)
        {
            return;
        }

        lastExtensionCheck = now;

        // Update settings from SettingsService periodically
        if (auto settingsService = MOSAIC_SERVICE(SettingsService))
        {
            autoRefreshEnabled = settingsService->get<bool>("extensions/autoRefreshEnabled");
            int intervalSeconds = settingsService->get<int>("extensions/checkInterval");
            const_cast<ExtensionService*>(this)->extensionCheckInterval = std::chrono::seconds(std::clamp(intervalSeconds, 5, 300));
        }

        if (!autoRefreshEnabled)
        {
            return;
        }

        // Check root extension directories; on change, refresh available extensions
        Vector<String> extensionDirectories = getExtensionDirectories();
        bool rootChanged = false;

        for (String const& directory : extensionDirectories)
        {
            DirectoryModificationTime lastModTime{};
            if (hasDirectoryChanged(directory, lastModTime))
            {
                directoryModTimes[directory] = lastModTime;
                rootChanged = true;
            }
        }

        if (rootChanged)
        {
            const_cast<ExtensionService*>(this)->refreshAvailableExtensions();
        }

        // Detect per-extension directory changes
        Vector<ExtensionInfo> changed;
        for (auto const& ext : availableExtensions)
        {
            String const& extName = ext.name;
            String const& extPath = ext.path;
            if (extPath.isEmpty())
            {
                continue;
            }
            try
            {
                if (!FileUtilities::exists(Path(extPath)) || !FileUtilities::isDirectory(Path(extPath)))
                {
                    continue;
                }
                auto current = getExtensionAggregateWriteTime(ext);
                auto it = extensionDirectoryModTimes.find(extName);
                if (it == extensionDirectoryModTimes.end())
                {
                    extensionDirectoryModTimes[extName] = current;
                    continue;
                }
                if (current != it->second)
                {
                    extensionDirectoryModTimes[extName] = current;
                    changed.append(ext);
                }
            }
            catch (...)
            {
            }
        }

        if (!changed.isEmpty())
        {
            extensionDirectoryChangedCallbacks.trigger(changed);
        }
    }
    ExtensionService::DirectoryModificationTime ExtensionService::getExtensionAggregateWriteTime(ExtensionInfo const& ext) const
    {
        std::filesystem::file_time_type latest = FileUtilities::lastWriteTimeFs(Path(ext.path));
        for (auto const& m : ext.modules)
        {
            if (!m.path.isEmpty())
            {
                Path p = Path(ext.path) / m.path;
                if (FileUtilities::exists(p))
                {
                    auto t = FileUtilities::lastWriteTimeFs(p);

                    if (t > latest)
                    {
                        latest = t;
                    }
                }
            }
        }

        if (!ext.iconPath.isEmpty())
        {
            Path ip = ext.iconPath;
            if (!ip.isAbsolute())
            {
                ip = Path(ext.path) / ip.string();
            }

            if (FileUtilities::exists(Path(ip.string())))
            {
                auto t = FileUtilities::lastWriteTimeFs(ip);
                if (t > latest)
                {
                    latest = t;
                }
            }
        }

        return latest;
    }

    void ExtensionService::setAutoRefreshEnabled(bool enabled)
    {
        autoRefreshEnabled = enabled;
        if (enabled)
        {
            // Reset timer to trigger immediate check on next call
            lastExtensionCheck = std::chrono::steady_clock::time_point{};
        }
    }

    bool ExtensionService::isAutoRefreshEnabled() const
    {
        return autoRefreshEnabled;
    }

    void ExtensionService::setExtensionCheckInterval(std::chrono::seconds interval)
    {
        extensionCheckInterval = interval;
    }

    std::chrono::seconds ExtensionService::getExtensionCheckInterval() const
    {
        return extensionCheckInterval;
    }

    void ExtensionService::updateDirectoryModificationTimes() const
    {
        Vector<String> extensionDirectories = getExtensionDirectories();

        for (String const& directory : extensionDirectories)
        {
            try
            {
                if (FileUtilities::exists(Path(directory)) && FileUtilities::isDirectory(Path(directory)))
                {
                    auto modTime = FileUtilities::lastWriteTimeFs(Path(directory));
                    directoryModTimes[directory] = modTime;
                }
            }
            catch (const std::exception& e)
            {
                MOSAIC_LOG_WARNING("Extensions", "Failed to get modification time for directory {}: {}", directory, e.what());
            }
        }
    }

    bool ExtensionService::hasDirectoryChanged(String const& directory, DirectoryModificationTime& lastModTime) const
    {
        try
        {
            if (!FileUtilities::exists(Path(directory)) || !FileUtilities::isDirectory(Path(directory)))
            {
                return false;
            }

            auto currentModTime = FileUtilities::lastWriteTimeFs(Path(directory));
            lastModTime = currentModTime;

            auto iter = directoryModTimes.find(directory);
            if (iter == directoryModTimes.end())
            {
                // First time checking this directory
                return true;
            }

            return currentModTime != iter->second;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_WARNING("Extensions", "Failed to check modification time for directory {}: {}", directory, e.what());
            return false;
        }
    }

    Vector<String> ExtensionService::getExtensionDirectories() const
    {
        Vector<String> directories;

        // Add user extensions directory
        String const userExtensionsDir = getUserExtensionsDirectory();
        if (!userExtensionsDir.isEmpty())
        {
            directories.append(userExtensionsDir);
        }

        // Add system extension directories (same logic as refreshAvailableExtensions)
        String baseDir;
        if (auto systemService = MOSAIC_SERVICE(SystemService))
        {
            baseDir = systemService->getExecutableDirectory();
        }
        else
        {
            baseDir = FileUtilities::currentPath().string();
        }

#if defined(MOSAIC_MACOS_BUNDLE) && defined(MOSAIC_PLATFORM_MACOS)
        // macOS bundle extensions
        String const macOSExtensionsDir = (Path(baseDir) / "Extensions").string();
        if (!macOSExtensionsDir.isEmpty())
        {
            directories.append(macOSExtensionsDir);
        }

        String const resourcesExtensionsDir = (Path(baseDir) / ".." / "Resources" / "Extensions").string();
        if (!resourcesExtensionsDir.isEmpty())
        {
            directories.append(resourcesExtensionsDir);
        }
#else
        // Non-bundle extensions directory
        String const appExtensionsDir = (Path(baseDir) / "Extensions").string();
        if (!appExtensionsDir.isEmpty())
        {
            directories.append(appExtensionsDir);
        }
#endif

        return directories;
    }

    void ExtensionService::registerMonitoringSettings()
    {
        SettingsCategory extensions = {
            .id = "extensions",
            .name = "Extensions",
            .description = "Configure automatic extension directory monitoring",
        };

        SettingDefinition autoRefreshSetting = {
            .id = "extensions/autoRefreshEnabled",
            .name = "Auto Refresh Extensions",
            .description = "Automatically refresh extensions when directories change",
            .type = SettingType::Boolean,
            .defaultValue = "true",
            .section = "Behavior",
        };

        SettingDefinition interval = {
            .id = "extensions/checkInterval",
            .name = "Check Interval (seconds)",
            .description = "How often to check for extension directory changes",
            .type = SettingType::Integer,
            .defaultValue = "30",
            .minValue = "5",
            .maxValue = "300",
            .section = "Behavior",
        };

        registerSettingsCategory(extensions);

        if (auto settingsService = MOSAIC_SERVICE(SettingsService))
        {
            settingsService->registerSetting("extensions/autoRefreshEnabled", true);
            settingsService->registerSetting("extensions/checkInterval", 30);
            settingsService->registerSetting("extensions/enabled");

            autoRefreshEnabled = settingsService->get<bool>("extensions/autoRefreshEnabled");
            int intervalSeconds = settingsService->get<int>("extensions/checkInterval");
            extensionCheckInterval = std::chrono::seconds(std::clamp(intervalSeconds, 5, 300));
        }
    }

    CallbackHandle ExtensionService::addExtensionDirectoryChangedCallback(ExtensionDirectoryChangedCallback callback)
    {
        return extensionDirectoryChangedCallbacks.add(std::move(callback));
    }

    void ExtensionService::removeExtensionDirectoryChangedCallback(CallbackHandle handle)
    {
        extensionDirectoryChangedCallbacks.remove(handle);
    }

    void ExtensionService::requestDeferredUnload(String const& extensionName)
    {
        MOSAIC_LOG_INFO("Extensions", "Deferred unload requested for extension: {}", extensionName);

        // Add to deferred unload queue if not already queued
        auto alreadyQueued = std::find_if(deferredUnloads.begin(), deferredUnloads.end(), [&extensionName](DeferredUnload const& deferred)
                                          {
                                              return deferred.extensionName == extensionName;
                                          }) != deferredUnloads.end();
        if (!alreadyQueued)
        {
            DeferredUnload d;
            d.extensionId = extensionName;
            d.extensionName = extensionName;
            deferredUnloads.append(d);
        }
    }

    void ExtensionService::processDeferredUnloads()
    {
        if (deferredUnloads.isEmpty())
        {
            return;
        }

        // Process all deferred unloads
        Vector<DeferredUnload> unloadsToProcess = std::move(deferredUnloads);
        deferredUnloads.removeAll();

        auto notificationService = MOSAIC_SERVICE(NotificationService);

        for (DeferredUnload const& deferred : unloadsToProcess)
        {
            MOSAIC_LOG_INFO("Extensions", "Processing deferred unload for extension: {}", deferred.extensionName);

            auto iter = std::find_if(
                extensions.begin(), extensions.end(), [&deferred](ExtensionInfo const& extension)
                {
                    return extension.name == deferred.extensionName;
                });

            if (iter == extensions.end())
            {
                MOSAIC_LOG_WARNING("Extensions", "Extension {} not found during deferred unload", deferred.extensionName);

                if (notificationService)
                {
                    notificationService->showWarning(std::format("Extension not found during deferred unload: {}", deferred.extensionName));
                }
                continue;
            }

            ExtensionInfo& info = *iter;

            // Check if extension is already being unloaded
            if (unloadingExtensions.find(info.name) != unloadingExtensions.end())
            {
                MOSAIC_LOG_WARNING("Extensions", "Extension {} already being unloaded during deferred processing", deferred.extensionName);
                continue;
            }

            // Mark as being unloaded to prevent double-unload
            unloadingExtensions.insert(info.name);

            MOSAIC_LOG_INFO("Extensions", "Unloading extension (deferred): {}", info.name);

            // Notify callbacks BEFORE unloading modules (deferred path)
            extensionUnloadingCallbacks.trigger(info.name);

            bool unloadSuccess = true;

            // Unload all modules for this extension
            for (auto const& module : info.modules)
            {
                if (shouldSkipPlatformSpecificModule(module.name))
                {
                    continue;
                }

                // Try the module name as-is first (for static modules)
                if (loadedModules.find(module.name) != loadedModules.end())
                {
                    unloadModule(module.name);
                }
                else if (!module.path.isEmpty())
                {
                    // For dynamic modules, use the cached library path from validation
                    Path libraryPath(module.path);
                    String const moduleKey = libraryPath.stem();

                    if (loadedModules.find(moduleKey) != loadedModules.end())
                    {
                        unloadModule(moduleKey);
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Extensions", "Module not found for unloading: {} (moduleKey: {})", module.name, moduleKey);
                        unloadSuccess = false;
                    }
                }
            }

            // Notify callbacks about extension unload
            extensionUnloadedCallbacks.trigger(info.name);

            // Remove from unloading tracking
            unloadingExtensions.remove(info.name);

            extensions.removeAt(iter);

            if (notificationService)
            {
                if (unloadSuccess)
                {
                    notificationService->addTemporaryNotification(
                        "Extension Unloaded",
                        deferred.extensionName + " has been unloaded",
                        NotificationType::Success,
                        3);
                }
                else
                {
                    notificationService->addTemporaryNotification(
                        "Extension Unload Issues",
                        deferred.extensionName + " was unloaded but encountered some issues",
                        NotificationType::Warning,
                        4);
                }
            }
        }
    }

    HashSet<TypeId> ExtensionService::getTypesForModule(String const& moduleName) const
    {
        auto const iter = moduleTypeRegistrations.find(moduleName);
        if (iter != moduleTypeRegistrations.end())
        {
            MOSAIC_LOG_DEBUG("Extensions", "Found {} types for module '{}'", iter->second.getCount(), moduleName);
            return iter->second;
        }

        MOSAIC_LOG_DEBUG("Extensions", "No types found for module '{}'", moduleName);
        return {};
    }

    Optional<String> ExtensionService::getModuleForType(TypeId typeId) const
    {
        auto const iter = typeToModule.find(typeId);
        if (iter != typeToModule.end())
        {
            MOSAIC_LOG_DEBUG("Extensions", "Type {} is registered by module '{}'", typeId.value, iter->second);
            return iter->second;
        }

        MOSAIC_LOG_DEBUG("Extensions", "Type {} is not registered by any module", typeId.value);
        return std::nullopt;
    }

    void ExtensionService::registerTypeForModule(TypeId typeId, String const& moduleName)
    {
        auto const insertResult = moduleTypeRegistrations[moduleName].insert(typeId);
        bool wasNewType = insertResult.second;

        typeToModule[typeId] = moduleName;

        if (wasNewType)
        {
            size_t totalTypesForModule = moduleTypeRegistrations[moduleName].getCount();
            MOSAIC_LOG_INFO("Extensions", "Registered type {} for module '{}' (module now has {} types)", typeId.value, moduleName, totalTypesForModule);
        }
        else
        {
            MOSAIC_LOG_DEBUG("Extensions", "Type {} already registered for module '{}'", typeId.value, moduleName);
        }
    }

    void ExtensionService::unregisterTypesForModule(String const& moduleName)
    {
        auto const iter = moduleTypeRegistrations.find(moduleName);
        if (iter != moduleTypeRegistrations.end())
        {
            size_t typeCount = iter->second.getCount();

            MOSAIC_LOG_INFO("Extensions", "Unregistering {} types for module '{}'", typeCount, moduleName);

            for (auto const typeId : iter->second)
            {
                typeToModule.remove(typeId);

                MOSAIC_LOG_DEBUG("Extensions", "Unregistered type {} from module '{}'", typeId.value, moduleName);
            }

            moduleTypeRegistrations.remove(iter);

            MOSAIC_LOG_INFO("Extensions", "Successfully unregistered all {} types for module '{}'", typeCount, moduleName);
        }
        else
        {
            MOSAIC_LOG_DEBUG("Extensions", "No types to unregister for module '{}'", moduleName);
        }
    }

    void ExtensionService::logTypeRegistrationSummary() const
    {
        if (moduleTypeRegistrations.isEmpty())
        {
            MOSAIC_LOG_INFO("Extensions", "No modules have registered types");
            return;
        }

        size_t totalTypes = 0;
        for (auto const& [moduleName, typeIds] : moduleTypeRegistrations)
        {
            totalTypes += typeIds.getCount();
            MOSAIC_LOG_INFO("Extensions", "Module '{}': {} types", moduleName, typeIds.getCount());

            for (auto const typeId : typeIds)
            {
                MOSAIC_LOG_DEBUG("Extensions", "  - Type {}", typeId.value);
            }
        }

        MOSAIC_LOG_INFO("Extensions", "Total: {} modules, {} types", moduleTypeRegistrations.getCount(), totalTypes);
    }

    // Global functions to access current loading module context
    void setCurrentLoadingModule(String const& moduleName)
    {
        g_currentLoadingModule = const_cast<String*>(&moduleName);

        MOSAIC_LOG_DEBUG("Extensions", "Set current loading module context to: '{}'", moduleName);
    }

    void clearCurrentLoadingModule()
    {
        if (g_currentLoadingModule != nullptr)
        {
            MOSAIC_LOG_DEBUG("Extensions", "Clearing current loading module context (was: '{}')", *g_currentLoadingModule);
        }

        g_currentLoadingModule = nullptr;
    }

    String const* getCurrentLoadingModule()
    {
        return g_currentLoadingModule;
    }

    void notifyExtensionServiceTypeRegistration(TypeId typeId, String const& moduleName)
    {
        auto& extensionService = getService<ExtensionService>();

        MOSAIC_LOG_DEBUG("Extensions", "Notifying ExtensionService of type {} registration for module '{}'", typeId.value, moduleName);

        extensionService.registerTypeForModule(typeId, moduleName);
    }

    void ExtensionService::requestDeferredLoad(String const& extensionName)
    {
        MOSAIC_LOG_INFO("Extensions", "Deferred load requested for extension: {}", extensionName);

        auto alreadyQueued = std::find_if(
                                 deferredLoads.begin(), deferredLoads.end(), [&extensionName](DeferredLoad const& deferred)
                                 {
                                     return deferred.extensionName == extensionName;
                                 }) != deferredLoads.end();

        if (!alreadyQueued)
        {
            DeferredLoad d;
            d.extensionName = extensionName;
            deferredLoads.append(d);
        }
    }

    void ExtensionService::processDeferredLoads()
    {
        if (deferredLoads.isEmpty())
        {
            return;
        }

        Vector<DeferredLoad> loadsToProcess = std::move(deferredLoads);
        deferredLoads.removeAll();

        auto notificationService = MOSAIC_SERVICE(NotificationService);

        for (DeferredLoad const& deferred : loadsToProcess)
        {
            MOSAIC_LOG_INFO("Extensions", "Processing deferred load for extension: {}", deferred.extensionName);
            auto const r = loadExtensionByName(deferred.extensionName);
            bool const loadSuccess = r.hasValue() || (r.isError() && r.getError() == LoadExtensionError::AlreadyLoaded);

            if (notificationService)
            {
                if (loadSuccess)
                {
                    notificationService->addTemporaryNotification(
                        "Extension Loaded",
                        deferred.extensionName + " has been loaded",
                        NotificationType::Success,
                        3);
                }
                else
                {
                    notificationService->addTemporaryNotification(
                        "Extension Load Failed",
                        String("Failed to load ") + deferred.extensionName,
                        NotificationType::Error,
                        5);
                }
            }
        }
    }

    ExtensionInfo* ExtensionService::getExtensionForType(TypeId typeId) const
    {
        auto itModule = typeToModule.find(typeId);
        if (itModule == typeToModule.end())
        {
            return nullptr;
        }

        auto itLoaded = loadedModules.find(itModule->second);
        if (itLoaded != loadedModules.end())
        {
            auto const& mod = itLoaded->second;

            // First try: fuzzy match by module short name (strip common prefixes like 'lib')
            String moduleName = mod.info.name;
            if (moduleName.firstIndex("lib") == 0)
            {
                moduleName = moduleName.substring(3);
            }

            auto itExt = std::find_if(
                extensions.begin(), extensions.end(), [&](ExtensionInfo const& info)
                {
                    for (auto const& m : info.modules)
                    {
                        if (m.name == moduleName)
                            return true;
                        // Also allow suffix match (e.g., moduleName ends with short name)
                        if (moduleName.getCount() >= m.name.getCount())
                        {
                            auto const start = moduleName.getCount() - m.name.getCount();

                            if (moduleName.substring(start, m.name.getCount()) == m.name)
                            {
                                return true;
                            }
                        }
                    }

                    // Fallback: path-based match (module binary lives under extension path)
                    if (!info.path.isEmpty() && !mod.info.path.isEmpty())
                    {
                        String extPath = info.path;
                        String modPath = mod.info.path;
                        // Normalize simple case-insensitive prefix test is avoided; use simple starts_with
                        if (modPath.findFirst(extPath) == 0)
                        {
                            return true;
                        }
                    }

                    return false;
                });

            if (itExt != extensions.end())
            {
                return const_cast<ExtensionInfo*>(&(*itExt));
            }
        }

        // Fallback: search built-in extensions list if not in loaded list
        auto itBuiltin = std::find_if(
            builtInExtensions.begin(), builtInExtensions.end(), [&](ExtensionInfo const& info)
            {
                for (auto const& m : info.modules)
                {
                    if (m.name == itModule->second)
                        return true;
                }
                return false;
            });

        if (itBuiltin != builtInExtensions.end())
        {
            return const_cast<ExtensionInfo*>(&(*itBuiltin));
        }

        return nullptr;
    }
}

MOSAIC_REGISTER_ENUM_TYPE(Mosaic::SettingType)
