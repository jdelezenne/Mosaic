#pragma once

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Services/NavigationService.hpp"
#include "Mosaic/Services/SettingsService.hpp"
// #include "Mosaic/Providers/ArchiveProvider.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/Storage/FileInfo.hpp"
#include "Mosaic/UI/AboutDialog.hpp"
#include "Mosaic/UI/CommandPalette.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/FontService.hpp"
#include "Mosaic/UI/ImageCache.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/NotificationPanel.hpp"
#include "Mosaic/UI/QuitConfirmationDialog.hpp"
#include "Mosaic/UI/SplashWindow.hpp"
#include "Mosaic/UI/View.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <map>

#ifdef MOSAIC_DEBUG_TESTS
#include "Mosaic/Tests/TestManager.hpp"
#endif

namespace Mosaic
{
    class FilesView;
    class View;
    class DocumentView;
    struct CachedImage;
    struct ViewTypeInfo;
    struct CommandInfo;
    enum class ViewCategory;
}

namespace Mosaic::UI
{

    struct MainWindowSettings final
    {
        bool showMenuBar = true;
        bool showToolBar = true;
        bool showStatusBar = true;
        bool showTitleBar = true;
        bool showSplashWindow = true;
        bool confirmOnQuit = true;
        bool showAllFilesInDialog = true; // Default to "All Files" in file dialogs
        DockingLayout dockingLayout;
    };

    class MainWindow final
    {
    private:
        // Cached service references
        SystemService* systemService = nullptr;
        SettingsService* settingsService = nullptr;
        ExtensionService* extensionService = nullptr;
        MarketplaceService* marketplaceService = nullptr;

        ViewService* viewService = nullptr;
        KeybindingService* keybindings = nullptr;
        FontService* fontService = nullptr;
        NavigationService* navigationService = nullptr;
        NotificationService* notificationService = nullptr;

        // Window management
        GLFWwindow* window = nullptr;
        GLFWwindow* splashGLFWWindow = nullptr;
        int windowPositionX = 0;
        int windowPositionY = 0;
        int windowWidth = 1200;
        int windowHeight = 800;
        bool isFullscreen = false;

        // Application state
        MainWindowSettings settings;
        String defaultPath;

        // UI state
        bool showAboutDialog = false;
        bool showSettingsDialog = false;
        bool showQuitConfirmationDialog = false;

        bool showSplashWindow = true;
        bool initializationComplete = false;
        bool splashMode = true;

        // Store original window properties for restoration
        struct WindowParameters
        {
            int width = 1280;
            int height = 800;
            int x = 0;
            int y = 0;
            bool decorated = true;
            bool resizable = true;
        } windowParameters;

        // Command palette
        std::unique_ptr<CommandPalette> commandPalette;

        // Docking
        bool dockingInitialized = false;
        ImGuiID dockSpaceID = 0;

        // Fonts
        ImFont* defaultFont = nullptr;
        ImFont* monoFont = nullptr;

        // Shared app resources
        std::unique_ptr<ImageCache> imageCache;

        // App icon for menu bar
        CachedImage const* appIcon = nullptr;

        // Dialogs
        std::unique_ptr<AboutDialog> aboutDialog;
        std::unique_ptr<QuitConfirmationDialog> quitConfirmationDialog;
        std::unique_ptr<SplashWindow> splashWindow;

        // Notification system
        std::unique_ptr<UI::NotificationPanel> notificationPanel;
        std::unique_ptr<UI::NotificationStatusIndicator> notificationIndicator;

        // File selection tracking for "Show in Enclosing Folder"
        std::map<String, String> pendingFileSelections; // parentPath -> targetFileName

#ifdef MOSAIC_DEBUG_TESTS
        // Test manager for debugging and development testing
        std::unique_ptr<Tests::TestManager> testManager;
#endif

    public:
        MainWindow(bool enableSplashWindow = true);
        ~MainWindow();

        // Access to cached services
        ViewService* getViewService() const
        {
            return viewService;
        }

        KeybindingService* getKeybindingService() const
        {
            return keybindings;
        }

        NavigationService* getNavigationService() const
        {
            return navigationService;
        }

        // Window lifecycle
        bool initialize1();
        bool initialize2();
        void finalize();
        void run();
        void show();
        void hide();
        bool isVisible() const;
        bool shouldClose() const;

        void registerSettings();
        void loadSettings();
        void saveSettings();
        void registerBuiltinProviders();

