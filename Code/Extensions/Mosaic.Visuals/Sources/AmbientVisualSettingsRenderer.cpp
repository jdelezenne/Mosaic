#include "AmbientVisualSettingsRenderer.hpp"
#include "AmbientVisualProvider.hpp"
#include "AmbientVisualService.hpp"
#include "AmbientVisualTypes.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/SettingRenderer.hpp"

namespace Mosaic::UI
{
    bool AmbientVisualSettingsRenderer::renderAmbientVisualMode([[maybe_unused]] SettingDefinition const& setting, SettingRenderContext const& context)
    {
        auto& ambientVisualService = getService<AmbientVisualService>();
        auto& settings = getService<SettingsService>();

        // Get available effects to determine if we should disable the mode dropdown
        auto availableEffects = ambientVisualService.getAvailableEffects();
        bool hasEffects = !availableEffects.isEmpty();

        // Get current setting value
        String currentValue = settings.get<String>(context.settingPath);

        // Create mode options using helper
        auto modeOptions = getAllEffectRenderModeStrings();
        Vector<String> modeLabels;
        modeLabels.reserve(modeOptions.getCount());
        for (auto const& mode : modeOptions)
        {
            modeLabels.append(mode);
        }

        // Find current selection index
        int selectedIndex = 0;
        for (usize i = 0; i < modeOptions.getCount(); ++i)
        {
            if (currentValue == StringView(modeOptions[i]))
            {
                selectedIndex = static_cast<int>(i);
                break;
            }
        }

        // Force visual display to "None" when no effects are available, but preserve actual setting
        int displayIndex = hasEffects ? selectedIndex : 0;

        ImGui::setNextItemWidth(-1.0f);

        if (!hasEffects)
        {
            ImGui::textDisabled("(No visual available)");
            return false;
        }

        int newIndex = displayIndex;
        bool changed = ImGui::combo("##workspace_effect_mode", &newIndex, modeLabels);

        if (changed && hasEffects && newIndex >= 0 && newIndex < static_cast<int>(modeOptions.getCount()))
        {
            settings.set<String>(context.settingPath, modeOptions[newIndex]);
        }

        return changed;
    }

    bool AmbientVisualSettingsRenderer::renderAmbientVisualSelection([[maybe_unused]] SettingDefinition const& setting, SettingRenderContext const& context)
    {
        auto& ambientVisualService = getService<AmbientVisualService>();
        auto& settings = getService<SettingsService>();

        String effectsModeStr = settings.get<String>(String(MOSAIC_MODULE_NAME) + "/mode");
        auto effectsMode = stringToEffectRenderMode(effectsModeStr);

        if (effectsMode == EffectRenderMode::None)
        {
            return false;
        }

        // Use cached available effects instead of querying TypeRegistry directly
        auto availableEffectNames = ambientVisualService.getAvailableEffects();
        bool hasEffects = !availableEffectNames.isEmpty();

        // If no effects available, hide the effect selection completely
        if (!hasEffects)
        {
            return false;
        }

        // Filter based on mode by checking provider support using cached providers from the service
        Vector<TypeId> availableTypes = ambientVisualService.getAllProviderTypeIds();
        Vector<TypeId> effectTypeIds;
        Vector<String> effectNames;
        Vector<String> effectDisplayNames;
        int selectedIndex = -1;

        for (TypeId typeId : availableTypes)
        {
            // For foreground mode, only include effects that support it
            if (effectsMode == EffectRenderMode::Foreground)
            {
                auto* provider = ambientVisualService.getProvider(typeId);
                if (provider == nullptr || !provider->supportsForegroundMode())
                {
                    continue;
                }
            }

            effectTypeIds.append(typeId);

            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
            effectNames.append(typeName);

            String selectedEffectName;
            auto typeInfo = TypeRegistry::get().findType(typeId);
            if (typeInfo != nullptr)
            {
                if (auto iter = typeInfo->attributes.find("DisplayName"); iter != typeInfo->attributes.end())
                {
                    selectedEffectName = iter->second.getValue<String>();
                }
            }

            if (selectedEffectName.isEmpty())
            {
                selectedEffectName = typeName;
            }

            effectDisplayNames.append(selectedEffectName);
        }

        // Sort effects alphabetically by display name
        if (!effectDisplayNames.isEmpty())
        {
            // Create indices for sorting
            Vector<usize> indices(effectDisplayNames.getCount());
            std::iota(indices.begin(), indices.end(), 0);

            // Sort indices based on display names (case-insensitive)
            std::sort(
                indices.begin(), indices.end(), [&effectDisplayNames](usize a, usize b)
                {
                    return StringUtilities::compareIgnoreCase(effectDisplayNames[a], effectDisplayNames[b]) < 0;
                });

            // Reorder all vectors using sorted indices
            Vector<TypeId> sortedTypeIds;
            Vector<String> sortedEffectNames;
            Vector<String> sortedDisplayNames;

            sortedTypeIds.reserve(effectTypeIds.getCount());
            sortedEffectNames.reserve(effectNames.getCount());
            sortedDisplayNames.reserve(effectDisplayNames.getCount());

            for (usize index : indices)
            {
                sortedTypeIds.append(effectTypeIds[index]);
                sortedEffectNames.append(effectNames[index]);
                sortedDisplayNames.append(effectDisplayNames[index]);
            }

            effectTypeIds = std::move(sortedTypeIds);
            effectNames = std::move(sortedEffectNames);
            effectDisplayNames = std::move(sortedDisplayNames);
        }

        // Get current setting value
        String currentTypeName = settings.get<String>(context.settingPath);
        TypeId currentTypeId = TypeRegistry::get().getTypeIdFromName(currentTypeName);

        // Find current selection index
        for (usize i = 0; i < effectTypeIds.getCount(); ++i)
        {
            if (effectTypeIds[i] == currentTypeId)
            {
                selectedIndex = static_cast<int>(i);
                break;
            }
        }

        // If no selection and we have effects, select the first one
        if (selectedIndex < 0 && !effectTypeIds.isEmpty())
        {
            selectedIndex = 0;
            settings.set<String>(context.settingPath, effectNames[0]);
        }

        // Handle empty filtered effect list case
        if (effectNames.isEmpty())
        {
            ImGui::textDisabled("(No visual available)");
            return false;
        }

        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(effectNames.getCount()))
        {
            selectedIndex = 0;
        }

