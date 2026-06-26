#include "Mosaic/UI/MainWindow.hpp"

#include "Mosaic/Application.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/AccentColor.hpp"
#include "Mosaic/Core/CoreModule.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Extensions/WorkspaceModule.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/FontService.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/VisualService.hpp"
#include "Mosaic/UI/WindowService.hpp"

namespace Mosaic::UI
{
    MainWindow::MainWindow()
        : showSplashWindow(false)
        , splashMode(false)
    {
        if (splashMode)
        {
            splashWindow = std::make_unique<SplashWindow>();
        }

        aboutDialog = std::make_unique<AboutDialog>();
        quitConfirmationDialog = std::make_unique<QuitConfirmationDialog>();

        notificationPanel = std::make_unique<UI::NotificationPanel>();
        notificationIndicator = std::make_unique<UI::NotificationStatusIndicator>();
    }

    MainWindow::~MainWindow()
    {
        finalize();
    }

    bool MainWindow::initialize1()
    {
        MOSAIC_LOG_DEBUG("Application", "Initializing window system...");
        updateSplashProgress(0.10f, "Initializing window system...");

        if (!initializeWindow())
        {
            MOSAIC_LOG_ERROR("Application", "Window initialization failed");
            return false;
        }

        return true;
    }

    bool MainWindow::initialize2()
    {
        systemService = MOSAIC_SERVICE(SystemService);
        settingsService = MOSAIC_SERVICE(SettingsService);
        extensionService = MOSAIC_SERVICE(ExtensionService);

        MOSAIC_LOG_DEBUG("Application", "Initializing font service...");
        updateSplashProgress(0.30f, "Initializing font service...");

        auto fontService = std::make_unique<UI::FontService>();
        this->fontService = fontService.get();
        ServiceContainer::get().registerService(std::move(fontService));

        MOSAIC_LOG_DEBUG("Application", "Initializing ImGui...");
        updateSplashProgress(0.40f, "Initializing font service...");

        if (!initializeImGui())
        {
            MOSAIC_LOG_ERROR("Application", "ImGui initialization failed");
            return false;
        }

        auto systemIconService = std::make_unique<SystemIconService>(systemService);
        ServiceContainer::get().registerService(std::move(systemIconService));
        auto iconSvc = MOSAIC_SERVICE(SystemIconService);
        if (iconSvc != nullptr)
        {
            iconSvc->initialize();
        }

        updateSplashProgress(0.50f, "Initializing user interface...");

        auto windowServicePtr = std::make_unique<UI::WindowService>();
        if (extensionService != nullptr)
        {
            extDirChangedCallbackHandle = extensionService->addExtensionDirectoryChangedCallback(
                [this](Vector<ExtensionInfo> const& changed)
                {
                    if (!notificationService)
                    {
                        return;
                    }

                    if (changed.isEmpty())
                    {
                        return;
                    }

                    // Filter to only currently loaded (enabled) extensions
                    Vector<String> enabled = extensionService->getEnabledExtensionNames();
                    HashSet<String> enabledSet(enabled.begin(), enabled.end());
                    Vector<ExtensionInfo> filtered;
                    filtered.reserve(changed.getCount());

                    for (auto const& e : changed)
                    {
                        if (enabledSet.find(e.name) != enabledSet.end())
                        {
                            filtered.append(e);
                        }
                    }

                    if (filtered.isEmpty())
                    {
                        return;
                    }

                    if (filtered.getCount() == 1)
                    {
                        String const name = filtered.front().name;
                        notificationService->addNotificationWithActions(
                            "Extension changed",
                            String("Detected changes in ") + name,
                            {{.id = "reload", .label = "Reload", .callback = [this, name](String const&)
                                                                 {
                                                                     extensionService->requestDeferredUnload(name);
                                                                     extensionService->requestDeferredLoad(name);
                                                                 },
                              .isPrimary = true,
                              .dismissOnClick = true},
                             {.id = "ignore", .label = "Ignore", .callback = [](String const&)
                                                                 {
                                                                 }}},
                            NotificationType::Info);
                        return;
                    }

                    // Batch case: multiple extensions changed
                    String message = StringUtilities::toString(filtered.getCount()) + " extensions changed";

                    Vector<String> list;
                    list.reserve(filtered.getCount());

                    for (auto const& e : filtered)
                    {
                        list.append(e.name);
                    }

                    notificationService->addNotificationWithActions(
                        "Extensions changed",
                        message,
                        {
                            {
                                .id = "reload",
                                .label = "Reload All",
                                .callback = [this, list](String const&)
                                {
                                    for (auto const& n : list)
                                    {
                                        extensionService->requestDeferredUnload(n);
                                    }

                                    for (auto const& n : list)
                                    {
                                        extensionService->requestDeferredLoad(n);
                                    }
                                },
                                .isPrimary = true,
                                .dismissOnClick = true,
                            },
                            {
                                .id = "ignore",
                                .label = "Ignore",
                                .callback = [](String const&)
                                {
                                },
                            },
                        },
                        NotificationType::Info);
                });
        }
        windowService = windowServicePtr.get();
        ServiceContainer::get().registerService<UI::IWindowService>(std::move(windowServicePtr));

        imageCache = std::make_unique<ImageCache>(systemService);
        ServiceContainer::get().registerServiceRaw(imageCache.get());
        appIcon = imageCache->getImage("Images/App.png");

        // Pre-load splash background image
        imageCache->getImage("Images/Splash.png");
        updateSplashProgress(0.70f, "Initializing view service...");

        if (!initializeViewService())
        {
            return false;
        }

        ViewRegistry& registry = viewService->getRegistry();
        ServiceContainer::get().registerServiceRaw(&registry);

        updateSplashProgress(0.75f, "Initializing navigation service...");
        if (!initializeNavigationService())
        {
            return false;
        }

        updateSplashProgress(0.78f, "Initializing notification service...");
        if (!initializeNotificationService())
        {
            return false;
        }

        registerKeybindingsSetting();

#ifdef MOSAIC_DEBUG_TESTS
        if (testManager && notificationPanel)
        {
            testManager->initialize(this, notificationPanel.get());
        }
#endif

        auto commandServicePtr = std::make_unique<CommandService>();
        commandService = commandServicePtr.get();

        // Register navigation commands
        auto commandRegistry = commandService->getRegistry();
        if (commandRegistry != nullptr)
        {
            // Navigation commands
            Command navigateBackCommand;
            navigateBackCommand.id = "navigation.back";
            navigateBackCommand.title = "Go Back";
            navigateBackCommand.category = "navigation";
            navigateBackCommand.icon = Mosaic::UI::Codicon::ArrowLeft;
            navigateBackCommand.handler = [this](CommandArguments const&)
            {
                if (navigationService != nullptr)
                {
                    navigationService->navigateBack();
                }
            };
            navigateBackCommand.enabledWhen = [this]()
            {
                if (navigationService == nullptr)
                {
                    return false;
                }

                return navigationService->canExecuteBackCommand();
            };
            commandRegistry->registerCommand(navigateBackCommand);

            Command navigateForwardCommand;
            navigateForwardCommand.id = "navigation.forward";
            navigateForwardCommand.title = "Go Forward";
            navigateForwardCommand.category = "navigation";
            navigateForwardCommand.icon = Mosaic::UI::Codicon::ArrowRight;
            navigateForwardCommand.handler = [this](CommandArguments const&)
            {
                if (navigationService != nullptr)
                {
                    navigationService->navigateForward();
                }
            };
            navigateForwardCommand.enabledWhen = [this]()
            {
                if (navigationService == nullptr)
                {
                    return false;
                }

                return navigationService->canExecuteForwardCommand();
            };
            commandRegistry->registerCommand(navigateForwardCommand);
        }

        auto keybindingServicePtr = std::make_unique<KeybindingService>(commandServicePtr.get());
        keybindingService = keybindingServicePtr.get();

        keybindingService->registerKeybinding(
            "navigation.back",
            UI::KeyBinding{UI::KeyCode::Left, 1});

        keybindingService->registerKeybinding(
            "navigation.forward",
            UI::KeyBinding{UI::KeyCode::Right, 1});

        auto menuServicePtr = std::make_unique<MenuService>(commandServicePtr.get(), keybindingServicePtr.get());
        menuService = menuServicePtr.get();

        auto toolBarServicePtr = std::make_unique<ToolBarService>(commandServicePtr.get());
        toolBarService = toolBarServicePtr.get();

        ServiceContainer::get().registerService(std::move(commandServicePtr));
        ServiceContainer::get().registerService(std::move(keybindingServicePtr));
        ServiceContainer::get().registerService(std::move(menuServicePtr));
        ServiceContainer::get().registerService(std::move(toolBarServicePtr));

        auto settingsService = MOSAIC_SERVICE(SettingsService);
        if (settingsService != nullptr)
        {
            keybindingService->load(settingsService);
            menuService->setSettingsService(settingsService);

            // Register menu hover settings
            settingsService->registerSetting("ui/menuHoverToOpen", false);
            settingsService->registerSetting("ui/menuHoverDelay", 300);
        }

        commandPalette = std::make_unique<CommandPalette>();

        // Register command palette settings
        if (settingsService != nullptr)
        {
            settingsService->registerSetting("ui/commandPalette/position", String("top"));
            settingsService->registerSetting("ui/commandPalette/maxItems", 16);
        }

        if (splashWindow)
        {
            splashWindow->startFadeOut();
            updateSplashProgress(1.0f, "Initialization complete!");
        }

        // Transition from splash window to main window after a brief fade
        if (splashMode)
        {
            transitionFromSplashToMainWindow();
        }

        if (!onInitializing())
        {
            return false;
        }

        // Mark initialization as complete
        initializationComplete = true;
        return true;
    }

