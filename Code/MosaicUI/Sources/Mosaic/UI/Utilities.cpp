#include "Mosaic/UI/Utilities.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/FontService.hpp"

namespace Mosaic::UI
{
#pragma region Font Management Implementation

    ScopedFont::ScopedFont(ImFont* font)
    {
        if (font != nullptr)
        {
            ImGui::PushFont(font);
            fontPushed = true;
        }
    }

    ScopedFont::~ScopedFont()
    {
        if (fontPushed)
        {
            ImGui::PopFont();
        }
    }

    ScopedFontScale::ScopedFontScale(float scale)
    {
        if (scale != 1.0f)
        {
            originalScale = 1.0f;
            ImGui::setWindowFontScale(scale);
            scaleChanged = true;
        }
    }

    ScopedFontScale::~ScopedFontScale()
    {
        if (scaleChanged)
        {
            ImGui::setWindowFontScale(originalScale);
        }
    }

    ScopedFontAndScale::ScopedFontAndScale(ImFont* font, float scale)
        : scopedFont(font)
        , scopedScale(scale)
    {
    }

    namespace
    {
        // Font cache to avoid repeated service lookups
        struct FontCache
        {
            UI::FontService* fontService = nullptr;
            ImFont* boldFont = nullptr;
            ImFont* italicFont = nullptr;
            ImFont* monospaceFont = nullptr;
            bool cacheValid = false;

            void updateCache()
            {
                fontService = MOSAIC_SERVICE(UI::FontService);
                if (fontService)
                {
                    boldFont = fontService->getBoldFont();
                    italicFont = fontService->getItalicFont();
                    monospaceFont = fontService->getMonospaceFont();
                    cacheValid = true;
                }
                else
                {
                    boldFont = nullptr;
                    italicFont = nullptr;
                    monospaceFont = nullptr;
                    cacheValid = false;
                }
            }

            void invalidateCache()
            {
                cacheValid = false;
            }
        };

        FontCache& getFontCache()
        {
            static FontCache cache;
            return cache;
        }
    }

    ImFont* getBoldFont()
    {
        FontCache& cache = getFontCache();
        if (!cache.cacheValid)
        {
            cache.updateCache();
        }
        return cache.boldFont;
    }

    ImFont* getItalicFont()
    {
        FontCache& cache = getFontCache();
        if (!cache.cacheValid)
        {
            cache.updateCache();
        }
        return cache.italicFont;
    }

    ImFont* getMonospaceFont()
    {
        FontCache& cache = getFontCache();
        if (!cache.cacheValid)
        {
            cache.updateCache();
        }
        return cache.monospaceFont;
    }

    void invalidateFontCache()
    {
        FontCache& cache = getFontCache();
        cache.invalidateCache();
    }

    bool withBoldFont(RenderCallback const& func)
    {
        return withFont(getBoldFont(), func);
    }

    bool withItalicFont(RenderCallback const& func)
    {
        return withFont(getItalicFont(), func);
    }

    bool withMonospaceFont(RenderCallback const& func)
    {
        return withFont(getMonospaceFont(), func);
    }

    bool withFont(ImFont* font, RenderCallback const& func)
    {
        if (font == nullptr)
        {
            func();
            return false;
        }

        ScopedFont scopedFont(font);
        func();
        return true;
    }

    void withFontScale(float scale, RenderCallback const& func)
    {
        ScopedFontScale scopedScale(scale);
        func();
    }

    bool withFontAndScale(ImFont* font, float scale, RenderCallback const& func)
    {
        ScopedFontAndScale scopedFontAndScale(font, scale);
        func();
        return scopedFontAndScale.isFontActive();
    }

    bool withBoldFontAndScale(float scale, RenderCallback const& func)
    {
        return withFontAndScale(getBoldFont(), scale, func);
    }

    bool withItalicFontAndScale(float scale, RenderCallback const& func)
    {
        return withFontAndScale(getItalicFont(), scale, func);
    }

