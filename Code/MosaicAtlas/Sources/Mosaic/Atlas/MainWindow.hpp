#pragma once

#include "Mosaic/UI/MainWindow.hpp"

#ifdef MOSAIC_DEBUG_TESTS
#include "Mosaic/Atlas/Tests/TestManager.hpp"
#include "Mosaic/Atlas/Tests/TestModule.hpp"
#endif

namespace Mosaic::Atlas
{
    class MainWindow final : public Mosaic::UI::MainWindow
    {
    private:
        std::shared_ptr<Mosaic::UI::StatusBarItem> accountStatusItem;
        std::shared_ptr<Mosaic::UI::StatusBarItem> focusedViewStatusItem;
        std::shared_ptr<Mosaic::UI::StatusBarItem> selectionStatusItem;
        bool attemptedSignIn = false;
        Mosaic::CallbackHandle viewFocusedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;
        Mosaic::CallbackHandle selectionChangedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;

#ifdef MOSAIC_DEBUG_TESTS
        std::unique_ptr<Tests::TestManager> testManager;
        std::unique_ptr<Tests::TestModule> testModule;
#endif

    public:
        MainWindow();
        ~MainWindow() override;

        bool onInitializing() override;
        bool onInitialized() override;

        void onUpdate() override;

        void onRenderTitleBarLeft() override;
        void onRenderTitleBarRight() override;

        // Build information overrides
        BuildInfoData getBuildInfo() const override;
        ExternalLibrariesData getExternalLibrariesData() const override;

    private:
        void registerMenus();
        void registerToolBars();
    };
}