    bool MainWindow::callOnInitialized()
    {
        return onInitialized();
    }

    void MainWindow::finalize()
    {
        if (!initializationComplete)
        {
            return;
        }

        if (extensionService != nullptr && extDirChangedCallbackHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService->removeExtensionDirectoryChangedCallback(extDirChangedCallbackHandle);
            extDirChangedCallbackHandle = INVALID_CALLBACK_HANDLE;
        }

        // Clean up navigation callback
        if (navigationCallbackHandle != INVALID_CALLBACK_HANDLE && navigationService != nullptr)
        {
            navigationService->removeNavigationCallback(navigationCallbackHandle);
            navigationCallbackHandle = INVALID_CALLBACK_HANDLE;
        }

        MOSAIC_LOG_DEBUG("Application", "Shutting down ImGui...");

        auto iconSvc = MOSAIC_SERVICE(SystemIconService);
        if (iconSvc != nullptr)
        {
            iconSvc->finalize();
        }

        finalizeImGui();

        MOSAIC_LOG_DEBUG("Application", "Shutting down window system...");
        finalizeWindow();

        initializationComplete = false;
    }

    void MainWindow::run()
    {
        while (!glfwWindowShouldClose(window))
        {
            processInput();
            update();
            render();
        }
    }

    void MainWindow::show()
    {
        if (window != nullptr)
        {
            glfwShowWindow(window);
        }
    }

    void MainWindow::hide()
    {
        if (window != nullptr)
        {
            glfwHideWindow(window);
        }
    }

    bool MainWindow::isVisible() const
    {
        if (window == nullptr)
        {
            return false;
        }

        return glfwGetWindowAttrib(window, GLFW_VISIBLE) == GLFW_TRUE;
    }

    bool MainWindow::initializeWindow()
    {
        MOSAIC_LOG_DEBUG("Window", "Initializing GLFW...");

        glfwSetErrorCallback(glfwErrorCallback);

        if (!glfwInit())
        {
            MOSAIC_LOG_ERROR("Window", "Failed to initialize GLFW");
            return false;
        }

        MOSAIC_LOG_DEBUG("Window", "GLFW initialized successfully");

        // Configure window for splash mode initially (borderless, small, centered)
        if (splashMode)
        {
            glfwWindowHint(GLFW_DECORATED, GLFW_FALSE); // No title bar/borders
            glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE); // Fixed size during splash
            glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);   // Always on top
        }
        else
        {
            glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        }

        glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        int windowWidth;
        int windowHeight;
        if (splashMode)
        {
            windowWidth = 500;
            windowHeight = 300;
        }
        else
        {
            windowWidth = windowParameters.width;
            windowHeight = windowParameters.height;
        }

        window = glfwCreateWindow(
            windowWidth,
            windowHeight,
            "Mosaic",
            nullptr,
            nullptr);

        if (window == nullptr)
        {
            MOSAIC_LOG_ERROR("Window", "Failed to create GLFW window");
            return false;
        }

        MOSAIC_LOG_DEBUG("Window", "GLFW window created successfully");

        // Center the window in splash mode
        if (splashMode)
        {
            GLFWmonitor* primaryMonitor = glfwGetPrimaryMonitor();
            GLFWvidmode const* videoMode = glfwGetVideoMode(primaryMonitor);
            int positionX = (videoMode->width - windowWidth) / 2;
            int positionY = (videoMode->height - windowHeight) / 2;

            glfwSetWindowPos(window, positionX, positionY);
        }

#if defined(MOSAIC_PLATFORM_WINDOWS)
        UI::Platform::setGLFWIconFromResource(window, IDI_APPICON);
