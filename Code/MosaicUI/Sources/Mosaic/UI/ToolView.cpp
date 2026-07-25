#include "Mosaic/UI/ToolView.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic::UI
{
    void ToolView::enableLocalDockspace(bool enable)
    {
        localDockspaceEnabled = enable;
        if (enable && !localDock)
        {
            localDock = Mosaic::makeUnique<LocalDockspace>(getId());
        }
    }

    void ToolView::registerLocalPanel(LocalPanelDefinition def)
    {
        if (!localDockspaceEnabled)
        {
            localDockspaceEnabled = true;
            if (!localDock)
            {
                localDock = Mosaic::makeUnique<LocalDockspace>(getId());
            }
        }

        if (!panelVisibility.contains(def.id))
        {
            panelVisibility[def.id] = def.visibleByDefault;
        }
        localPanels.appendMake(std::move(def));
    }

    void ToolView::setLocalPanelVisible(String const& id, bool visible)
    {
        panelVisibility[id] = visible;
    }

    void ToolView::setLocalPanelTogglable(String const& id, bool togglable)
    {
        for (auto& panel : localPanels)
        {
            if (panel.id == id)
            {
                panel.togglable = togglable;
                break;
            }
        }
    }

    void ToolView::renderLocalViewsButton(char const* popupId)
    {
        if (!localDockspaceEnabled)
        {
            return;
        }
        localViewsDropdownButton.render(
            popupId,
            []() -> bool
            {
                return ImGui::button("👁 Views");
            },
            [this]()
            {
                for (auto const& p : localPanels)
                {
                    if (!p.togglable)
                    {
                        continue;
                    }
                    String const label = p.icon.isEmpty() ? p.title : (p.icon + String(" ") + p.title);
                    bool& vis = panelVisibility[p.id];
                    ImGui::menuItem(label, "", &vis);
                }
            });
    }

    void ToolView::renderLocalDockspaceAndPanels()
    {
        renderLocalDockspaceAndPanelsInternal(ImVec2(0, 0));
    }

    void ToolView::renderLocalDockspaceAndPanels(ImVec2 const& size)
    {
        renderLocalDockspaceAndPanelsInternal(size);
    }

    void ToolView::renderLocalDockspaceAndPanelsInternal(ImVec2 const& size)
    {
        if (!localDockspaceEnabled)
        {
            return;
        }

        if (!localDock)
        {
            localDock = Mosaic::makeUnique<LocalDockspace>(getId());
        }

        localDock->beginChildHost("LocalDockHost", size);
        localDock->ensureInitialized();
        ImGui::setNextWindowClass(localDock->getWindowClass());
        localDock->dockSpace();

        auto panelDockToImGuiId = [this](DockPosition pos) -> ImGuiID
        {
            switch (pos)
            {
                case DockPosition::Left:
                    return localDock->getLeftDockId();
                    
                case DockPosition::Right:
                    return localDock->getRightDockId();
                    
                case DockPosition::Top:
                    return localDock->getTopDockId();
                    
                case DockPosition::Bottom:
                    return localDock->getBottomDockId();
                    
                case DockPosition::Center:
                    return localDock->getCenterDockId();
                    
                default:
                    MOSAIC_UNREACHABLE("UI");
                    return localDock->getCenterDockId();
            }
        };

        {
            ImGuiID const sideNodes[] = {
                localDock->getLeftDockId(),
                localDock->getRightDockId(),
                localDock->getTopDockId(),
                localDock->getBottomDockId(),
            };

            for (ImGuiID nid : sideNodes)
            {
                if (ImGuiDockNode* node = ImGui::DockBuilderGetNode(nid))
                {
                    node->LocalFlags &= ~ImGuiDockNodeFlags_AutoHideTabBar;
                }
            }
        }

        if (ImGuiDockNode* centerNode = ImGui::DockBuilderGetNode(localDock->getCenterDockId()))
        {
            centerNode->LocalFlags |= ImGuiDockNodeFlags_AutoHideTabBar;
        }

        for (auto const& p : localPanels)
        {
            bool isVisible = panelVisibility.contains(p.id) ? panelVisibility[p.id] : true;
            if (!isVisible)
            {
                continue;
            }

            String const windowTitle = p.icon.isEmpty() ? p.title : (p.icon + String(" ") + p.title);
            String const windowName = windowTitle + "###" + getId() + "@@@" + p.id;
            localDock->ensureInLocalDock(windowName, panelDockToImGuiId(p.preferredDock));
        }

        ImGui::DockBuilderFinish(localDock->getDockspaceId());

        for (auto const& p : localPanels)
        {
            bool isVisible = panelVisibility.contains(p.id) ? panelVisibility[p.id] : true;
            if (!isVisible)
            {
                continue;
            }

            String const windowTitle = p.icon.isEmpty() ? p.title : (p.icon + String(" ") + p.title);
            String const windowName = windowTitle + "###" + getId() + "@@@" + p.id;
            ImGui::setNextWindowClass(localDock->getWindowClass());
            ImGui::setNextWindowDockID(panelDockToImGuiId(p.preferredDock), ImGui::Cond::Appearing);
            ImGui::WindowFlags windowFlags = ImGui::WindowFlags::NoCollapse;
            bool* pOpen = p.togglable ? &panelVisibility[p.id] : nullptr;
            if (ImGui::begin(windowName, pOpen, windowFlags))
            {
                if (p.renderer)
                {
                    p.renderer();
                }
            }
            ImGui::end();
        }

        localDock->endChildHost();
    }
}
