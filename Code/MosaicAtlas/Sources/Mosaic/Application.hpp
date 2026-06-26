#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NavigationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/MainWindow.hpp"

namespace Mosaic
{
    class SystemService;
    class SettingsService;
    class LogService;
    class ExtensionService;
    class ViewService;
    class KeybindingService;

    struct ApplicationSettings final
    {
        Vector<String> recentPaths;
        Vector<String> bookmarks;
    };

    class Application final
    {
    private:
        bool initialized = false;

        // Service management
        ServiceContainer serviceContainer;
        ServiceContext serviceContext;

        // Services
        SystemService* systemService = nullptr;
        SettingsService* settingsService = nullptr;
        ExtensionService* extensionService = nullptr;

        // Application state
        ApplicationSettings settings;
        String defaultPath;

        // Main window
        std::unique_ptr<UI::MainWindow> mainWindow;

    public:
        Application();
        ~Application();

        // Service container access
        ServiceContainer& getServiceContainer()
        {
            return serviceContainer;
        }

        // Access to services (prefer ServiceContainer for new code)
        SystemService* getSystemService() const
        {
            return serviceContainer.getService<SystemService>();
        }

        SettingsService* getSettingsService() const
        {
            return serviceContainer.getService<SettingsService>();
        }

        ExtensionService* getExtensionService() const
        {
            return serviceContainer.getService<ExtensionService>();
        }

        // Application lifecycle
        bool initialize();
        void finalize();
        void run();

        // Settings
        ApplicationSettings const& getSettings() const
        {
            return settings;
        }

        void setSettings(ApplicationSettings const& value);
        void loadSettings();
        void saveSettings();

        // File operations
        void openPath(String const& path);

    private:
        // Service initialization
        bool initializeSystemService();
        bool initializeLogService();
        bool applyLogSettings();
        bool initializeExtensionService();
        void registerBuiltinProviders();
        void registerExtensionSettings();
    };
}
