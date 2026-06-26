#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"

#include <algorithm>
#include <filesystem>

namespace Mosaic
{
    // Using alias for renderer function
    using PetsVisibleRenderer = SettingRenderFunction;

    // Renders a dropdown button with checkboxes and pet icons for bitmask selection
    static bool renderPetsVisibleSelector(SettingDefinition const& def, SettingRenderContext const& ctx)
    {
        auto* settings = tryGetService<SettingsService>();
        auto* extensionService = tryGetService<ExtensionService>();
        if (settings == nullptr || extensionService == nullptr)
        {
            return false;
        }

        int mask = settings->get<int>(ctx.settingPath);
        bool changed = false;
        auto toDisplayName = [](String const& id) -> String
        {
            String name;
            String token;

            for (char c : id)
            {
                if (c == '-' || c == '_' || c == ' ')
                {
                    if (!token.isEmpty())
                    {
                        token[0] = (char)toupper((unsigned char)token[0]);

                        for (size_t i = 1; i < token.getCount(); ++i)
                        {
                            token[i] = (char)tolower((unsigned char)token[i]);
                        }

                        if (!name.isEmpty())
                        {
                            name += ' ';
                        }

                        name += token;
                        token.removeAll();
                    }
                }
                else
                {
                    token += c;
                }
            }

            if (!token.isEmpty())
            {
                token[0] = (char)toupper((unsigned char)token[0]);
                for (size_t i = 1; i < token.getCount(); ++i)
                    token[i] = (char)tolower((unsigned char)token[i]);
                if (!name.isEmpty())
                    name += ' ';
                name += token;
            }

            return name;
        };

        Path base = extensionService->getExtensionPath("Mosaic.Visual.Pets");
        Path imagesDir = base / "Images";
        Vector<String> petIds;

        if (FileUtilities::exists(imagesDir) && FileUtilities::isDirectory(imagesDir))
        {
            auto const dirs = FileUtilities::listDirectories(imagesDir);

            for (auto const& dir : dirs)
            {
                String id = dir.filename();

                HashMap<String, HashSet<String>> variantToBeh;
                auto const files = FileUtilities::listFiles(dir);
                for (auto const& filePath : files)
                {
                    if (Path(filePath).extension() != ".gif")
                    {
                        continue;
                    }

                    String filename = Path(filePath).filename();
                    size_t fpsPos = filename.findLast("_8fps.gif");

                    if (fpsPos == String::noPosition)
                    {
                        continue;
                    }

                    size_t us = filename.findLastOf('_', fpsPos - 1);

                    if (us == String::noPosition)
                    {
                        continue;
                    }

                    String variant = filename.substring(0, us);
                    String suffix = filename.substring(us + 1, fpsPos - (us + 1));
                    variantToBeh[variant].insert(suffix);
                }

                bool valid = false;
                for (auto const& kv : variantToBeh)
                {
                    auto const& s = kv.second;

                    if (s.getCount("idle") && s.getCount("walk") && s.getCount("run") && s.getCount("swipe"))
                    {
                        valid = true;
                        break;
                    }
                }

                if (valid)
                {
                    petIds.append(id);
                }
            }

            std::sort(petIds.begin(), petIds.end());
        }

        int const totalPets = (int)petIds.getCount();
        int selectedCount = 0;
        Vector<String> selectedNames;
        selectedNames.reserve((size_t)totalPets);

        for (int i = 0; i < totalPets; ++i)
        {
            if ((mask & (1 << i)) != 0)
            {
                ++selectedCount;
                selectedNames.emplaceLast(toDisplayName(petIds[(size_t)i]));
            }
        }

        String label;
        if (selectedCount == 0)
        {
            label = "Pets: None";
        }
        else if (selectedCount == totalPets)
        {
            label = "Pets: All";
        }
        else if (selectedCount <= 3)
        {
            label = "Pets: ";

            for (size_t i = 0; i < selectedNames.getCount(); ++i)
            {
                if (i)
                    label += ", ";
                label += selectedNames[i];
            }
        }
        else
        {
            label = "Pets: " + StringUtilities::toString(selectedCount) + " selected";
        }

        if (ImGui::button(label))
        {
            ImGui::openPopup("pets_visible_popup");
        }

        ImGui::setNextWindowSize(ImVec2(220.0f, 0.0f), ImGui::Cond::Appearing);
        if (ImGui::beginPopup("pets_visible_popup"))
        {
            static HashMap<String, ImageUtilities::TextureData> s_iconCache;

            // Scrollable list area with limited height
            ImVec2 const listSize(ImGui::getContentSize().x, 200.0f);
            if (ImGui::beginChild("pets_visible_list", listSize, ImGui::ChildFlags::Borders, ImGui::WindowFlags::AlwaysVerticalScrollbar))
            {
                for (int i = 0; i < totalPets; ++i)
                {
                    int bit = (1 << i);
                    bool checked = (mask & bit) != 0;

                    ImGui::pushID(i);
                    // Icon: Each folder has icon.png
                    Path iconPath = imagesDir / petIds[(size_t)i] / "icon.png";
                    auto& iconTex = s_iconCache[iconPath.string()];
                    ImageUtilities::ensureTextureLoaded(iconTex, iconPath.string());

                    if (iconTex.getId() != 0)
                    {
                        ImGui::Image((void*)(intptr_t)iconTex.getId(), ImVec2(16, 16));
                        ImGui::sameLine();
                    }

                    String displayName = toDisplayName(petIds[(size_t)i]);

                    if (ImGui::checkbox(displayName, &checked))
                    {
                        if (checked)
                        {
                            mask |= bit;
                        }
                        else
                        {
                            mask &= ~bit;
                        }
                        changed = true;
                    }
                    ImGui::popID();
                }
            }

            ImGui::endChild();

            // Center two same-width buttons: "All" and "None"
            ImGuiStyle const& style = ImGui::getStyle();
            ImVec2 const avail = ImGui::getContentSize();
            float textAll = ImGui::measureText("All").x;
            float textNone = ImGui::measureText("None").x;
            float baseWidth = (textAll > textNone ? textAll : textNone) + style.FramePadding.x * 2.0f;
            float spacing = style.ItemSpacing.x;
            float totalWidth = baseWidth * 2.0f + spacing;
            float startX = (avail.x > totalWidth) ? (ImGui::GetCursorPosX() + (avail.x - totalWidth) * 0.5f) : ImGui::GetCursorPosX();

            ImGui::SetCursorPosX(startX);
            if (ImGui::button("All", ImVec2(baseWidth, 0.0f)))
            {
                int allMask = 0;
                for (int i = 0; i < totalPets; ++i)
                    allMask |= (1 << i);
                if (mask != allMask)
                {
                    mask = allMask;
                    changed = true;
                }
            }

            ImGui::sameLine();

            if (ImGui::button("None", ImVec2(baseWidth, 0.0f)))
            {
                if (mask != 0)
                {
                    mask = 0;
                    changed = true;
                }
            }

            ImGui::endPopup();
        }

        if (changed)
        {
            settings->set<int>(ctx.settingPath, mask);
            return true;
        }

        return false;
    }

    struct PetsSettingsRendererRegistration
    {
        PetsSettingsRendererRegistration()
        {
            SettingsRendererRegistry::get().registerRenderer("pets.visiblePetsSelector", renderPetsVisibleSelector);
        }

        ~PetsSettingsRendererRegistration()
        {
            SettingsRendererRegistry::get().unregisterRenderer("pets.visiblePetsSelector");
        }
    };

    static PetsSettingsRendererRegistration s_petsSettingsRendererRegistration;
}
