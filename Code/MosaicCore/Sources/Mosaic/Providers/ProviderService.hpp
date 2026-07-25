#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Ark/Strings/UUID.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/Services/Service.hpp"

#include <functional>
#include <type_traits>

namespace Mosaic
{
    class Module;

    using ProviderRegisteredCallback = std::function<void(Provider* provider, TypeId typeId, String const& typeName)>;
    using ProviderUnregisteredCallback = std::function<void(String const& name, TypeId typeId, String const& typeName)>;

    // Concrete provider service used by the app and modules
    class ProviderService final : public Service
    {
    private:
        bool initialized = false;

        // Instance cache for lazy-created providers
        HashMap<TypeId, std::unique_ptr<Provider>> instanceCache;

        // Module ownership tracking for automatic cleanup
        HashMap<Module*, Vector<std::unique_ptr<Provider>>> moduleProviders;

        // Module => owning extension id (set by ExtensionService post-load)
        HashMap<Module*, Ark::UUID> moduleOwners;

        // Callbacks for provider events using CallbackManager
        Delegate<void(Provider* provider, TypeId typeId, String const& typeName)> onRegisteredCallbacks;
        Delegate<void(String const& name, TypeId typeId, String const& typeName)> onUnregisteredCallbacks;

    public:
        ProviderService() = default;

        virtual ~ProviderService()
        {
            finalize();
        }

        // IService interface
        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        // Instance-based registration (for module lifecycle management)

        /// @brief Register a provider instance with module ownership tracking
        /// @param module The module that owns this provider (for automatic cleanup)
        /// @param provider The provider instance to register
        void registerProvider(Module* module, std::unique_ptr<Provider> provider);

        /// @brief Register a provider with in-place construction
        /// @tparam T The provider type to construct
        /// @param module The module that owns this provider (for automatic cleanup)
        /// @param args Constructor arguments for the provider
        template <typename T, typename... Args>
        void registerProvider(Module* module, Args&&... args)
        {
            static_assert(std::is_base_of_v<Provider, T>, "T must be derived from Provider");
            registerProvider(module, std::make_unique<T>(std::forward<Args>(args)...));
        }

        /// @brief Unregister all providers owned by a specific module
        /// @param module The module whose providers should be unregistered
        /// This is called automatically by ExtensionService during module unload
        void unregisterProvidersForModule(Module* module);

        // Event callbacks
        /// @brief Register callback for provider registration events
        /// @return Handle that can be used to unregister this specific callback
        CallbackHandle onProviderRegistered(ProviderRegisteredCallback callback);

        /// @brief Register callback for provider unregistration events
        /// @return Handle that can be used to unregister this specific callback
        CallbackHandle onProviderUnregistered(ProviderUnregisteredCallback callback);

        /// @brief Unregister a specific callback by handle
        void unregisterCallback(CallbackHandle handle);

        /// @brief Clear all registered callbacks (used during finalization)
        void clearAllCallbacks();

        // Provider queries and management

        /// @brief Get available provider type names that implement the given interface
        template <typename InterfaceT>
        Vector<String> getAvailableProviderTypeNames() const
        {
            auto const& registry = TypeRegistry::get();
            auto typeIds = registry.getConcreteImplementingTypes<InterfaceT>();
            Vector<String> result;
            result.reserve(typeIds.getCount());

            for (TypeId typeId : typeIds)
            {
                result.append(registry.getTypeNameFromId(typeId));
            }

            return result;
        }

        /// @brief Get available provider type IDs that implement the given interface
        template <typename InterfaceT>
        Vector<TypeId> getAvailableProviderTypes() const
        {
            return TypeRegistry::get().getConcreteImplementingTypes<InterfaceT>();
        }

        /// @brief Get or create a provider instance of the specified type
        template <typename T>
        T* getOrCreateProvider()
        {
            static_assert(std::is_base_of<Provider, T>::value, "T must derive from Provider");

            TypeId const typeId = getTypeId<T>();

            // Check if we already have a cached instance
            auto cacheIter = instanceCache.find(typeId);
            if (cacheIter != instanceCache.end() && cacheIter->second != nullptr)
            {
                return static_cast<T*>(cacheIter->second.get());
            }

            // Create new instance using TypeRegistry
            auto instance = TypeRegistry::get().createInstance<T>();
            if (instance == nullptr)
            {
                MOSAIC_LOG_ERROR("ProviderService", "Failed to create instance of provider type: {}", getQualifiedTypeNameString<T>());
                return nullptr;
            }

            // Initialize the provider instance
            try
            {
                if (!instance->initialize())
                {
                    MOSAIC_LOG_ERROR("ProviderService", "Failed to initialize provider instance: {}", getQualifiedTypeNameString<T>());
                    delete instance;
                    return nullptr;
                }
                MOSAIC_LOG_DEBUG("ProviderService", "Initialized provider instance: {}", getQualifiedTypeNameString<T>());
            }
            catch (std::exception const& e)
            {
                MOSAIC_LOG_ERROR("ProviderService", "Exception during provider initialization: {}", e.what());
                delete instance;
                return nullptr;
            }

            // Register contributions
            try
            {
                instance->registerContributions();
                MOSAIC_LOG_DEBUG("ProviderService", "Registered contributions for provider: {}", getQualifiedTypeNameString<T>());
            }
            catch (std::exception const& e)
            {
                MOSAIC_LOG_ERROR("ProviderService", "Exception during provider contribution registration: {}", e.what());
                delete instance;
                return nullptr;
            }

            // Cache the instance and return
            auto uniqueInstance = std::unique_ptr<Provider>(instance);
            T* rawPtr = static_cast<T*>(uniqueInstance.get());
            instanceCache[typeId] = std::move(uniqueInstance);

            return rawPtr;
        }

        /// @brief Check if a provider type is available
        template <typename T>
        bool isProviderTypeAvailable() const
        {
            return TypeRegistry::get().isRegistered<T>();
        }

        bool isProviderTypeAvailable(String const& typeName) const;

        Module* getOwnerModule(Provider* provider) const;

        // Enumerate all providers (non-owning raw pointers)
        Vector<Provider*> getAllProviders() const;

        // Ownership mapping hooks (called by ExtensionService)
        void setModuleOwner(Module* module, Ark::UUID const& extensionId);

        // Resolve owning extension id for a provider if known
        Optional<Ark::UUID> getProviderExtensionId(Provider* provider) const;
    };
}
