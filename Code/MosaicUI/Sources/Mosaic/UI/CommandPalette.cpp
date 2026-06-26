#include "Mosaic/UI/CommandPalette.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <algorithm>

namespace Mosaic
{
    /// @brief Get display text for command palette (prefers paletteTitle over title over id)
    String getCommandDisplayText(Mosaic::UI::CommandInfo const& cmd)
    {
        if (!cmd.paletteTitle.isEmpty())
        {
            return cmd.paletteTitle;
        }

        if (!cmd.title.isEmpty())
        {
            return cmd.title;
        }

        return cmd.id;
    }

    /// @brief Check if command matches search query
    bool commandMatchesSearch(Mosaic::UI::CommandInfo const& cmd, String const& searchQuery)
    {
        if (cmd.id == "palette.open")
        {
            return false;
        }

        if (searchQuery.isEmpty())
        {
            return true;
        }

        String displayText = getCommandDisplayText(cmd);
        String lowerDisplayText = Mosaic::StringUtilities::toLower(displayText);
        String lowerQuery = Mosaic::StringUtilities::toLower(searchQuery);

        return lowerDisplayText.contains(lowerQuery);
    }
}

namespace Mosaic::UI
{
    void CommandPalette::open()
    {
        commandPopupPending = true;
        commandInputFocusPending = true;
        justOpened = true;
    }

    void CommandPalette::close()
    {
        showCommandOverlay = false;
        commandSearchText.removeAll();
        commandSearchSelectedIndex = 0;
        justOpened = false;
    }

    bool CommandPalette::isOpen() const
    {
        return showCommandOverlay;
    }

    void CommandPalette::setAnchorPosition(ImVec2 const& pos, float width)
    {
        commandPopupPos = pos;
        commandPopupWidth = width;
    }

    String CommandPalette::getPositionSetting() const
    {
        auto* settingsService = tryGetService<SettingsService>();
        if (settingsService != nullptr)
        {
            return settingsService->get<String>("ui/commandPalette/position");
        }
        return "top";
    }

    int CommandPalette::getMaxItemsSetting() const
    {
        auto* settingsService = tryGetService<SettingsService>();
        if (settingsService != nullptr)
        {
            return settingsService->get<int>("ui/commandPalette/maxItems");
        }
        return 16;
    }

