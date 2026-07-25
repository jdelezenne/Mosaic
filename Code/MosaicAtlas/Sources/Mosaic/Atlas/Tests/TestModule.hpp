#pragma once

#ifdef MOSAIC_DEBUG_TESTS

#include "Mosaic/Extensions/Module.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/UI/MenuProvider.hpp"

namespace Mosaic::Tests
{
    class TestManager;

    /// @brief Module that contributes test commands and menus to the application
    /// Only available in DEBUG builds
    class TestModule final : public Module
    {
    private:
        TestManager* testManager = nullptr;

    public:
        TestModule(TestManager* manager);
        ~TestModule() override = default;

        bool initialize() override;
        void finalize() override;

    private:
        /// @brief Create command handlers for all test methods
        Vector<CommandInfo> createTestCommands();

        /// @brief Create menu structure for tests
        Vector<UI::MenuInfo> createTestMenus();
    };
}

#endif