#endif

        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);

        glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);

        glfwSetWindowUserPointer(window, this);
        glfwSetKeyCallback(window, glfwKeyCallback);
        glfwSetWindowFocusCallback(
            window,
            [](GLFWwindow* win, int focused)
            {
                auto viewService = tryGetService<UI::ViewService>();
                if (!viewService)
                    return;
                viewService->setWindowFocused(focused == GLFW_TRUE);
            });

        glfwSetWindowSizeCallback(window, glfwWindowSizeCallback);
        glfwSetDropCallback(window, glfwDropCallback);
        glfwSetWindowCloseCallback(window, glfwWindowCloseCallback);
        glfwSetWindowMaximizeCallback(window, glfwWindowMaximizeCallback);

        return true;
    }

    bool MainWindow::initializeImGui()
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        // io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
        io.ConfigInputTextEnterKeepActive = true;

        if (!initializeFonts())
        {
            MOSAIC_LOG_WARNING("ImGui", "Failed to load custom font");
        }
        else
        {
            MOSAIC_LOG_DEBUG("ImGui", "Custom font loaded successfully");
        }

        if (!ImGui_ImplGlfw_InitForOpenGL(window, true))
        {
            MOSAIC_LOG_ERROR("ImGui", "Failed to initialize ImGui GLFW backend");
            return false;
        }

        MOSAIC_LOG_DEBUG("ImGui", "ImGui GLFW backend initialized successfully");

        char const* glsl_version = "#version 330";
        if (!ImGui_ImplOpenGL3_Init(glsl_version))
        {
            MOSAIC_LOG_ERROR("ImGui", "Failed to initialize ImGui OpenGL 3 backend");
            return false;
        }

        MOSAIC_LOG_DEBUG("ImGui", "ImGui OpenGL 3 backend initialized successfully");

        return true;
    }

    bool MainWindow::initializeFonts()
    {
        ImGuiIO& io = ImGui::GetIO();

        float xscale, yscale;
        glfwGetWindowContentScale(window, &xscale, &yscale);
        float dpiScale = 1; // xscale;

        float constexpr BaseFontSize = 16.0f;
        float fontSize = BaseFontSize * dpiScale;

        io.Fonts->Clear();

        String const executableDirectory = systemService->getExecutableDirectory();

        auto loadFont = [&](String const& fileName,
                            String const& systemFontName,
                            std::function<ImFont*()> const& onFailure,
                            ImFontConfig* configuration = nullptr) -> ImFont*
        {
            ImFont* font = io.Fonts->AddFontFromFileTTF(fileName.asPointer(), fontSize, configuration);

            if (font != nullptr)
            {
                return font;
            }

            MOSAIC_LOG_WARNING("Fonts", "Failed to load font from: {}", fileName);

            font = io.Fonts->AddFontFromFileTTF(systemFontName.asPointer(), fontSize, nullptr);

            if (font != nullptr)
            {
                return font;
            }

            font = onFailure();
            if (font == nullptr)
            {
                MOSAIC_LOG_WARNING("Fonts", "Failed to load fallback font");
            }

            return font;
        };

        struct FontParameters final
        {
            String fontFileName;
            String systemFontName;
            std::function<ImFont*()> onFailure;
            int oversampleH = 2;
            int oversampleV = 2;
            bool pixelSnapH = true;
            ImFontFlags flags = ImFontFlags_NoLoadError;
        };

        auto loadFontWithConfig = [&](FontParameters const& parameters) -> ImFont*
        {
            ImFontConfig fontConfig = {};
            fontConfig.Flags = parameters.flags;
            fontConfig.OversampleH = parameters.oversampleH;
            fontConfig.OversampleV = parameters.oversampleV;
            fontConfig.PixelSnapH = parameters.pixelSnapH;

            String const fontPath = systemService->getResourcePath("Fonts/" + parameters.fontFileName);

            return loadFont(fontPath, parameters.systemFontName, parameters.onFailure, &fontConfig);
        };

        // Load default font
#if defined(MOSAIC_PLATFORM_WINDOWS)
        String const defaultSystemFont = "C:\\Windows\\Fonts\\segoeui.ttf";
#elif defined(MOSAIC_PLATFORM_MACOS)
        String const defaultSystemFont = "/System/Library/Fonts/LucidaGrande.ttc";
#endif

        defaultFont = loadFontWithConfig(
            {
                .fontFileName = "NotoSans-Regular.ttf",
                .systemFontName = defaultSystemFont,
                .onFailure = [&]() -> ImFont*
                {
                    MOSAIC_LOG_WARNING("Fonts", "Failed to load system font");
                    return io.Fonts->AddFontDefault();
                },
            });

        // Load and merge emoji font
        ImFontConfig emojiConfig = {};
        emojiConfig.Flags = ImFontFlags_NoLoadError;
        emojiConfig.MergeMode = true;
        emojiConfig.PixelSnapH = true;
        emojiConfig.OversampleH = 1;
        emojiConfig.OversampleV = 1;

        static ImWchar const emojiRanges[] = {
            0x1F300,
            0x1F5FF, // Miscellaneous Symbols and Pictographs
            0x1F600,
            0x1F64F, // Emoticons
            0x1F680,
            0x1F6FF, // Transport and Map Symbols
            0x1F900,
            0x1F9FF, // Supplemental Symbols and Pictographs (includes 🧪 test tube)
            0x2600,
            0x26FF, // Miscellaneous Symbols
            0x2700,
            0x27BF, // Dingbats
            0x25A0,
            0x25FF, // Geometric Shapes
            0x2190,
            0x21FF, // Arrows
            0,
        };

        String const emojiPath = systemService->getResourcePath("Fonts/NotoEmoji-Regular.ttf");
        ImFont* emojiFont = io.Fonts->AddFontFromFileTTF(emojiPath.asPointer(), fontSize, &emojiConfig, emojiRanges);

        if (emojiFont == nullptr)
        {
            MOSAIC_LOG_WARNING("Fonts", "Failed to load emoji font from: {}", emojiPath);
        }

        // Load and merge codicon font
        ImFontConfig codiconMergeConfig = {};
        codiconMergeConfig.Flags = ImFontFlags_NoLoadError;
        codiconMergeConfig.MergeMode = true;
        codiconMergeConfig.PixelSnapH = true;
        codiconMergeConfig.OversampleH = 1;
        codiconMergeConfig.OversampleV = 1;
        codiconMergeConfig.GlyphOffset = ImVec2(0.0f, 2.0f);

        // Codicon Unicode ranges
        static ImWchar const codiconRanges[] = {
            0xEA60,
            0xEBBE,
            0,
        };

        String const codiconMergePath = systemService->getResourcePath("Fonts/codicon.ttf");
        ImFont* codiconMergeFont = io.Fonts->AddFontFromFileTTF(codiconMergePath.asPointer(), fontSize, &codiconMergeConfig, codiconRanges);

        if (codiconMergeFont == nullptr)
        {
            MOSAIC_LOG_WARNING("Fonts", "Failed to merge codicon font from: {}", codiconMergePath);
        }

        // Merge modifier key symbols into default font
        ImFontConfig modifierConfig = {};
        modifierConfig.Flags = ImFontFlags_NoLoadError;
        modifierConfig.MergeMode = true;
        modifierConfig.PixelSnapH = true;
        modifierConfig.OversampleH = 1;
        modifierConfig.OversampleV = 1;

        // Unicode ranges for keyboard modifier symbols
        static ImWchar const modifierRanges[] = {
            0x2300,
            0x232B, // Miscellaneous Technical (includes ⌃⌥⌘)
            0x229E,
            0x229E, // Windows key symbol ⊞
            0,
        };

        // Try system fonts that typically have these symbols
        ImFont* modifierFont = nullptr;
#ifdef __APPLE__
        // macOS system font usually has these symbols
        modifierFont = io.Fonts->AddFontFromFileTTF("/System/Library/Fonts/LucidaGrande.ttc", fontSize, &modifierConfig, modifierRanges);
        if (modifierFont == nullptr)
        {
            modifierFont = io.Fonts->AddFontFromFileTTF("/System/Library/Fonts/Helvetica.ttc", fontSize, &modifierConfig, modifierRanges);
        }
#elif defined(MOSAIC_PLATFORM_WINDOWS)
        // Windows system fonts
        modifierFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontSize, &modifierConfig, modifierRanges);
        if (modifierFont == nullptr)
        {
            modifierFont = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", fontSize, &modifierConfig, modifierRanges);
        }
#endif

        if (modifierFont == nullptr)
        {
            MOSAIC_LOG_WARNING("Fonts", "Failed to merge modifier key symbols - symbols may not display correctly");
        }

        emojiConfig.MergeMode = false;
        emojiConfig.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LoadColor;

        // Monospace font
#if defined(MOSAIC_PLATFORM_WINDOWS)
        String const monospaceSystemFont = "C:\\Windows\\Fonts\\Consola.ttf";
#elif defined(MOSAIC_PLATFORM_MACOS)
        String const monospaceSystemFont = "/System/Library/Fonts/Menlo.ttc";
