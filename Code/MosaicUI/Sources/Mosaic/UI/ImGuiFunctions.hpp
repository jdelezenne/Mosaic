#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/Codicon/Codicon.hpp"
#include "Mosaic/UI/ImGuiTypes.hpp"

#include <cstdarg>
#include <format>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

// Clipboard wrappers removed; use SystemService directly where needed

namespace ImGui
{
    using String = Ark::String;
    using StringView = Ark::StringSlice;

    // Private helper function for efficient codicon conversion
    namespace Internal
    {
        /// @brief Convert text with codicons if needed
        /// @param text Input text that may contain $(codicon-name) syntax
        /// @return Converted text if codicons present, or original text as string
        inline String convertCodicons(StringView text)
        {
            if (!text.contains("$("))
            {
                return String(text);
            }

            return Mosaic::UI::Codicon::toText(text);
        }
    }

    struct DrawContext final
    {
    private:
        ImDrawList* drawList;

    public:
        /// @brief Implicit conversion constructor from ImDrawList*
        /// @param drawList Pointer to ImGui's draw list
        DrawContext(ImDrawList* drawList)
            : drawList(drawList)
        {
        }

        /// @brief Get wrapped ImDrawList pointer for direct access
        /// @return Pointer to the wrapped ImDrawList
        ImDrawList* operator->() const
        {
            return drawList;
        }

        /// @brief Get wrapped ImDrawList reference
        /// @return Reference to the wrapped ImDrawList
        ImDrawList& operator*() const
        {
            return *drawList;
        }

        /// @brief Implicit conversion to ImDrawList*
        /// @return Pointer to the wrapped ImDrawList
        operator ImDrawList*() const
        {
            return drawList;
        }

        // Modern text rendering methods with codicon support

        /// @brief Add text with automatic codicon conversion
        /// @param pos Text position
        /// @param color Text color
        /// @param text Text to render (supports codicons)
        void addText(ImVec2 const& pos, ImU32 color, StringView text)
        {
            auto converted = Internal::convertCodicons(text);
            drawList->AddText(pos, color, converted.asPointer());
        }

        /// @brief Add text with font and automatic codicon conversion
        /// @param font Font to use
        /// @param fontSize Font size
        /// @param pos Text position
        /// @param color Text color
        /// @param text Text to render (supports codicons)
        /// @param wrapWidth Text wrapping width (0.0f to disable)
        /// @param cpuFineClipRect Optional clipping rectangle
        void addText(ImFont* font, float fontSize, ImVec2 const& pos, ImU32 color, StringView text, float wrapWidth = 0.0f, ImVec4 const* cpuFineClipRect = nullptr)
        {
            auto converted = Internal::convertCodicons(text);
            drawList->AddText(
                font,
                fontSize,
                pos,
                color,
                converted.asPointer(),
                converted.asPointer() + converted.getCount(),
                wrapWidth,
                cpuFineClipRect);
        }

        /// @brief Add formatted text with codicon support
        /// @param pos Text position
        /// @param color Text color
        /// @param format Format string
        /// @param ...args Format arguments
        template <typename... Args>
        void addTextFormat(ImVec2 const& pos, ImU32 color, StringView format, Args&&... args)
        {
            auto formatted = std::format(format, std::forward<Args>(args)...);
            addText(pos, color, formatted);
        }

        // Modern shape methods with improved ergonomics

        /// @brief Add line with modern parameters
        /// @param start Start position
        /// @param end End position
        /// @param color Line color
        /// @param thickness Line thickness
        void addLine(ImVec2 const& start, ImVec2 const& end, ImU32 color, float thickness = 1.0f)
        {
            drawList->AddLine(start, end, color, thickness);
        }

        /// @brief Add rectangle with modern parameters
        /// @param minPoint Top-left corner
        /// @param maxPoint Bottom-right corner
        /// @param color Rectangle color
        /// @param rounding Corner rounding
        /// @param flags Rounding flags
        /// @param thickness Line thickness
        void addRect(ImVec2 const& minPoint, ImVec2 const& maxPoint, ImU32 color, float rounding = 0.0f, ImDrawFlags flags = 0, float thickness = 1.0f)
        {
            drawList->AddRect(minPoint, maxPoint, color, rounding, flags, thickness);
        }

        /// @brief Add filled rectangle with modern parameters
        /// @param minPoint Top-left corner
        /// @param maxPoint Bottom-right corner
        /// @param color Fill color
        /// @param rounding Corner rounding
        /// @param flags Rounding flags
        void addRectFilled(ImVec2 const& minPoint, ImVec2 const& maxPoint, ImU32 color, float rounding = 0.0f, ImDrawFlags flags = 0)
        {
            drawList->AddRectFilled(minPoint, maxPoint, color, rounding, flags);
        }

        /// @brief Add image with modern parameters
        /// @param textureId Texture identifier
        /// @param minPoint Top-left corner
        /// @param maxPoint Bottom-right corner
        /// @param uv0 UV minimum
        /// @param uv1 UV maximum
        /// @param color Tint color
        void addImage(ImTextureID textureId, ImVec2 const& minPoint, ImVec2 const& maxPoint, ImVec2 const& uv0, ImVec2 const& uv1, ImU32 color = IM_COL32_WHITE)
        {
            drawList->AddImage(textureId, minPoint, maxPoint, uv0, uv1, color);
        }

        /// @brief Add image by size with default UVs and color
        /// @param textureId Texture identifier
        /// @param minPoint Top-left corner
        /// @param size Image size
        void addImage(ImTextureID textureId, ImVec2 const& minPoint, ImVec2 const& size)
        {
            ImVec2 const maxPoint(minPoint.x + size.x, minPoint.y + size.y);
            drawList->AddImage(textureId, minPoint, maxPoint);
        }

        /// @brief Add image by size with tint color
        /// @param textureId Texture identifier
        /// @param minPoint Top-left corner
        /// @param size Image size
        /// @param color Tint color
        void addImage(ImTextureID textureId, ImVec2 const& minPoint, ImVec2 const& size, ImU32 color)
        {
            ImVec2 const maxPoint(minPoint.x + size.x, minPoint.y + size.y);
            drawList->AddImage(textureId, minPoint, maxPoint, ImVec2(0, 0), ImVec2(1, 1), color);
        }

        /// @brief Add rounded image with modern parameters
        /// @param textureId Texture identifier
        /// @param minPoint Top-left corner
        /// @param maxPoint Bottom-right corner
        /// @param uv0 UV minimum
        /// @param uv1 UV maximum
        /// @param color Tint color
        /// @param rounding Corner rounding
        /// @param flags Rounding flags
        void addImageRounded(ImTextureID textureId, ImVec2 const& minPoint, ImVec2 const& maxPoint, ImVec2 const& uv0 = ImVec2(0, 0), ImVec2 const& uv1 = ImVec2(1, 1), ImU32 color = IM_COL32_WHITE, float rounding = 0.0f, ImDrawFlags flags = 0)
        {
            drawList->AddImageRounded(textureId, minPoint, maxPoint, uv0, uv1, color, rounding, flags);
        }

        /// @brief Add rounded image by size (bottom-right computed from size)
        /// @param textureId Texture identifier
        /// @param minPoint Top-left corner
        /// @param size Image size
        /// @param rounding Corner rounding
        /// @param flags Rounding flags
        /// @param uv0 UV minimum (default 0,0)
        /// @param uv1 UV maximum (default 1,1)
        /// @param color Tint color (default white)
        void addImageRounded(ImTextureID textureId, ImVec2 const& minPoint, ImVec2 const& size, float rounding, ImDrawFlags flags = 0, ImVec2 const& uv0 = ImVec2(0, 0), ImVec2 const& uv1 = ImVec2(1, 1), ImU32 color = IM_COL32_WHITE)
        {
            ImVec2 const maxPoint(minPoint.x + size.x, minPoint.y + size.y);
            drawList->AddImageRounded(textureId, minPoint, maxPoint, uv0, uv1, color, rounding, flags);
        }

        /// @brief Add circle with modern parameters
        /// @param center Circle center
        /// @param radius Circle radius
        /// @param color Circle color
        /// @param numSegments Number of segments (0 for auto)
        /// @param thickness Line thickness
        void addCircle(ImVec2 const& center, float radius, ImU32 color, int numSegments = 0, float thickness = 1.0f)
        {
            drawList->AddCircle(center, radius, color, numSegments, thickness);
        }

        /// @brief Add filled circle with modern parameters
        /// @param center Circle center
        /// @param radius Circle radius
        /// @param color Fill color
        /// @param numSegments Number of segments (0 for auto)
        void addCircleFilled(ImVec2 const& center, float radius, ImU32 color, int numSegments = 0)
        {
            drawList->AddCircleFilled(center, radius, color, numSegments);
        }

        /// @brief Push clipping rectangle onto the stack
        /// @param clipRectMin Minimum clip rectangle
        /// @param clipRectMax Maximum clip rectangle
        /// @param intersectWithCurrent Intersect with current clip rect if true
        void pushClipRect(ImVec2 const& clipRectMin, ImVec2 const& clipRectMax, bool intersectWithCurrent = false)
        {
            drawList->PushClipRect(clipRectMin, clipRectMax, intersectWithCurrent);
        }

        /// @brief Push full screen clipping rectangle
        void pushClipRectFullScreen()
        {
            drawList->PushClipRectFullScreen();
        }

        /// @brief Pop clipping rectangle from the stack
        void popClipRect()
        {
            drawList->PopClipRect();
        }

        // Modern container-based methods

        /// @brief Add polyline from modern containers
        /// @param points Container of points
        /// @param color Line color
        /// @param flags Draw flags
        /// @param thickness Line thickness
        template <typename Container>
        void addPolyline(Container const& points, ImU32 color, ImDrawFlags flags = 0, float thickness = 1.0f)
        {
            static_assert(std::is_same_v<typename Container::value_type, ImVec2>, "Container must contain ImVec2");
            drawList->AddPolyline(points.asPointer(), static_cast<int>(points.getCount()), color, flags, thickness);
        }

        /// @brief Add filled polygon from modern containers
        /// @param points Container of points
        /// @param color Fill color
        template <typename Container>
        void addConvexPolyFilled(Container const& points, ImU32 color)
        {
            static_assert(std::is_same_v<typename Container::value_type, ImVec2>, "Container must contain ImVec2");
            drawList->AddConvexPolyFilled(points.asPointer(), static_cast<int>(points.getCount()), color);
        }
    };

