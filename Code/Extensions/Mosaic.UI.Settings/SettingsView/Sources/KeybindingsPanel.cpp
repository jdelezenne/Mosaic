#include "KeybindingsPanel.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <map>

namespace Mosaic::UI
{
    void KeybindingsPanel::initialize()
    {
        settingsService = MOSAIC_SERVICE(SettingsService);
        commandService = MOSAIC_SERVICE(CommandService);
        keybindings = MOSAIC_SERVICE(KeybindingService);
    }

    void KeybindingsPanel::finalize()
    {
    }

    void KeybindingsPanel::render()
    {
        bool hasGlobalSearch = false;
        String globalSearchQuery;

        UI::textScaled("Keyboard Shortcuts", UI::Scale::Larger);
        ImGui::separator();
        ImGui::textDisabledFormat("Assign shortcuts to commands.");
        ImGui::dummy(ImVec2(0, 6));

        if (keybindings == nullptr)
        {
            ImGui::textDisabledFormat("Keybinding service unavailable.");
            return;
        }

        if (!hasGlobalSearch)
        {
            keybindingSearchBox.render("##KeybindingSearch", keybindingSearchQuery, "Type to search");
        }

        ImGui::text("Display Mode:");
        ImGui::sameLine();
        if (ImGui::RadioButton("Table", !keybindingGroupedMode))
        {
            keybindingGroupedMode = false;
        }
        ImGui::sameLine();
        if (ImGui::RadioButton("Grouped by Source", keybindingGroupedMode))
        {
            keybindingGroupedMode = true;
        }
        ImGui::dummy(ImVec2(0, 6));

        thread_local String editingId;

        auto startCapture = [this](String const& commandId)
        {
            editingId = commandId;
            keybindings->beginCapture([this, commandId](KeyBinding b)
                                      {
                                          if (editingId == commandId)
                                          {
                                              if (b.isValid())
                                              {
                                                  String existingCommandId = keybindings->getBoundCommand(b.key, b.mods);
                                                  if (!existingCommandId.isEmpty() && existingCommandId != commandId)
                                                  {
                                                      auto* windowService = MOSAIC_SERVICE(IWindowService);
                                                      String bindingStr = KeybindingService::bindingToString(b);
                                                      String existingTitle = existingCommandId;
                                                      if (commandService)
                                                      {
                                                          auto const* existingCmd = commandService->getRegistry()->getCommand(existingCommandId);
                                                          if (existingCmd && !existingCmd->title.isEmpty())
                                                          {
                                                              existingTitle = existingCmd->title;
                                                          }
                                                      }
                                                      if (windowService)
                                                      {
                                                          auto thenable = windowService->showInformationMessage(
                                                              "The key combination '" + bindingStr + "' is already assigned to '" + existingTitle + "'. Override it?",
                                                              {"$(check) Override", "$(x) Cancel"});
                                                          thenable->onResolve([this, existingCommandId, commandId, b](String const& result)
                                                                              {
                                                                                  if (result == "$(check) Override")
                                                                                  {
                                                                                      keybindings->removeBinding(existingCommandId);
                                                                                      keybindings->setBinding(commandId, b);
                                                                                      if (settingsService != nullptr)
                                                                                      {
                                                                                          keybindings->save(settingsService);
                                                                                      }
                                                                                  }
                                                                              });
                                                      }
                                                  }
                                                  else
                                                  {
                                                      keybindings->setBinding(commandId, b);
                                                      if (settingsService != nullptr)
                                                      {
                                                          keybindings->save(settingsService);
                                                      }
                                                  }
                                              }
                                          }
                                          editingId.removeAll();
                                      });
        };

        auto renderContextMenu = [&](Command const* cmd)
        {
            if (ImGui::menuItem("✏️ Change..."))
            {
                startCapture(cmd->id);
                ImGui::CloseCurrentPopup();
            }

            KeyBinding currentBinding = keybindings->getBinding(cmd->id);
            KeyBinding defaultBinding = keybindings->getDefaultBinding(cmd->id);
            bool isDifferentFromDefault = currentBinding.key != defaultBinding.key || currentBinding.mods != defaultBinding.mods;

            if (ImGui::menuItem("🔄 Reset", "", false, isDifferentFromDefault))
            {
                String const def = keybindings->getDefaultBindingLabel(cmd->id);
                keybindings->setBindingFromString(cmd->id, def);
                if (settingsService != nullptr)
                {
                    keybindings->save(settingsService);
                }
                ImGui::CloseCurrentPopup();
            }

            bool hasBinding = currentBinding.isValid();
            if (ImGui::menuItem("🗑️ Clear", "", false, hasBinding))
            {
                keybindings->removeBinding(cmd->id);
                if (settingsService != nullptr)
                {
                    keybindings->save(settingsService);
                }
                ImGui::CloseCurrentPopup();
            }
        };

        Vector<Command const*> allCommands;
        Vector<Command const*> filteredCommands;

        if (commandService != nullptr)
        {
            auto commands = commandService->getRegistry()->getCommands();

            for (auto const* command : commands)
            {
                allCommands.append(command);
            }
        }

        String searchLower;
        String effectiveSearchQuery;

        if (hasGlobalSearch)
        {
            effectiveSearchQuery = globalSearchQuery;
        }
        else if (!keybindingSearchQuery.isEmpty())
        {
            effectiveSearchQuery = keybindingSearchQuery;
        }

        if (!effectiveSearchQuery.isEmpty())
        {
            searchLower = StringUtilities::toLower(effectiveSearchQuery);
        }

        for (auto const& cmd : allCommands)
        {
            if (searchLower.isEmpty())
            {
                filteredCommands.append(cmd);
            }
            else
            {
                String titleLower = cmd->title;
                String idLower = cmd->id;
                titleLower = StringUtilities::toLower(titleLower);
                idLower = StringUtilities::toLower(idLower);
                if (titleLower.findFirst(searchLower) != String::InvalidIndex || idLower.findFirst(searchLower) != String::InvalidIndex)
                {
                    filteredCommands.append(cmd);
                }
            }
        }

        std::sort(filteredCommands.begin(), filteredCommands.end(), [](Command const* a, Command const* b)
                  {
                      String aTitle = StringUtilities::toLower(a->title);
                      String bTitle = StringUtilities::toLower(b->title);
                      return aTitle < bTitle;
                  });

        if (!searchLower.isEmpty())
        {
            if (hasGlobalSearch)
            {
                ImGui::textDisabledFormat("Showing {} of {} shortcuts matching \"{}\"", (int)filteredCommands.getCount(), (int)allCommands.getCount(), globalSearchQuery);
            }
            else
            {
                ImGui::textDisabledFormat("Showing {} of {} shortcuts", (int)filteredCommands.getCount(), (int)allCommands.getCount());
            }
            ImGui::dummy(ImVec2(0, 3));
        }

        if (!keybindingGroupedMode)
        {
            if (ImGui::beginTable("Keybindings", 3, ImGui::TableFlags::Borders | ImGui::TableFlags::Resizable))
            {
                ImGui::tableSetupColumn("Command");
                ImGui::tableSetupColumn("Source", ImGui::TableColumnFlags::WidthFixed, 120.0f);
                ImGui::tableSetupColumn("Binding", ImGui::TableColumnFlags::WidthFixed, 200.0f);
                ImGui::tableHeadersRow();

                for (auto const& cmd : filteredCommands)
                {
                    ImGui::tableNextRow();

                    ImGui::tableSetColumnIndex(0);
                    String rowId = "##row_" + cmd->id;
                    ImGui::pushStyleColor(ImGui::Color::HeaderHovered, ImVec4(0.26f, 0.59f, 0.98f, 0.20f));

                    if (ImGui::selectable(rowId, false, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap))
                    {
                    }

                    if (ImGui::beginPopupContextItem())
                    {
                        renderContextMenu(cmd);
                        ImGui::endPopup();
                    }

                    ImGui::popStyleColor();
                    ImGui::sameLine(0, 0);
                    ImGui::text(cmd->title);

                    ImGui::tableSetColumnIndex(1);
                    String const source = keybindings->getBindingSource(cmd->id);
                    ImGui::text(source.isEmpty() ? "Application" : source);

                    // Remove the per-cell Source popup to avoid confusion; the row popup handles it.

                    ImGui::tableSetColumnIndex(2);
                    String const binding = keybindings->getBindingLabel(cmd->id);
                    bool isActive = (editingId == cmd->id) && keybindings->isCapturing();

                    if (!isActive)
                    {
                        String bindingText = binding.isEmpty() ? "[Unassigned]" : binding;
                        String selectableId = bindingText + "##binding_" + cmd->id;
                        ImGui::pushStyleColor(ImGui::Color::HeaderHovered, ImVec4(0.98f, 0.67f, 0.26f, 0.25f));
                        if (ImGui::selectable(selectableId, false, ImGui::SelectableFlags::None))
                        {
                            startCapture(cmd->id);
                        }

                        if (ImGui::isItemHovered())
                        {
                            ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                        }
                        ImGui::popStyleColor();

                        // Keep binding-cell popup for convenience, but row popup covers the common case.
                    }
                    else
                    {
                        ImGui::textDisabledFormat("Press keys...");
                        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
                        {
                            keybindings->cancelCapture();
                            editingId.removeAll();
                        }
                    }
                }

                ImGui::endTable();
            }
        }
        else
        {
            std::map<String, Vector<Command const*>> groupedCommands;

            for (auto const& cmd : filteredCommands)
            {
                String source = keybindings->getBindingSource(cmd->id);
                if (source.isEmpty())
                {
                    source = "Application";
                }
                groupedCommands[source].append(cmd);
            }

            Vector<std::pair<String, Vector<Command const*>>> sortedGroups;

            for (auto& [source, commands] : groupedCommands)
            {
                sortedGroups.appendMake(std::move(source), std::move(commands));
            }
            std::sort(sortedGroups.begin(), sortedGroups.end(), [](auto const& a, auto const& b)
                      {
                          if (a.first == "Application")
                          {
                              return true;
                          }
                          if (b.first == "Application")
                          {
                              return false;
                          }
                          return a.first < b.first;
                      });

            for (auto const& [source, commands] : sortedGroups)
            {
                if (ImGui::collapsingHeader(source, ImGui::TreeNodeFlags::DefaultOpen))
                {
                    if (ImGui::beginTable(("GroupTable_" + source), 2, ImGui::TableFlags::Borders | ImGui::TableFlags::Resizable))
                    {
                        ImGui::tableSetupColumn("Command");
                        ImGui::tableSetupColumn("Binding", ImGui::TableColumnFlags::WidthFixed, 200.0f);
                        ImGui::tableHeadersRow();

                        for (auto const& cmd : commands)
                        {
                            ImGui::tableNextRow();

                            ImGui::tableSetColumnIndex(0);
                            ImGui::text(cmd->title);

                            String contextMenuId = "GroupContextMenu##" + cmd->id;

                            if (ImGui::beginPopupContextItem(contextMenuId))
                            {
                                if (ImGui::menuItem("✏️ Change..."))
                                {
                                    startCapture(cmd->id);
                                    ImGui::CloseCurrentPopup();
                                }

                                KeyBinding currentBinding = keybindings->getBinding(cmd->id);
                                KeyBinding defaultBinding = keybindings->getDefaultBinding(cmd->id);
                                bool isDifferentFromDefault = currentBinding.key != defaultBinding.key || currentBinding.mods != defaultBinding.mods;

                                if (ImGui::menuItem("🔄 Reset", "", false, isDifferentFromDefault))
                                {
                                    String const def = keybindings->getDefaultBindingLabel(cmd->id);
                                    keybindings->setBindingFromString(cmd->id, def);
                                    if (settingsService != nullptr)
                                    {
                                        keybindings->save(settingsService);
                                    }
                                    ImGui::CloseCurrentPopup();
                                }

                                bool hasBinding = currentBinding.isValid();
                                if (ImGui::menuItem("🗑️ Clear", "", false, hasBinding))
                                {
                                    keybindings->removeBinding(cmd->id);
                                    if (settingsService != nullptr)
                                    {
                                        keybindings->save(settingsService);
                                    }
                                    ImGui::CloseCurrentPopup();
                                }

                                ImGui::endPopup();
                            }

                            ImGui::tableSetColumnIndex(1);
                            String const binding = keybindings->getBindingLabel(cmd->id);
                            bool isActive = (editingId == cmd->id) && keybindings->isCapturing();

                            if (!isActive)
                            {
                                String bindingText = binding.isEmpty() ? "[Unassigned]" : binding;
                                String selectableId = bindingText + "##group_binding_" + cmd->id;
                                if (ImGui::selectable(selectableId, false, ImGui::SelectableFlags::None))
                                {
                                    startCapture(cmd->id);
                                }
                            }
                            else
                            {
                                ImGui::textColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "Press keys...");
                            }
                        }

                        ImGui::endTable();
                    }
                }
                ImGui::dummy(ImVec2(0, 6));
            }
        }
    }
}