    bool withMonospaceFontAndScale(float scale, RenderCallback const& func)
    {
        return withFontAndScale(getMonospaceFont(), scale, func);
    }

    void textBold(StringView text)
    {
        withBoldFont([text]()
                     {
                         ImGui::text(text);
                     });
    }

    void textItalic(StringView text)
    {
        withItalicFont([text]()
                       {
                           ImGui::text(text);
                       });
    }

    void textMonospace(StringView text)
    {
        withMonospaceFont([text]()
                          {
                              ImGui::text(text);
                          });
    }

    void textScaled(StringView text, float scale)
    {
        withFontScale(scale, [text]()
                      {
                          ImGui::text(text);
                      });
    }

    void textBoldScaled(StringView text, float scale)
    {
        withBoldFontAndScale(scale, [text]()
                             {
                                 ImGui::text(text);
                             });
    }

    void textItalicScaled(StringView text, float scale)
    {
        withItalicFontAndScale(scale, [text]()
                               {
                                   ImGui::text(text);
                               });
    }

    void textMonospaceScaled(StringView text, float scale)
    {
        withMonospaceFontAndScale(scale, [text]()
                                  {
                                      ImGui::text(text);
                                  });
    }

#pragma endregion

#pragma region Toggle Switch

    bool toggleSwitch(StringView label, bool* value, float width)
    {
        ImGuiStyle const& style = ImGui::getStyle();

        // Convert to null-terminated string for ImGui compatibility
        String labelStr(label);

        // Render visible text on the left if present (text before "##")
        const char* textEnd = ImGui::FindRenderedTextEnd(labelStr.asPointer());
        bool const hasVisible = (textEnd != labelStr.asPointer());
        if (hasVisible)
        {
            ImGui::AlignTextToFramePadding();
            ImGui::textRange(labelStr.asPointer(), textEnd);
            ImGui::sameLine();
        }

        // Resolve ID: if caller didn't include an explicit id, derive one
        const char* idStart = nullptr;
        for (const char* p = labelStr.asPointer(); *p; ++p)
        {
            if (p[0] == '#' && p[1] == '#')
            {
                idStart = p;
                break;
            }
        }
        String idStr = idStart ? String(idStart) : (String("##") + labelStr);

        float const h = ImGui::GetFrameHeight();
        float const w = (width > 0.0f) ? width : (h * 1.9f);
        float const rounding = h * 0.5f;

        ImVec2 const pos = ImGui::GetCursorScreenPos();
        ImVec2 const size(w, h);

        ImGui::invisibleButton(idStr, size);
        bool const pressed = ImGui::isItemClicked();
        bool const hovered = ImGui::isItemHovered();
        bool const held = ImGui::isItemActive();
        if (pressed)
        {
            *value = !*value;
        }

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImRect const bb(pos, ImVec2(pos.x + w, pos.y + h));

        // Derive colors matching Checkbox rendering
        auto adjust = [](ImVec4 c, float delta)
        {
            c.x = ImClamp(c.x + delta, 0.0f, 1.0f);
            c.y = ImClamp(c.y + delta, 0.0f, 1.0f);
            c.z = ImClamp(c.z + delta, 0.0f, 1.0f);
            return c;
        };

        ImVec4 frameBg = ImGui::getStyleColorVec4(ImGui::Color::FrameBg);
        ImVec4 frameBgHovered = ImGui::getStyleColorVec4(ImGui::Color::FrameBgHovered);
        ImVec4 frameBgActive = ImGui::getStyleColorVec4(ImGui::Color::FrameBgActive);
        ImVec4 checkColor = ImGui::getStyleColorVec4(ImGui::Color::CheckMark); // Accent used when ON

        // Track color: OFF uses FrameBg variants; ON uses CheckMark slightly varied for hover/active
        ImU32 trackCol;
        if (*value)
        {
            ImVec4 on = checkColor;
            if (held && hovered)
                on = adjust(checkColor, -0.05f);
            else if (hovered)
                on = adjust(checkColor, +0.07f);
            trackCol = ImGui::ColorConvertFloat4ToU32(on);
        }
        else
        {
            ImVec4 off = (held && hovered) ? frameBgActive : (hovered ? frameBgHovered : frameBg);
            trackCol = ImGui::ColorConvertFloat4ToU32(off);
        }

        ImU32 colBorder = (style.FrameBorderSize > 0.0f) ? ImGui::getColorU32(ImGui::Color::Border) : 0;
        dl->AddRectFilled(bb.Min, bb.Max, trackCol, rounding);
        if (style.FrameBorderSize > 0.0f && colBorder)
        {
            dl->AddRect(bb.Min, bb.Max, colBorder, rounding, 0, style.FrameBorderSize);
        }

        // Knob: ensure contrast with track
        float const pad = 2.0f;
        float const knobD = h - pad * 2.0f;
        float const knobX = *value ? (bb.Max.x - pad - knobD) : (bb.Min.x + pad);
        ImVec2 const kMin(knobX, bb.Min.y + pad);
        ImVec2 const kMax(knobX + knobD, bb.Max.y - pad);

        ImVec4 knobBase = *value ? frameBg : ImGui::getStyleColorVec4(ImGui::Color::SliderGrab);
        if (held)
            knobBase = *value ? frameBgActive : ImGui::getStyleColorVec4(ImGui::Color::SliderGrabActive);
        else if (hovered)
            knobBase = *value ? frameBgHovered : ImGui::getStyleColorVec4(ImGui::Color::SliderGrabActive);
        ImU32 knobCol = ImGui::ColorConvertFloat4ToU32(knobBase);

        dl->AddRectFilled(kMin, kMax, knobCol, knobD * 0.5f);
        if (style.FrameBorderSize > 0.0f && colBorder)
        {
            dl->AddRect(kMin, kMax, colBorder, knobD * 0.5f, 0, style.FrameBorderSize);
        }

        return pressed;
    }

#pragma endregion

#pragma region Style Management Implementation