        // Render the dropdown
        Vector<String> labels;
        labels.reserve(effectDisplayNames.getCount());
        for (auto const& name : effectDisplayNames)
        {
            labels.append(name);
        }

        ImGui::setNextItemWidth(-1.0f);
        int newIndex = selectedIndex;
        bool changed = ImGui::combo("##workspace_effect", &newIndex, labels);

        // Show mode-specific help text
        if (effectsMode == EffectRenderMode::Foreground)
        {
            ImGui::sameLine();
            ImGui::textDisabled("(Showing foreground-capable effects only)");
        }

        // Validate the new index before using it
        bool effectChanged = false;
        if (changed && newIndex >= 0 && newIndex < static_cast<int>(effectTypeIds.getCount()) && newIndex < static_cast<int>(effectNames.getCount()))
        {
            settings.set<String>(context.settingPath, effectNames[newIndex]);
            effectChanged = true;
        }

        // Show effect-specific settings if an effect is selected
        if (selectedIndex >= 0 && selectedIndex < static_cast<int>(effectNames.getCount()))
        {
            renderEffectSettings(effectNames[selectedIndex], &settings, effectChanged);
        }

        return changed;
    }

    void AmbientVisualSettingsRenderer::renderEffectSettings(String const& effectTypeName, SettingsService* settingsService, [[maybe_unused]] bool effectChanged)
    {
        // Get the display name for the UI header
        String effectDisplayName = "";
        auto availableTypes = getService<AmbientVisualService>().getAllProviderTypeIds();
        for (TypeId typeId : availableTypes)
        {
            String typeName = TypeRegistry::get().getTypeNameFromId(typeId);
            if (typeName == effectTypeName)
            {
                // Get the display name from type attributes
                auto typeInfo = TypeRegistry::get().findType(typeId);
                if (typeInfo != nullptr)
                {
                    if (auto it = typeInfo->attributes.find("DisplayName"); it != typeInfo->attributes.end())
                    {
                        effectDisplayName = it->second.getValue<String>();
                    }
                }
                if (effectDisplayName.isEmpty())
                {
                    effectDisplayName = typeName;
                }
                break;
            }
        }

        // Get extension service to access extension settings
        auto* extensionService = tryGetService<ExtensionService>();

        // Look for settings categories that match the effect type across ALL extensions
        Vector<SettingDefinition> effectSettings;
        String settingsExtensionName;

        // Support both fully qualified (e.g., "Mosaic::MatrixRainProvider") and simple names ("MatrixRainProvider")
        String simpleEffectTypeName = effectTypeName;
        usize doubleColonPos = simpleEffectTypeName.findLast("::");
        if (doubleColonPos != String::InvalidIndex && doubleColonPos + 2 < simpleEffectTypeName.getCount())
        {
            simpleEffectTypeName = simpleEffectTypeName.substring(doubleColonPos + 2);
        }

        // Iterate all loaded extensions (including built-ins) to find matching settings category
        auto allExtensions = extensionService->getExtensions();
        for (auto const& ext : allExtensions)
        {
            for (auto const& category : ext.settingsCategories)
            {
                if (StringUtilities::equalsIgnoreCase(category.id, effectTypeName) ||
                    StringUtilities::equalsIgnoreCase(category.id, simpleEffectTypeName))
                {
                    effectSettings = category.settings;
                    settingsExtensionName = ext.name;
                    break;
                }
            }

            if (!effectSettings.isEmpty())
            {
                break;
            }
        }

        if (effectSettings.isEmpty())
        {
            return;
        }

        // Settings display without header/separator since context is obvious
        ImGui::spacing();

        // Render each setting using the reusable SettingRenderer
        for (auto const& setting : effectSettings)
        {
            // Prefix with the owning extension's name so reads/writes map to the right store
            String fullSettingPath = settingsExtensionName + "/" + setting.id;

            // Show setting with proper indentation
            ImGui::Indent(16.0f);

            UI::SettingRenderer::renderSetting(setting, fullSettingPath, settingsService);

            // Show description as help text if available
            if (!setting.description.isEmpty())
            {
                ImGui::sameLine();
                ImGui::textDisabled("(?)");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip(setting.description.asPointer());
                }
            }

            ImGui::Unindent(16.0f);
        }
    }
}
