#include "SettingRenderer.hpp"

#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"

#include <algorithm>

namespace Mosaic::UI
{
    bool SettingRenderer::renderSetting(
        SettingDefinition const& setting,
        String const& settingPath,
        SettingsService* settingsService)
    {
        if (settingsService == nullptr)
        {
            return false;
        }

        bool changed = false;

        // Check for custom renderer first
        if (!setting.rendererId.isEmpty())
        {
            auto& registry = SettingsRendererRegistry::get();
            if (registry.hasRenderer(setting.rendererId))
            {
                SettingRenderContext context{
                    .settingPath = settingPath,
                };
                return registry.render(setting.rendererId, setting, context);
            }
        }

        // Show description as tooltip if available
        if (!setting.description.isEmpty())
        {
            ImGui::setItemTooltip(setting.description);
        }

        switch (setting.type)
        {
            case SettingType::Boolean:
            {
                bool value = settingsService->get<bool>(settingPath);
                if (ImGui::checkbox(setting.name, &value))
                {
                    settingsService->set<bool>(settingPath, value);
                    changed = true;
                }
                break;
            }

            case SettingType::Integer:
            {
                int value = settingsService->get<int>(settingPath);

                if (!setting.minValue.isEmpty() && !setting.maxValue.isEmpty())
                {
                    int minVal = StringUtilities::tryParseInt32(setting.minValue).getValueOr(0);
                    int maxVal = StringUtilities::tryParseInt32(setting.maxValue).getValueOr(0);

                    if (ImGui::sliderInt(setting.name, &value, minVal, maxVal))
                    {
                        settingsService->set<int>(settingPath, value);
                        changed = true;
                    }
                }
                else
                {
                    if (ImGui::inputInt(setting.name, &value))
                    {
                        settingsService->set<int>(settingPath, value);
                        changed = true;
                    }
                }
                break;
            }

            case SettingType::Float:
            {
                float value = settingsService->get<float>(settingPath);

                if (!setting.minValue.isEmpty() && !setting.maxValue.isEmpty())
                {
                    float minVal = StringUtilities::tryParseFloat(setting.minValue).getValueOr(0.0f);
                    float maxVal = StringUtilities::tryParseFloat(setting.maxValue).getValueOr(0.0f);

                    if (ImGui::sliderFloat(setting.name, &value, minVal, maxVal, "%.1f"))
                    {
                        settingsService->set<float>(settingPath, value);
                        changed = true;
                    }
                }
                else
                {
                    if (ImGui::inputFloat(setting.name, &value))
                    {
                        settingsService->set<float>(settingPath, value);
                        changed = true;
                    }
                }
                break;
            }

            case SettingType::String:
            {
                String value = settingsService->get<String>(settingPath);

                if (ImGui::inputText(setting.name, value))
                {
                    settingsService->set<String>(settingPath, value);
                    changed = true;
                }
                break;
            }

            case SettingType::Enum:
            {
                if (!setting.enumValues.isEmpty())
                {
                    String const currentValue = settingsService->get<String>(settingPath);

                    // Find current selection index using modern C++ algorithms
                    auto const it = std::find(setting.enumValues.begin(), setting.enumValues.end(), currentValue);
                    int currentIndex = (it != setting.enumValues.end())
                                         ? static_cast<int>(std::distance(setting.enumValues.begin(), it))
                                         : 0;

                    // Create display items (use enumLabels if available, otherwise enumValues)
                    Vector<StringView> displayItems;
                    displayItems.reserve(setting.enumValues.getCount());

                    for (size_t i = 0; i < setting.enumValues.getCount(); ++i)
                    {
                        if (i < setting.enumLabels.getCount())
                        {
                            displayItems.append(setting.enumLabels[i]);
                        }
                        else
                        {
                            displayItems.append(setting.enumValues[i]);
                        }
                    }

                    if (ImGui::combo(setting.name, &currentIndex, displayItems))
                    {
                        if (currentIndex >= 0 && currentIndex < static_cast<int>(setting.enumValues.getCount()))
                        {
                            settingsService->set<String>(settingPath, setting.enumValues[currentIndex]);
                            changed = true;
                        }
                    }
                }
                break;
            }

            case SettingType::Color:
            {
                Color color = settingsService->get(settingPath);
                ImVec4 imguiColor = toImVec4(color);

                if (ImGui::colorEdit4(setting.name, (float*)&imguiColor))
                {
                    Color newColor = fromImVec4(imguiColor);
                    settingsService->set(settingPath, newColor);
                    changed = true;
                }
                break;
            }

            default:
                ImGui::textFormat("Unsupported setting type for: {}", setting.name);
                break;
        }

        return changed;
    }
}
