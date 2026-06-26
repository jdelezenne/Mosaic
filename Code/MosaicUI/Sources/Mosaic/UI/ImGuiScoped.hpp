#pragma once

#include "Mosaic/UI/ImGuiFunctions.hpp"

#include <string_view>

namespace ImGui
{
    /// @brief Scope for ImGui ID stack
    struct WithId final
    {
    public:
        explicit WithId(int id)
        {
            pushID(id);
        }

        explicit WithId(std::string_view id)
        {
            pushID(id);
        }

        ~WithId()
        {
            popID();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithId)
    };

    /// @brief Scope for current font
    struct WithFont final
    {
    public:
        explicit WithFont(ImFont* font)
        {
            pushFont(font);
        }

        ~WithFont()
        {
            popFont();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithFont)
    };

    /// @brief Scope for windows
    struct WithWindow final
    {
        bool open = false;

    public:
        WithWindow(std::string_view name, bool* open = nullptr, WindowFlags flags = WindowFlags::None)
        {
            this->open = begin(name, open, flags);
        }

        ~WithWindow()
        {
            end();
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithWindow)
    };

    /// @brief Scope for child windows
    struct WithChild final
    {
        bool open = false;

    public:
        WithChild(std::string_view id, ImVec2 const& size = ImVec2(0, 0), ChildFlags childFlags = ChildFlags::None, WindowFlags windowFlags = WindowFlags::None)
        {
            open = beginChild(id, size, childFlags, windowFlags);
        }

        WithChild(ImGuiID id, ImVec2 const& size = ImVec2(0, 0), ChildFlags childFlags = ChildFlags::None, WindowFlags windowFlags = WindowFlags::None)
        {
            open = beginChild(id, size, childFlags, windowFlags);
        }

        ~WithChild()
        {
            endChild();
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithChild)
    };

    /// @brief Scope for tooltips
    struct WithTooltip final
    {
        bool open = false;

    public:
        WithTooltip()
        {
            open = beginTooltip();
        }

        ~WithTooltip()
        {
            if (open)
            {
                endTooltip();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithTooltip)
    };

    /// @brief Scope for groups
    struct WithGroup final
    {
    public:
        WithGroup()
        {
            beginGroup();
        }

        ~WithGroup()
        {
            endGroup();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithGroup)
    };

    // MenuBar scopes
    /// @brief Scope for menu bars
    struct WithMenuBar final
    {
        bool open = false;

    public:
        WithMenuBar()
        {
            open = beginMenuBar();
        }

        ~WithMenuBar()
        {
            if (open)
            {
                endMenuBar();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithMenuBar)
    };

    /// @brief Scope for the main menu bar
    struct WithMainMenuBar final
    {
        bool open = false;

    public:
        WithMainMenuBar()
        {
            open = beginMainMenuBar();
        }

        ~WithMainMenuBar()
        {
            if (open)
            {
                endMainMenuBar();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithMainMenuBar)
    };

    /// @brief Scope for menus
    struct WithMenu final
    {
        bool open = false;

    public:
        WithMenu(std::string_view label, bool enabled = true)
        {
            open = beginMenu(label, enabled);
        }

        ~WithMenu()
        {
            if (open)
            {
                endMenu();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithMenu)
    };

    // Tab scopes
    /// @brief Scope for tab bars
    struct WithTabBar final
    {
        bool open = false;

    public:
        WithTabBar(std::string_view label, TabBarFlags flags = TabBarFlags::None)
        {
            open = beginTabBar(label, flags);
        }

        ~WithTabBar()
        {
            if (open)
            {
                endTabBar();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithTabBar)
    };

    /// @brief Scope for tab items
    struct WithTabItem final
    {
        bool open = false;

    public:
        WithTabItem(std::string_view label, bool* openPtr = nullptr, TabItemFlags flags = TabItemFlags::None)
        {
            open = beginTabItem(label, openPtr, flags);
        }

        ~WithTabItem()
        {
            if (open)
            {
                endTabItem();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithTabItem)
    };

    // Combo scope
    /// @brief Scope for combo boxes
    struct WithCombo final
    {
        bool open = false;

    public:
        WithCombo(std::string_view label, std::string_view previewValue, ComboFlags flags = ComboFlags::None)
        {
            open = beginCombo(label, previewValue, flags);
        }
        explicit WithCombo(std::string_view label, ComboFlags flags = ComboFlags::None)
        {
            open = beginCombo(label, flags);
        }