#endif

        monospaceFont = loadFontWithConfig(
            {
                .fontFileName = "RobotoMono-Regular.ttf",
                .systemFontName = monospaceSystemFont,
                .onFailure = [&]() -> ImFont*
                {
                    MOSAIC_LOG_WARNING("Fonts", "Failed to load system monospace font, using default font fallback");
                    return defaultFont;
                },
            });

        // Bold face
        ImFont* boldFont = loadFontWithConfig(
            {
                .fontFileName = "NotoSans-Bold.ttf",
                .onFailure = [&]() -> ImFont*
                {
                    return defaultFont;
                },
            });

        //  Italic face
        ImFont* italicFont = loadFontWithConfig(
            {
                .fontFileName = "NotoSans-Italic.ttf",
                .onFailure = [&]() -> ImFont*
                {
                    return defaultFont;
                },
            });

        fontService->initialize(defaultFont, boldFont, italicFont, monospaceFont);

        Mosaic::UI::invalidateFontCache();

        return true;
    }

    bool MainWindow::initializeViewService()
    {
        MOSAIC_LOG_DEBUG("ViewService", "Initializing view service...");

        auto viewServicePtr = std::make_unique<ViewService>();

        if (!viewServicePtr->initialize())
        {
            MOSAIC_LOG_ERROR("ViewService", "Failed to initialize view service");
            return false;
        }

        viewService = viewServicePtr.get();
        ServiceContainer::get().registerService(std::move(viewServicePtr));

        MOSAIC_LOG_INFO("ViewService", "View service initialized successfully");
        return true;
    }

    bool MainWindow::initializeNotificationService()
    {
        auto notificationServicePtr = std::make_unique<NotificationService>();

        if (!notificationServicePtr->initialize())
        {
            MOSAIC_LOG_ERROR("NotificationService", "Failed to initialize notification service");
            return false;
        }

        notificationService = notificationServicePtr.get();
        ServiceContainer::get().registerService(std::move(notificationServicePtr));

        notificationPanel->setNotificationService(notificationService);
        notificationIndicator->setNotificationService(notificationService);
        notificationIndicator->setCompactMode(true);
        notificationIndicator->setShowBadge(true);

        windowService->setNotificationIndicator(notificationIndicator.get(), notificationPanel.get());

        MOSAIC_LOG_INFO("ViewService", "Notification service initialized successfully");
        return true;
    }

    bool MainWindow::initializeNavigationService()
    {
        auto navigationServicePtr = std::make_unique<NavigationService>();
        navigationService = navigationServicePtr.get();
        ServiceContainer::get().registerService(std::move(navigationServicePtr));

        // Debug: Check initial state
        MOSAIC_LOG_DEBUG("Navigation", "NavigationService initialized - canExecuteBack: {}, canExecuteForward: {}", navigationService->canExecuteBackCommand(), navigationService->canExecuteForwardCommand());

        navigationCallbackHandle = navigationService->addNavigationCallback([this](String const& viewId)
                                                                            {
                                                                                if (viewService != nullptr)
                                                                                {
                                                                                    viewService->focusView(viewId);
                                                                                }
                                                                            });

        MOSAIC_LOG_INFO("NavigationService", "Navigation service initialized successfully");
        return true;
    }

    void MainWindow::registerKeybindingsSetting()
    {
        MOSAIC_LOG_DEBUG("MainWindow", "Registering keybindings setting");

        SettingDefinition keybindingsSetting = {
            .id = "keybindings",
            .type = SettingType::String,
            .hidden = true,
        };

        SettingsCategory keybindingsCategory = {
            .id = "keybindings",
            .hidden = true,
        };
        keybindingsCategory.settings.append(keybindingsSetting);

        extensionService->registerSettingsCategory(keybindingsCategory);
        MOSAIC_LOG_INFO("MainWindow", "Successfully registered keybindings setting");
    }

    void MainWindow::processInput()
    {
        glfwPollEvents();
    }

    void MainWindow::update()
    {
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);

        if (width != windowWidth || height != windowHeight)
        {
            windowWidth = width;
            windowHeight = height;
        }

        if (viewService != nullptr)
        {
            viewService->update();
        }

        applySettings();

        if (notificationService != nullptr)
        {
            // notificationService->cleanupStaleProgressNotifications();
        }

        if (extensionService != nullptr)
        {
            extensionService->checkForExtensionChanges();
        }

        // Process deferred extension unloads
        extensionService->processDeferredUnloads();
        extensionService->processDeferredLoads();

        // Process pending window messages
        windowService->processPendingMessages();
        windowService->processPendingInputBoxes();
        windowService->processPendingCustomDialogs();

        onUpdate();
    }

    bool MainWindow::menuItemFor(String const& commandId, bool selected, bool enabled)
    {
        String const label = keybindingService->getMenuLabel(commandId);

        // Skip rendering if command is not registered (empty label would cause ImGui assertion)
        if (label.isEmpty())
        {
            return false;
        }

        String const shortcut = keybindingService->getBindingLabel(commandId);

        if (ImGui::menuItem(label, shortcut, selected, enabled))
        {
            commandService->executeCommand(commandId);
            return true;
        }

        return false;
    }

    void MainWindow::onViewRefresh()
    {
        if (viewService != nullptr)
        {
            viewService->refreshFocusedView();
        }
    }

    bool MainWindow::toolBarButtonForIcon(String const& commandId, ImVec2 const& size)
    {
        auto const* command = commandService->getRegistry()->getCommand(commandId);
        String const icon = command ? command->icon : "";
        String const title = command ? command->title : commandId;

        if (ImGui::button(icon.isEmpty() ? title : icon, size))
        {
            commandService->executeCommand(commandId);
            ImGui::sameLine();
            return true;
        }

        if (ImGui::isItemHovered() && !title.isEmpty())
        {
            ImGui::setTooltipFormat("{} ({})", title, keybindingService->getBindingLabel(commandId));
        }

        ImGui::sameLine();
        return false;
    }

    bool MainWindow::toolBarButtonForText(String const& commandId, ImVec2 const& size)
    {
        String const label = keybindingService->getMenuLabel(commandId);

        if (ImGui::button(label, size))
        {
            commandService->executeCommand(commandId);
            return true;
        }

        return false;
    }

    void MainWindow::onKeyPressed(int key, int mods)
    {
        auto convertKeyCode = [](int glfwKey) -> KeyCode
        {
            if (glfwKey >= GLFW_KEY_A && glfwKey <= GLFW_KEY_Z)
            {
                return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (glfwKey - GLFW_KEY_A));
            }

            switch (glfwKey)
            {
                case GLFW_KEY_COMMA:
                    return KeyCode::Comma;
                case GLFW_KEY_TAB:
                    return KeyCode::Tab;
                case GLFW_KEY_LEFT:
                    return KeyCode::Left;
                case GLFW_KEY_RIGHT:
                    return KeyCode::Right;
                case GLFW_KEY_UP:
                    return KeyCode::Up;
                case GLFW_KEY_DOWN:
                    return KeyCode::Down;
                case GLFW_KEY_F1:
                    return KeyCode::F1;
                case GLFW_KEY_F2:
                    return KeyCode::F2;
                case GLFW_KEY_F3:
                    return KeyCode::F3;
                case GLFW_KEY_F4:
                    return KeyCode::F4;
                case GLFW_KEY_F5:
                    return KeyCode::F5;
                case GLFW_KEY_F6:
                    return KeyCode::F6;
                case GLFW_KEY_F7:
                    return KeyCode::F7;
                case GLFW_KEY_F8:
                    return KeyCode::F8;
                case GLFW_KEY_F9:
                    return KeyCode::F9;
                case GLFW_KEY_F10:
                    return KeyCode::F10;
                case GLFW_KEY_F11:
                    return KeyCode::F11;
                case GLFW_KEY_F12:
                    return KeyCode::F12;
                default:
                    return KeyCode::None;
            }
        };

        auto convertModifiers = [](int glfwMods) -> int
        {
            int modifiers = 0;

            if (glfwMods & GLFW_MOD_CONTROL)
            {
                modifiers |= Mod::Control;
            }

            if (glfwMods & GLFW_MOD_SHIFT)
            {
                modifiers |= Mod::Shift;
            }

            if (glfwMods & GLFW_MOD_ALT)
            {
                modifiers |= Mod::Alt;
            }

            if (glfwMods & GLFW_MOD_SUPER)
            {
                modifiers |= Mod::Super;
            }

            return modifiers;
        };

        if (keybindingService->triggerByKey(convertKeyCode(key), convertModifiers(mods)))
        {
            return;
        }

        View* focusedView = viewService->getFocusedView();
        if (focusedView)
        {
            if (windowService == nullptr || !windowService->isAnyModalOpen())
            {
                focusedView->onKeyPressed(key, mods);
            }
        }
    }

    int MainWindow::primaryModifierMask()
    {
#ifdef __APPLE__
        return GLFW_MOD_SUPER;
#else
        return GLFW_MOD_CONTROL;
#endif
    }

    char const* MainWindow::primaryModifierLabel()
    {
#ifdef __APPLE__
        return "Command";
#else
        return "Ctrl";
#endif
    }