        // File operations
        void openPath(String const& path);

        // View operations
        String createView(String const& viewTypeId);
        String createDocumentView(String const& path);
        void closeCurrentView();
        void closeAllViews();
        void toggleView(String const& viewTypeId);
        void showView(String const& viewTypeId);
        void showView(String const& viewTypeId, String const& context);
        void showViewWithContext(String const& viewTypeId, String const& context);

        // Navigation
        void navigateToPath(String const& path);
        bool canNavigateBack() const;
        bool canNavigateForward() const;
        void navigateBack();
        void navigateForward();

        // Main loop
        void processInput();
        void update();
        void render();

        // Notification panel management (public for TestManager)
        void openNotificationPanel();
        void closeNotificationPanel();

        // Layout
        void toggleFullscreen();
        void resetLayout();

        // Splash window
        void updateSplashProgress(float progress, String const& status);
        void transitionFromSplashToMainWindow();
        void closeSplashWindow();

        // Dialog management
        void showAbout();
        void showSettings();
        void showQuitConfirmation();

        // Shared resource access
        ImageCache* getImageCache() const
        {
            return imageCache.get();
        }

    private:
        // Initialization
        bool initializeSplashWindow();
        bool initializeWindow();
        bool initializeImGui();
        bool initializeFonts();
        bool initializeExtensionService();
        bool initializeViewService();
        bool initializeNavigationService();
        bool initializeNotificationService();

        // UI
        void setupDocking();
        void renderContent();
        float renderMenuBar();
        float renderToolBar();
        void renderStatusBar();

        bool menuItemFor(String const& commandId, bool selected = false, bool enabled = true);
        bool toolbarButtonForIcon(String const& commandId, ImVec2 const& size = ImVec2(0, 0));
        bool toolbarButtonForText(String const& commandId, ImVec2 const& size = ImVec2(0, 0));
        void onOpenCommandPalette();

        // Event handlers
        void onKeyPressed(int key, int mods);

        // Menu actions
        void onMenuFileNew();
        void onMenuFileOpenDirectory();
        void onMenuFileOpenGame();
        void onMenuFileOpenFile();
        void onApplicationExit();

        void onEditCopy();
        void onEditPaste();
        void onEditSelectAll();
        void onEditInvertSelection();

        void onViewRefresh();
        void onViewToggle(String const& viewTypeId);

        void onViewShow(String const& viewTypeId);
        void onMenuViewReset();
        void onMenuViewFullscreen();

        void onMenuToolsSettings();
        void onMenuHelpAbout();
        void onMenuHelpKeyboardShortcuts();
        void focusSettingsKeybindingsPage();

        // Window management
        void setupNavigationViewConnections(String const& viewId);
        void setupFilesViewConnections(String const& viewId);
        void handleFileActionFromView(FileInfo const& file, String const& action);
        void updateDetailsViewFromFilesView(FilesView* fileView);
        void updateDetailsViewFromSelection(Vector<FileInfo> const& selectedFiles);
        // void updateArchiveDetailsView(ArchiveInfo const& archiveInfo);
        void handleDroppedFiles(Vector<String> const& files);

        // View management
        void onViewCreated(String const& viewId);
        bool onViewClosed(String const& viewId);
        void onViewFocused(String const& viewId);

        // File handling
        void handleFileOpen(FileInfo const& file);
        void handleFileEdit(FileInfo const& file);
        void handleFilePreview(FileInfo const& file);
        void handleFileProperties(FileInfo const& file);

        // Utility
        View* getActiveDocumentView() const;
        void applySettings();
        void resetSettings();
        bool hasDefaultToolViews() const;
        void createDefaultToolViews();

        // Cross-platform shortcut helpers
        static int primaryModifierMask();
        static char const* primaryModifierLabel();

#ifdef __APPLE__
        void restoreFocusAfterDialog();
#endif

        // Cleanup
        void finalizeImGui();
        void finalizeWindow();

        // Callbacks for GLFW
        static void glfwErrorCallback(int error, char const* description);
        static void glfwKeyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void glfwWindowSizeCallback(GLFWwindow* window, int width, int height);
        static void glfwDropCallback(GLFWwindow* window, int count, char const** paths);
        static void glfwWindowCloseCallback(GLFWwindow* window);
        static void glfwWindowMaximizeCallback(GLFWwindow* window, int maximized);
    };
}
