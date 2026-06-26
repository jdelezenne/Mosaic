#pragma once

#include "TtsProvider.hpp"

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Providers/ProviderService.hpp"

#include "Mosaic/Core/Pointers.hpp"

#include <functional>

namespace Mosaic
{
    using ProviderRemovedCallback = std::function<void()>;

    class TtsSettingsView final
    {
        MOSAIC_NON_COPYABLE(TtsSettingsView)

    private:
        String inputText;
        float speed = 1.0f;
        float pitch = 1.0f;

        Vector<String> languages;
        int selectedLanguage = 0;

        Vector<String> voices;
        int selectedVoice = 0;

        Vector<String> styles = {"General"};
        int selectedStyle = 0;

        Vector<TypeId> providerTypes;
        Vector<String> providerNames;
        TypeId selectedProviderId;
        int selectedProviderIndex = 0;

        mutable HashMap<TypeId, std::unique_ptr<TtsProvider>> providerInstances;

        CallbackHandle registeredCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle unregisteredCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle extensionLoadedCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle extensionUnloadingCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle extensionUnloadedCallbackHandle = INVALID_CALLBACK_HANDLE;

        ProviderRemovedCallback onProviderRemoved;

    public:
        TtsSettingsView() = default;

        bool initialize();
        void finalize();
        void setProviderRemovedCallback(ProviderRemovedCallback callback);

        void loadSettings();
        void saveSettings();

        void refreshProviderNames();
        void refreshLanguageAndVoices(TtsProvider* provider);
        TtsProvider* getSelectedProvider() const;
        TtsProvider* getOrCreateProviderInstance(TypeId typeId) const;
        void clearCachedProviders();

        void renderSettings();
        bool hasValidConfiguration() const;

        TtsSynthesisParameters getParameters() const;

        String const& getInputText() const
        {
            return inputText;
        }
        void setInputText(String const& text)
        {
            inputText = text;
        }

        Vector<String> const& getProviderNames() const
        {
            return providerNames;
        }
        int getSelectedProviderIndex() const
        {
            return selectedProviderIndex;
        }
    };
}