#ifdef __APPLE__
    void MainWindow::restoreFocusAfterDialog()
    {
        if (window != nullptr)
        {
            glfwFocusWindow(window);
            glfwRequestWindowAttention(window);
        }
    }
#endif

#pragma region Rendering

    void MainWindow::render()
    {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Show splash window during initialization or fade out
        if (showSplashWindow && splashWindow && splashWindow->isVisible())
        {
            splashWindow->render(imageCache.get());

            // If splash is no longer visible, hide it completely
            if (!splashWindow->isVisible())
            {
                showSplashWindow = false;
            }

            // During initialization, only render the splash
            if (!initializationComplete)
            {
                ImGui::Render();

                int width, height;
                glfwGetFramebufferSize(window, &width, &height);
                glViewport(0, 0, width, height);
                glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);

                ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
                glfwSwapBuffers(window);
                return;
            }
        }

        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        float topOffset = 0.0f;
        float bottomOffset = 0.0f;

        bool const showMenuBar = settingsService->get<bool>("ui/showMenuBar");
        if (showMenuBar)
        {
            if (ImGui::beginMainMenuBar())
            {
                onRenderTitleBarLeft();

                bool handled = onRenderMenuBar();
                if (!handled)
                {
                    menuService->renderMenus();
                }

                onRenderTitleBarCenter();
                onRenderTitleBarRight();

#if defined(MOSAIC_PLATFORM_MACOS)
                // Detect double-click on empty menu bar background to toggle zoom
                if (ImGui::isWindowHovered(ImGui::HoveredFlags::AllowWhenBlockedByPopup | ImGui::HoveredFlags::AllowWhenBlockedByActiveItem))
                {
                    bool const hoveredAnyItem = ImGui::IsAnyItemHovered();

                    if (!hoveredAnyItem)
                    {
                        if (ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                        {
                            int maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED);

                            if (maximized == GLFW_TRUE)
                            {
                                glfwRestoreWindow(window);
                            }
                            else
                            {
                                glfwMaximizeWindow(window);
                            }
                        }
                    }
                }
#endif

                float actualMenuBarHeight = ImGui::GetWindowSize().y;
                ImGui::endMainMenuBar();
                topOffset += actualMenuBarHeight;
            }
        }

        bool const showToolBar = settingsService->get<bool>("ui/showToolBar");
        if (showToolBar)
        {
            ImGui::setNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + topOffset));
            renderToolbar();
            topOffset += TOOL_BAR_HEIGHT;
        }

        bool const showStatusBar = settingsService->get<bool>("ui/showStatusBar");
        if (showStatusBar)
        {
            bottomOffset = STATUS_BAR_HEIGHT;
        }

        // Setup docking with fixed offsets
        ImVec2 const dockingPos(viewport->Pos.x, viewport->Pos.y + topOffset);
        ImVec2 const dockingSize(viewport->Size.x, viewport->Size.y - topOffset - bottomOffset);

        viewService->setupDocking(dockingPos, dockingSize);
        viewService->renderViews();

        if (showStatusBar)
        {
            ImGui::setNextWindowPos(ImVec2(viewport->Pos.x, viewport->Pos.y + viewport->Size.y - bottomOffset));
            renderStatusBar();
        }

        // Render command palette overlay
        if (commandPalette)
        {
            commandPalette->renderOverlay();
        }

        // Render dialogs
        if (showAboutDialog && aboutDialog)
        {
            if (showAboutDialog)
            {
                ImGui::openPopup("About Mosaic##About");
            }

            BuildInfoData const buildInfo = getBuildInfo();
            ExternalLibrariesData const externalLibraries = getExternalLibrariesData();
            aboutDialog->render(showAboutDialog, buildInfo, externalLibraries, imageCache.get());
        }

        if (showQuitConfirmationDialog && quitConfirmationDialog)
        {
            if (showQuitConfirmationDialog)
            {
                ImGui::openPopup("Confirm Exit##QuitConfirmation");
            }

            if (quitConfirmationDialog->render(showQuitConfirmationDialog, imageCache.get()))
            {
                if (quitConfirmationDialog->getDontShowAgain())
                {
                    settingsService->set<bool>("ui/confirmOnQuit", false);
                    settingsService->save();
                }

                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }

        windowService->renderMessageDialogs();
        windowService->renderInputBoxDialogs();
        windowService->renderCustomDialogs();

        if (notificationPanel && notificationPanel->shouldRender())
        {
            ImGuiViewport const* viewport = ImGui::GetMainViewport();
            notificationPanel->renderAsOverlay(viewport);
        }

        if (notificationPanel)
        {
            ImGuiViewport const* viewport = ImGui::GetMainViewport();
            notificationPanel->updateToast();
            notificationPanel->renderToast(viewport);
        }

        if (notificationService != nullptr)
        {
            notificationService->updateAutoHide();
        }

        auto visualService = tryGetService<VisualService>();
        if (visualService != nullptr)
        {
            ImGuiViewport const* viewport = ImGui::GetMainViewport();
            visualService->renderForeground(viewport->Pos, viewport->Size);
        }

        ImGui::Render();

        int width, height;
        glfwGetFramebufferSize(window, &width, &height);

        glViewport(0, 0, width, height);

        glClearColor(0.45f, 0.55f, 0.60f, 1.00f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        GLFWwindow* currentContext = glfwGetCurrentContext();
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        glfwMakeContextCurrent(currentContext);

        glfwSwapBuffers(window);
    }

    void MainWindow::renderToolbar()
    {
        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        ImGui::setNextWindowSize(ImVec2(viewport->Size.x, TOOL_BAR_HEIGHT));
        ImGui::setNextWindowViewport(viewport->ID);

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoDecoration |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoSavedSettings |
                                         ImGui::WindowFlags::NoDocking;

        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(8.0f, 0.0f));

        if (ImGui::begin("ToolBar", nullptr, flags))
        {
            // Check if app wants to handle toolbar rendering manually
            bool appHandledToolBar = onRenderToolBar();

            // If app didn't handle it, render toolbar items inline in this window
            if (!appHandledToolBar && toolBarService)
            {
                auto reg = toolBarService->getRegistry();
                if (reg)
                {
                    auto const* tb = reg->getToolBar("main");
                    if (tb != nullptr)
                    {
                        toolBarService->renderToolBarItems(tb->items);
                    }
                }
            }
        }
        ImGui::end();

        ImGui::popStyleVar(2);
    }

    void MainWindow::renderStatusBar()
    {
        ImGuiViewport const* viewport = ImGui::GetMainViewport();
        ImGui::setNextWindowSize(ImVec2(viewport->Size.x, STATUS_BAR_HEIGHT));
        ImGui::setNextWindowViewport(viewport->ID);

        ImGui::WindowFlags const flags = ImGui::WindowFlags::NoDecoration |
                                         ImGui::WindowFlags::NoMove |
                                         ImGui::WindowFlags::NoResize |
                                         ImGui::WindowFlags::NoSavedSettings |
                                         ImGui::WindowFlags::NoDocking;

        const ImGuiStyle& style = ImGui::getStyle();
        ImGui::pushStyleVar(ImGui::StyleVar::WindowRounding, 0.0f);
        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(style.WindowPadding.x, style.WindowPadding.y));

        if (ImGui::begin("StatusBar", nullptr, flags))
        {
            // Check if app wants to handle status bar rendering manually
            bool appHandledStatusBar = onRenderStatusBar();

            // If app didn't handle it, render default content
            if (!appHandledStatusBar)
            {
                windowService->renderStatusBarItems();
            }

            if (notificationIndicator)
            {
                ImVec2 windowPosition = ImGui::GetWindowPos();
                ImVec2 windowSize = ImGui::GetWindowSize();

                // Square icon that matches status bar height
                constexpr float ICON_SIZE = STATUS_BAR_HEIGHT - 4.0f; // 20px square icon
                constexpr float MARGIN_FROM_EDGE = 4.0f;              // Minimal margin for VS Code-like positioning

                // Position at the rightmost edge with minimal margin
                float rightX = windowPosition.x + windowSize.x - ICON_SIZE - MARGIN_FROM_EDGE;
                float centerY = windowPosition.y + (STATUS_BAR_HEIGHT * 0.5f) - (ICON_SIZE * 0.5f);

                ImGui::SetCursorPos(ImVec2(rightX - windowPosition.x, centerY - windowPosition.y));

                bool indicatorClicked = notificationIndicator->render();
                if (indicatorClicked)
                {
                    if (notificationPanel)
                    {
                        notificationPanel->toggle();
                    }
                }
            }
        }
        ImGui::end();

        ImGui::popStyleVar(2);
    }

