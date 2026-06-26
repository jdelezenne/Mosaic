#pragma once

#include "Mosaic/Application.hpp"
#include "Mosaic/Shell/MainWindow.hpp"

namespace Mosaic::Shell
{
    class Application final : public Mosaic::Application
    {
    public:
        Application();
        ~Application() override;

    protected:
        String getName() override
        {
            return "Mosaic Shell";
        }

        std::unique_ptr<Mosaic::UI::MainWindow> createMainWindow() override
        {
            return std::make_unique<Shell::MainWindow>();
        }

        bool onInitializing() override;
    };
}
