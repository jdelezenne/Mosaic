#pragma once

#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/LocalDockspace.hpp"
#include "Mosaic/UI/View.hpp"

namespace Mosaic::UI
{
    /// @brief Callback to render a local panel's content
    using LocalPanelRenderer = std::function<void()>;

    /// @brief Definition of a local panel rendered inside a ToolView-managed dockspace
    struct LocalPanelDefinition final
    {
        String id;
        String title;
        String icon;
        DockPosition preferredDock = DockPosition::Right;
        bool togglable = true;
        bool visibleByDefault = false;
        LocalPanelRenderer renderer;
    };

    class ToolView : public View
    {
    private:
        bool localDockspaceEnabled = false;
        UniquePtr<LocalDockspace> localDock;
        Vector<LocalPanelDefinition> localPanels;
        HashMap<String, bool> panelVisibility;
        UI::DropdownButton localViewsDropdownButton;

    protected:
        ToolView(ViewLayoutFlags flags = ViewLayoutFlags::None)
            : View(ViewCategory::Tool, flags)
        {
        }

        virtual void renderMainContent()
        {
        }

        void enableLocalDockspace(bool enable = true);

        bool hasLocalDockspace() const
        {
            return localDockspaceEnabled;
        }

        void registerLocalPanel(LocalPanelDefinition def);

        void setLocalPanelVisible(String const& id, bool visible);

        void setLocalPanelTogglable(String const& id, bool togglable);

        void renderLocalViewsButton(char const* popupId = "LocalViewsPopup");

        void renderLocalDockspaceAndPanels();

        void renderLocalDockspaceAndPanels(ImVec2 const& size);

    private:
        void renderLocalDockspaceAndPanelsInternal(ImVec2 const& size);
    };
}
