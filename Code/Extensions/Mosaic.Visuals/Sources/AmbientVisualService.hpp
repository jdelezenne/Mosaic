#pragma once

#include "AmbientVisualTypes.hpp"

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/Extension.hpp"
#include "Mosaic/Providers/Provider.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/VisualService.hpp"

namespace Mosaic
{
    class AmbientVisualProvider;
}

namespace Mosaic
{
    /// @brief Workspace service implementation for background effects
    class AmbientVisualService final : public VisualService
    {
        MOSAIC_NON_COPYABLE_NON_MOVABLE(AmbientVisualService)

    private:
        bool initialized = false;
        UniquePtr<AmbientVisual> currentEffect;
        TypeId currentEffectTypeId = TypeId::Invalid;
        bool supportsForegroundMode = false;
        EffectRenderMode renderMode = EffectRenderMode::Background;

        // Cached effect providers - kept alive until extension unload
        HashMap<TypeId, UniquePtr<AmbientVisualProvider>> cachedProviders;

        // Cached available effects list - updated on extension load/unload
        mutable Vector<String> cachedAvailableEffects;
        mutable bool effectsCacheValid = false;

        // Extension event handling
        CallbackHandle extensionLoadedCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle extensionUnloadCallbackHandle = INVALID_CALLBACK_HANDLE;
        void onExtensionLoaded(String const& extensionName);
        void onExtensionUnloaded(String const& extensionName);
        void refreshEffectsCache() const;
        void clearProviderForExtension([[maybe_unused]] String const& extensionName);

    public:
        AmbientVisualService() = default;

        ~AmbientVisualService() override;

        bool initialize() override;
        void finalize() override;
        bool isInitialized() const override
        {
            return initialized;
        }

        void update(ImVec2 const& size) override;

        void renderBackground(ImVec2 const& pos, ImVec2 const& size) override
        {
            if (renderMode != EffectRenderMode::Background)
            {
                return;
            }

            render(pos, size);
        }

        void renderForeground(ImVec2 const& pos, ImVec2 const& size) override
        {
            if (renderMode != EffectRenderMode::Foreground)
            {
                return;
            }

            render(pos, size);
        }

        void render(ImVec2 const& pos, ImVec2 const& size);

        Vector<String> getAvailableEffects() const;

        void setCurrentEffect(TypeId effectTypeId);
        TypeId getCurrentEffect() const
        {
            return currentEffectTypeId;
        }

        String getCurrentEffectName() const
        {
            return getDisplayNameFromTypeId(currentEffectTypeId);
        }

        // Render mode management
        void setRenderMode(EffectRenderMode mode);
        EffectRenderMode getRenderMode() const
        {
            return renderMode;
        }

        bool isForegroundMode() const
        {
            return renderMode == EffectRenderMode::Foreground;
        }

        // Settings moved to extension.json

        // Provider cache access
        Vector<TypeId> getAllProviderTypeIds() const;
        AmbientVisualProvider* getProvider(TypeId typeId) const;

    private:
        TypeId getTypeIdFromDisplayName(String const& displayName) const;
        TypeId getTypeIdFromTypeName(String const& typeName) const;
        String getDisplayNameFromTypeId(TypeId typeId) const;
        AmbientVisualProvider* getOrCreateProvider(TypeId typeId);
    };
}