    /// @brief Get modern DrawContext wrapper for current window
    /// @return DrawContext wrapper with modern methods
    inline DrawContext getWindowDrawContext()
    {
        return DrawContext(::ImGui::GetWindowDrawList());
    }

    /// @brief Get modern DrawContext wrapper for background
    /// @return DrawContext wrapper for background rendering
    inline DrawContext getBackgroundDrawContext()
    {
        return DrawContext(::ImGui::GetBackgroundDrawList());
    }

    /// @brief Get modern DrawContext wrapper for foreground
    /// @return DrawContext wrapper for foreground rendering
    inline DrawContext getForegroundDrawContext()
    {
        return DrawContext(::ImGui::GetForegroundDrawList());
    }

#pragma region Text Display Functions

    /// @brief Display text
    /// @param text Text to display
    inline void text(StringView text)
    {
        auto converted = Internal::convertCodicons(text);
        ::ImGui::TextUnformatted(converted.asPointer(), converted.asPointer() + converted.getCount());
    }

    /// @brief Display text from a character range
    /// @param textBegin Pointer to start of text range
    /// @param textEnd Pointer to end of text range (one past last)
    /// @param flags Optional ImGui text flags
    inline void textRange(char const* textBegin, char const* textEnd, TextFlags flags = TextFlags::None)
    {
        ::ImGui::TextEx(textBegin, textEnd, static_cast<ImGuiTextFlags>(flags));
    }

    /// @brief Display colored text
    /// @param color Text color
    /// @param text Text to display
    inline void textColored(ImVec4 const& color, StringView text)
    {
        ::ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::text(text);
        ::ImGui::PopStyleColor();
    }

    /// @brief Display disabled/grayed text
    /// @param text Text to display
    inline void textDisabled(StringView text)
    {
        ::ImGui::PushStyleColor(ImGuiCol_Text, ::ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::text(text);
        ::ImGui::PopStyleColor();
    }

    inline void pushTextWrapPos(float wrapPosX = 0.0f)
    {
        ::ImGui::PushTextWrapPos(wrapPosX);
    }

    inline void popTextWrapPos()
    {
        ::ImGui::PopTextWrapPos();
    }

    /// @brief Display wrapped text
    /// @param text Text to display with word wrapping
    inline void textWrapped(StringView text)
    {
        ::ImGui::PushTextWrapPos(0.0f);
        ImGui::text(text);
        ::ImGui::PopTextWrapPos();
    }

    /// @brief Display formatted text
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void textFormat(StringView format, Args&&... args)
    {
        if constexpr (sizeof...(args) == 0)
        {
            ImGui::text(format);
        }
        else
        {
            auto formatted = std::vformat(format, std::make_format_args(args...));
            ImGui::text(formatted);
        }
    }

    /// @brief Display formatted colored text
    /// @param color Text color
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void textColoredFormat(ImVec4 const& color, StringView format, Args&&... args)
    {
        ::ImGui::PushStyleColor(ImGuiCol_Text, color);
        textFormat(format, std::forward<Args>(args)...);
        ::ImGui::PopStyleColor();
    }

    /// @brief Display formatted disabled/grayed text
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void textDisabledFormat(StringView format, Args&&... args)
    {
        ::ImGui::PushStyleColor(ImGuiCol_Text, ::ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        textFormat(format, std::forward<Args>(args)...);
        ::ImGui::PopStyleColor();
    }

    /// @brief Display formatted wrapped text
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void textWrappedFormat(StringView format, Args&&... args)
    {
        ::ImGui::PushTextWrapPos(0.0f);
        textFormat(format, std::forward<Args>(args)...);
        ::ImGui::PopTextWrapPos();
    }

    /// @brief Display label and text on same line
    /// @param label Label text
    /// @param text Value text
    inline void labelText(StringView label, StringView text)
    {
        auto converted = Internal::convertCodicons(label);
        auto convertedText = Internal::convertCodicons(text);
        ::ImGui::LabelText(converted.asPointer(), "%s", convertedText.asPointer());
    }

    /// @brief Display formatted label and text on same line
    /// @param label Label text
    /// @param format Format string for value text
    /// @param args Format arguments
    template <typename... Args>
    inline void labelTextFormat(StringView label, StringView format, Args&&... args)
    {
        if constexpr (sizeof...(args) == 0)
        {
            labelText(label, format);
        }
        else
        {
            auto formatted = std::format(format, std::forward<Args>(args)...);
            labelText(label, formatted);
        }
    }

    /// @brief Display bullet point followed by text
    /// @param text Bullet text
    inline void bulletText(StringView text)
    {
        auto converted = Internal::convertCodicons(text);
        ::ImGui::BulletText("%s", converted.asPointer());
    }

    /// @brief Display bullet point followed by formatted text
    /// @param format Format string for bullet text
    /// @param args Format arguments
    template <typename... Args>
    inline void bulletTextFormat(StringView format, Args&&... args)
    {
        if constexpr (sizeof...(args) == 0)
        {
            bulletText(format);
        }
        else
        {
            auto formatted = std::vformat(format, std::make_format_args(args...));
            bulletText(formatted);
        }
    }

#pragma endregion

#pragma region Input Widgets

    /// @brief Text input widget (uses String)
    /// @param label Widget label
    /// @param text Reference to string for input/output
    /// @param flags Optional input flags
    /// @return True if text was modified
    inline bool inputText(StringView label, String& text, InputTextFlags flags = InputTextFlags::None, ImGuiInputTextCallback callback = nullptr, void* userData = nullptr)
    {
        std::string buffer = std::string(text);
        bool const changed = ::ImGui::InputText(
            label.asPointer(),
            &buffer,
            static_cast<ImGuiInputTextFlags>(flags),
            callback,
            userData);
        text = String(std::move(buffer));
        return changed;
    }

    /// @brief Text input with hint placeholder
    /// @param label Widget label
    /// @param hint Placeholder text when empty
    /// @param text Reference to string for input/output
    /// @param flags Optional input flags
    /// @return True if text was modified
    inline bool inputTextWithHint(StringView label, StringView hint, String& text, InputTextFlags flags = InputTextFlags::None, ImGuiInputTextCallback callback = nullptr, void* userData = nullptr)
    {
        std::string buffer = std::string(text);
        bool const changed = ::ImGui::InputTextWithHint(
            label.asPointer(),
            hint.asPointer(),
            &buffer,
            static_cast<ImGuiInputTextFlags>(flags),
            callback,
            userData);
        text = String(std::move(buffer));
        return changed;
    }

    /// @brief Multiline text input widget
    /// @param label Widget label
    /// @param text Reference to string for input/output
    /// @param size Widget size
    /// @param flags Optional input flags
    /// @return True if text was modified
    inline bool inputTextMultiline(StringView label, String& text, ImVec2 const& size = ImVec2(0, 0), InputTextFlags flags = InputTextFlags::None)
    {
        std::string buffer = std::string(text);
        bool const changed = ::ImGui::InputTextMultiline(label.asPointer(), &buffer, size, static_cast<ImGuiInputTextFlags>(flags));
        text = String(std::move(buffer));
        return changed;
    }

#pragma endregion

#pragma region Buttons and Interaction

    /// @brief Standard button
    /// @param label Button text
    /// @param size Button size (0,0 for auto-size)
    /// @return True if button was clicked
    inline bool button(StringView label, ImVec2 const& size = ImVec2(0, 0))
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Button(converted.asPointer(), size);
    }

    /// @brief Small button (reduced padding)
    /// @param label Button text
    /// @return True if button was clicked
    inline bool smallButton(StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::SmallButton(converted.asPointer());
    }

    /// @brief Bullet item on current line
    inline void bullet()
    {
        ::ImGui::Bullet();
    }

    /// @brief Square arrow button
    inline bool arrowButton(StringView id, Dir dir)
    {
        return ::ImGui::ArrowButton(id.asPointer(), static_cast<ImGuiDir>(dir));
    }

    /// @brief Image widget
    inline void image(ImTextureID userTextureId, ImVec2 const& size, ImVec2 const& uv0 = ImVec2(0, 0), ImVec2 const& uv1 = ImVec2(1, 1), ImVec4 const& tintCol = ImVec4(1, 1, 1, 1), ImVec4 const& borderCol = ImVec4(0, 0, 0, 0))
    {
        ::ImGui::Image(userTextureId, size, uv0, uv1, tintCol, borderCol);
    }

    /// @brief Image button widget
    inline bool imageButton(StringView strId, ImTextureID userTextureId, ImVec2 const& size, ImVec2 const& uv0 = ImVec2(0, 0), ImVec2 const& uv1 = ImVec2(1, 1), ImVec4 const& bgCol = ImVec4(0, 0, 0, 0), ImVec4 const& tintCol = ImVec4(1, 1, 1, 1))
    {
        return ::ImGui::ImageButton(strId.asPointer(), userTextureId, size, uv0, uv1, bgCol, tintCol);
    }

    /// @brief Invisible button (for custom drawing)
    /// @param label Button identifier
    /// @param size Button size
    /// @param flags Optional button flags
    /// @return True if button was clicked
    inline bool invisibleButton(StringView label, ImVec2 const& size, ButtonFlags flags = ButtonFlags::None)
    {
        return ::ImGui::InvisibleButton(label.asPointer(), size, static_cast<ImGuiButtonFlags>(flags));
    }

    /// @brief Radio button (value comparison)
    /// @param label Button label
    /// @param active True if selected
    /// @return True if clicked and selection state changed to true
    inline bool radioButton(StringView label, bool active)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::RadioButton(converted.asPointer(), active);
    }

    /// @brief Radio button (set selected value)
    /// @param label Button label
    /// @param value Pointer to current value
    /// @param valueToSet Value to set when selected
    /// @return True if selection changed
    inline bool radioButton(StringView label, int* value, int valueToSet)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::RadioButton(converted.asPointer(), value, valueToSet);
    }

    /// @brief Selectable item (read-only selection state)
    /// @param label Item text
    /// @param selected Current selection state
    /// @param flags Optional selectable flags
    /// @param size Item size (0,0 for auto-size)
    /// @return True if item was clicked
    inline bool selectable(StringView label, bool selected = false, SelectableFlags flags = SelectableFlags::None, ImVec2 const& size = ImVec2(0, 0))
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Selectable(converted.asPointer(), selected, static_cast<ImGuiSelectableFlags>(flags), size);
    }

    /// @brief Selectable item (read-write selection state)
    /// @param label Item text
    /// @param selected Reference to selection state (modified automatically)
    /// @param flags Optional selectable flags
    /// @param size Item size (0,0 for auto-size)
    /// @return True if item was clicked
    inline bool selectable(StringView label, bool* selected, SelectableFlags flags = SelectableFlags::None, ImVec2 const& size = ImVec2(0, 0))
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Selectable(converted.asPointer(), selected, static_cast<ImGuiSelectableFlags>(flags), size);
    }

