#pragma once

#include "Mosaic/Core/CallbackManager.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NavigationService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/AboutDialog.hpp"
#include "Mosaic/UI/CommandPalette.hpp"
#include "Mosaic/UI/FontService.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/MenuService.hpp"
#include "Mosaic/UI/NotificationPanel.hpp"
#include "Mosaic/UI/QuitConfirmationDialog.hpp"
#include "Mosaic/UI/SplashWindow.hpp"
#include "Mosaic/UI/ToolBarService.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic
{
    class Application;
    class CoreModule;
    class WorkspaceModule;
    struct CachedImage;
}

namespace Mosaic::UI
{
    class View;
    class DocumentView;
    class WindowService;
    struct ViewTypeInfo;
    enum class ViewCategory;
}

namespace Mosaic::UI
{

    class MainWindow
    {
        friend class ::Mosaic::WorkspaceModule;

    private:
        // Services
        ViewService* viewService = nullptr;
        WindowService* windowService = nullptr;
        FontService* fontService = nullptr;
        NotificationService* notificationService = nullptr;
        NavigationService* navigationService = nullptr;

        CommandService* commandService = nullptr;
        KeybindingService* keybindingService = nullptr;
        MenuService* menuService = nullptr;
        ToolBarService* toolBarService = nullptr;

        // Callback handles
        CallbackHandle navigationCallbackHandle = INVALID_CALLBACK_HANDLE;
        CallbackHandle extDirChangedCallbackHandle = INVALID_CALLBACK_HANDLE;

        // Service references
        SystemService* systemService = nullptr;
        SettingsService* settingsService = nullptr;
        ExtensionService* extensionService = nullptr;

        // Built-in module
        std::unique_ptr<CoreModule> coreModule;
        std::unique_ptr<WorkspaceModule> workspaceModule;

        // Window management
        GLFWwindow* window = nullptr;
        int windowWidth = 1200;
        int windowHeight = 800;
        int windowPositionX = 0;
        int windowPositionY = 0;
        bool isFullScreen = false;

        // UI state
        bool showSplashWindow = true;
        bool initializationComplete = false;
        bool splashMode = true;

        bool showAboutDialog = false;
        bool showQuitConfirmationDialog = false;

        struct WindowParameters
        {
            int width = 1280;
            int height = 800;
            int x = 0;
            int y = 0;
            bool decorated = true;
            bool resizable = true;
        } windowParameters;

        // Docking
        bool dockingInitialized = false;
        ImGuiID dockSpaceID = 0;

        // Command palette
        std::unique_ptr<CommandPalette> commandPalette;

        // Fonts
        ImFont* defaultFont = nullptr;
        ImFont* monospaceFont = nullptr;

        // Images
        std::unique_ptr<ImageCache> imageCache;
        CachedImage const* appIcon = nullptr;

        // Dialogs
        std::unique_ptr<SplashWindow> splashWindow;
        std::unique_ptr<AboutDialog> aboutDialog;
        std::unique_ptr<QuitConfirmationDialog> quitConfirmationDialog;

        // Notifications
        std::unique_ptr<UI::NotificationPanel> notificationPanel;
        std::unique_ptr<UI::NotificationStatusIndicator> notificationIndicator;

    public:
        MainWindow();
        virtual ~MainWindow();

        // Window lifecycle
        bool initialize1();
        bool initialize2();
        void finalize();

        // Ready callback - called when application is fully ready
        bool callOnInitialized();  // Public interface to call protected virtual method

        // Main loop
        void run();
        void processInput();
        void update();
        void render();

        void show();
        void hide();
        bool isVisible() const;

        bool shouldClose() const;

        /// @brief Initialize the built-in workspace module
        void initializeBuiltinModule();

        // Navigation
        void onNavigateToPath(String const& path);
        bool onCanNavigateBack() const;
        bool onCanNavigateForward() const;
        void onNavigateBack();
        void onNavigateForward();

        // Notifications
        void onNotificationPanelOpen();
        void onNotificationPanelClose();

        // Layout
        void onLayoutReset();

        // Splash window
        void updateSplashProgress(float progress, String const& status);
        void transitionFromSplashToMainWindow();
        void closeSplashWindow();

        ImageCache* getImageCache() const
        {
            return imageCache.get();
        }

        UI::NotificationPanel* getNotificationPanel() const
        {
            return notificationPanel.get();
        }

        UI::NotificationStatusIndicator* getNotificationIndicator() const
        {
            return notificationIndicator.get();
        }

    protected:
        virtual bool onInitializing()
        {
            return true;
        }

        virtual bool onInitialized()
        {
            return true;
        }

        virtual void onUpdate()
        {
        }

        virtual bool onRenderMenuBar()
        {
            return false;
        }

        virtual bool onRenderToolBar()
        {
            return false;
        }

        virtual bool onRenderStatusBar()
        {
            return false;
        }

        virtual void onRenderTitleBarLeft();
        virtual void onRenderTitleBarCenter();
        virtual void onRenderTitleBarRight();

        void renderAppIcon();

        // Helpers
        bool menuItemFor(String const& commandId, bool selected = false, bool enabled = true);
        bool toolBarButtonForIcon(String const& commandId, ImVec2 const& size = ImVec2(0, 0));
        bool toolBarButtonForText(String const& commandId, ImVec2 const& size = ImVec2(0, 0));

        void onOpenCommandPalette();

        // Views
        void onViewCreated(String const& viewId);
        bool onViewClosed(String const& viewId);
        void onViewFocused(String const& viewId);

    private:
        // Initialization
        bool initializeSplashWindow();
        bool initializeWindow();
        bool initializeImGui();
        bool initializeFonts();

        // Services
        bool initializeExtensionService();
        bool initializeViewService();
        bool initializeNavigationService();
        bool initializeNotificationService();

        void registerKeybindingsSetting();

        // Input
        void onKeyPressed(int key, int mods);
        static int primaryModifierMask();
        static char const* primaryModifierLabel();

        // UI - Fixed heights for simplified layout
        static constexpr float MENU_BAR_HEIGHT = 26.0f;
        static constexpr float TOOL_BAR_HEIGHT = 32.0f;
        static constexpr float STATUS_BAR_HEIGHT = 24.0f;

        void setupDocking();
        void renderContent();
        void renderToolbar();
        void renderStatusBar();

        void applySettings();

        // Views
        View* getActiveDocumentView() const;

#ifdef __APPLE__
        void restoreFocusAfterDialog();
#endif

        // Finalize
        void finalizeImGui();
        void finalizeWindow();

        // GLFW callbacks
        static void glfwErrorCallback(int error, char const* description);
        static void glfwKeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void glfwWindowSizeCallback(GLFWwindow* window, int width, int height);
        static void glfwDropCallback(GLFWwindow* window, int count, char const** paths);
        static void glfwWindowCloseCallback(GLFWwindow* window);
        static void glfwWindowMaximizeCallback(GLFWwindow* window, int maximized);

        void handleDroppedFiles(Vector<String> const& files);

        // Commands
        void onApplicationExit();
        void onApplicationAbout();
        void onShowSettings();
        void onShowKeybindings();

        // Virtual methods for executable targets to provide build information
        virtual BuildInfoData getBuildInfo() const;
        virtual ExternalLibrariesData getExternalLibrariesData() const;

        void onEditCopy();
        void onEditPaste();
        void onEditSelectAll();
        void onEditInvertSelection();

        void onViewRefresh();
    };
}
