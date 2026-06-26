#include "AmbientVisualService.hpp"
#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    bool AmbientVisualService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        if (!currentEffectTypeId.isValid())
        {
            currentEffectTypeId = TypeId::Invalid;
        }

        if (auto* extensionService = tryGetService<ExtensionService>())
        {
            extensionLoadedCallbackHandle = extensionService->addExtensionLoadedCallback(
                [this](String const& extensionName)
                {
                    onExtensionLoaded(extensionName);
                });

            extensionUnloadCallbackHandle = extensionService->addExtensionUnloadingCallback(
                [this](String const& extensionName)
                {
                    onExtensionUnloaded(extensionName);
                });

            MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension loaded callback registered with handle: {}", extensionLoadedCallbackHandle);
            MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension unloading callback registered with handle: {}", extensionUnloadCallbackHandle);
        }

        auto providerTypes = TypeRegistry::get().getConcreteImplementingTypes<AmbientVisualProvider>();
        for (TypeId typeId : providerTypes)
        {
            if (cachedProviders.find(typeId) == cachedProviders.end())
            {
                auto* rawProvider = TypeRegistry::get().createInstanceAs<AmbientVisualProvider>(typeId);
                if (rawProvider != nullptr)
                {
                    cachedProviders[typeId] = UniquePtr<AmbientVisualProvider>(rawProvider);
                }
            }
        }

        initialized = true;
        return true;
    }

    void AmbientVisualService::finalize()
    {
        if (!initialized)
        {
            return;
        }

        // Unregister extension callbacks
        if (auto* extensionService = tryGetService<ExtensionService>())
        {
            if (extensionLoadedCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                extensionService->removeExtensionLoadedCallback(extensionLoadedCallbackHandle);
                MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension loaded callback unregistered");
                extensionLoadedCallbackHandle = INVALID_CALLBACK_HANDLE;
            }

            if (extensionUnloadCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                extensionService->removeExtensionUnloadingCallback(extensionUnloadCallbackHandle);
                MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension unloading callback unregistered");
                extensionUnloadCallbackHandle = INVALID_CALLBACK_HANDLE;
            }
        }

        // Clear cached providers and effects
        cachedProviders.removeAll();
        cachedAvailableEffects.removeAll();
        effectsCacheValid = false;

        currentEffect = nullptr;
        currentEffectTypeId = TypeId::Invalid;

        initialized = false;
    }

    AmbientVisualService::~AmbientVisualService()
    {
        finalize();
    }

    Vector<String> AmbientVisualService::getAvailableEffects() const
    {
        if (!effectsCacheValid)
        {
            refreshEffectsCache();
        }

        return cachedAvailableEffects;
    }

    void AmbientVisualService::setCurrentEffect(TypeId typeId)
    {
        if (currentEffectTypeId == typeId)
        {
            return;
        }

        if (currentEffect != nullptr && currentEffectTypeId.isValid())
        {
            currentEffect->finalize();
            currentEffect.reset();
        }

        currentEffectTypeId = typeId;
        String const currentEffectDisplayName = getDisplayNameFromTypeId(typeId);

        if (typeId.isValid())
        {
            // Get or create cached provider instance
            auto* provider = getOrCreateProvider(typeId);

            if (provider != nullptr)
            {
                currentEffect = provider->createEffect();
                supportsForegroundMode = provider->supportsForegroundMode();

                if (currentEffect != nullptr)
                {
                    if (currentEffect->initialize())
                    {
                        MOSAIC_LOG_INFO("AmbientVisualService", "Successfully initialized effect: '{}'", currentEffectDisplayName);
                    }
                    else
                    {
                        MOSAIC_LOG_ERROR("AmbientVisualService", "Failed to initialize effect: '{}'", currentEffectDisplayName);
                        currentEffect.reset();
                        currentEffectTypeId = TypeId::Invalid;
                    }
                }
            }
            else
            {
                MOSAIC_LOG_ERROR("AmbientVisualService", "Failed to get provider for effect: '{}'", currentEffectDisplayName);
                currentEffectTypeId = TypeId::Invalid;
            }
        }
    }

    void AmbientVisualService::setRenderMode(EffectRenderMode mode)
    {
        if (renderMode != mode)
        {
            renderMode = mode;
        }
    }

    void AmbientVisualService::update(ImVec2 const& size)
    {
        auto shouldHideBackground = [this]()
        {
            bool const isBackgroundMode = (getRenderMode() == EffectRenderMode::Background);
            bool const hasEffect = getCurrentEffect().isValid();

            return isBackgroundMode && hasEffect;
        };

        getService<UI::ViewService>().setHideBackground(shouldHideBackground());

        // Use extension-scoped settings
        String modeStr = ExtensionSettings::get<String>("Mosaic.Visuals", "mode");
        EffectRenderMode newEffectMode = stringToEffectRenderMode(modeStr);
        TypeId newEffectTypeId = TypeId::Invalid;

        if (newEffectMode == EffectRenderMode::None)
        {
            newEffectTypeId = TypeId::Invalid;
            setRenderMode(EffectRenderMode::None);
        }
        else
        {
            if (newEffectMode != renderMode)
            {
                setRenderMode(newEffectMode);
            }

            String typeName = ExtensionSettings::get<String>("Mosaic.Visuals", "visual");
            if (!typeName.isEmpty())
            {
                newEffectTypeId = getTypeIdFromTypeName(typeName);
            }
        }

        if (newEffectTypeId != currentEffectTypeId)
        {
            setCurrentEffect(newEffectTypeId);
        }

        if (currentEffect != nullptr && currentEffectTypeId.isValid())
        {
            currentEffect->update(size);
        }
    }

    void AmbientVisualService::render(ImVec2 const& pos, ImVec2 const& size)
    {
        ImDrawList* drawList = (renderMode == EffectRenderMode::Foreground)
                                 ? ImGui::GetForegroundDrawList()
                                 : ImGui::GetBackgroundDrawList();

        ImU32 color = (renderMode == EffectRenderMode::Foreground)
                        ? ImGui::getColorU32(ImGui::Color::DockingEmptyBg)
                        : ImGui::ColorConvertFloat4ToU32(ThemeManager::get().getWindowBackgroundColor());

        if (!currentEffectTypeId.isValid() || currentEffect == nullptr)
        {
            return;
        }
        else
        {
            if (renderMode == EffectRenderMode::Background && supportsForegroundMode)
            {
                drawList->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), color);
            }

            currentEffect->render(drawList, pos, size);
        }
    }

    TypeId AmbientVisualService::getTypeIdFromDisplayName(String const& displayName) const
    {
        if (displayName.isEmpty())
        {
            return TypeId::Invalid;
        }

        auto providerTypes = TypeRegistry::get().getConcreteImplementingTypes<AmbientVisualProvider>();

        for (TypeId typeId : providerTypes)
        {
            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
            // For display name, we'll use type name for now (could be enhanced with attributes later)
            if (typeName == displayName)
            {
                return typeId;
            }
        }

        return TypeId::Invalid;
    }

    TypeId AmbientVisualService::getTypeIdFromTypeName(String const& typeName) const
    {
        if (typeName.isEmpty())
        {
            return TypeId::Invalid;
        }

        // Use TypeRegistry to get TypeId directly from name
        return TypeRegistry::get().getTypeIdFromName(typeName);
    }

    String AmbientVisualService::getDisplayNameFromTypeId(TypeId typeId) const
    {
        if (!typeId.isValid())
        {
            return "";
        }

        // Use TypeRegistry to get name directly from TypeId
        String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
        // For display name, we'll use type name for now (could be enhanced with attributes later)
        return typeName;
    }

    void AmbientVisualService::onExtensionLoaded(String const& extensionName)
    {
        MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension loaded notification received: {}", extensionName);

        // Invalidate effects cache when new extensions are loaded
        effectsCacheValid = false;

        // Eagerly cache newly available providers
        auto providerTypes = TypeRegistry::get().getConcreteImplementingTypes<AmbientVisualProvider>();
        for (TypeId typeId : providerTypes)
        {
            if (cachedProviders.find(typeId) == cachedProviders.end())
            {
                auto* rawProvider = TypeRegistry::get().createInstanceAs<AmbientVisualProvider>(typeId);
                if (rawProvider != nullptr)
                {
                    cachedProviders[typeId] = UniquePtr<AmbientVisualProvider>(rawProvider);
                }
            }
        }
    }

    void AmbientVisualService::onExtensionUnloaded(String const& extensionName)
    {
        MOSAIC_LOG_DEBUG("AmbientVisualService", "Extension unload notification received: {}", extensionName);

        // Clear any cached providers from this extension
        clearProviderForExtension(extensionName);

        // Invalidate effects cache when extensions are unloaded
        effectsCacheValid = false;

        // Clear current effect if it belongs to the unloaded extension
        if (extensionName == "Mosaic.UI.AmbientVisual" && currentEffect)
        {
            MOSAIC_LOG_INFO("AmbientVisualService", "AmbientVisual extension being unloaded - clearing current effect");
            currentEffect = nullptr;
            currentEffectTypeId = TypeId::Invalid;
        }
    }

    void AmbientVisualService::refreshEffectsCache() const
    {
        cachedAvailableEffects.removeAll();

        auto providerTypes = TypeRegistry::get().getConcreteImplementingTypes<AmbientVisualProvider>();

        for (TypeId typeId : providerTypes)
        {
            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
            cachedAvailableEffects.append(typeName);
        }

        effectsCacheValid = true;
        MOSAIC_LOG_DEBUG("AmbientVisualService", "Refreshed effects cache with {} effects", cachedAvailableEffects.getCount());
    }

    void AmbientVisualService::clearProviderForExtension(String const&)
    {
        // Remove all cached providers belonging to the unloaded extension
        // Note: This is a simplified approach. A more sophisticated approach would
        // track which TypeId belongs to which extension, but for now we clear all
        // cached providers when any extension unloads to be safe.
        if (!cachedProviders.isEmpty())
        {
            MOSAIC_LOG_DEBUG("AmbientVisualService", "Clearing {} cached providers due to extension unload", cachedProviders.getCount());
            cachedProviders.removeAll();
        }
    }

    AmbientVisualProvider* AmbientVisualService::getOrCreateProvider(TypeId typeId)
    {
        // Check if we already have a cached provider for this type
        auto it = cachedProviders.find(typeId);
        if (it != cachedProviders.end())
        {
            return it->second.get();
        }

        // Create new provider and cache it
        auto* rawProvider = TypeRegistry::get().createInstanceAs<AmbientVisualProvider>(typeId);
        if (rawProvider != nullptr)
        {
            UniquePtr<AmbientVisualProvider> provider(rawProvider);
            auto* result = provider.get();
            cachedProviders[typeId] = std::move(provider);

            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
            MOSAIC_LOG_DEBUG("AmbientVisualService", "Created and cached provider for effect: '{}'", typeName);

            return result;
        }

        return nullptr;
    }

    Vector<TypeId> AmbientVisualService::getAllProviderTypeIds() const
    {
        Vector<TypeId> result;
        result.reserve(cachedProviders.getCount());
        for (auto const& kv : cachedProviders)
        {
            result.append(kv.first);
        }
        return result;
    }

    AmbientVisualProvider* AmbientVisualService::getProvider(TypeId typeId) const
    {
        auto it = cachedProviders.find(typeId);
        if (it != cachedProviders.end())
        {
            return it->second.get();
        }
        return nullptr;
    }
}
