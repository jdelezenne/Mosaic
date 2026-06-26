#include "Mosaic/UI/LocalDockspace.hpp"

namespace Mosaic::UI
{
    ImGuiID LocalDockspace::getDockspaceId() const
    {
        return dockspaceId;
    }

    ImGuiID LocalDockspace::getCenterDockId() const
    {
        return centerDockId;
    }

    ImGuiID LocalDockspace::getRightDockId() const
    {
        return rightDockId;
    }

    ImGuiID LocalDockspace::getLeftDockId() const
    {
        return leftDockId;
    }

    ImGuiID LocalDockspace::getTopDockId() const
    {
        return topDockId;
    }

    ImGuiID LocalDockspace::getBottomDockId() const
    {
        return bottomDockId;
    }

    ImGuiWindowClass* LocalDockspace::getWindowClass()
    {
        return &windowClass;
    }

    void LocalDockspace::beginChildHost(char const* childName, ImVec2 size)
    {
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));
        ImGui::beginChild(childName, size, ImGui::ChildFlags::None, ImGui::WindowFlags::NoMove | ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse);
        ImGui::popStyleVar();
    }

    void LocalDockspace::endChildHost()
    {
        ImGui::endChild();
    }

    void LocalDockspace::ensureInitialized()
    {
        if (!windowClassInitialized)
        {
            windowClass.ClassId = ImGui::getID((uniqueKey + ":WindowClass").asPointer());
            windowClass.DockingAllowUnclassed = false;
            windowClassInitialized = true;
        }

        if (!initialized)
        {
            dockspaceId = ImGui::getID((uniqueKey + ":DockSpace").asPointer());
            ImGuiDockNode* existing = ImGui::DockBuilderGetNode(dockspaceId);
            if (existing == nullptr)
            {
                ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_None);
                ImVec2 sz = ImGui::getContentSize();
                if (sz.x <= 0.0f || sz.y <= 0.0f)
                {
                    ImVec2 winSize = ImGui::GetWindowSize();

                    if (winSize.x > 0.0f && winSize.y > 0.0f)
                    {
                        sz = winSize;
                    }
                    else if (ImGuiViewport* vp = ImGui::GetMainViewport())
                    {
                        sz = vp->WorkSize;
                    }
                    else
                    {
                        sz = ImVec2(800.0f, 600.0f);
                    }
                }
                ImGui::DockBuilderSetNodeSize(dockspaceId, sz);

                ImGuiID remaining = dockspaceId;
                rightDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Right, 0.33f, nullptr, &remaining);
                leftDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Left, 0.20f, nullptr, &remaining);
                topDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Up, 0.20f, nullptr, &remaining);
                bottomDockId = ImGui::DockBuilderSplitNode(remaining, ImGuiDir_Down, 0.30f, nullptr, &remaining);
                centerDockId = remaining;

                ImGui::DockBuilderFinish(dockspaceId);
            }
            else
            {
                if (ImGuiDockNode* central = ImGui::DockBuilderGetCentralNode(dockspaceId))
                {
                    centerDockId = central->ID;
                }
            }
            initialized = true;
        }
    }

    void LocalDockspace::dockSpace()
    {
        ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
        bool allowDockSpace = true;
        if (node != nullptr)
        {
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (node->LastFrameActive == g->FrameCount)
            {
                allowDockSpace = false;
            }
        }

        if (allowDockSpace)
        {
            ImGui::DockSpace(dockspaceId, ImVec2(0, 0), ImGuiDockNodeFlags_None, &windowClass);
        }
    }

    void LocalDockspace::ensureInLocalDock(String const& windowName, ImGuiID preferredId)
    {
        ImGuiWindow* w = ImGui::findWindowByName(windowName.asPointer());
        if (dockedOnce.find(windowName) != dockedOnce.end())
        {
            return;
        }

        if (ImGuiContext* g = ImGui::GetCurrentContext())
        {
            if (g->MovingWindow == w)
            {
                return;
            }
        }
        ImGuiID targetId = dockspaceId;
        ImGuiDockNode* targetNode = nullptr;
        if (preferredId != 0)
        {
            if (ImGuiDockNode* pref = ImGui::DockBuilderGetNode(preferredId))
            {
                ImGuiDockNode* m = pref;
                bool sameTree = false;
                while (m != nullptr)
                {
                    if (m->ID == dockspaceId)
                    {
                        sameTree = true;
                        break;
                    }
                    m = m->ParentNode;
                }
                if (sameTree)
                {
                    targetId = preferredId;
                }
            }
        }
        targetNode = ImGui::DockBuilderGetNode(targetId);
        if (targetNode == nullptr)
        {
            return;
        }

        if (w == nullptr)
        {
            ImGui::DockBuilderDockWindow(windowName.asPointer(), targetId);
            dockedOnce.insert(windowName);
            return;
        }

        if (w->DockNode == nullptr)
        {
            ImGuiContext* g = ImGui::GetCurrentContext();
            if (g != nullptr && g->MovingWindow == w)
            {
                return;
            }
            ImGui::DockBuilderDockWindow(windowName.asPointer(), targetId);
            return;
        }
        ImGuiDockNode* n = w->DockNode;
        while (n != nullptr)
        {
            if (n->ID == dockspaceId)
            {
                dockedOnce.insert(windowName);
                return;
            }
            n = n->ParentNode;
        }

        ImGui::DockBuilderDockWindow(windowName.asPointer(), targetId);
        dockedOnce.insert(windowName);
    }
}