#pragma endregion

#pragma region Commands

    void MainWindow::onOpenCommandPalette()
    {
        if (commandPalette)
        {
            commandPalette->open();
        }
    }

    void MainWindow::applySettings()
    {
        // Apply title bar visibility at runtime
        if (window != nullptr)
        {
            bool const showTitleBar = settingsService->get<bool>("ui/showTitleBar");
            int const desiredDecorated = showTitleBar ? GLFW_TRUE : GLFW_FALSE;
            if (glfwGetWindowAttrib(window, GLFW_DECORATED) != desiredDecorated)
            {
                glfwSetWindowAttrib(window, GLFW_DECORATED, desiredDecorated);
            }
        }

        // Load and apply theme settings with auto-detection support
        bool const autoDetectColorScheme = settingsService->get<bool>("ui/autoDetectColorScheme");
        bool const autoDetectHighContrast = settingsService->get<bool>("ui/autoDetectHighContrast");

        ThemeVariant themeToApply = ThemeVariant::Dark; // Default

        if (autoDetectColorScheme)
        {
            // Enable auto-detection in ThemeManager
            ThemeManager::get().setAutoDetectionEnabled(true);

            // Get the auto-detected theme
            themeToApply = ThemeManager::get().getAutoDetectedTheme();

            // If high contrast auto-detection is disabled, use the manual high contrast settings
            if (!autoDetectHighContrast)
            {
                auto systemService = tryGetService<SystemService>();

                SystemService::ColorScheme systemScheme = systemService->getSystemColorScheme();

                auto mapDisplayToEnumToken = [](String const& display) -> String
                {
                    if (display == "High Contrast")
                        return "HighContrast";

                    if (display == "Dark High Contrast")
                        return "DarkHighContrast";

                    if (display == "Light High Contrast")
                        return "LightHighContrast";
                    return display;
                };

                auto& registry = TypeRegistry::get();

                if (systemScheme == SystemService::ColorScheme::Dark)
                {
                    String darkTheme = settingsService->get<String>("ui/darkColorTheme");
                    String token = mapDisplayToEnumToken(darkTheme);

                    auto value = registry.enumStringToValue<ThemeVariant>(token);
                    if (value.hasValue())
                    {
                        themeToApply = *value;
                    }
                }
                else
                {
                    String lightTheme = settingsService->get<String>("ui/lightColorTheme");
                    String token = mapDisplayToEnumToken(lightTheme);

                    auto value = registry.enumStringToValue<ThemeVariant>(token);
                    if (value.hasValue())
                    {
                        themeToApply = *value;
                    }
                }
            }
        }
        else
        {
            // Disable auto-detection and use manual theme
            ThemeManager::get().setAutoDetectionEnabled(false);

            String const theme = settingsService->get<String>("ui/theme");
            auto mapDisplayToEnumToken = [](String const& display) -> String
            {
                if (display == "High Contrast")
                    return "HighContrast";
                if (display == "Dark High Contrast")
                    return "DarkHighContrast";
                if (display == "Light High Contrast")
                    return "LightHighContrast";
                return display;
            };
            String token = mapDisplayToEnumToken(theme);
            auto& registry = TypeRegistry::get();
            auto value = registry.enumStringToValue<ThemeVariant>(token);
            if (value.hasValue())
            {
                themeToApply = *value;
            }
        }

        ThemeManager::get().setTheme(themeToApply);

        // Load and apply accent color settings
        String const accentColorMode = settingsService->get<String>("ui/accentColor");
        if (accentColorMode == "system")
        {
            // Use system accent color from OS
            ThemeManager::get().applySystemAccentColor();
        }
        else if (accentColorMode == "theme")
        {
            // Use theme's own defined accent color
            ThemeManager::get().resetAccentToThemeDefault();
        }
        else
        {
            // Use specific color from centralized palette
            AccentColor selectedColor = AccentColorUtilities::fromString(accentColorMode);

            // For system and theme, fall back to default behavior
            if (selectedColor == AccentColor::System || selectedColor == AccentColor::Theme)
            {
                ThemeManager::get().resetAccentToThemeDefault();
                return;
            }

            // Convert to ImVec4 and apply
            Math::Vector4 colorVec = AccentColorUtilities::getColor(selectedColor).toVector4();
            ImVec4 accentColor = ImVec4(colorVec.data[0], colorVec.data[1], colorVec.data[2], colorVec.data[3]);
            ThemeManager::get().setAccentColor(accentColor);
        }
    }

    void MainWindow::onApplicationExit()
    {
        bool const confirmOnQuit = settingsService->get<bool>("ui/confirmOnQuit");
        if (confirmOnQuit)
        {
            showQuitConfirmationDialog = true;
        }
        else
        {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }
    }

    void MainWindow::onEditCopy()
    {
    }

    void MainWindow::onEditPaste()
    {
    }

    void MainWindow::onNavigateToPath(String const& path)
    {
        // TODO: Implement navigation to specific path
    }

    bool MainWindow::onCanNavigateBack() const
    {
        if (navigationService)
        {
            return navigationService->canNavigateBack();
        }
        return false;
    }

    bool MainWindow::onCanNavigateForward() const
    {
        if (navigationService)
        {
            return navigationService->canNavigateForward();
        }
        return false;
    }

    void MainWindow::onNavigateBack()
    {
        if (navigationService)
        {
            navigationService->navigateBack();
        }
    }

    void MainWindow::onNavigateForward()
    {
        if (navigationService)
        {
            navigationService->navigateForward();
        }
    }

    void MainWindow::onNotificationPanelOpen()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->show();
        MOSAIC_LOG_DEBUG("MainWindow", "Notification panel opened");
    }

    void MainWindow::onNotificationPanelClose()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->hide();
        MOSAIC_LOG_DEBUG("MainWindow", "Notification panel closed");
    }

    void MainWindow::onLayoutReset()
    {
        viewService->resetDockingLayout();
    }

    void MainWindow::onShowSettings()
    {
        viewService->openView("tool.settings");
    }

    void MainWindow::onApplicationAbout()
    {
        showAboutDialog = true;
    }

    void MainWindow::onShowKeybindings()
    {
        viewService->openView("tool.keybindings");
    }

    BuildInfoData MainWindow::getBuildInfo() const
    {
        return BuildInfoData{
            .version = "unknown",
            .buildTimestamp = "Unknown",
            .buildYear = "",
            .gitHash = "",
            .gitBranch = "",
            .gitTag = "",
        };
    }

    ExternalLibrariesData MainWindow::getExternalLibrariesData() const
    {
        return ExternalLibrariesData{};
    }