    ScopedStyleColors::~ScopedStyleColors()
    {
        if (colorCount > 0)
        {
            ImGui::popStyleColor(colorCount);
        }
    }

    void ScopedStyleColors::pushColor(ImGui::Color colorId, ImU32 color)
    {
        ImGui::pushStyleColor(colorId, color);
        colorCount++;
    }

    void ScopedStyleColors::pushColor(ImGui::Color colorId, ImVec4 const& color)
    {
        ImGui::pushStyleColor(colorId, color);
        colorCount++;
    }

    ScopedStyleVars::~ScopedStyleVars()
    {
        if (varCount > 0)
        {
            ImGui::popStyleVar(varCount);
        }
    }

    void ScopedStyleVars::pushVar(ImGui::StyleVar varId, float value)
    {
        ImGui::pushStyleVar(varId, value);
        varCount++;
    }

    void ScopedStyleVars::pushVar(ImGui::StyleVar varId, ImVec2 const& value)
    {
        ImGui::pushStyleVar(varId, value);
        varCount++;
    }

    void withTransparentButton(RenderCallback const& func)
    {
        ScopedStyleVars vars;
        ScopedStyleColors colors;

        vars.pushVar(ImGui::StyleVar::FramePadding, ImVec2(4, 4));
        vars.pushVar(ImGui::StyleVar::FrameRounding, 4.0f);
        colors.pushColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));
        colors.pushColor(ImGui::Color::ButtonHovered, ImVec4(0.2f, 0.2f, 0.2f, 0.3f));
        colors.pushColor(ImGui::Color::ButtonActive, ImVec4(0.1f, 0.1f, 0.1f, 0.5f));

        func();
    }

    void withToolBarButton(RenderCallback const& func, bool enabled)
    {
        ScopedStyleColors colors;

        // Transparent button styling for toolbar buttons
        colors.pushColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));

        if (enabled)
        {
            // Normal enabled state - use default hover and active colors
            colors.pushColor(ImGui::Color::ButtonHovered, ImGui::getStyleColorVec4(ImGui::Color::ButtonHovered));
            colors.pushColor(ImGui::Color::ButtonActive, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
        }
        else
        {
            // Disabled state - no hover or active effects
            colors.pushColor(ImGui::Color::ButtonHovered, ImVec4(0, 0, 0, 0));
            colors.pushColor(ImGui::Color::ButtonActive, ImVec4(0, 0, 0, 0));
            colors.pushColor(ImGui::Color::Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
        }

        func();
    }

    void withToolBarButton(StringView commandId, StringView icon, bool enabled)
    {
        withToolBarButton(
            [&]()
            {
                if (enabled)
                {
                    if (ImGui::button(icon))
                    {
                        auto commandService = tryGetService<CommandService>();
                        if (commandService != nullptr)
                        {
                            commandService->executeCommand(String(commandId));
                        }
                    }
                }
                else
                {
                    ImGui::beginDisabled();
                    ImGui::button(icon);
                    ImGui::endDisabled();
                }
            },
            enabled);
    }

    void withToolBarButton(StringView commandId)
    {
        bool enabled = true;
        String iconStr;
        bool visible = true;

        if (auto commandService = tryGetService<CommandService>())
        {
            visible = commandService->isCommandVisible(String(commandId));
            enabled = commandService->canExecuteCommand(String(commandId));
            iconStr = commandService->getCommandIcon(String(commandId));
        }

        if (!visible)
        {
            return;
        }

        withToolBarButton(commandId, iconStr, enabled);
    }

    void withDialogStyle(RenderCallback const& func)
    {
        ScopedStyleVars vars;
        ScopedStyleColors colors;

        vars.pushVar(ImGui::StyleVar::WindowPadding, ImVec2(20, 16));
        vars.pushVar(ImGui::StyleVar::WindowRounding, 12.0f);
        vars.pushVar(ImGui::StyleVar::FrameRounding, 8.0f);
        vars.pushVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 8));
        colors.pushColor(ImGui::Color::PopupBg, ImVec4(0.16f, 0.16f, 0.16f, 0.95f));
        colors.pushColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
        colors.pushColor(ImGui::Color::Separator, ImVec4(0.4f, 0.4f, 0.4f, 1.0f));

        func();
    }

    void withNoPaddingChild(StringView id, ImVec2 const& size, RenderCallback const& func)
    {
        ScopedStyleVars vars;
        vars.pushVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));

        ImGui::beginChild(id, size, ImGui::ChildFlags::None);
        func();
        ImGui::endChild();
    }

    void withSearchInputStyle(RenderCallback const& func)
    {
        ScopedStyleVars vars;
        ScopedStyleColors colors;

        vars.pushVar(ImGui::StyleVar::FrameRounding, 8.0f);
        vars.pushVar(ImGui::StyleVar::FrameBorderSize, 0.0f);
        colors.pushColor(ImGui::Color::Border, ImVec4(0, 0, 0, 0));
        colors.pushColor(ImGui::Color::NavHighlight, ImVec4(0, 0, 0, 0));

        func();
    }

