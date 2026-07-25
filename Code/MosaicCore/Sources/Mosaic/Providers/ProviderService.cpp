#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Core/Logging.hpp"

namespace Mosaic
{
    bool ProviderService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        initialized = true;
        return true;
    }

    void ProviderService::finalize()
    {
        onRegisteredCallbacks.finalize();
        onUnregisteredCallbacks.finalize();

        // Extract all instances from cache first to avoid iterator invalidation
        Vector<std::unique_ptr<Provider>> instancesToFinalize;
        instancesToFinalize.reserve(instanceCache.getCount());

        for (auto& [typeId, instance] : instanceCache)
        {
            if (instance != nullptr)
            {
                String const typeName = TypeRegistry::get().getTypeNameFromId(typeId);

                MOSAIC_LOG_DEBUG("ProviderService", "Extracting provider for finalization: {}", typeName);
                instancesToFinalize.append(std::move(instance));
            }
        }

        instanceCache.removeAll();

        for (auto& instance : instancesToFinalize)
        {
            instance->unregisterContributions();

            instance->finalize();
            instance.reset();
        }
        instancesToFinalize.removeAll();

        clearAllCallbacks();
    }

    CallbackHandle ProviderService::onProviderRegistered(ProviderRegisteredCallback callback)
    {
        if (callback != nullptr)
        {
            CallbackHandle handle = onRegisteredCallbacks.add(callback);

            MOSAIC_LOG_DEBUG("ProviderService", "Registered callback with handle: {}", handle);
            return handle;
        }

        return INVALID_CALLBACK_HANDLE;
    }

    CallbackHandle ProviderService::onProviderUnregistered(ProviderUnregisteredCallback callback)
    {
        if (callback != nullptr)
        {
            CallbackHandle handle = onUnregisteredCallbacks.add(callback);

            MOSAIC_LOG_DEBUG("ProviderService", "Registered unregister callback with handle: {}", handle);
            return handle;
        }

        return INVALID_CALLBACK_HANDLE;
    }

    void ProviderService::unregisterCallback(CallbackHandle handle)
    {
        if (handle == INVALID_CALLBACK_HANDLE)
        {
            return;
        }

        // Try to remove from registered callbacks first
        if (onRegisteredCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("ProviderService", "Unregistered callback handle: {}", handle);
            return;
        }

        // Try to remove from unregistered callbacks
        if (onUnregisteredCallbacks.remove(handle))
        {
            MOSAIC_LOG_DEBUG("ProviderService", "Unregistered callback handle: {}", handle);
            return;
        }

        MOSAIC_LOG_WARNING("ProviderService", "Attempted to unregister invalid callback handle: {}", handle);
    }

    void ProviderService::clearAllCallbacks()
    {
        onRegisteredCallbacks.removeAll();
        onUnregisteredCallbacks.removeAll();
    }

    bool ProviderService::isProviderTypeAvailable(String const& typeName) const
    {
        TypeId typeId = TypeRegistry::get().getTypeIdFromName(typeName);
        return typeId.isValid() && TypeRegistry::get().isTypeRegistered(typeId);
    }

    void ProviderService::registerProvider(Module* module, std::unique_ptr<Provider> provider)
    {
        if (module == nullptr || provider == nullptr)
        {
            MOSAIC_LOG_WARNING("ProviderService", "Invalid module or provider for registration");
            return;
        }

        // Initialize and register the provider
        if (!provider->initialize())
        {
            MOSAIC_LOG_ERROR("ProviderService", "Failed to initialize provider for module");
            return;
        }

        provider->registerContributions();

        // Track ownership by storing the provider with the module
        moduleProviders[module].append(std::move(provider));

        MOSAIC_LOG_DEBUG("ProviderService", "Registered provider for module");
    }

    void ProviderService::unregisterProvidersForModule(Module* module)
    {
        if (module == nullptr)
        {
            MOSAIC_LOG_WARNING("ProviderService", "Invalid module for provider cleanup");
            return;
        }

        auto moduleIter = moduleProviders.find(module);
        if (moduleIter == moduleProviders.end())
        {
            MOSAIC_LOG_DEBUG("ProviderService", "No providers found for module cleanup");
            return;
        }

        Vector<std::unique_ptr<Provider>>& providers = moduleIter->second;
        size_t cleanedCount = 0;

        // Unregister providers in reverse order for dependency safety
        for (auto iter = providers.rbegin(); iter != providers.rend(); ++iter)
        {
            if (*iter != nullptr)
            {
                try
                {
                    (*iter)->unregisterContributions();
                    (*iter)->finalize();
                    cleanedCount++;

                    MOSAIC_LOG_DEBUG("ProviderService", "Cleaned up provider for module");
                }
                catch (std::exception const& e)
                {
                    MOSAIC_LOG_ERROR("ProviderService", "Failed to cleanup provider: {}", e.what());
                }
            }
        }

        // Clear all providers for this module
        providers.removeAll();

        // Remove module from tracking
        moduleProviders.remove(moduleIter);

        MOSAIC_LOG_DEBUG("ProviderService", "Cleaned up {} providers for module", cleanedCount);
    }

    Module* ProviderService::getOwnerModule(Provider* provider) const
    {
        if (provider == nullptr)
        {
            return nullptr;
        }
        for (auto const& [module, providers] : moduleProviders)
        {
            for (auto const& p : providers)
            {
                if (p.get() == provider)
                {
                    return module;
                }
            }
        }
        return nullptr;
    }

    Vector<Provider*> ProviderService::getAllProviders() const
    {
        Vector<Provider*> list;

        for (auto const& [module, providers] : moduleProviders)
        {
            for (auto const& provider : providers)
            {
                if (provider != nullptr)
                {
                    list.append(provider.get());
                }
            }
        }

        return list;
    }

    void ProviderService::setModuleOwner(Module* module, Ark::UUID const& extensionId)
    {
        if (module == nullptr)
        {
            return;
        }

        moduleOwners[module] = extensionId;
    }

    Optional<Ark::UUID> ProviderService::getProviderExtensionId(Provider* provider) const
    {
        Module* owner = getOwnerModule(provider);
        if (owner == nullptr)
        {
            return std::nullopt;
        }

        auto iter = moduleOwners.find(owner);
        if (iter == moduleOwners.end())
        {
            return std::nullopt;
        }

        return iter->second;
    }
}
