#pragma once

#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ImGui.hpp"


namespace Mosaic::UI
{
    class LocalDockspace final
    {
    private:
        ImGuiID dockspaceId = 0;
        ImGuiID centerDockId = 0;
        ImGuiID rightDockId = 0;
        ImGuiID leftDockId = 0;
        ImGuiID topDockId = 0;
        ImGuiID bottomDockId = 0;
        ImGuiWindowClass windowClass{};
        bool windowClassInitialized = false;
        bool initialized = false;
        String uniqueKey;
        HashSet<String> dockedOnce;

    public:
        explicit LocalDockspace(String key)
            : uniqueKey(std::move(key))
        {
        }

        ImGuiID getDockspaceId() const;
        ImGuiID getCenterDockId() const;
        ImGuiID getRightDockId() const;
        ImGuiID getLeftDockId() const;
        ImGuiID getTopDockId() const;
        ImGuiID getBottomDockId() const;
        ImGuiWindowClass* getWindowClass();

        void beginChildHost(char const* childName, ImVec2 size = ImVec2(0, 0));

        void endChildHost();

        void ensureInitialized();

        void dockSpace();

        void ensureInLocalDock(String const& windowName, ImGuiID preferredId = 0);
    };
}
