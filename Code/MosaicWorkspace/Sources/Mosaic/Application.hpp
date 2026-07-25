#pragma once

#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/MainWindow.hpp"

namespace Mosaic
{
    class SettingsService;
    class LogService;
    class ExtensionService;
    class SystemService;
}

namespace Mosaic
{
    class Application
    {
    private:
        bool initialized = false;
        bool readyCallbackExecuted = false;

        // Service management
        ServiceContainer serviceContainer;
        ServiceContext serviceContext;

        // Services
        SystemService* systemService = nullptr;
        SettingsService* settingsService = nullptr;
        ExtensionService* extensionService = nullptr;

        // Main window
        std::unique_ptr<UI::MainWindow> mainWindow;

    public:
        Application();
        virtual ~Application();

        // Service container access
        ServiceContainer const& getServiceContainer() const
        {
            return serviceContainer;
        }

        // Application lifecycle
        bool initialize();
        void finalize();
        void run();

        virtual String getName()
        {
            return "Mosaic";
        }

        virtual std::unique_ptr<UI::MainWindow> createMainWindow()
        {
            return std::make_unique<UI::MainWindow>();
        }

        /// Extensions treated as built-in for this app (always loaded, not user-disableable).
        /// Shell returns empty; branded apps like Atlas can declare core UI here.
        virtual Vector<ExtensionService::BuiltInExtension> getBuiltInExtensions() const
        {
            return {};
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

    private:
        // Service initialization
        bool initializeSystemService();
        bool initializeLogService();
        bool initializeExtensionService();

        void registerLogSettings();
        bool applyLogSettings();

        void registerBuiltinProviders();
    };
}
