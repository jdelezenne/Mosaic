#include "TtsSettingsView.hpp"
#include "TtsSettings.hpp"

#include "Mosaic/Core/LocaleUtilities.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic
{
    bool TtsSettingsView::initialize()
    {
        loadSettings();
        refreshProviderNames();

        if (auto* extensionService = tryGetService<ExtensionService>())
        {
            if (extensionLoadedCallbackHandle == INVALID_CALLBACK_HANDLE)
            {
                extensionLoadedCallbackHandle = extensionService->addExtensionLoadedCallback([this](String const& /*extensionName*/)
                                                                                             {
                                                                                                 refreshProviderNames();
                                                                                             });
            }

            if (extensionUnloadingCallbackHandle == INVALID_CALLBACK_HANDLE)
            {
                extensionUnloadingCallbackHandle = extensionService->addExtensionUnloadingCallback([this](String const& extensionName)
                                                                                                   {
                                                                                                       auto* extSvc = tryGetService<ExtensionService>();
                                                                                                       if (extSvc != nullptr)
                                                                                                       {
                                                                                                           HashSet<String> unloadingModules;
                                                                                                           if (auto* info = extSvc->getExtensionByName(extensionName))
                                                                                                           {
                                                                                                               for (auto const& module : info->modules)
                                                                                                               {
                                                                                                                   unloadingModules.insert(module.name);
                                                                                                               }
                                                                                                           }

                                                                                                           if (!unloadingModules.isEmpty())
                                                                                                           {
                                                                                                               Vector<TypeId> toErase;
                                                                                                               toErase.reserve(providerInstances.getCount());
                                                                                                               for (auto const& pair : providerInstances)
                                                                                                               {
                                                                                                                   auto moduleName = extSvc->getModuleForType(pair.first);
                                                                                                                   if (moduleName.hasValue() && unloadingModules.find(*moduleName) != unloadingModules.end())
                                                                                                                   {
                                                                                                                       toErase.append(pair.first);
                                                                                                                   }
                                                                                                               }

                                                                                                               for (TypeId const& tid : toErase)
                                                                                                               {
                                                                                                                   auto it = providerInstances.find(tid);
                                                                                                                   if (it != providerInstances.end())
                                                                                                                   {
                                                                                                                       if (it->second)
                                                                                                                       {
                                                                                                                           it->second->finalize();
                                                                                                                       }
                                                                                                                       providerInstances.remove(it);
                                                                                                                   }
                                                                                                               }
                                                                                                           }
                                                                                                       }

                                                                                                       // Refresh providers after clearing instances
                                                                                                       refreshProviderNames();

                                                                                                       // Inform UI to stop playback/update state if needed
                                                                                                       if (onProviderRemoved)
                                                                                                       {
                                                                                                           onProviderRemoved();
                                                                                                       }
                                                                                                   });
            }

            if (extensionUnloadedCallbackHandle == INVALID_CALLBACK_HANDLE)
            {
                extensionUnloadedCallbackHandle = extensionService->addExtensionUnloadedCallback([this](String const& /*extensionName*/)
                                                                                                 {
                                                                                                     // After unload completes and types/providers are removed, refresh again to ensure UI is correct
                                                                                                     refreshProviderNames();

                                                                                                     if (selectedProviderIndex >= static_cast<int>(providerNames.getCount()))
                                                                                                     {
                                                                                                         selectedProviderIndex = providerNames.isEmpty() ? 0 : static_cast<int>(providerNames.getCount()) - 1;
                                                                                                     }

                                                                                                     if (onProviderRemoved)
                                                                                                     {
                                                                                                         onProviderRemoved();
                                                                                                     }
                                                                                                 });
            }
        }

        if (registeredCallbackHandle == INVALID_CALLBACK_HANDLE)
        {
            auto* providerService = tryGetService<ProviderService>();
            if (providerService != nullptr)
            {
                registeredCallbackHandle = providerService->onProviderRegistered(
                    [this](Provider* provider, TypeId, String const&)
                    {
                        if (provider == nullptr)
                        {
                            refreshProviderNames();

                            if (providerNames.getCount() == 1)
                            {
                                selectedProviderIndex = 0;
                                if (TtsProvider* p = getSelectedProvider())
                                {
                                    refreshLanguageAndVoices(p);
                                }
                            }
                        }
                    });

                unregisteredCallbackHandle = providerService->onProviderUnregistered(
                    [this](String const&, TypeId, String const& typeName)
                    {
                        size_t previousProviderCount = providerNames.getCount();

                        refreshProviderNames();

                        if (providerNames.getCount() < previousProviderCount)
                        {
                            if (onProviderRemoved)
                            {
                                onProviderRemoved();
                            }

                            if (selectedProviderIndex >= static_cast<int>(providerNames.getCount()))
                            {
                                selectedProviderIndex = 0;
                                if (TtsProvider* p = getSelectedProvider())
                                {
                                    refreshLanguageAndVoices(p);
                                }
                            }

                            MOSAIC_LOG_DEBUG("TtsSettings", "TTS provider removed: {} (count: {} -> {})", typeName, previousProviderCount, providerNames.getCount());
                        }
                    });

                if (registeredCallbackHandle != INVALID_CALLBACK_HANDLE)
                {
                    MOSAIC_LOG_DEBUG("TtsSettings", "Registered provider registration callback with handle: {}", registeredCallbackHandle);
                }
                if (unregisteredCallbackHandle != INVALID_CALLBACK_HANDLE)
                {
                    MOSAIC_LOG_DEBUG("TtsSettings", "Registered provider unregistration callback with handle: {}", unregisteredCallbackHandle);
                }
            }
        }

        return true;
    }

    void TtsSettingsView::finalize()
    {
        auto* providerService = tryGetService<ProviderService>();
        if (providerService != nullptr)
        {
            if (registeredCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                providerService->unregisterCallback(registeredCallbackHandle);
                MOSAIC_LOG_DEBUG("TtsSettings", "Unregistered provider registration callback with handle: {}", registeredCallbackHandle);
                registeredCallbackHandle = INVALID_CALLBACK_HANDLE;
            }

            if (unregisteredCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                providerService->unregisterCallback(unregisteredCallbackHandle);
                MOSAIC_LOG_DEBUG("TtsSettings", "Unregistered provider unregistration callback with handle: {}", unregisteredCallbackHandle);
                unregisteredCallbackHandle = INVALID_CALLBACK_HANDLE;
            }
        }

        // Unregister extension callbacks
        if (auto* extensionService = tryGetService<ExtensionService>())
        {
            if (extensionLoadedCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                extensionService->removeExtensionLoadedCallback(extensionLoadedCallbackHandle);
                extensionLoadedCallbackHandle = INVALID_CALLBACK_HANDLE;
            }

            if (extensionUnloadingCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                extensionService->removeExtensionUnloadingCallback(extensionUnloadingCallbackHandle);
                extensionUnloadingCallbackHandle = INVALID_CALLBACK_HANDLE;
            }

            if (extensionUnloadedCallbackHandle != INVALID_CALLBACK_HANDLE)
            {
                extensionService->removeExtensionUnloadedCallback(extensionUnloadedCallbackHandle);
                extensionUnloadedCallbackHandle = INVALID_CALLBACK_HANDLE;
            }
        }

        clearCachedProviders();
    }

    void TtsSettingsView::setProviderRemovedCallback(ProviderRemovedCallback callback)
    {
        onProviderRemoved = std::move(callback);
    }

    void TtsSettingsView::loadSettings()
    {
        inputText = ExtensionSettings::get<String>("ui/defaultText");

        String selectedProvider = TtsSettings::get().getProvider();
        selectedProviderId = TypeRegistry::get().getTypeIdFromName(selectedProvider);

        String savedLanguage = TtsSettings::get().getLanguage();
        String savedVoice = TtsSettings::get().getVoice();

        speed = TtsSettings::get().getSpeed();

        float pitchSemitones = TtsSettings::get().getPitchSemitones();
        pitch = 1.0f + (pitchSemitones / 24.0f);

        selectedProviderIndex = 0;
        for (size_t i = 0; i < providerTypes.getCount(); ++i)
        {
            if (providerTypes[i] == selectedProviderId)
            {
                selectedProviderIndex = static_cast<int>(i);
                break;
            }
        }

        selectedLanguage = 0;
        if (!savedLanguage.isEmpty())
        {
            for (size_t i = 0; i < languages.getCount(); ++i)
            {
                if (languages[i] == savedLanguage)
                {
                    selectedLanguage = static_cast<int>(i);
                    break;
                }
            }
        }

        selectedVoice = 0;
        if (!savedVoice.isEmpty())
        {
            for (size_t i = 0; i < voices.getCount(); ++i)
            {
                if (voices[i] == savedVoice)
                {
                    selectedVoice = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    void TtsSettingsView::saveSettings()
    {
        // Persist speed and pitch via TtsSettingsStore
        TtsSettings::get().setSpeed(speed);
        TtsSettings::get().setPitchSemitones((pitch - 1.0f) * 24.0f);

        // Save provider name
        if (selectedProviderIndex >= 0 && selectedProviderIndex < static_cast<int>(providerTypes.getCount()))
        {
            selectedProviderId = providerTypes[selectedProviderIndex];
            String selectedProviderName = providerNames[selectedProviderIndex];
            TtsSettings::get().setProvider(selectedProviderName);
        }

        if (selectedLanguage >= 0 && selectedLanguage < static_cast<int>(languages.getCount()))
        {
            TtsSettings::get().setLanguage(languages[selectedLanguage]);
        }

        if (selectedVoice >= 0 && selectedVoice < static_cast<int>(voices.getCount()))
        {
            TtsSettings::get().setVoice(voices[selectedVoice]);
        }

        ExtensionSettings::set("ui/defaultText", inputText);
    }

    void TtsSettingsView::renderSettings()
    {
        if (providerNames.isEmpty())
        {
            ImGui::text("Provider");
            ImGui::setNextItemWidth(-1.0f);
            ImGui::beginDisabled();
            String noneLabel = "(None)";
            int dummyIndex = 0;
            Vector<String> single{noneLabel};
            ImGui::combo("##tts_provider", &dummyIndex, single);
            ImGui::endDisabled();
            ImGui::sameLine();
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "No TTS providers found");
            return;
        }

        // Provider selection
        ImGui::text("Provider");
        {
            Vector<String> names = providerNames;

            int newProvider = selectedProviderIndex;

            ImGui::setNextItemWidth(-1.0f);
            if (ImGui::combo("##tts_provider", &newProvider, names))
            {
                if (newProvider != selectedProviderIndex && onProviderRemoved)
                {
                    onProviderRemoved();
                }

                selectedProviderIndex = newProvider;

                if (newProvider >= 0 && newProvider < static_cast<int>(providerTypes.getCount()))
                {
                    selectedProviderId = providerTypes[newProvider];
                }

                saveSettings();

                if (TtsProvider* p = getSelectedProvider())
                {
                    refreshLanguageAndVoices(p);
                }
            }
        }

        ImGui::separator();

        // Language selection
        ImGui::text("Language");
        {
            if (languages.isEmpty())
            {
                ImGui::textDisabled("No languages available");
            }
            else
            {
                Vector<String> displayLanguages;
                displayLanguages.reserve(languages.getCount());
                for (auto const& code : languages)
                {
                    displayLanguages.append(Mosaic::getLocaleDisplayName(code));
                }

                Vector<String> labels = displayLanguages;

                ImGui::setNextItemWidth(-1.0f);
                if (ImGui::beginCombo("##tts_lang", labels[selectedLanguage].asPointer()))
                {
                    for (int i = 0; i < static_cast<int>(labels.getCount()); ++i)
                    {
                        bool isSelected = (selectedLanguage == i);
                        if (ImGui::selectable(labels[i], isSelected))
                        {
                            selectedLanguage = i;

                            if (TtsProvider* p = getSelectedProvider())
                            {
                                refreshLanguageAndVoices(p);
                            }
                            saveSettings();
                        }

                        if (ImGui::isItemHovered())
                        {
                            ImGui::beginTooltip();
                            ImGui::text(languages[i]);
                            ImGui::endTooltip();
                        }

                        if (isSelected)
                        {
                            ImGui::setItemDefaultFocus();
                        }
                    }
                    ImGui::endCombo();
                }
            }
        }

        // Voice selection
        ImGui::text("Voice");
        {
            Vector<String> displayVoices;
            displayVoices.reserve(voices.getCount());

            TtsProvider* provider = getSelectedProvider();
            struct VoiceLabel
            {
                String id;
                String label;
            };
            Vector<VoiceLabel> voiceLabels;
            voiceLabels.reserve(voices.getCount());

            for (size_t i = 0; i < voices.getCount(); ++i)
            {
                if (i == 0 && voices[i].isEmpty())
                {
                    voiceLabels.append({String(), String("Default")});
                    continue;
                }

                String label = voices[i];
                if (provider != nullptr)
                {
                    // Build enriched label with name + metadata icons
                    TtsVoiceInfo info;

                    if (provider->getVoiceInfo(voices[i], info) || provider != nullptr)
                    {
                        String name = info.name.isEmpty() ? provider->getVoiceDisplayName(voices[i]) : info.name;
                        String suffix;
                        if (info.gender == TtsVoiceGender::Male)
                        {
                            suffix += "  🙎‍♂️";
                        }
                        else if (info.gender == TtsVoiceGender::Female)
                        {
                            suffix += "  🙎‍♀️";
                        }

                        if (info.quality == TtsVoiceQuality::Enhanced)
                        {
                            suffix += "  ⭐️";
                        }
                        else if (info.quality == TtsVoiceQuality::Premium)
                        {
                            suffix += "  🌟";
                        }

                        label = name + suffix;
                    }
                }
                voiceLabels.append({voices[i], std::move(label)});
            }

            // Sort by label (case-insensitive), keeping Default (empty id) first
            std::stable_sort(
                voiceLabels.begin(), voiceLabels.end(), [&](VoiceLabel const& a, VoiceLabel const& b)
                {
                    if (a.id.isEmpty() != b.id.isEmpty())
                    {
                        return a.id.isEmpty();
                    }

                    auto qualityRank = [&](String const& id) -> int
                    {
                        if (id.isEmpty() || provider == nullptr)
                            return 2; // default/unknown lowest priority
                        TtsVoiceInfo inf;
                        if (!provider->getVoiceInfo(id, inf))
                            return 2;
                        switch (inf.quality)
                        {
                            case TtsVoiceQuality::Premium:
                                return 0;
                            case TtsVoiceQuality::Enhanced:
                                return 1;
                            default:
                                return 2;
                        }
                    };

                    int ra = qualityRank(a.id);
                    int rb = qualityRank(b.id);

                    if (ra != rb)
                        return ra < rb;

                    String al = StringUtilities::toLower(a.label);
                    String bl = StringUtilities::toLower(b.label);
                    return al < bl;
                });

            // Rebuild voices and selection index accordingly
            int previousSelectedVoiceIndex = selectedVoice;
            String previousVoiceId = (previousSelectedVoiceIndex >= 0 && previousSelectedVoiceIndex < (int)voices.getCount()) ? voices[previousSelectedVoiceIndex] : String();
            voices.removeAll();

            for (auto const& vl : voiceLabels)
                voices.append(vl.id);
            selectedVoice = 0;
            if (!previousVoiceId.isEmpty())
            {
                for (size_t i = 0; i < voices.getCount(); ++i)
                {
                    if (voices[i] == previousVoiceId)
                    {
                        selectedVoice = static_cast<int>(i);
                        break;
                    }
                }
            }

            Vector<String> labels;
            labels.reserve(voiceLabels.getCount());

            for (auto const& vl : voiceLabels)
            {
                labels.append(vl.label);
            }

            ImGui::setNextItemWidth(-1.0f);
            String const currentLabel = labels.isEmpty() ? String("") : labels[std::min<int>(selectedVoice, static_cast<int>(labels.getCount()) - 1)];
            if (ImGui::beginCombo("##tts_voice", currentLabel.asPointer()))
            {
                for (int i = 0; i < static_cast<int>(labels.getCount()); ++i)
                {
                    bool isSelected = (selectedVoice == i);

                    if (ImGui::selectable(labels[i], isSelected))
                    {
                        selectedVoice = i;
                        saveSettings();
                    }

                    if (ImGui::isItemHovered())
                    {
                        String const& vid = voices[i];
                        if (!vid.isEmpty())
                        {
                            ImGui::beginTooltip();
                            ImGui::text(vid);
                            ImGui::endTooltip();
                        }
                    }

                    if (isSelected)
                    {
                        ImGui::setItemDefaultFocus();
                    }
                }
                ImGui::endCombo();
            }
        }

        // Voice style selection (shown only if provider supports styles and offers > 1 option)
        if (TtsProvider* p = getSelectedProvider())
        {
            if (p->supportsStyles())
            {
                styles.removeAll();
                String lang = (selectedLanguage >= 0 && selectedLanguage < static_cast<int>(languages.getCount())) ? languages[selectedLanguage] : String();
                String vid = (selectedVoice >= 0 && selectedVoice < static_cast<int>(voices.getCount())) ? voices[selectedVoice] : String();
                styles = p->getAvailableStyles(lang, vid);

                if (styles.getCount() > 1)
                {
                    ImGui::text("Voice Style");
                    selectedStyle = std::min(selectedStyle, static_cast<int>(styles.getCount()) - 1);

                    Vector<String> labels = styles;

                    ImGui::setNextItemWidth(-1.0f);
                    ImGui::combo("##tts_style", &selectedStyle, labels);
                }
            }
        }

        ImGui::separator();

        // Audio parameters
        ImGui::text("Speed");
        ImGui::setNextItemWidth(-1.0f);
        ImGui::SliderFloat("##tts_speed", &speed, 0.5f, 2.0f, "%.2f");

        ImGui::text("Pitch");
        ImGui::setNextItemWidth(-1.0f);
        ImGui::SliderFloat("##tts_pitch", &pitch, 0.5f, 2.0f, "%.2f");

        ImGui::separator();

        // Text input
        ImGui::text("Text");

        // Calculate height based on content - start with single line and grow
        float lineHeight = ImGui::GetTextLineHeightWithSpacing();
        int lineCount = 1;

        // Count newlines in text to determine number of lines
        for (char c : inputText)
        {
            if (c == '\n')
            {
                lineCount++;
            }
        }

        // Minimum 1 line, maximum reasonable height
        lineCount = std::max(1, std::min(lineCount + 1, 8)); // +1 for current line being typed
        float textAreaHeight = lineHeight * lineCount + ImGui::getStyle().FramePadding.y * 2.0f;

        ImGui::inputTextMultiline("##tts-input", inputText, ImVec2(-1.0f, textAreaHeight));
    }

    bool TtsSettingsView::hasValidConfiguration() const
    {
        return !providerNames.isEmpty() &&
               !languages.isEmpty() &&
               !voices.isEmpty() &&
               !inputText.isEmpty() &&
               getSelectedProvider() != nullptr;
    }

    TtsSynthesisParameters TtsSettingsView::getParameters() const
    {
        TtsSynthesisParameters parameters;
        parameters.speakingRate = speed;
        parameters.pitchShiftSemiTones = (pitch - 1.0f) * 24.0f;

        if (selectedLanguage >= 0 && selectedLanguage < static_cast<int>(languages.getCount()))
        {
            parameters.language = languages[selectedLanguage];
        }

        if (selectedVoice >= 0 && selectedVoice < static_cast<int>(voices.getCount()))
        {
            parameters.voice = voices[selectedVoice];
        }

        return parameters;
    }

    void TtsSettingsView::refreshProviderNames()
    {
        providerNames.removeAll();
        providerTypes.removeAll();

        auto types = TypeRegistry::get().getConcreteImplementingTypes<TtsProvider>();

        // Build a set of current types for pruning stale instances later
        HashSet<TypeId> currentTypes;

        for (const auto& type : types)
        {
            auto typeDescriptor = TypeRegistry::get().findType(type);
            if (typeDescriptor == nullptr)
            {
                continue;
            }

            String displayName = typeDescriptor->name;
            if (auto iter = typeDescriptor->attributes.find("DisplayName"); iter != typeDescriptor->attributes.end())
            {
                displayName = iter->second.getValue<String>();
            }

            providerTypes.append(type);
            providerNames.append(displayName);
            currentTypes.insert(type);
        }

        // Remove cached instances for types that no longer exist
        if (!providerInstances.isEmpty())
        {
            Vector<TypeId> toErase;
            toErase.reserve(providerInstances.getCount());

            for (auto const& kv : providerInstances)
            {
                if (currentTypes.find(kv.first) == currentTypes.end())
                {
                    toErase.append(kv.first);
                }
            }
            for (TypeId const& tid : toErase)
            {
                providerInstances.remove(tid);
            }
        }

        // Find index for currently selected provider type
        selectedProviderIndex = 0;
        if (selectedProviderId.isValid())
        {
            for (size_t i = 0; i < providerTypes.getCount(); ++i)
            {
                if (providerTypes[i] == selectedProviderId)
                {
                    selectedProviderIndex = static_cast<int>(i);
                    break;
                }
            }
        }

        // Ensure valid index
        if (selectedProviderIndex < 0 || selectedProviderIndex >= static_cast<int>(providerNames.getCount()))
        {
            selectedProviderIndex = 0;
        }

        // Clear language/voice/style state and refresh for current provider
        languages.removeAll();
        voices.removeAll();
        styles.removeAll();
        selectedLanguage = 0;
        selectedVoice = 0;
        selectedStyle = 0;

        if (TtsProvider* p = getSelectedProvider())
        {
            refreshLanguageAndVoices(p);
        }
    }

    TtsProvider* TtsSettingsView::getSelectedProvider() const
    {
        if (selectedProviderIndex < static_cast<int>(providerTypes.getCount()))
        {
            TypeId const& selectedTypeId = providerTypes[selectedProviderIndex];

            return getOrCreateProviderInstance(selectedTypeId);
        }

        return nullptr;
    }

    void TtsSettingsView::refreshLanguageAndVoices(TtsProvider* provider)
    {
        String previousLanguage;
        if (selectedLanguage >= 0 && selectedLanguage < static_cast<int>(languages.getCount()))
        {
            previousLanguage = languages[selectedLanguage];
        }

        if (previousLanguage.isEmpty())
        {
            previousLanguage = TtsSettings::get().getLanguage();
        }

        String previousVoice;
        if (selectedVoice >= 0 && selectedVoice < static_cast<int>(voices.getCount()))
        {
            previousVoice = voices[selectedVoice];
        }

        if (previousVoice.isEmpty())
        {
            previousVoice = TtsSettings::get().getVoice();
        }

        languages.removeAll();
        voices.removeAll();

        if (provider == nullptr)
        {
            return;
        }

        languages = provider->getSupportedLanguages();
        // Sort languages by display name for friendlier UI
        std::stable_sort(languages.begin(), languages.end(), [](String const& a, String const& b)
                         {
                             String da = StringUtilities::toLower(Mosaic::getLocaleDisplayName(a));
                             String db = StringUtilities::toLower(Mosaic::getLocaleDisplayName(b));
                             return da < db;
                         });
        selectedLanguage = 0;
        if (!previousLanguage.isEmpty())
        {
            for (size_t i = 0; i < languages.getCount(); ++i)
            {
                if (languages[i] == previousLanguage)
                {
                    selectedLanguage = static_cast<int>(i);
                    break;
                }
            }
        }

        String currentLanguage = languages.isEmpty() ? String() : languages[std::min<size_t>(static_cast<size_t>(std::max(0, selectedLanguage)), languages.getCount() - 1)];
        bool preserveVoice = (!previousLanguage.isEmpty() && !currentLanguage.isEmpty() && previousLanguage == currentLanguage);

        // Ask provider for voices filtered by the selected/current language when possible
        if (selectedLanguage >= 0 && selectedLanguage < static_cast<int>(languages.getCount()))
        {
            voices = provider->getAvailableVoicesForLanguage(languages[selectedLanguage]);
        }
        else
        {
            voices = provider->getAvailableVoices();
        }
        // voices are sorted later alongside labels after enrichment; keep underlying order for now

        // Insert a default entry at the top to allow provider/language-driven selection
        voices.insert(voices.begin(), String());

        selectedVoice = 0;
        if (preserveVoice && !previousVoice.isEmpty())
        {
            for (size_t i = 0; i < voices.getCount(); ++i)
            {
                if (voices[i] == previousVoice)
                {
                    selectedVoice = static_cast<int>(i);
                    break;
                }
            }
        }
    }

    TtsProvider* TtsSettingsView::getOrCreateProviderInstance(TypeId typeId) const
    {
        auto it = providerInstances.find(typeId);
        if (it != providerInstances.end())
        {
            return it->second.get();
        }

        TtsProvider* created = TypeRegistry::get().createInstanceAs<TtsProvider>(typeId);
        if (created != nullptr)
        {
            if (!created->initialize())
            {
                delete created;
                return nullptr;
            }
            providerInstances[typeId] = std::unique_ptr<TtsProvider>(created);
            return created;
        }
        return nullptr;
    }

    void TtsSettingsView::clearCachedProviders()
    {
        for (auto& kv : providerInstances)
        {
            if (kv.second)
            {
                kv.second->finalize();
            }
        }
        providerInstances.removeAll();
    }
}
