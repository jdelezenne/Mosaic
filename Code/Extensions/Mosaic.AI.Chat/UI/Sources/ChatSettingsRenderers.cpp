#include "ChatSettingsRenderers.hpp"

#include "LlmProvider.hpp"
#include "TtsProvider.hpp"

#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic
{
    void ChatSettingsRenderers::registerRenderers()
    {
        SettingsRendererRegistry& registry = SettingsRendererRegistry::get();
        registry.registerRenderer("ai.chat.llmProviderSelection", renderLlmProviderSelection);
        registry.registerRenderer("ai.chat.ttsProviderSelection", renderTtsProviderSelection);
    }

    void ChatSettingsRenderers::unregisterRenderers()
    {
        SettingsRendererRegistry& registry = SettingsRendererRegistry::get();
        registry.unregisterRenderer("ai.chat.llmProviderSelection");
        registry.unregisterRenderer("ai.chat.ttsProviderSelection");
    }

    bool ChatSettingsRenderers::renderLlmProviderSelection(SettingDefinition const& setting, SettingRenderContext const& context)
    {
        auto* providerService = tryGetService<ProviderService>();
        if (providerService == nullptr)
        {
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Provider service unavailable");
            return false;
        }

        auto& settings = getService<SettingsService>();

        // Get available LLM provider types
        auto availableTypes = TypeRegistry::get().getConcreteImplementingTypes<LlmProvider>();

        // Get current setting value
        String currentValue = settings.get<String>(context.settingPath);

        // Build provider list for UI
        Vector<String> providerNames;
        Vector<String> providerTypes;
        int selectedIndex = -1;

        for (TypeId typeId : availableTypes)
        {
            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);

            String displayName = typeName;
            if (auto* typeDescriptor = TypeRegistry::get().findType(typeId))
            {
                auto iter = typeDescriptor->attributes.find("DisplayName");
                if (iter != typeDescriptor->attributes.end())
                {
                    displayName = iter->second.getValue<String>();
                }
            }

            providerNames.append(displayName);
            providerTypes.append(typeName);

            if (typeName == currentValue)
            {
                selectedIndex = static_cast<int>(providerNames.getCount()) - 1;
            }
        }

        // Render combo box
        ImGui::text(setting.name);

        // When no providers are available, show disabled "(None)"
        if (providerNames.isEmpty())
        {
            ImGui::setNextItemWidth(-1.0f);
            ImGui::beginDisabled();
            String noneLabel = "(None)";
            int dummyIndex = 0;
            Vector<String> single{noneLabel};
            ImGui::combo("##llm_provider_combo", &dummyIndex, single);
            ImGui::endDisabled();
            ImGui::sameLine();
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "(No LLM providers available)");
            return false;
        }

        // Ensure a valid selection index
        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(providerNames.getCount()))
        {
            selectedIndex = 0;
        }

        // Create combo box items
        Vector<String> comboItems = providerNames;

        int newSelectedIndex = selectedIndex;
        ImGui::setNextItemWidth(-1.0f);
        bool changed = ImGui::combo("##llm_provider_combo", &newSelectedIndex, comboItems);

        if (changed && newSelectedIndex >= 0 && newSelectedIndex < static_cast<int>(providerTypes.getCount()))
        {
            settings.set(context.settingPath, providerTypes[newSelectedIndex]);
        }

        return changed;
    }

    bool ChatSettingsRenderers::renderTtsProviderSelection(SettingDefinition const& setting, SettingRenderContext const& context)
    {
        auto* providerService = tryGetService<ProviderService>();
        if (providerService == nullptr)
        {
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Provider service unavailable");
            return false;
        }

        auto& settings = getService<SettingsService>();

        // Get available TTS provider types
        auto availableTypes = TypeRegistry::get().getConcreteImplementingTypes<TtsProvider>();

        // Get current setting value
        String currentValue = settings.get<String>(context.settingPath);

        // Build provider list for UI
        Vector<String> providerNames;
        Vector<String> providerTypes;
        int selectedIndex = -1;

        for (TypeId typeId : availableTypes)
        {
            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);

            String displayName = typeName;
            if (auto* typeDescriptor = TypeRegistry::get().findType(typeId))
            {
                auto iter = typeDescriptor->attributes.find("DisplayName");
                if (iter != typeDescriptor->attributes.end())
                {
                    displayName = iter->second.getValue<String>();
                }
            }

            providerNames.append(displayName);
            providerTypes.append(typeName);

            if (typeName == currentValue)
            {
                selectedIndex = static_cast<int>(providerNames.getCount()) - 1;
            }
        }

        // Render combo box
        ImGui::text(setting.name);

        // When no providers are available, show disabled "(None)"
        if (providerNames.isEmpty())
        {
            ImGui::setNextItemWidth(-1.0f);
            ImGui::beginDisabled();
            String noneLabel = "(None)";
            int dummyIndex = 0;
            Vector<String> single{noneLabel};
            ImGui::combo("##tts_provider_combo", &dummyIndex, single);
            ImGui::endDisabled();
            ImGui::sameLine();
            ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "(No TTS providers available)");
            return false;
        }

        // Ensure a valid selection index
        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(providerNames.getCount()))
        {
            selectedIndex = 0;
        }

        // Create combo box items
        Vector<String> comboItems = providerNames;

        int newSelectedIndex = selectedIndex;
        ImGui::setNextItemWidth(-1.0f);
        bool changed = ImGui::combo("##tts_provider_combo", &newSelectedIndex, comboItems);

        if (changed && newSelectedIndex >= 0 && newSelectedIndex < static_cast<int>(providerTypes.getCount()))
        {
            settings.set(context.settingPath, providerTypes[newSelectedIndex]);
        }

        return changed;
    }
}