#pragma endregion

#pragma region Toggle Push Button

    // Draws a button that remains visually pressed when value is true
    // Returns true when clicked (same as ImGui::button semantics)
    bool togglePushButton(StringView label, bool value, ImVec2 const& size)
    {
        ImGuiStyle const& style = ImGui::getStyle();

        ScopedStyleVars vars;
        ScopedStyleColors colors;

        // Slight rounding consistent with frames
        vars.pushVar(ImGui::StyleVar::FrameRounding, style.FrameRounding);

        if (value)
        {
            // Make idle color match active to show retained state
            colors.pushColor(ImGui::Color::Button, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
            colors.pushColor(ImGui::Color::ButtonHovered, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
            colors.pushColor(ImGui::Color::ButtonActive, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
        }

        return ImGui::button(label, size);
    }

    bool togglePushButton(StringView label, bool* value, ImVec2 const& size)
    {
        bool const clicked = togglePushButton(label, *value, size);
        if (clicked)
        {
            *value = !*value;
        }
        return clicked;
    }

#pragma endregion

#pragma region Popup Menu Button

    // Renders a button that opens a popup menu with configurable positioning
    bool popupMenuButton(
        StringView label,
        StringView popupId,
        RenderCallback const& renderMenu,
        ImVec2 const& size,
        bool alignWithButton)
    {
        bool const clicked = ImGui::button(label, size);
        if (clicked)
        {
            ImGui::openPopup(popupId);

            if (alignWithButton)
            {
                // Position at bottom-left of the button
                ImVec2 const buttonMin = ImGui::GetItemRectMin();
                ImVec2 const buttonMax = ImGui::GetItemRectMax();
                ImVec2 const popupPos = ImVec2(buttonMin.x, buttonMax.y);
                ImGui::setNextWindowPos(popupPos, ImGui::Cond::Appearing);
            }
            else
            {
                // Position at bottom-right of cursor so it does not occlude the pointer
                ImVec2 const mousePos = ImGui::GetMousePos();
                ImVec2 const popupPos = ImVec2(mousePos.x + 1.0f, mousePos.y + ImGui::GetFontSize());
                ImGui::setNextWindowPos(popupPos, ImGui::Cond::Appearing);
            }
        }

        [[maybe_unused]] bool opened = false;
        if (ImGui::beginPopup(popupId))
        {
            opened = true;
            if (renderMenu)
            {
                renderMenu();
            }
            ImGui::endPopup();
        }

        return clicked;
    }

#pragma endregion

#pragma region Layout Helpers Implementation

    void spacing(float pixels)
    {
        if (pixels < 0.0f)
        {
            ImGui::spacing();
        }
        else
        {
            ImGui::dummy(ImVec2(0, pixels));
        }
    }

    void sameLine(float spacing)
    {
        ImGui::sameLine(0.0f, spacing);
    }

    void separator()
    {
        ImGui::separator();
    }

    void dummy(float width, float height)
    {
        ImGui::dummy(ImVec2(width, height));
    }

    void renderVerticalSeparator()
    {
        ImGui::sameLine();
        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));

        ImGui::Text("|");

        ImGui::popStyleColor();
        ImGui::sameLine();
    }

    void centerText(StringView text)
    {
        // For CalcTextSize we need null-terminated string
        String textStr(text);
        float const textWidth = ImGui::measureText(textStr).x;
        float const availableWidth = ImGui::getContentSize().x;
        if (textWidth < availableWidth)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availableWidth - textWidth) * 0.5f);
        }
        ImGui::text(text);
    }

    void centerTextInWidth(StringView text, float width)
    {
        // For CalcTextSize we need null-terminated string
        String textStr(text);
        float const textWidth = ImGui::measureText(textStr).x;
        if (textWidth < width)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - textWidth) * 0.5f);
        }
        ImGui::text(text);
    }

    void childWindow(StringView id, ImVec2 const& size, ImGui::ChildFlags childFlags, RenderCallback const& func)
    {
        if (ImGui::beginChild(id, size, childFlags))
        {
            func();
        }
        ImGui::endChild();
    }

    void scrollableChild(StringView id, ImVec2 const& size, RenderCallback const& func)
    {
        ImGui::ChildFlags childFlags = ImGui::ChildFlags::None;
        ImGui::WindowFlags windowFlags = ImGui::WindowFlags::AlwaysVerticalScrollbar;

        if (ImGui::beginChild(id, size, childFlags, windowFlags))
        {
            func();
        }
        ImGui::endChild();
    }

#pragma endregion

}