        ~WithCombo()
        {
            if (open)
            {
                endCombo();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithCombo)
    };

    // Popup scopes
    /// @brief Scope for popups
    struct WithPopup final
    {
        bool open = false;

    public:
        WithPopup(std::string_view name, WindowFlags flags = WindowFlags::None)
        {
            open = beginPopup(name, flags);
        }

        ~WithPopup()
        {
            if (open)
            {
                endPopup();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithPopup)
    };

    /// @brief Scope for modal popups
    struct WithPopupModal final
    {
        bool open = false;

    public:
        WithPopupModal(std::string_view name, bool* pOpen = nullptr, WindowFlags flags = WindowFlags::None)
        {
            open = beginPopupModal(name, pOpen, flags);
        }

        ~WithPopupModal()
        {
            if (open)
            {
                endPopup();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithPopupModal)
    };

    /// @brief Scope for context popup of the last item
    struct WithPopupContextItem final
    {
        bool open = false;

    public:
        explicit WithPopupContextItem(std::string_view strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
        {
            open = beginPopupContextItem(strId, popupFlags);
        }

        ~WithPopupContextItem()
        {
            if (open)
            {
                endPopup();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithPopupContextItem)
    };

    /// @brief Scope for context popup of current window
    struct WithPopupContextWindow final
    {
        bool open = false;

    public:
        explicit WithPopupContextWindow(std::string_view strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
        {
            open = beginPopupContextWindow(strId, popupFlags);
        }

        ~WithPopupContextWindow()
        {
            if (open)
            {
                endPopup();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithPopupContextWindow)
    };

    /// @brief Scope for context popup when clicking void area
    struct WithPopupContextVoid final
    {
        bool open = false;

    public:
        explicit WithPopupContextVoid(std::string_view strId = {}, PopupFlags popupFlags = PopupFlags::MouseButtonRight)
        {
            open = beginPopupContextVoid(strId, popupFlags);
        }

        ~WithPopupContextVoid()
        {
            if (open)
            {
                endPopup();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithPopupContextVoid)
    };

    // Table scope
    /// @brief Scope for tables
    struct WithTable final
    {
        bool open = false;

    public:
        WithTable(std::string_view id, int columns, TableFlags flags = TableFlags::None, ImVec2 const& outerSize = ImVec2(0, 0), float innerWidth = 0.0f)
        {
            open = beginTable(id, columns, flags, outerSize, innerWidth);
        }

        ~WithTable()
        {
            if (open)
            {
                endTable();
            }
        }

        operator bool() const
        {
            return open;
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithTable)
    };

    // Style scopes
    /// @brief Scope for style colors
    struct WithStyleColor final
    {
        WithStyleColor(Color idx, ImU32 col)
        {
            pushStyleColor(idx, col);
        }

        WithStyleColor(Color idx, ImVec4 const& col)
        {
            pushStyleColor(idx, col);
        }

        ~WithStyleColor()
        {
            popStyleColor();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithStyleColor)
    };

    /// @brief Scope for style variables
    struct WithStyleVar final
    {
        bool isVec2 = false;

        WithStyleVar(StyleVar idx, float val)
        {
            pushStyleVar(idx, val);
        }

        WithStyleVar(StyleVar idx, ImVec2 const& val)
            : isVec2(true)
        {
            pushStyleVar(idx, val);
        }

        ~WithStyleVar()
        {
            popStyleVar();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithStyleVar)
    };

    /// @brief Scope for item width
    struct WithItemWidth final
    {
        explicit WithItemWidth(float width)
        {
            pushItemWidth(width);
        }

        ~WithItemWidth()
        {
            popItemWidth();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithItemWidth)
    };

    /// @brief Scope for text wrapping position
    struct WithTextWrapPos final
    {
    public:
        explicit WithTextWrapPos(float wrapPosX = 0.0f)
        {
            pushTextWrapPos(wrapPosX);
        }

        ~WithTextWrapPos()
        {
            popTextWrapPos();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithTextWrapPos)
    };

    /// @brief Scope for disabled blocks
    struct WithDisabled final
    {
        explicit WithDisabled(bool disabled = true)
        {
            beginDisabled(disabled);
        }

        ~WithDisabled()
        {
            endDisabled();
        }

        MOSAIC_NON_COPYABLE_NON_MOVABLE(WithDisabled)
    };
}
