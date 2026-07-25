#pragma once

#include "Mosaic/Application.hpp"
#include "Mosaic/Atlas/MainWindow.hpp"

namespace Mosaic::Atlas
{
    class Application final : public Mosaic::Application
    {
    public:
        Application();
        ~Application() override;

    protected:
        String getName() override
        {
            return "Mosaic Atlas";
        }

        std::unique_ptr<Mosaic::UI::MainWindow> createMainWindow() override
        {
            return std::make_unique<Atlas::MainWindow>();
        }

        Vector<ExtensionService::BuiltInExtension> getBuiltInExtensions() const override;

        bool onInitializing() override;
    };
}
