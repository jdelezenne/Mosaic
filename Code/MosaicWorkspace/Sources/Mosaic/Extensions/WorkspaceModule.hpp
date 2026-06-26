#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Extensions/Module.hpp"
#include "Mosaic/Services/NavigationService.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

namespace Mosaic::UI
{
    class MainWindow;
    class LayoutManagerService;
    class LayoutManagerDialog;
}

namespace Mosaic
{
    
    class WorkspaceModule final : public Module
    {
    private:
        UI::MainWindow* mainWindow = nullptr;

        HashSet<String> dynamicViewCommands;      // Track commands we've created
        HashSet<String> dynamicMenuItems;         // Track menu items we've created
        HashSet<String> dynamicWindowCommands;    // Track window commands we've created
        HashSet<String> dynamicWindowMenuItems;   // Track window menu items we've created
        CallbackHandle viewClosedCallbackHandle;  // Track our view closed callback

        // Layout management
        std::unique_ptr<UI::LayoutManagerService> layoutManagerService;
        std::unique_ptr<UI::LayoutManagerDialog> layoutManagerDialog;

    public:
        explicit WorkspaceModule(UI::MainWindow* mainWindow);
        ~WorkspaceModule() override;

        bool initialize() override;
        void finalize() override;

        void initializeSettings();
        void initializeCommands();

        // Generate command ID for a tool view
        String generateViewCommandId(String const& viewId) const;

        // Generate menu item ID for a tool view
        String generateMenuItemId(String const& viewId) const;

        // Generate command ID for an open window/view
        String generateWindowCommandId(String const& viewId) const;

        // Generate menu item ID for an open window/view
        String generateWindowMenuItemId(String const& viewId) const;

        // Handle view registration/unregistration
        void onToolViewRegistered(UI::ToolViewInfo const& viewInfo);
        void onToolViewUnregistered(String const& viewId);

        // Handle view opened/closed for windows menu
        void onViewOpened(String const& viewId);
        void onViewClosed(String const& viewId);

        // Layout management methods
        void showLayoutManagerDialog();
        void saveCurrentLayoutDialog();
    };
}