#pragma endregion

#pragma region Input Controls

    /// @brief Checkbox widget (upper-case legacy alias removed; use checkbox)

    /// @brief Checkbox widget (lower-case alias)
    inline bool checkbox(StringView label, bool* value)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Checkbox(converted.asPointer(), value);
    }

    inline bool checkboxFlags(StringView label, int* flags, int flagsValue)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::CheckboxFlags(converted.asPointer(), flags, flagsValue);
    }

    inline bool checkboxFlags(StringView label, unsigned int* flags, unsigned int flagsValue)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::CheckboxFlags(converted.asPointer(), flags, flagsValue);
    }

    /// @brief Integer input widget
    /// @param label Widget label
    /// @param value Pointer to integer value
    /// @param step Step size for +/- buttons
    /// @param stepFast Step size for fast +/- buttons
    /// @param flags Optional input flags
    /// @return True if value was modified
    inline bool inputInt(StringView label, int* value, int step = 1, int stepFast = 100, InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputInt(converted.asPointer(), value, step, stepFast, static_cast<ImGuiInputTextFlags>(flags));
    }

    /// @brief Integer slider widget
    /// @param label Widget label
    /// @param value Pointer to integer value
    /// @param minValue Minimum slider value
    /// @param maxValue Maximum slider value
    /// @param format Display format string
    /// @param flags Optional slider flags
    /// @return True if value was modified
    inline bool sliderInt(StringView label, int* value, int minValue, int maxValue, char const* format = "%d", SliderFlags flags = SliderFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::SliderInt(converted.asPointer(), value, minValue, maxValue, format, static_cast<ImGuiSliderFlags>(flags));
    }

    /// @brief Float input widget
    /// @param label Widget label
    /// @param value Pointer to float value
    /// @param step Step size for +/- buttons
    /// @param stepFast Step size for fast +/- buttons
    /// @param format Display format string
    /// @param flags Optional input flags
    /// @return True if value was modified
    inline bool inputFloat(StringView label, float* value, float step = 0.0f, float stepFast = 0.0f, char const* format = "%.3f", InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputFloat(converted.asPointer(), value, step, stepFast, format, static_cast<ImGuiInputTextFlags>(flags));
    }

    /// @brief Float slider widget
    /// @param label Widget label
    /// @param value Pointer to float value
    /// @param minValue Minimum slider value
    /// @param maxValue Maximum slider value
    /// @param format Display format string
    /// @param flags Optional slider flags
    /// @return True if value was modified
    inline bool sliderFloat(StringView label, float* value, float minValue, float maxValue, char const* format = "%.3f", SliderFlags flags = SliderFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::SliderFloat(converted.asPointer(), value, minValue, maxValue, format, static_cast<ImGuiSliderFlags>(flags));
    }

    // Drag widgets
    inline bool dragInt(StringView label, int* value, float speed = 1.0f, int minValue = 0, int maxValue = 0, char const* format = "%d", SliderFlags flags = SliderFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::DragInt(converted.asPointer(), value, speed, minValue, maxValue, format, static_cast<ImGuiSliderFlags>(flags));
    }

    inline bool dragFloat(StringView label, float* value, float speed = 1.0f, float minValue = 0.0f, float maxValue = 0.0f, char const* format = "%.3f", SliderFlags flags = SliderFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::DragFloat(converted.asPointer(), value, speed, minValue, maxValue, format, static_cast<ImGuiSliderFlags>(flags));
    }

    // Multi-component inputs
    inline bool inputInt2(StringView label, int v[2], InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputInt2(converted.asPointer(), v, static_cast<ImGuiInputTextFlags>(flags));
    }

    inline bool inputInt3(StringView label, int v[3], InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputInt3(converted.asPointer(), v, static_cast<ImGuiInputTextFlags>(flags));
    }

    inline bool inputInt4(StringView label, int v[4], InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputInt4(converted.asPointer(), v, static_cast<ImGuiInputTextFlags>(flags));
    }

    inline bool inputFloat2(StringView label, float v[2], char const* format = "%.3f", InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputFloat2(converted.asPointer(), v, format, static_cast<ImGuiInputTextFlags>(flags));
    }

    inline bool inputFloat3(StringView label, float v[3], char const* format = "%.3f", InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputFloat3(converted.asPointer(), v, format, static_cast<ImGuiInputTextFlags>(flags));
    }

    inline bool inputFloat4(StringView label, float v[4], char const* format = "%.3f", InputTextFlags flags = InputTextFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::InputFloat4(converted.asPointer(), v, format, static_cast<ImGuiInputTextFlags>(flags));
    }

    // Color editors/pickers
    inline bool colorEdit3(StringView label, float col[3], ColorEditFlags flags = ColorEditFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::ColorEdit3(converted.asPointer(), col, static_cast<ImGuiColorEditFlags>(flags));
    }

    inline bool colorEdit4(StringView label, float col[4], ColorEditFlags flags = ColorEditFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::ColorEdit4(converted.asPointer(), col, static_cast<ImGuiColorEditFlags>(flags));
    }

    inline bool colorPicker3(StringView label, float col[3], ColorEditFlags flags = ColorEditFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::ColorPicker3(converted.asPointer(), col, static_cast<ImGuiColorEditFlags>(flags));
    }

    inline bool colorPicker4(StringView label, float col[4], ColorEditFlags flags = ColorEditFlags::None, float const* refCol = nullptr)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::ColorPicker4(converted.asPointer(), col, static_cast<ImGuiColorEditFlags>(flags), refCol);
    }

    inline bool colorButton(StringView descId, ImVec4 const& col, ColorEditFlags flags = ColorEditFlags::None, ImVec2 const& size = ImVec2(0, 0))
    {
        return ::ImGui::ColorButton(descId.asPointer(), col, static_cast<ImGuiColorEditFlags>(flags), size);
    }

#pragma endregion