#pragma endregion

    void MainWindow::renderAppIcon()
    {
        if (appIcon != nullptr && appIcon->isLoaded)
        {
            float const iconSize = ImGui::GetFrameHeight() * 0.8f;

            ImGui::beginGroup();
            {
                ImVec2 const groupStart = ImGui::GetCursorPos();

                UI::withTransparentButton([&]()
                                          {
                                              float const yOffset = (ImGui::GetFrameHeight() - iconSize) - 8.0f;
                                              ImGui::SetCursorPosY(groupStart.y + yOffset);

                                              if (ImGui::ImageButton(
                                                      "##AppIcon",
                                                      reinterpret_cast<void*>(static_cast<intptr_t>(appIcon->textureId)),
                                                      ImVec2(iconSize, iconSize),
                                                      ImVec2(0, 0),
                                                      ImVec2(1, 1)))
                                              {
                                                  commandService->executeCommand("application.about");
                                              }
                                          });
            }
            ImGui::endGroup();
        }
    }

    void MainWindow::onRenderTitleBarLeft()
    {
    }

    void MainWindow::onRenderTitleBarCenter()
    {
        commandPalette->renderBar();
    }

    void MainWindow::onRenderTitleBarRight()
    {
    }

    void MainWindow::onViewFocused(String const& viewId)
    {
        View* view = viewService->getView(viewId);
        if (view != nullptr && view->getCategory() == ViewCategory::Document)
        {
            navigationService->addEntry(viewId);
        }
    }

    bool MainWindow::onViewClosed(String const& viewId)
    {
        View* view = viewService->getView(viewId);
        if (view == nullptr)
        {
            return true;
        }

        if (!view->canClose())
        {
            return false;
        }

        navigationService->removeEntry(viewId);

        return true;
    }

    void MainWindow::onViewCreated(String const& viewId)
    {
    }

    void MainWindow::handleDroppedFiles(Vector<String> const& files)
    {
        MOSAIC_LOG_INFO("DragDrop", "Processing {} dropped item(s)", files.getCount());

        auto commandService = tryGetService<CommandService>();
        if (commandService == nullptr)
        {
            return;
        }

        for (String const& filePath : files)
        {
            if (filePath.isEmpty())
            {
                continue;
            }

            Path const path(filePath);

            // Handle .mosaicpkg package install
            if (path.hasExtension())
            {
                String const extension = StringUtilities::toLower(path.extension());
                if (extension == ".mosaicpkg")
                {
                    auto marketplace = tryGetService<MarketplaceService>();
                    if (marketplace != nullptr)
                    {
                        NotificationService* notification = tryGetService<NotificationService>();

                        String notificationId;
                        if (notification)
                        {
                            notificationId = notification->addIndeterminateProgressNotification("Installing Extension", path.filename());
                        }

                        auto progressCb = [notification, notificationId](Mosaic::InstallProgress const& progress)
                        {
                            if (!notification || notificationId.isEmpty())
                            {
                                return;
                            }

                            if (progress.progress > 0.0f)
                            {
                                notification->convertToDeterminateProgress(notificationId, progress.progress);
                                notification->updateProgressWithMessage(notificationId, progress.progress, progress.message);
                            }
                            else
                            {
                                notification->convertToIndeterminateProgress(notificationId);
                                notification->updateNotification(notificationId, "Installing Extension", progress.message);
                            }
                        };

                        auto completeCb = [notification, notificationId](bool success, String const& errorMessage)
                        {
                            if (notification && !notificationId.isEmpty())
                            {
                                notification->dismissNotification(notificationId);
                            }

                            if (notification)
                            {
                                if (success)
                                {
                                    notification->showTemporarySuccess("Extension installed successfully");
                                }
                                else
                                {
                                    notification->showTemporaryError(errorMessage.isEmpty() ? String("Failed to install extension") : errorMessage);
                                }
                            }
                        };

                        marketplace->installExtensionFromPackage(filePath, progressCb, completeCb);
                    }
                    continue;
                }
            }

            if (FileUtilities::isDirectory(path))
            {
                commandService->executeCommand("folder.open", {filePath});
            }
            else if (FileUtilities::isRegularFile(path))
            {
                commandService->executeCommand("file.open", {filePath});
            }
            else
            {
                continue;
            }
        }
    }

    View* MainWindow::getActiveDocumentView() const
    {
        return nullptr;
    }

    void MainWindow::finalizeImGui()
    {
        if (window != nullptr)
        {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
        }
    }

    void MainWindow::finalizeWindow()
    {
        workspaceModule.reset();
        coreModule.reset();

        if (window != nullptr)
        {
            glfwDestroyWindow(window);
            window = nullptr;
        }

        glfwTerminate();
    }