    void CommandPalette::renderBar()
    {
        ImVec2 const fullSize = ImGui::GetWindowSize();

        ImGui::sameLine();

        float const inputWidth = std::min(320.0f, fullSize.x * 0.35f);
        float const centerX = (fullSize.x - inputWidth) * 0.5f;
        float const cursorX = ImGui::GetCursorPosX();
        if (centerX > cursorX)
        {
            ImGui::SetCursorPosX(centerX);
        }

        ImGuiStyle const baseStyle = ImGui::getStyle();
        float const iconWidth = ImGui::measureText("🔎").x;
        float const iconGap = 6.0f;
        float const padLeft = baseStyle.FramePadding.x + iconWidth + iconGap;

        {
            UI::ScopedStyleVars vars;
            UI::ScopedStyleColors colors;
            vars.pushVar(ImGui::StyleVar::FrameRounding, 8.0f);
            vars.pushVar(ImGui::StyleVar::FrameBorderSize, 0.0f);
            vars.pushVar(ImGui::StyleVar::FramePadding, ImVec2(padLeft, baseStyle.FramePadding.y * 0.7f));
            colors.pushColor(ImGui::Color::Border, ImVec4(1, 1, 1, 1));
            colors.pushColor(ImGui::Color::NavHighlight, ImVec4(0, 0, 0, 0));
            ImGui::setNextItemWidth(inputWidth);

            bool const overlayOpen = isOpen();

            if (overlayOpen)
            {
                ImVec2 fauxPos = ImGui::GetCursorScreenPos();
                float const fauxH = ImGui::GetFrameHeight();
                ImGui::invisibleButton("##CommandPalette_OpenOverlay", ImVec2(inputWidth, fauxH));
                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                }
                if (ImGui::isItemActivated() || (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left)))
                {
                    open();
                }

                ImDrawList* drawList = ImGui::GetWindowDrawList();
                ImU32 frameColor = ImGui::getColorU32(ImGui::Color::FrameBg);
                ImU32 borderColor = ImGui::getColorU32(ImGui::Color::Border);
                ImU32 hintColor = ImGui::getColorU32(ImGui::Color::TextDisabled);
                drawList->AddRectFilled(fauxPos, ImVec2(fauxPos.x + inputWidth, fauxPos.y + fauxH), frameColor, ImGui::getStyle().FrameRounding);
                drawList->AddRect(fauxPos, ImVec2(fauxPos.x + inputWidth, fauxPos.y + fauxH), borderColor, ImGui::getStyle().FrameRounding);

                float const textH2 = ImGui::GetTextLineHeight();
                float const iconY2 = fauxPos.y + (fauxH - textH2) * 0.5f;
                drawList->AddText(ImVec2(fauxPos.x + baseStyle.FramePadding.x, iconY2), hintColor, "🔎");
                drawList->AddText(ImVec2(fauxPos.x + padLeft, iconY2), hintColor, "Search commands…");
            }
            else
            {
                // Render regular input that opens the command palette when clicked
                ImGui::InputTextFlags inputFlags = ImGui::InputTextFlags::ReadOnly;
                String dummyText = "";
                ImGui::inputTextWithHint("##CommandPalette", "Search commands…", dummyText, inputFlags);

                // When user interacts with the input, open the command palette
                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                }
                if (ImGui::isItemActivated() || (ImGui::isItemHovered() && ImGui::isMouseClicked(ImGui::MouseButton::Left)))
                {
                    open();
                }
            }
        }

        ImVec2 const inputMin = ImGui::GetItemRectMin();
        ImVec2 const inputSize = ImGui::GetItemRectSize();

        ImGuiViewport const* vp_for_anchor = ImGui::GetMainViewport();
        ImVec2 anchorPos = ImVec2(inputMin.x, vp_for_anchor->Pos.y);

        setAnchorPosition(anchorPos, inputWidth);

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        float const textH = ImGui::GetTextLineHeight();
        float const iconY = inputMin.y + (inputSize.y - textH) * 0.5f;
        drawList->AddText(ImVec2(inputMin.x + baseStyle.FramePadding.x, iconY), ImGui::getColorU32(ImGui::Color::TextDisabled), "🔎");
    }

    void CommandPalette::renderOverlay()
    {
        auto resetPaletteState = [this]()
        {
            commandSearchText.removeAll();
            commandSearchSelectedIndex = 0;
            showCommandOverlay = false;
        };

        ImGuiViewport const* viewport = ImGui::GetMainViewport();

        // Overlay aligned to the top or center based on setting
        float const overlayWidth = commandPopupWidth > 0.0f ? commandPopupWidth : std::min(720.0f, viewport->Size.x * 0.65f);
        float const overlayHeight = std::min(420.0f, viewport->Size.y * 0.6f);

        // Predict visible rows to compute a tight window height
        int const maxItems = getMaxItemsSetting();
        int predictedVisible = 0;
        auto* keybindingService = tryGetService<KeybindingService>();
        if (!commandSearchText.isEmpty() && keybindingService)
        {
            Vector<CommandInfo> const items = keybindingService->getCommands();
            String const command = StringUtilities::toLower(commandSearchText);

            for (size_t i = 0; i < items.getCount(); ++i)
            {
                if (!commandMatchesSearch(items[i], commandSearchText))
                {
                    continue;
                }

                ++predictedVisible;
                if (predictedVisible >= maxItems)
                {
                    break;
                }
            }
        }

        // Calculate Y position based on setting
        float overlayY;
        String const position = getPositionSetting();
        if (position == "center")
        {
            // Calculate center position based on the predicted palette height
            float const inputH = ImGui::GetFrameHeight();
            float const selectableH = ImGui::GetTextLineHeight() + ImGui::getStyle().ItemSpacing.y;
            float const rowsH = selectableH * static_cast<float>(predictedVisible);
            float const paddingH = ImGui::getStyle().WindowPadding.y * 2.0f;
            float const separatorH = predictedVisible > 0 ? ImGui::getStyle().ItemSpacing.y : 0.0f;
            float const actualPaletteHeight = inputH + separatorH + rowsH + paddingH;

            overlayY = viewport->Pos.y + (viewport->Size.y - actualPaletteHeight) * 0.5f;
        }
        else
        {
            // Default to top position
            overlayY = viewport->Pos.y;
        }

        float const overlayX = (commandPopupPos.x > 0.0f)
                                 ? commandPopupPos.x
                                 : viewport->Pos.x + (viewport->Size.x - overlayWidth) * 0.5f;
        ImVec2 const overlayPos(overlayX, overlayY);

        float const inputH = ImGui::GetFrameHeight();
        float const selectableH = ImGui::GetTextLineHeight() + ImGui::getStyle().ItemSpacing.y;
        float const rowsH = selectableH * static_cast<float>(predictedVisible);
        float const paddingH = ImGui::getStyle().WindowPadding.y * 2.0f;
        float const separatorH = predictedVisible > 0 ? ImGui::getStyle().ItemSpacing.y : 0.0f;
        float const dynamicHeight = std::min(overlayHeight, inputH + separatorH + rowsH + paddingH);

        // Force position every frame so the popup doesn't retain old coordinates
        ImGui::setNextWindowViewport(viewport->ID);
        ImGui::setNextWindowPos(overlayPos, ImGui::Cond::Always);
        ImGui::setNextWindowSize(ImVec2(overlayWidth, dynamicHeight), ImGui::Cond::Always);
        if (commandPopupPending)
        {
            showCommandOverlay = true;
            commandPopupPending = false;
        }

        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 8.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowBorderSize, 1.0f);
        ImGui::WindowFlags const windowFlags = ImGui::WindowFlags::NoTitleBar |
                                               ImGui::WindowFlags::NoResize |
                                               ImGui::WindowFlags::NoMove |
                                               ImGui::WindowFlags::NoSavedSettings |
                                               ImGui::WindowFlags::NoDocking |
                                               ImGui::WindowFlags::NoScrollbar;

        // Replace popup with a regular, always-on-top window to avoid popup stack asserts
        if (showCommandOverlay)
        {
            if (ImGui::begin("CommandPaletteOverlay", nullptr, windowFlags | ImGui::WindowFlags::NoCollapse))
            {
                // Input via UI::SearchBox widget
                ImGui::SetCursorPosX(ImGui::getStyle().WindowPadding.x);
                ImGui::setNextItemWidth(overlayWidth - ImGui::getStyle().WindowPadding.x * 2);
                if (commandInputFocusPending)
                {
                    overlaySearchBox.setFocusRequested(true);
                }

                // Disable focus border for the search input
                ImGui::pushStyleColor(ImGui::Color::NavHighlight, ImVec4(0, 0, 0, 0));

                String prevText = commandSearchText;
                overlaySearchBox.render(
                    "##CommandPaletteOverlayInput",
                    commandSearchText,
                    "Search commands…",
                    overlayWidth - ImGui::getStyle().WindowPadding.x * 2);

                if (commandSearchText != prevText)
                {
                    commandSearchSelectedIndex = 0;
                }

                commandInputFocusPending = false;

                ImGui::popStyleColor(); // Restore NavHighlight

                bool const inputFocused = ImGui::isItemFocused();
                bool const windowFocused = ImGui::isWindowFocused(ImGui::FocusedFlags::RootAndChildWindows);

                // Check for focus loss - close palette if neither input nor window is focused
                if (!justOpened && !inputFocused && !windowFocused)
                {
                    resetPaletteState();
                    ImGui::end();
                    ImGui::popStyleVar(2);
                    justOpened = false;
                    return;
                }

                // Only show list when there is a query
                if (!commandSearchText.isEmpty())
                {
                    // Precompute total matches to size the child height tightly
                    Vector<CommandInfo> items;
                    auto* keybindingService = tryGetService<KeybindingService>();

                    if (keybindingService)
                    {
                        items = keybindingService->getCommands();
                    }

                    String command = Mosaic::StringUtilities::toLower(commandSearchText);
                    int preCount = 0;

                    for (size_t i = 0; i < items.getCount(); ++i)
                    {
                        if (!commandMatchesSearch(items[i], commandSearchText))
                        {
                            continue;
                        }

                        ++preCount;
                        if (preCount >= maxItems)
                        {
                            break;
                        }
                    }

                    // Only create child area if we have matches
                    if (preCount > 0)
                    {
                        float const selectableItemH = ImGui::GetTextLineHeight() + ImGui::getStyle().ItemSpacing.y;
                        int const visibleCount = std::max(0, preCount);
                        float const listHeight = selectableItemH * visibleCount;
                        ImVec2 const listSize(overlayWidth - ImGui::getStyle().WindowPadding.x * 2, listHeight);

                        // Disable focus border for list items
                        ImGui::pushStyleColor(ImGui::Color::NavHighlight, ImVec4(0, 0, 0, 0));

                        if (ImGui::beginChild("##CommandPaletteOverlayList", listSize, ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar))
                        {
                            int shown = 0;
                            int index = -1;
                            int totalMatches = 0;

                            ImGuiStyle const& style = ImGui::getStyle();

                            for (size_t i = 0; i < items.getCount(); ++i)
                            {
                                if (!commandMatchesSearch(items[i], commandSearchText))
                                {
                                    continue;
                                }

                                String text = getCommandDisplayText(items[i]);

                                ++index;
                                ++totalMatches;

                                bool const selected = (index == commandSearchSelectedIndex);
                                String const shortcut = keybindingService ? keybindingService->getBindingLabel(items[i].id) : String();

                                String const rowId = String("##ov_cmd_") + items[i].id;
                                if (ImGui::selectable(rowId, selected, ImGui::SelectableFlags::AllowOverlap))
                                {
                                    if (keybindingService)
                                    {
                                        keybindingService->executeWithInput(items[i].id);
                                    }

                                    resetPaletteState();
                                    break;
                                }

                                if (ImGui::isItemHovered())
                                {
                                    ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                                    commandSearchSelectedIndex = index;
                                }

                                ImVec2 rMin = ImGui::GetItemRectMin();
                                ImVec2 rMax = ImGui::GetItemRectMax();
                                ImVec2 pos = rMin;

                                float const lineH = ImGui::GetTextLineHeight();
                                pos.y += (rMax.y - rMin.y - lineH) * 0.5f;
                                pos.x += style.FramePadding.x;
                                ImGui::DrawContext dl2 = ImGui::getWindowDrawContext();

                                String itemText = getCommandDisplayText(items[i]);
                                String hay2 = StringUtilities::toLower(itemText);

                                if (!items[i].icon.isEmpty())
                                {
                                    dl2.addText(pos, ImGui::getColorU32(ImGui::Color::Text), items[i].icon);
                                    pos.x += ImGui::measureText(items[i].icon).x + 6.0f;
                                }

                                auto matchIndex = hay2.firstIndex(command);
                                if (matchIndex.hasValue())
                                {
                                    dl2.addText(pos, ImGui::getColorU32(ImGui::Color::Text), itemText);
                                }
                                else
                                {
                                    String pre = itemText.substring(0, matchIndex.getValue());
                                    String mid = itemText.substring(matchIndex.getValue(), command.getCount());
                                    String suf = itemText.substring(matchIndex.getValue() + command.getCount());

                                    // Use normal text color for non-matching parts
                                    dl2.addText(pos, ImGui::getColorU32(ImGui::Color::Text), pre);

                                    pos.x += ImGui::measureText(pre).x;
                                    // Use accent color for highlighted match to make it clearly visible
                                    ImU32 accentColor = ImGui::ColorConvertFloat4ToU32(ThemeManager::get().getAccentColor());
                                    dl2.addText(pos, accentColor, mid);

                                    pos.x += ImGui::measureText(mid).x;
                                    dl2.addText(pos, ImGui::getColorU32(ImGui::Color::Text), suf);
                                }

                                if (!shortcut.isEmpty())
                                {
                                    float const scWidth = ImGui::measureText(shortcut).x;
                                    float const scX = rMax.x - style.FramePadding.x - scWidth;
                                    float const scY = rMin.y + (rMax.y - rMin.y - lineH) * 0.5f;
                                    dl2.addText(ImVec2(scX, scY), ImGui::getColorU32(ImGui::Color::TextDisabled), shortcut);
                                }

                                ++shown;
                                if (shown >= maxItems)
                                {
                                    break;
                                }
                            }

                            if (totalMatches > 0)
                            {
                                if (commandSearchSelectedIndex < 0)
                                {
                                    commandSearchSelectedIndex = 0;
                                }

                                if (commandSearchSelectedIndex >= totalMatches)
                                {
                                    commandSearchSelectedIndex = totalMatches - 1;
                                }
                            }

                            if (inputFocused || windowFocused)
                            {
                                if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, false))
                                {
                                    commandSearchSelectedIndex = std::max(0, commandSearchSelectedIndex - 1);
                                }

                                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, false))
                                {
                                    commandSearchSelectedIndex = commandSearchSelectedIndex + 1;
                                }

                                if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false))
                                {
                                    int selectedIndex = -1;
                                    for (auto const& item : items)
                                    {
                                        if (!commandMatchesSearch(item, commandSearchText))
                                        {
                                            continue;
                                        }

                                        ++selectedIndex;
                                        if (selectedIndex == commandSearchSelectedIndex)
                                        {
                                            if (keybindingService)
                                            {
                                                keybindingService->executeWithInput(item.id);
                                            }
                                            resetPaletteState();
                                            break;
                                        }
                                    }
                                }
                                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                                {
                                    resetPaletteState();
                                }
                            }

                            // Only close if click was outside window AND ImGui doesn't want the mouse
                            ImGuiIO& io = ImGui::GetIO();

                            if (!justOpened && ImGui::isMouseClicked(ImGui::MouseButton::Left) &&
                                !ImGui::isWindowHovered(ImGui::HoveredFlags::RootAndChildWindows) &&
                                !io.WantCaptureMouse)
                            {
                                resetPaletteState();
                            }

                            ImGui::endChild();
                        }
                        else
                        {
                            ImGui::endChild();
                        }

                        ImGui::popStyleColor();
                    }
                }

                // Handle global keyboard events even when list is empty or not shown
                if (inputFocused || windowFocused)
                {
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                    {
                        resetPaletteState();
                    }
                }

                ImGuiIO& io = ImGui::GetIO();
                if (!justOpened && ImGui::isMouseClicked(ImGui::MouseButton::Left) &&
                    !ImGui::isWindowHovered(ImGui::HoveredFlags::RootAndChildWindows) &&
                    !io.WantCaptureMouse)
                {
                    resetPaletteState();
                }
            }

            ImGui::end();
        }

        ImGui::popStyleVar(2);

        if (justOpened)
        {
            justOpened = false;
        }
    }
}