#pragma region Layout and Windows

    /// @brief Horizontal separator line
    inline void separator()
    {
        ::ImGui::Separator();
    }

    /// @brief Labeled separator text
    inline void separatorText(StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        ::ImGui::SeparatorText(converted.asPointer());
    }

    inline void separatorEx(SeparatorFlags flags)
    {
        ::ImGui::SeparatorEx(static_cast<ImGuiSeparatorFlags>(flags));
    }

    inline void separatorHorizontal()
    {
        ::ImGui::SeparatorEx(ImGuiSeparatorFlags_Horizontal);
    }

    inline void separatorVertical()
    {
        ::ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
    }

    /// @brief Begin window
    /// @param name Window title/identifier
    /// @param open Optional pointer to open state
    /// @param flags Optional window flags
    /// @return True if window is open and visible
    inline bool begin(StringView name, bool* open = nullptr, WindowFlags flags = WindowFlags::None)
    {
        auto converted = Internal::convertCodicons(name);
        return ::ImGui::Begin(converted.asPointer(), open, static_cast<ImGuiWindowFlags>(flags));
    }

    /// @brief End window
    inline void end()
    {
        ::ImGui::End();
    }

    /// @brief Begin child window
    /// @param id Child identifier
    /// @param size Child size
    /// @param childFlags Child window flags
    /// @param windowFlags Additional window flags
    /// @return True if child is visible
    inline bool beginChild(StringView id, ImVec2 const& size = ImVec2(0, 0), ChildFlags childFlags = ChildFlags::None, WindowFlags windowFlags = WindowFlags::None)
    {
        return ::ImGui::BeginChild(id.asPointer(), size, static_cast<ImGuiChildFlags>(childFlags), static_cast<ImGuiWindowFlags>(windowFlags));
    }

    /// @brief Begin child window
    /// @param id Child identifier
    /// @param size Child size
    /// @param childFlags Child window flags
    /// @param windowFlags Additional window flags
    /// @return True if child is visible
    inline bool beginChild(ImGuiID id, ImVec2 const& size = ImVec2(0, 0), ChildFlags childFlags = ChildFlags::None, WindowFlags windowFlags = WindowFlags::None)
    {
        return ::ImGui::BeginChild(id, size, static_cast<ImGuiChildFlags>(childFlags), static_cast<ImGuiWindowFlags>(windowFlags));
    }

    /// @brief End child window
    inline void endChild()
    {
        ::ImGui::EndChild();
    }

    /// @brief Place next item on the same line
    inline void sameLine(float offsetFromStartX = 0.0f, float spacing = -1.0f)
    {
        ::ImGui::SameLine(offsetFromStartX, spacing);
    }

    /// @brief Add vertical spacing
    inline void spacing()
    {
        ::ImGui::Spacing();
    }

    /// @brief Add a new line
    inline void newLine()
    {
        ::ImGui::NewLine();
    }

    /// @brief Add an invisible item of given size
    inline void dummy(ImVec2 const& size)
    {
        ::ImGui::Dummy(size);
    }

    /// @brief Align text baseline to frame padding
    inline void alignTextToFramePadding()
    {
        ::ImGui::AlignTextToFramePadding();
    }

    /// @brief Begin a group block
    inline void beginGroup()
    {
        ::ImGui::BeginGroup();
    }

    /// @brief End a group block
    inline void endGroup()
    {
        ::ImGui::EndGroup();
    }

    /// @brief Increase current indent
    inline void indent(float indentW = 0.0f)
    {
        ::ImGui::Indent(indentW);
    }

    /// @brief Decrease current indent
    inline void unindent(float indentW = 0.0f)
    {
        ::ImGui::Unindent(indentW);
    }

    /// @brief Disable a block of items when disabled is true
    inline void beginDisabled(bool disabled = true)
    {
        ::ImGui::BeginDisabled(disabled);
    }

    /// @brief End disabled block
    inline void endDisabled()
    {
        ::ImGui::EndDisabled();
    }

    // Item state and next-item helpers
    inline void setNextItemOpen(bool isOpen, Cond cond = Cond::None)
    {
        ::ImGui::SetNextItemOpen(isOpen, static_cast<ImGuiCond>(cond));
    }

    inline void setItemDefaultFocus()
    {
        ::ImGui::SetItemDefaultFocus();
    }

    inline bool isItemActivated()
    {
        return ::ImGui::IsItemActivated();
    }

    inline bool isItemDeactivated()
    {
        return ::ImGui::IsItemDeactivated();
    }

    inline bool isItemDeactivatedAfterEdit()
    {
        return ::ImGui::IsItemDeactivatedAfterEdit();
    }

    inline bool isItemHovered(HoveredFlags flags = HoveredFlags::None)
    {
        return ::ImGui::IsItemHovered(static_cast<ImGuiHoveredFlags>(flags));
    }

    inline bool isItemActive()
    {
        return ::ImGui::IsItemActive();
    }

    inline bool isItemFocused()
    {
        return ::ImGui::IsItemFocused();
    }

    inline bool isItemVisible()
    {
        return ::ImGui::IsItemVisible();
    }

    inline bool isItemEdited()
    {
        return ::ImGui::IsItemEdited();
    }

    inline bool isItemToggledOpen()
    {
        return ::ImGui::IsItemToggledOpen();
    }

    inline bool isItemClicked(MouseButton mouseButton = MouseButton::Left)
    {
        return ::ImGui::IsItemClicked(static_cast<ImGuiMouseButton>(mouseButton));
    }

    // Mouse & Keyboard input helpers
    inline bool isMouseDown(MouseButton button)
    {
        return ::ImGui::IsMouseDown(static_cast<ImGuiMouseButton>(button));
    }

    inline bool isMouseClicked(MouseButton button, bool repeat = false)
    {
        return ::ImGui::IsMouseClicked(static_cast<ImGuiMouseButton>(button), repeat);
    }

    inline bool isMouseReleased(MouseButton button)
    {
        return ::ImGui::IsMouseReleased(static_cast<ImGuiMouseButton>(button));
    }

    inline bool isMouseDoubleClicked(MouseButton button)
    {
        return ::ImGui::IsMouseDoubleClicked(static_cast<ImGuiMouseButton>(button));
    }

    inline bool isMouseDragging(MouseButton button, float lockThreshold = -1.0f)
    {
        return ::ImGui::IsMouseDragging(static_cast<ImGuiMouseButton>(button), lockThreshold);
    }

    inline bool isAnyMouseDown()
    {
        return ::ImGui::IsAnyMouseDown();
    }

    inline bool isMouseHoveringRect(ImVec2 const& rectMin, ImVec2 const& rectMax, bool clip = true)
    {
        return ::ImGui::IsMouseHoveringRect(rectMin, rectMax, clip);
    }

    inline bool isMousePosValid(ImVec2 const* mousePos = nullptr)
    {
        return ::ImGui::IsMousePosValid(mousePos);
    }

    inline ImVec2 getMouseDragDelta(MouseButton button = MouseButton::Left, float lockThreshold = -1.0f)
    {
        return ::ImGui::GetMouseDragDelta(static_cast<ImGuiMouseButton>(button), lockThreshold);
    }

    inline void resetMouseDragDelta(MouseButton button = MouseButton::Left)
    {
        ::ImGui::ResetMouseDragDelta(static_cast<ImGuiMouseButton>(button));
    }

    inline ImVec2 getMousePosOnOpeningCurrentPopup()
    {
        return ::ImGui::GetMousePosOnOpeningCurrentPopup();
    }

    inline bool isAnyItemHovered()
    {
        return ::ImGui::IsAnyItemHovered();
    }

    inline bool isAnyItemActive()
    {
        return ::ImGui::IsAnyItemActive();
    }

    inline bool isAnyItemFocused()
    {
        return ::ImGui::IsAnyItemFocused();
    }

    inline ImVec2 getMousePos()
    {
        return ::ImGui::GetMousePos();
    }

    inline bool isKeyDown(Key key)
    {
        return ::ImGui::IsKeyDown(static_cast<ImGuiKey>(key));
    }

    inline bool isKeyPressed(Key key, bool repeat = true)
    {
        return ::ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), repeat);
    }

    inline bool isKeyReleased(Key key)
    {
        return ::ImGui::IsKeyReleased(static_cast<ImGuiKey>(key));
    }

    inline void pushStyleColor(Color idx, ImU32 col)
    {
        ::ImGui::PushStyleColor(static_cast<ImGuiCol>(idx), col);
    }

    inline void pushStyleColor(Color idx, ImVec4 const& col)
    {
        ::ImGui::PushStyleColor(static_cast<ImGuiCol>(idx), col);
    }

    inline void popStyleColor(int count = 1)
    {
        ::ImGui::PopStyleColor(count);
    }

    inline void pushStyleVar(StyleVar idx, float val)
    {
        ::ImGui::PushStyleVar(static_cast<ImGuiStyleVar>(idx), val);
    }

    inline void pushStyleVar(StyleVar idx, ImVec2 const& val)
    {
        ::ImGui::PushStyleVar(static_cast<ImGuiStyleVar>(idx), val);
    }

    inline void popStyleVar(int count = 1)
    {
        ::ImGui::PopStyleVar(count);
    }
    inline ImGuiStyle& getStyle()
    {
        return ::ImGui::GetStyle();
    }
    inline ImGuiIO& getIO()
    {
        return ::ImGui::GetIO();
    }
    inline ImFont* getFont()
    {
        return ::ImGui::GetFont();
    }
    inline float getFontSize()
    {
        return ::ImGui::GetFontSize();
    }
    inline ImVec2 getFontTexUvWhitePixel()
    {
        return ::ImGui::GetFontTexUvWhitePixel();
    }
    inline void pushFont(ImFont* font)
    {
        ::ImGui::PushFont(font);
    }
    inline void popFont()
    {
        ::ImGui::PopFont();
    }
    /// @brief Set width for the next item
    inline void setNextItemWidth(float itemWidth)
    {
        ::ImGui::SetNextItemWidth(itemWidth);
    }

    /// @brief Push item width
    inline void pushItemWidth(float itemWidth)
    {
        ::ImGui::PushItemWidth(itemWidth);
    }

    /// @brief Pop item width
    inline void popItemWidth()
    {
        ::ImGui::PopItemWidth();
    }

    /// @brief Begin a table
    inline bool beginTable(StringView id, int columns, TableFlags flags = TableFlags::None, ImVec2 const& outerSize = ImVec2(0, 0), float innerWidth = 0.0f)
    {
        return ::ImGui::BeginTable(id.asPointer(), columns, static_cast<ImGuiTableFlags>(flags), outerSize, innerWidth);
    }

    /// @brief End the current table
    inline void endTable()
    {
        ::ImGui::EndTable();
    }

    /// @brief Setup a table column
    inline void tableSetupColumn(StringView label, TableColumnFlags flags = TableColumnFlags::None, float initWidthOrWeight = 0.0f, ImGuiID userId = 0)
    {
        ::ImGui::TableSetupColumn(label.asPointer(), static_cast<ImGuiTableColumnFlags>(flags), initWidthOrWeight, userId);
    }

    /// @brief Freeze table rows/columns
    inline void tableSetupScrollFreeze(int cols, int rows)
    {
        ::ImGui::TableSetupScrollFreeze(cols, rows);
    }

    /// @brief Submit one header cell manually
    inline void tableHeader(StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        ::ImGui::TableHeader(converted.asPointer());
    }

    /// @brief Emit a header row
    inline void tableHeadersRow()
    {
        ::ImGui::TableHeadersRow();
    }

    /// @brief Emit angled headers row for columns flagged with AngledHeader
    inline void tableAngledHeadersRow()
    {
        ::ImGui::TableAngledHeadersRow();
    }

    /// @brief Move to next table row
    inline void tableNextRow(TableRowFlags rowFlags = TableRowFlags::None, float minRowHeight = 0.0f)
    {
        ::ImGui::TableNextRow(static_cast<ImGuiTableRowFlags>(rowFlags), minRowHeight);
    }

    /// @brief Move to next table column
    inline bool tableNextColumn()
    {
        return ::ImGui::TableNextColumn();
    }

    /// @brief Set current table column by index
    inline bool tableSetColumnIndex(int columnIndex)
    {
        return ::ImGui::TableSetColumnIndex(columnIndex);
    }

    /// @brief Get current table column index
    inline int tableGetColumnIndex()
    {
        return ::ImGui::TableGetColumnIndex();
    }

    /// @brief Get current table row index
    inline int tableGetRowIndex()
    {
        return ::ImGui::TableGetRowIndex();
    }

    /// @brief Get table column name
    inline char const* tableGetColumnName(int columnIndex = -1)
    {
        return ::ImGui::TableGetColumnName(columnIndex);
    }

    /// @brief Get table column flags
    inline ImGuiTableColumnFlags tableGetColumnFlags(int columnIndex = -1)
    {
        return ::ImGui::TableGetColumnFlags(columnIndex);
    }

    /// @brief Set table background color
    inline void tableSetBgColor(TableBgTarget target, ImU32 color, int columnIndex = -1)
    {
        ::ImGui::TableSetBgColor(static_cast<ImGuiTableBgTarget>(target), color, columnIndex);
    }

    /// @brief Get sort specs for current table (nullptr if not sorting)
    inline ImGuiTableSortSpecs* tableGetSortSpecs()
    {
        return ::ImGui::TableGetSortSpecs();
    }

    /// @brief Get number of columns in current table
    inline int tableGetColumnCount()
    {
        return ::ImGui::TableGetColumnCount();
    }

    /// @brief Enable/disable a column by index
    inline void tableSetColumnEnabled(int columnIndex, bool enabled)
    {
        ::ImGui::TableSetColumnEnabled(columnIndex, enabled);
    }

    /// @brief Get hovered column index or -1
    inline int tableGetHoveredColumn()
    {
        return ::ImGui::TableGetHoveredColumn();
    }

    // Legacy Columns API
    inline void columns(int count = 1, StringView id = {}, bool borders = true)
    {
        char const* idPtr = id.isEmpty() ? nullptr : id.asPointer();
        ::ImGui::Columns(count, idPtr, borders);
    }

    inline void nextColumn()
    {
        ::ImGui::NextColumn();
    }

    inline int getColumnIndex()
    {
        return ::ImGui::GetColumnIndex();
    }

    inline float getColumnWidth(int columnIndex = -1)
    {
        return ::ImGui::GetColumnWidth(columnIndex);
    }

    inline void setColumnWidth(int columnIndex, float width)
    {
        ::ImGui::SetColumnWidth(columnIndex, width);
    }

    inline float getColumnOffset(int columnIndex = -1)
    {
        return ::ImGui::GetColumnOffset(columnIndex);
    }

    inline void setColumnOffset(int columnIndex, float offsetX)
    {
        ::ImGui::SetColumnOffset(columnIndex, offsetX);
    }

    inline int getColumnsCount()
    {
        return ::ImGui::GetColumnsCount();
    }

    /// @brief Render a progress bar
    inline void progressBar(float fraction, ImVec2 const& size = ImVec2(-FLT_MIN, 0.0f), StringView overlay = {})
    {
        char const* overlayPtr = overlay.isEmpty() ? nullptr : overlay.asPointer();
        ::ImGui::ProgressBar(fraction, size, overlayPtr);
    }

    /// @brief Begin popup modal (with automatic codicon conversion)
    /// @param name Popup identifier (supports codicons)
    /// @param open Optional pointer to open state
    /// @param flags Optional window flags
    /// @return True if popup is open
    inline bool beginPopupModal(StringView name, bool* open = nullptr, WindowFlags flags = WindowFlags::None)
    {
        auto converted = Internal::convertCodicons(name);
        return ::ImGui::BeginPopupModal(converted.asPointer(), open, static_cast<ImGuiWindowFlags>(flags));
    }

    /// @brief Begin regular popup (with automatic codicon conversion)
    /// @param name Popup identifier (supports codicons)
    /// @param flags Optional window flags
    /// @return True if popup is open
    inline bool beginPopup(StringView name, WindowFlags flags = WindowFlags::None)
    {
        auto converted = Internal::convertCodicons(name);
        return ::ImGui::BeginPopup(converted.asPointer(), static_cast<ImGuiWindowFlags>(flags));
    }

    /// @brief End the current popup
    inline void endPopup()
    {
        ::ImGui::EndPopup();
    }

    /// @brief Open popup by name (with automatic codicon conversion)
    /// @param name Popup identifier (supports codicons)
    /// @param flags Optional popup flags
    inline void openPopup(StringView name, PopupFlags flags = PopupFlags::None)
    {
        auto converted = Internal::convertCodicons(name);
        ::ImGui::OpenPopup(converted.asPointer(), static_cast<ImGuiPopupFlags>(flags));
    }

    /// @brief Close the current popup
    inline void closeCurrentPopup()
    {
        ::ImGui::CloseCurrentPopup();
    }

    // Popup Context Functions

    /// @brief Begin context popup for last item (with automatic codicon conversion)
    /// @param strId Popup identifier (supports codicons, nullptr to associate with previous item)
    /// @param popupFlags Optional popup flags
    /// @return True if popup is open
    inline bool beginPopupContextItem(StringView strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
    {
        char const* strIdPtr = strId.isEmpty() ? nullptr : strId.asPointer();
        if (strIdPtr != nullptr)
        {
            auto converted = Internal::convertCodicons(strId);
            return ::ImGui::BeginPopupContextItem(converted.asPointer(), static_cast<ImGuiPopupFlags>(popupFlags));
        }

        return ::ImGui::BeginPopupContextItem(nullptr, static_cast<ImGuiPopupFlags>(popupFlags));
    }

    /// @brief Begin context popup for current window (with automatic codicon conversion)
    /// @param strId Popup identifier (supports codicons, nullptr for default)
    /// @param popupFlags Optional popup flags
    /// @return True if popup is open
    inline bool beginPopupContextWindow(StringView strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
    {
        char const* strIdPtr = strId.isEmpty() ? nullptr : strId.asPointer();
        if (strIdPtr != nullptr)
        {
            auto converted = Internal::convertCodicons(strId);
            return ::ImGui::BeginPopupContextWindow(converted.asPointer(), static_cast<ImGuiPopupFlags>(popupFlags));
        }

        return ::ImGui::BeginPopupContextWindow(nullptr, static_cast<ImGuiPopupFlags>(popupFlags));
    }

    /// @brief Begin context popup when clicked in void area (with automatic codicon conversion)
    /// @param strId Popup identifier (supports codicons, nullptr for default)
    /// @param popupFlags Optional popup flags
    /// @return True if popup is open
    inline bool beginPopupContextVoid(StringView strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
    {
        char const* strIdPtr = strId.isEmpty() ? nullptr : strId.asPointer();
        if (strIdPtr != nullptr)
        {
            auto converted = Internal::convertCodicons(strId);
            return ::ImGui::BeginPopupContextVoid(converted.asPointer(), static_cast<ImGuiPopupFlags>(popupFlags));
        }

        return ::ImGui::BeginPopupContextVoid(nullptr, static_cast<ImGuiPopupFlags>(popupFlags));
    }

    /// @brief Open popup on last item click (with automatic codicon conversion)
    /// @param strId Popup identifier (supports codicons, nullptr to use last item)
    /// @param popupFlags Mouse button/behavior flags (defaults to right-click)
    inline void openPopupOnItemClick(StringView strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
    {
        char const* strIdPtr = strId.isEmpty() ? nullptr : strId.asPointer();
        if (strIdPtr != nullptr)
        {
            auto converted = Internal::convertCodicons(strId);
            ::ImGui::OpenPopupOnItemClick(converted.asPointer(), static_cast<ImGuiPopupFlags>(popupFlags));
            return;
        }
        ::ImGui::OpenPopupOnItemClick(nullptr, static_cast<ImGuiPopupFlags>(popupFlags));
    }

    /// @brief Check if popup is open (with automatic codicon conversion)
    /// @param strId Popup identifier to check (supports codicons)
    /// @param flags Optional popup flags
    /// @return True if the popup is open
    inline bool isPopupOpen(StringView strId, PopupFlags flags = PopupFlags::None)
    {
        auto converted = Internal::convertCodicons(strId);
        return ::ImGui::IsPopupOpen(converted.asPointer(), static_cast<ImGuiPopupFlags>(flags));
    }

    // Window Control Functions

    /// @brief Set next window position
    /// @param pos Window position
    /// @param condition Condition for when to apply
    /// @param pivot Position pivot point
    inline void setNextWindowPos(ImVec2 const& pos, Cond condition = Cond::None, ImVec2 const& pivot = ImVec2(0, 0))
    {
        ::ImGui::SetNextWindowPos(pos, static_cast<ImGuiCond>(condition), pivot);
    }

    /// @brief Set next window size
    /// @param size Window size
    /// @param condition Condition for when to apply
    inline void setNextWindowSize(ImVec2 const& size, Cond condition = Cond::None)
    {
        ::ImGui::SetNextWindowSize(size, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set next window size constraints
    /// @param sizeMin Minimum window size
    /// @param sizeMax Maximum window size
    /// @param customCallback Optional custom resize callback
    /// @param customCallbackData Optional data for custom callback
    inline void setNextWindowSizeConstraints(ImVec2 const& sizeMin, ImVec2 const& sizeMax, ImGuiSizeCallback customCallback = nullptr, void* customCallbackData = nullptr)
    {
        ::ImGui::SetNextWindowSizeConstraints(sizeMin, sizeMax, customCallback, customCallbackData);
    }

    /// @brief Set next window dock ID
    /// @param dockId Target dock node ID
    /// @param condition Condition for when to apply
    inline void setNextWindowDockID(ImGuiID dockId, Cond condition = Cond::None)
    {
        ::ImGui::SetNextWindowDockID(dockId, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set next window content size (scrollable area)
    /// @param size Content area size
    inline void setNextWindowContentSize(ImVec2 const& size)
    {
        ::ImGui::SetNextWindowContentSize(size);
    }

    /// @brief Set next window collapsed state
    /// @param collapsed Whether window should be collapsed
    /// @param condition Condition for when to apply
    inline void setNextWindowCollapsed(bool collapsed, Cond condition = Cond::None)
    {
        ::ImGui::SetNextWindowCollapsed(collapsed, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set next window focus
    inline void setNextWindowFocus()
    {
        ::ImGui::SetNextWindowFocus();
    }

    /// @brief Set next window background alpha
    /// @param alpha Background alpha (0.0f = fully transparent, 1.0f = fully opaque)
    inline void setNextWindowBgAlpha(float alpha)
    {
        ::ImGui::SetNextWindowBgAlpha(alpha);
    }

    /// @brief Set next window viewport
    /// @param viewportId Target viewport ID
    inline void setNextWindowViewport(ImGuiID viewportId)
    {
        ::ImGui::SetNextWindowViewport(viewportId);
    }

    /// @brief Set next window class
    /// @param windowClass Pointer to ImGuiWindowClass describing constraints/behaviors
    inline void setNextWindowClass(ImGuiWindowClass const* windowClass)
    {
        ::ImGui::SetNextWindowClass(windowClass);
    }

    // Current Window Property Functions

    /// @brief Get current window position
    /// @return Window position in screen coordinates
    inline ImVec2 getWindowPos()
    {
        return ::ImGui::GetWindowPos();
    }

    /// @brief Get current window size
    /// @return Window size
    inline ImVec2 getWindowSize()
    {
        return ::ImGui::GetWindowSize();
    }

    /// @brief Get current window width
    /// @return Window width
    inline float getWindowWidth()
    {
        return ::ImGui::GetWindowWidth();
    }

    /// @brief Get current window height
    /// @return Window height
    inline float getWindowHeight()
    {
        return ::ImGui::GetWindowHeight();
    }

    /// @brief Check if current window is collapsed
    /// @return True if window is collapsed
    inline bool isWindowCollapsed()
    {
        return ::ImGui::IsWindowCollapsed();
    }

    /// @brief Check if current window is focused
    /// @param flags Optional focus flags
    /// @return True if window is focused
    inline bool isWindowFocused(FocusedFlags flags = FocusedFlags::None)
    {
        return ::ImGui::IsWindowFocused(static_cast<ImGuiFocusedFlags>(flags));
    }

    /// @brief Check if current window is hovered
    /// @param flags Optional hover flags
    /// @return True if window is hovered
    inline bool isWindowHovered(HoveredFlags flags = HoveredFlags::None)
    {
        return ::ImGui::IsWindowHovered(static_cast<ImGuiHoveredFlags>(flags));
    }

    /// @brief Set current window position
    /// @param pos New window position
    /// @param condition Condition for when to apply
    inline void setWindowPos(ImVec2 const& pos, Cond condition)
    {
        ::ImGui::SetWindowPos(pos, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set current window size
    /// @param size New window size
    /// @param condition Condition for when to apply
    inline void setWindowSize(ImVec2 const& size, Cond condition)
    {
        ::ImGui::SetWindowSize(size, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set current window collapsed state
    /// @param collapsed Whether window should be collapsed
    /// @param condition Condition for when to apply
    inline void setWindowCollapsed(bool collapsed, Cond condition)
    {
        ::ImGui::SetWindowCollapsed(collapsed, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set current window focus
    inline void setWindowFocus()
    {
        ::ImGui::SetWindowFocus();
    }

    /// @brief Set current window font scale
    /// @param scale Font scale factor for the current window
    inline void setWindowFontScale(float scale)
    {
        ::ImGui::SetWindowFontScale(scale);
    }

    /// @brief Focus the current window (alias)
    inline void focusWindow()
    {
        ::ImGui::SetWindowFocus();
    }

    /// @brief Focus a specific window by pointer (internal API)
    /// @param window Pointer to ImGuiWindow
    inline void focusWindow(ImGuiWindow* window)
    {
        ::ImGui::FocusWindow(window);
    }

    /// @brief Get pointer to current window (internal API)
    /// @return ImGuiWindow*
    inline ImGuiWindow* getCurrentWindow()
    {
        return ::ImGui::GetCurrentWindow();
    }

    /// @brief Set window position by name (with automatic codicon conversion)
    /// @param name Window name/identifier (supports codicons)
    /// @param pos New window position
    /// @param condition Condition for when to apply
    inline void setWindowPos(StringView name, ImVec2 const& pos, Cond condition)
    {
        auto converted = Internal::convertCodicons(name);
        ::ImGui::SetWindowPos(converted.asPointer(), pos, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set window size by name (with automatic codicon conversion)
    /// @param name Window name/identifier (supports codicons)
    /// @param size New window size
    /// @param condition Condition for when to apply
    inline void setWindowSize(StringView name, ImVec2 const& size, Cond condition)
    {
        auto converted = Internal::convertCodicons(name);
        ::ImGui::SetWindowSize(converted.asPointer(), size, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set window collapsed state by name (with automatic codicon conversion)
    /// @param name Window name/identifier (supports codicons)
    /// @param collapsed Whether window should be collapsed
    /// @param condition Condition for when to apply
    inline void setWindowCollapsed(StringView name, bool collapsed, Cond condition)
    {
        auto converted = Internal::convertCodicons(name);
        ::ImGui::SetWindowCollapsed(converted.asPointer(), collapsed, static_cast<ImGuiCond>(condition));
    }

    /// @brief Set window focus by name (with automatic codicon conversion)
    /// @param name Window name/identifier (supports codicons)
    inline void setWindowFocus(StringView name)
    {
        auto converted = Internal::convertCodicons(name);
        ::ImGui::SetWindowFocus(converted.asPointer());
    }

    /// @brief Find window by name (with automatic codicon conversion)
    /// @param name Window name/identifier to search for (supports codicons)
    /// @return Pointer to ImGuiWindow if found, nullptr otherwise
    inline ImGuiWindow* findWindowByName(StringView name)
    {
        auto converted = Internal::convertCodicons(name);
        return ::ImGui::FindWindowByName(converted.asPointer());
    }

#pragma endregion

#pragma region Cursor and Layout Metrics

    /// @brief Get absolute cursor position in screen coordinates
    inline ImVec2 getCursorScreenPos()
    {
        return ::ImGui::GetCursorScreenPos();
    }

    /// @brief Set absolute cursor position in screen coordinates
    inline void setCursorScreenPos(ImVec2 const& pos)
    {
        ::ImGui::SetCursorScreenPos(pos);
    }

    /// @brief Get available content region from current cursor
    inline ImVec2 getContentSize()
    {
        return ::ImGui::GetContentRegionAvail();
    }

    /// @brief Get cursor position in window-local coordinates
    inline ImVec2 getCursorPos()
    {
        return ::ImGui::GetCursorPos();
    }

    /// @brief Get cursor X in window-local coordinates
    inline float getCursorPosX()
    {
        return ::ImGui::GetCursorPosX();
    }

    /// @brief Get cursor Y in window-local coordinates
    inline float getCursorPosY()
    {
        return ::ImGui::GetCursorPosY();
    }

    /// @brief Set cursor position in window-local coordinates
    inline void setCursorPos(ImVec2 const& localPos)
    {
        ::ImGui::SetCursorPos(localPos);
    }

    /// @brief Set cursor X in window-local coordinates
    inline void setCursorPosX(float localX)
    {
        ::ImGui::SetCursorPosX(localX);
    }

    /// @brief Set cursor Y in window-local coordinates
    inline void setCursorPosY(float localY)
    {
        ::ImGui::SetCursorPosY(localY);
    }

    /// @brief Get initial cursor position in window-local coordinates
    inline ImVec2 getCursorStartPos()
    {
        return ::ImGui::GetCursorStartPos();
    }

    /// @brief Get single text line height (FontSize)
    inline float getTextLineHeight()
    {
        return ::ImGui::GetTextLineHeight();
    }

    /// @brief Get text line height with spacing
    inline float getTextLineHeightWithSpacing()
    {
        return ::ImGui::GetTextLineHeightWithSpacing();
    }

    /// @brief Get frame height (FontSize + 2*FramePadding.y)
    inline float getFrameHeight()
    {
        return ::ImGui::GetFrameHeight();
    }

    /// @brief Get frame height with spacing
    inline float getFrameHeightWithSpacing()
    {
        return ::ImGui::GetFrameHeightWithSpacing();
    }

#pragma endregion

#pragma region Colors

    /// @brief Convert color index to packed color with optional alpha multiplier
    inline ImU32 getColorU32(Color idx, float alphaMul = 1.0f)
    {
        return ::ImGui::GetColorU32(static_cast<ImGuiCol>(idx), alphaMul);
    }

    /// @brief Convert ImVec4 color to packed color
    inline ImU32 getColorU32(ImVec4 const& color)
    {
        return ::ImGui::GetColorU32(color);
    }

    inline ImVec4 const& getStyleColorVec4(Color color)
    {
        return ::ImGui::GetStyleColorVec4(static_cast<ImGuiCol>(color));
    }

#pragma endregion

#pragma region Clipping

    /// @brief Push clipping rectangle onto the global stack
    inline void pushClipRect(ImVec2 const& clipRectMin, ImVec2 const& clipRectMax, bool intersectWithCurrent = false)
    {
        ::ImGui::PushClipRect(clipRectMin, clipRectMax, intersectWithCurrent);
    }

    /// @brief Pop clipping rectangle from the global stack
    inline void popClipRect()
    {
        ::ImGui::PopClipRect();
    }

#pragma endregion

#pragma region Tree and Collapsing Headers

    /// @brief Tree node widget
    /// @param label Node label/identifier
    /// @return True if node is expanded
    inline bool treeNode(StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TreeNode(converted.asPointer());
    }

    /// @brief Tree node with custom formatting
    /// @param id Unique node identifier
    /// @param label Display label
    /// @return True if node is expanded
    inline bool treeNode(StringView id, StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TreeNode(id.asPointer(), "%s", converted.asPointer());
    }

    /// @brief Advanced tree node with flags (pointer ID)
    /// @param ptrId Pointer-based unique identifier
    /// @param flags Tree node flags
    /// @param label Node label
    /// @return True if node is expanded
    inline bool treeNodeEx(void* ptrId, TreeNodeFlags flags, StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TreeNodeEx(ptrId, static_cast<ImGuiTreeNodeFlags>(flags), "%s", converted.asPointer());
    }

    /// @brief Advanced tree node with flags (string ID)
    /// @param label Node label (also used as ID)
    /// @param flags Tree node flags
    /// @return True if node is expanded
    inline bool treeNodeEx(StringView label, TreeNodeFlags flags = TreeNodeFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TreeNodeEx(converted.asPointer(), static_cast<ImGuiTreeNodeFlags>(flags));
    }

    /// @brief Advanced tree node with flags (string ID + custom label)
    /// @param id String-based unique identifier
    /// @param flags Tree node flags
    /// @param label Display label
    /// @return True if node is expanded
    inline bool treeNodeEx(StringView id, TreeNodeFlags flags, StringView label)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TreeNodeEx(id.asPointer(), static_cast<ImGuiTreeNodeFlags>(flags), "%s", converted.asPointer());
    }

    /// @brief Pop the last tree node from the stack
    inline void treePop()
    {
        ::ImGui::TreePop();
    }

    /// @brief Collapsing header widget
    /// @param label Header label
    /// @param flags Optional tree node flags
    /// @return True if header is expanded
    inline bool collapsingHeader(StringView label, TreeNodeFlags flags = TreeNodeFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::CollapsingHeader(converted.asPointer(), static_cast<ImGuiTreeNodeFlags>(flags));
    }

    /// @brief Collapsing header with close button
    /// @param label Header label
    /// @param open Pointer to visibility state
    /// @param flags Optional tree node flags
    /// @return True if header is expanded
    inline bool collapsingHeader(StringView label, bool* open, TreeNodeFlags flags = TreeNodeFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::CollapsingHeader(converted.asPointer(), open, static_cast<ImGuiTreeNodeFlags>(flags));
    }

#pragma endregion

#pragma region Menus and Combo Boxes

    /// @brief Begin menu bar
    /// @return True if menu bar is active
    inline bool beginMenuBar()
    {
        return ::ImGui::BeginMenuBar();
    }

    /// @brief Begin menu
    /// @param label Menu label
    /// @param enabled Whether menu is enabled
    /// @return True if menu is open
    inline bool beginMenu(StringView label, bool enabled = true)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::BeginMenu(converted.asPointer(), enabled);
    }

    /// @brief End the current menu
    inline void endMenu()
    {
        ::ImGui::EndMenu();
    }

    /// @brief End the current menu bar
    inline void endMenuBar()
    {
        ::ImGui::EndMenuBar();
    }

    /// @brief Begin the main menu bar
    inline bool beginMainMenuBar()
    {
        return ::ImGui::BeginMainMenuBar();
    }

    /// @brief End the main menu bar
    inline void endMainMenuBar()
    {
        ::ImGui::EndMainMenuBar();
    }

    /// @brief Menu item
    /// @param label Item label
    /// @param shortcut Optional keyboard shortcut display
    /// @param selected Optional selection state
    /// @param enabled Whether item is enabled
    /// @return True if item was activated
    inline bool menuItem(StringView label, StringView shortcut = {}, bool selected = false, bool enabled = true)
    {
        auto converted = Internal::convertCodicons(label);
        char const* shortcutPtr = shortcut.isEmpty() ? nullptr : shortcut.asPointer();
        return ::ImGui::MenuItem(converted.asPointer(), shortcutPtr, selected, enabled);
    }

    /// @brief Menu item with selection state and automatic codicon conversion
    /// @param label Item label
    /// @param shortcut Optional keyboard shortcut display
    /// @param selected Pointer to selection state
    /// @param enabled Whether item is enabled
    /// @return True if item was activated
    inline bool menuItem(StringView label, StringView shortcut, bool* selected, bool enabled = true)
    {
        auto converted = Internal::convertCodicons(label);
        char const* shortcutPtr = shortcut.isEmpty() ? nullptr : shortcut.asPointer();
        return ::ImGui::MenuItem(converted.asPointer(), shortcutPtr, selected, enabled);
    }

    /// @brief Combo box widget with modern C++ container
    /// @param label Widget label
    /// @param currentItem Pointer to current selection index
    /// @param items Span of string items
    /// @param heightInItems Height in items (-1 for default)
    /// @return True if selection changed
    inline bool combo(StringView label, int* currentItem, std::span<StringView const> items, int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);

        // Convert codicons in items and create char* array for ImGui
        Ark::Collections::Array<String> convertedItems;
        Ark::Collections::Array<char const*> cItems;

        convertedItems.reserve(items.size());
        cItems.reserve(items.size());

        for (auto const& item : items)
        {
            convertedItems.append(Internal::convertCodicons(item));
            cItems.append(convertedItems.back().asPointer());
        }

        return ::ImGui::Combo(converted.asPointer(), currentItem, cItems.asPointer(), static_cast<int>(cItems.getCount()), heightInItems);
    }

    /// @brief Combo box widget with vector of strings
    /// @param label Widget label
    /// @param currentItem Pointer to current selection index
    /// @param items Vector of string items
    /// @param heightInItems Height in items (-1 for default)
    /// @return True if selection changed
    inline bool combo(StringView label, int* currentItem, Ark::Collections::Array<StringView> const& items, int heightInItems = -1)
    {
        return combo(label, currentItem, std::span<StringView const>(items.data(), items.size()), heightInItems);
    }

    /// @brief Combo box widget with vector of strings
    /// @param label Widget label
    /// @param currentItem Pointer to current selection index
    /// @param items Vector of string items
    /// @param heightInItems Height in items (-1 for default)
    /// @return True if selection changed
    inline bool combo(StringView label, int* currentItem, Ark::Collections::Array<String> const& items, int heightInItems = -1)
    {
        Ark::Collections::Array<StringView> views;
        views.reserve(items.getCount());
        for (auto const& item : items)
        {
            views.append(item);
        }

        return combo(label, currentItem, std::span<StringView const>(views.data(), views.size()), heightInItems);
    }

    inline bool combo(StringView label, int* currentItem, char const* itemsSeparatedByZeros, int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Combo(converted.asPointer(), currentItem, itemsSeparatedByZeros, heightInItems);
    }

    inline bool combo(StringView label, int* currentItem, ComboItemsGetter getter, void* userData, int itemsCount, int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Combo(converted.asPointer(), currentItem, getter, userData, itemsCount, heightInItems);
    }

    /// @brief Combo box widget with initializer list
    /// @param label Widget label
    /// @param currentItem Pointer to current selection index
    /// @param items Initializer list of string items
    /// @param heightInItems Height in items (-1 for default)
    /// @return True if selection changed
    inline bool combo(StringView label, int* currentItem, std::initializer_list<StringView> items, int heightInItems = -1)
    {
        return combo(label, currentItem, std::span<StringView const>(items.begin(), items.size()), heightInItems);
    }

    /// @brief combo with C-array of const char* (deduces length)
    template <size_t N>
    inline bool combo(StringView label, int* currentItem, char const* const (&items)[N], int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::Combo(converted.asPointer(), currentItem, items, static_cast<int>(N), heightInItems);
    }

    /// @brief combo with C-array of StringView (deduces length)
    template <size_t N>
    inline bool combo(StringView label, int* currentItem, StringView const (&items)[N], int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);
        std::array<String, N> convertedItems{};
        std::array<char const*, N> cItems{};

        for (size_t i = 0; i < N; ++i)
        {
            convertedItems[i] = Internal::convertCodicons(items[i]);
            cItems[i] = convertedItems[i].asPointer();
        }

        return ::ImGui::Combo(converted.asPointer(), currentItem, cItems.data(), static_cast<int>(N), heightInItems);
    }

    /// @brief combo with C-array of String (deduces length)
    template <size_t N>
    inline bool combo(StringView label, int* currentItem, String const (&items)[N], int heightInItems = -1)
    {
        auto converted = Internal::convertCodicons(label);
        std::array<String, N> convertedItems{};
        std::array<char const*, N> cItems{};

        for (size_t i = 0; i < N; ++i)
        {
            convertedItems[i] = Internal::convertCodicons(items[i]);
            cItems[i] = convertedItems[i].asPointer();
        }

        return ::ImGui::Combo(converted.asPointer(), currentItem, cItems.data(), static_cast<int>(N), heightInItems);
    }

    // Advanced Combo Box Functions

    /// @brief Begin combo box (for custom content) with automatic codicon conversion
    /// @param label Combo box label (supports codicons)
    /// @param previewValue Text to display in combo preview (supports codicons)
    /// @param flags Optional combo flags
    /// @return True if combo is open (call EndCombo when done)
    inline bool beginCombo(StringView label, StringView previewValue, ComboFlags flags = ComboFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        auto convertedPreview = Internal::convertCodicons(previewValue);
        return ::ImGui::BeginCombo(converted.asPointer(), convertedPreview.asPointer(), static_cast<ImGuiComboFlags>(flags));
    }

    /// @brief Begin combo box with empty preview (for custom content)
    /// @param label Combo box label (supports codicons)
    /// @param flags Optional combo flags
    /// @return True if combo is open (call EndCombo when done)
    inline bool beginCombo(StringView label, ComboFlags flags = ComboFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::BeginCombo(converted.asPointer(), nullptr, static_cast<ImGuiComboFlags>(flags));
    }

    /// @brief End combo box
    inline void endCombo()
    {
        ::ImGui::EndCombo();
    }

#pragma endregion

#pragma region Tooltips and Help

    /// @brief Set tooltip for last item
    /// @param text Tooltip text
    inline void setItemTooltip(StringView text)
    {
        auto converted = Internal::convertCodicons(text);
        ::ImGui::SetItemTooltip("%s", converted.asPointer());
    }

    /// @brief Set tooltip (call between BeginTooltip/EndTooltip)
    /// @param text Tooltip text
    inline void setTooltip(StringView text)
    {
        auto converted = Internal::convertCodicons(text);
        ::ImGui::SetTooltip("%s", converted.asPointer());
    }

    /// @brief Begin a tooltip window
    inline bool beginTooltip()
    {
        return ::ImGui::BeginTooltip();
    }

    /// @brief End a tooltip window
    inline void endTooltip()
    {
        ::ImGui::EndTooltip();
    }

    /// @brief Set formatted tooltip for last item
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void setItemTooltipFormat(StringView format, Args&&... args)
    {
        if constexpr (sizeof...(args) == 0)
        {
            setItemTooltip(format);
        }
        else
        {
            auto formatted = std::format(format, std::forward<Args>(args)...);
            setItemTooltip(formatted);
        }
    }

    /// @brief Set formatted tooltip
    /// @param format Format string with std::format-style formatting
    /// @param args Format arguments
    template <typename... Args>
    inline void setTooltipFormat(StringView format, Args&&... args)
    {
        if constexpr (sizeof...(args) == 0)
        {
            setTooltip(format);
        }
        else
        {
            auto formatted = std::vformat(format, std::make_format_args(args...));
            setTooltip(formatted);
        }
    }

    // Logging/Capture
    inline void logToTTY(int autoOpenDepth = -1)
    {
        ::ImGui::LogToTTY(autoOpenDepth);
    }

    inline void logToFile(int autoOpenDepth = -1, char const* filename = nullptr)
    {
        ::ImGui::LogToFile(autoOpenDepth, filename);
    }

    inline void logToClipboard(int autoOpenDepth = -1)
    {
        ::ImGui::LogToClipboard(autoOpenDepth);
    }

    inline void logFinish()
    {
        ::ImGui::LogFinish();
    }

    inline void logButtons()
    {
        ::ImGui::LogButtons();
    }

    inline void logText(char const* fmt, ...)
    {
        va_list args;
        va_start(args, fmt);
        ::ImGui::LogTextV(fmt, args);
        va_end(args);
    }

#pragma endregion

#pragma region Drag and Drop

    inline bool beginDragDropSource(DragDropFlags flags = DragDropFlags::None)
    {
        return ::ImGui::BeginDragDropSource(static_cast<ImGuiDragDropFlags>(flags));
    }

    inline void endDragDropSource()
    {
        ::ImGui::EndDragDropSource();
    }

    inline bool setDragDropPayload(StringView type, void const* data, size_t size, Cond cond = Cond::None)
    {
        return ::ImGui::SetDragDropPayload(type.asPointer(), data, size, static_cast<ImGuiCond>(cond));
    }

    inline bool beginDragDropTarget()
    {
        return ::ImGui::BeginDragDropTarget();
    }

    inline ImGuiPayload const* acceptDragDropPayload(StringView type, DragDropFlags flags = DragDropFlags::None)
    {
        return ::ImGui::AcceptDragDropPayload(type.asPointer(), static_cast<ImGuiDragDropFlags>(flags));
    }

    inline void endDragDropTarget()
    {
        ::ImGui::EndDragDropTarget();
    }

    inline ImGuiPayload const* getDragDropPayload()
    {
        return ::ImGui::GetDragDropPayload();
    }

#pragma endregion

#pragma region Tabs

    /// @brief Begin tab bar
    /// @param label Tab bar identifier
    /// @param flags Optional tab bar flags
    /// @return True if tab bar is active
    inline bool beginTabBar(StringView label, TabBarFlags flags = TabBarFlags::None)
    {
        return ::ImGui::BeginTabBar(label.asPointer(), static_cast<ImGuiTabBarFlags>(flags));
    }

    /// @brief Begin tab item
    /// @param label Tab label
    /// @param open Optional pointer to open state
    /// @param flags Optional tab item flags
    /// @return True if tab is selected
    inline bool beginTabItem(StringView label, bool* open = nullptr, TabItemFlags flags = TabItemFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::BeginTabItem(converted.asPointer(), open, static_cast<ImGuiTabItemFlags>(flags));
    }

    /// @brief End current tab bar
    inline void endTabBar()
    {
        ::ImGui::EndTabBar();
    }

    /// @brief End current tab item
    inline void endTabItem()
    {
        ::ImGui::EndTabItem();
    }

    inline bool tabItemButton(StringView label, TabItemFlags flags = TabItemFlags::None)
    {
        auto converted = Internal::convertCodicons(label);
        return ::ImGui::TabItemButton(converted.asPointer(), static_cast<ImGuiTabItemFlags>(flags));
    }

    inline void setTabItemClosed(StringView tabOrDockedWindowLabel)
    {
        auto converted = Internal::convertCodicons(tabOrDockedWindowLabel);
        ::ImGui::SetTabItemClosed(converted.asPointer());
    }

#pragma endregion

#pragma region Utility Functions

    /// @brief Get unique ID from string
    /// @param id String identifier
    /// @return ImGui ID
    inline ImGuiID getID(StringView id)
    {
        return ::ImGui::GetID(id.asPointer());
    }

    /// @brief Get last item's rectangle in screen space
    inline ImVec2 getItemRectMin()
    {
        return ::ImGui::GetItemRectMin();
    }

    inline ImVec2 getItemRectMax()
    {
        return ::ImGui::GetItemRectMax();
    }

    inline ImVec2 getItemRectSize()
    {
        return ::ImGui::GetItemRectSize();
    }

    inline ImGuiID getItemID()
    {
        return ::ImGui::GetItemID();
    }

    /// @brief Convert color between float4 and U32
    inline ImU32 colorConvertFloat4ToU32(ImVec4 const& col)
    {
        return ::ImGui::ColorConvertFloat4ToU32(col);
    }

    inline ImVec4 colorConvertU32ToFloat4(ImU32 in)
    {
        return ::ImGui::ColorConvertU32ToFloat4(in);
    }

    /// @brief Push string ID onto ID stack
    /// @param id String identifier
    inline void pushID(StringView id)
    {
        ::ImGui::PushID(id.asPointer());
    }

    /// @brief Push integer ID onto ID stack
    /// @param id Integer identifier
    inline void pushID(int id)
    {
        ::ImGui::PushID(id);
    }

    /// @brief Push pointer ID onto ID stack
    /// @param id Pointer identifier
    inline void pushID(void* id)
    {
        ::ImGui::PushID(id);
    }

    /// @brief Pop ID from ID stack
    inline void popID()
    {
        ::ImGui::PopID();
    }

    /// @brief Calculate the size of text when rendered
    /// @param text Text to measure
    /// @param hideTextAfterDoubleHash If true, hide text after ## marker
    /// @param wrapWidth Text wrapping width (-1.0f to disable)
    /// @return Size of the text in pixels
    inline ImVec2 measureText(StringView text, bool hideTextAfterDoubleHash = true, float wrapWidth = -1.0f)
    {
        auto converted = Internal::convertCodicons(text);
        return ::ImGui::CalcTextSize(converted.asPointer(), nullptr, hideTextAfterDoubleHash, wrapWidth);
    }

#pragma endregion

#pragma region Viewport and DockSpace

    inline ImGuiViewport* getMainViewport()
    {
        return ::ImGui::GetMainViewport();
    }

    inline ImGuiViewport* getWindowViewport()
    {
        return ::ImGui::GetWindowViewport();
    }

    inline ImGuiID dockSpace(ImGuiID id, ImVec2 const& size = ImVec2(0, 0), DockNodeFlags flags = DockNodeFlags::None, ImGuiWindowClass* windowClass = nullptr)
    {
        return ::ImGui::DockSpace(id, size, static_cast<ImGuiDockNodeFlags>(flags), windowClass);
    }

    inline ImGuiID dockSpaceOverViewport(ImGuiID dockspaceId, ImGuiViewport const* viewport, DockNodeFlags flags = DockNodeFlags::None, ImGuiWindowClass const* windowClass = nullptr)
    {
        return ::ImGui::DockSpaceOverViewport(dockspaceId, viewport, static_cast<ImGuiDockNodeFlags>(flags), windowClass);
    }

    inline ImGuiID getWindowDockID()
    {
        return ::ImGui::GetWindowDockID();
    }

    inline bool isWindowDocked()
    {
        return ::ImGui::IsWindowDocked();
    }

#pragma endregion

#pragma region Scrolling

    inline void setScrollHereY(float centerYRatio = 0.5f)
    {
        ::ImGui::SetScrollHereY(centerYRatio);
    }

    inline void setScrollFromPosY(float localY, float centerYRatio = 0.5f)
    {
        ::ImGui::SetScrollFromPosY(localY, centerYRatio);
    }

    inline void setScrollY(float scrollY)
    {
        ::ImGui::SetScrollY(scrollY);
    }

    inline float getScrollY()
    {
        return ::ImGui::GetScrollY();
    }

    inline float getScrollMaxY()
    {
        return ::ImGui::GetScrollMaxY();
    }

    inline void setScrollX(float scrollX)
    {
        ::ImGui::SetScrollX(scrollX);
    }

    inline float getScrollX()
    {
        return ::ImGui::GetScrollX();
    }

    inline float getScrollMaxX()
    {
        return ::ImGui::GetScrollMaxX();
    }

#pragma endregion

#pragma region Mouse Cursor

    inline void setMouseCursor(MouseCursor cursor)
    {
        ::ImGui::SetMouseCursor(static_cast<ImGuiMouseCursor>(cursor));
    }

    inline MouseCursor getMouseCursor()
    {
        return static_cast<MouseCursor>(::ImGui::GetMouseCursor());
    }

#pragma endregion

#pragma region DockBuilder

    inline void dockBuilderDockWindow(StringView windowName, ImGuiID nodeId)
    {
        auto converted = Internal::convertCodicons(windowName);
        ::ImGui::DockBuilderDockWindow(converted.asPointer(), nodeId);
    }

    inline ImGuiDockNode* dockBuilderGetNode(ImGuiID nodeId)
    {
        return ::ImGui::DockBuilderGetNode(nodeId);
    }

    inline ImGuiDockNode* dockBuilderGetCentralNode(ImGuiID nodeId)
    {
        ImGuiDockNode* node = dockBuilderGetNode(nodeId);
        if (node == nullptr)
        {
            return nullptr;
        }
        return ::ImGui::DockNodeGetRootNode(node)->CentralNode;
    }

    inline ImGuiID dockBuilderAddNode(ImGuiID nodeId = 0, DockNodeFlags flags = DockNodeFlags::None)
    {
        return ::ImGui::DockBuilderAddNode(nodeId, static_cast<ImGuiDockNodeFlags>(flags));
    }

    inline void dockBuilderRemoveNode(ImGuiID nodeId)
    {
        ::ImGui::DockBuilderRemoveNode(nodeId);
    }

    inline void dockBuilderRemoveNodeDockedWindows(ImGuiID nodeId, bool clearSettingsRefs = true)
    {
        ::ImGui::DockBuilderRemoveNodeDockedWindows(nodeId, clearSettingsRefs);
    }

    inline void dockBuilderRemoveNodeChildNodes(ImGuiID nodeId)
    {
        ::ImGui::DockBuilderRemoveNodeChildNodes(nodeId);
    }

    inline void dockBuilderSetNodePos(ImGuiID nodeId, ImVec2 pos)
    {
        ::ImGui::DockBuilderSetNodePos(nodeId, pos);
    }

    inline void dockBuilderSetNodeSize(ImGuiID nodeId, ImVec2 size)
    {
        ::ImGui::DockBuilderSetNodeSize(nodeId, size);
    }

    inline ImGuiID dockBuilderSplitNode(ImGuiID nodeId, Dir splitDir, float sizeRatioForNodeAtDir, ImGuiID* outIdAtDir, ImGuiID* outIdAtOppositeDir)
    {
        return ::ImGui::DockBuilderSplitNode(nodeId, static_cast<ImGuiDir>(splitDir), sizeRatioForNodeAtDir, outIdAtDir, outIdAtOppositeDir);
    }

    inline void dockBuilderCopyDockSpace(ImGuiID srcDockspaceId, ImGuiID dstDockspaceId, ImVector<char const*>* inWindowRemapPairs)
    {
        ::ImGui::DockBuilderCopyDockSpace(srcDockspaceId, dstDockspaceId, inWindowRemapPairs);
    }

    inline void dockBuilderCopyNode(ImGuiID srcNodeId, ImGuiID dstNodeId, ImVector<ImGuiID>* outNodeRemapPairs)
    {
        ::ImGui::DockBuilderCopyNode(srcNodeId, dstNodeId, outNodeRemapPairs);
    }

    inline void dockBuilderCopyWindowSettings(StringView srcName, StringView dstName)
    {
        auto src = Internal::convertCodicons(srcName);
        auto dst = Internal::convertCodicons(dstName);
        ::ImGui::DockBuilderCopyWindowSettings(src.asPointer(), dst.asPointer());
    }

    inline void dockBuilderFinish(ImGuiID nodeId)
    {
        ::ImGui::DockBuilderFinish(nodeId);
    }

#pragma endregion

    inline ImVec4 getStyleColorVec4(ImGuiStyle const& style, Color color)
    {
        return style.Colors[static_cast<int>(color)];
    }

    inline ImU32 getStyleColorU32(ImGuiStyle const& style, Color color)
    {
        return ImGui::getColorU32(style.Colors[static_cast<int>(color)]);
    }

    inline ImU32 getStyleColorU32(Color color)
    {
        return ImGui::getColorU32(::ImGui::GetStyle().Colors[static_cast<int>(color)]);
    }
}