#pragma region GLFW callbacks

    void MainWindow::glfwErrorCallback([[maybe_unused]] int error, [[maybe_unused]] char const* description)
    {
        MOSAIC_LOG_ERROR("GLFW", "GLFW Error {}: {}", error, description);
    }

    void MainWindow::glfwKeyCallback(GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, int mods)
    {
        MainWindow* app = static_cast<MainWindow*>(glfwGetWindowUserPointer(window));

        if (app == nullptr)
        {
            return;
        }

        if (app->splashWindow && app->showSplashWindow)
        {
            return;
        }

        if (action == GLFW_PRESS)
        {
            auto toKeyCode = [](int glfwKey) -> KeyCode
            {
                if (glfwKey >= GLFW_KEY_A && glfwKey <= GLFW_KEY_Z)
                {
                    return static_cast<KeyCode>(static_cast<int>(KeyCode::A) + (glfwKey - GLFW_KEY_A));
                }

                switch (glfwKey)
                {
                    case GLFW_KEY_COMMA:
                        return KeyCode::Comma;
                    case GLFW_KEY_TAB:
                        return KeyCode::Tab;
                    case GLFW_KEY_ESCAPE:
                        return KeyCode::Escape;
                    case GLFW_KEY_F1:
                        return KeyCode::F1;
                    case GLFW_KEY_F2:
                        return KeyCode::F2;
                    case GLFW_KEY_F3:
                        return KeyCode::F3;
                    case GLFW_KEY_F4:
                        return KeyCode::F4;
                    case GLFW_KEY_F5:
                        return KeyCode::F5;
                    case GLFW_KEY_F6:
                        return KeyCode::F6;
                    case GLFW_KEY_F7:
                        return KeyCode::F7;
                    case GLFW_KEY_F8:
                        return KeyCode::F8;
                    case GLFW_KEY_F9:
                        return KeyCode::F9;
                    case GLFW_KEY_F10:
                        return KeyCode::F10;
                    case GLFW_KEY_F11:
                        return KeyCode::F11;
                    case GLFW_KEY_F12:
                        return KeyCode::F12;
                    case GLFW_KEY_LEFT:
                        return KeyCode::Left;
                    case GLFW_KEY_RIGHT:
                        return KeyCode::Right;
                    case GLFW_KEY_UP:
                        return KeyCode::Up;
                    case GLFW_KEY_DOWN:
                        return KeyCode::Down;
                    default:
                        return KeyCode::None;
                }
            };

            auto toModifiers = [](int glfwMods) -> int
            {
                int m = 0;
                if (glfwMods & GLFW_MOD_CONTROL)
                    m |= Mod::Control;
                if (glfwMods & GLFW_MOD_SHIFT)
                    m |= Mod::Shift;
                if (glfwMods & GLFW_MOD_ALT)
                    m |= Mod::Alt;
                if (glfwMods & GLFW_MOD_SUPER)
                    m |= Mod::Super;
                return m;
            };

            auto isModifierKey = [](int glfwKey) -> bool
            {
                return glfwKey == GLFW_KEY_LEFT_SHIFT || glfwKey == GLFW_KEY_RIGHT_SHIFT ||
                       glfwKey == GLFW_KEY_LEFT_CONTROL || glfwKey == GLFW_KEY_RIGHT_CONTROL ||
                       glfwKey == GLFW_KEY_LEFT_ALT || glfwKey == GLFW_KEY_RIGHT_ALT ||
                       glfwKey == GLFW_KEY_LEFT_SUPER || glfwKey == GLFW_KEY_RIGHT_SUPER;
            };

            KeyCode const code = toKeyCode(key);
            int const m = toModifiers(mods);

            if (app->keybindingService->isCapturing())
            {
                // Allow ESC to cancel capture without recording a binding
                if (code == KeyCode::Escape)
                {
                    app->keybindingService->cancelCapture();
                    return;
                }

                if (isModifierKey(key))
                {
                    return;
                }

                if (app->keybindingService->handleKeyEvent(code, m))
                {
                    return;
                }
            }

            if (app->keybindingService->triggerByKey(code, m))
            {
                return;
            }

            app->onKeyPressed(key, mods);
        }
    }

    void MainWindow::glfwWindowSizeCallback(GLFWwindow* window, int width, int height)
    {
        MainWindow* app = static_cast<MainWindow*>(glfwGetWindowUserPointer(window));
        if (app != nullptr)
        {
            app->windowWidth = width;
            app->windowHeight = height;
        }
    }

    void MainWindow::glfwDropCallback(GLFWwindow* window, int count, char const** paths)
    {
        MainWindow* app = static_cast<MainWindow*>(glfwGetWindowUserPointer(window));
        if (app != nullptr)
        {
            Vector<String> files;
            files.reserve(count);

            for (int i = 0; i < count; ++i)
            {
                files.append(paths[i]);
            }
            app->handleDroppedFiles(files);
        }
    }

    void MainWindow::glfwWindowCloseCallback(GLFWwindow* window)
    {
        // Prevent the window from closing immediately
        glfwSetWindowShouldClose(window, GLFW_FALSE);

        MainWindow* app = static_cast<MainWindow*>(glfwGetWindowUserPointer(window));
        if (app != nullptr)
        {
            app->onApplicationExit();
        }
    }

    void MainWindow::glfwWindowMaximizeCallback([[maybe_unused]] GLFWwindow* window, [[maybe_unused]] int maximized)
    {
    }

#pragma endregion

#pragma region Splash window

    void MainWindow::updateSplashProgress(float progress, String const& status)
    {
        if (splashWindow && showSplashWindow && !initializationComplete)
        {
            splashWindow->setProgress(progress, status);

            // Only render if window and ImGui are properly initialized
            // Check if ImGui context exists and backends are initialized
            if (window != nullptr && ImGui::GetCurrentContext() != nullptr &&
                ImGui::GetIO().BackendRendererUserData != nullptr)
            {
                glfwPollEvents();

                glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);

                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();

                splashWindow->render(imageCache.get());

                ImGui::Render();
                ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

                // Complete the ImGui frame cycle with platform window updates
                GLFWwindow* currentContext = glfwGetCurrentContext();
                ImGui::UpdatePlatformWindows();
                ImGui::RenderPlatformWindowsDefault();
                glfwMakeContextCurrent(currentContext);

                glfwSwapBuffers(window);
            }
        }
    }

    void MainWindow::transitionFromSplashToMainWindow()
    {
        if (!splashMode || window == nullptr)
            return;

        MOSAIC_LOG_DEBUG("Window", "Transitioning from splash to main window");

        // Modify existing window properties instead of recreating it

        // Resize window to main application size
        glfwSetWindowSize(window, windowParameters.width, windowParameters.height);

        // Center the resized window
        GLFWmonitor* primaryMonitor = glfwGetPrimaryMonitor();
        GLFWvidmode const* mode = glfwGetVideoMode(primaryMonitor);
        int mainX = (mode->width - windowParameters.width) / 2;
        int mainY = (mode->height - windowParameters.height) / 2;
        glfwSetWindowPos(window, mainX, mainY);

        // Enable window decorations and make resizable
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowAttrib(window, GLFW_RESIZABLE, GLFW_TRUE);
        glfwSetWindowAttrib(window, GLFW_FLOATING, GLFW_FALSE);

        // Update window title for main application
        glfwSetWindowTitle(window, "Mosaic");

        splashMode = false;
        showSplashWindow = false;

        MOSAIC_LOG_DEBUG("Window", "Successfully transitioned to main window");
    }

#pragma endregion

    void MainWindow::initializeBuiltinModule()
    {
        MOSAIC_LOG_DEBUG("MainWindow", "Creating built-in workspace module...");

        coreModule = std::make_unique<CoreModule>();

        if (!coreModule->initialize())
        {
            MOSAIC_LOG_ERROR("MainWindow", "Failed to initialize core module");
            coreModule.reset();
            return;
        }

        workspaceModule = std::make_unique<WorkspaceModule>(this);

        if (!workspaceModule->initialize())
        {
            MOSAIC_LOG_ERROR("MainWindow", "Failed to initialize workspace builtin module");
            workspaceModule.reset();
            return;
        }

        MOSAIC_LOG_INFO("MainWindow", "Successfully initialized workspace builtin module");
    }
}
