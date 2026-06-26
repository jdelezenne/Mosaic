#ifdef MOSAIC_DEBUG_TESTS

#include "Mosaic/Shell/Tests/TestModule.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Providers/CommandProvider.hpp"
#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Shell/Tests/TestManager.hpp"
#include "Mosaic/UI/MenuProvider.hpp"

namespace Mosaic::Tests
{
    TestModule::TestModule(TestManager* manager)
        : testManager(manager)
    {
    }

    bool TestModule::initialize()
    {
        if (testManager == nullptr)
        {
            MOSAIC_LOG_ERROR("TestModule", "TestManager is null, cannot contribute providers");
            return false;
        }

        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        auto commandProvider = std::make_unique<CommandProvider>(
            createTestCommands(),
            Vector<CommandCategoryInfo>{
                {"tests", "Tests", "🧪"},
                {"tests.modal", "Modal Tests", "$(zap)"},
                {"tests.modeless", "Modeless Tests", "$(loading)"},
                {"tests.input", "Input Tests", "$(keyboard)"},
                {"tests.statusbar", "Status Bar Tests", "$(layout-statusbar)"},
                {"tests.toasts", "Toast Tests", "$(bell)"},
                {"tests.notifications", "Notification Tests", "$(bell)"}});
        providerService.registerProvider(this, std::move(commandProvider));

        // Create and register menu provider
        auto menuProvider = std::make_unique<UI::MenuProvider>(createTestMenus());
        providerService.registerProvider(this, std::move(menuProvider));

        MOSAIC_LOG_DEBUG("TestModule", "Successfully contributed test providers");
        return true;
    }

    void TestModule::finalize()
    {
    }

    Vector<CommandInfo> TestModule::createTestCommands()
    {
        Vector<CommandInfo> commands;

        // Modal Dialog Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.modal.info",
            .title = "Modal Info",
            .category = "tests.modal",
            .icon = "$(info)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInfoMessageModal();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modal.warning",
            .title = "Modal Warning",
            .category = "tests.modal",
            .icon = "$(warning)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testWarningMessageModal();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modal.error",
            .title = "Modal Error",
            .category = "tests.modal",
            .icon = "$(error)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testErrorMessageModal();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modal.items",
            .title = "Message Items Dialog",
            .category = "tests.modal",
            .icon = "$(lock)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testMessageItems(true);
            }});

        // Modeless Dialog Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.modeless.info",
            .title = "Info Dialog",
            .category = "tests.modeless",
            .icon = "$(info)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInfoMessageModeless();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modeless.warning",
            .title = "Warning Dialog",
            .category = "tests.modeless",
            .icon = "$(warning)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testWarningMessageModeless();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modeless.error",
            .title = "Error Dialog",
            .category = "tests.modeless",
            .icon = "$(error)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testErrorMessageModeless();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.modeless.items",
            .title = "Message Items Dialog",
            .category = "tests.modeless",
            .icon = "$(settings)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testMessageItems(false);
            }});

        // Input Dialog Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.input.modal",
            .title = "Modal Input",
            .category = "tests.input",
            .icon = "$(keyboard)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInputBoxModal();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.input.modeless",
            .title = "Modeless Input",
            .category = "tests.input",
            .icon = "$(keyboard)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInputBoxModeless();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.input.options",
            .title = "Input with Options",
            .category = "tests.input",
            .icon = "$(gear)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInputBoxWithOptions();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.input.password",
            .title = "Password Input",
            .category = "tests.input",
            .icon = "$(lock)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInputBoxPassword();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.input.cancellation",
            .title = "Input with Cancellation",
            .category = "tests.input",
            .icon = "$(debug-disconnect)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testInputBoxCancellation();
            }});

        // Status Bar Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.statusbar.items",
            .title = "Status Bar Items",
            .category = "tests.statusbar",
            .icon = "$(symbol-text)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testStatusBarItems();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.statusbar.messages",
            .title = "Status Messages",
            .category = "tests.statusbar",
            .icon = "$(comment)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testStatusBarMessages();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.statusbar.timeout",
            .title = "Message Timeout",
            .category = "tests.statusbar",
            .icon = "$(clock)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testStatusBarMessageTimeout();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.statusbar.promise",
            .title = "Message with Promise",
            .category = "tests.statusbar",
            .icon = "$(sync)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testStatusBarMessageThenable();
            }});

        // Toast Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.info",
            .title = "Info Toast",
            .category = "tests.toasts",
            .icon = "$(info)",
            .hidden = true,
            .handler = [this](CommandArguments const&)
            {
                testManager->testToastInfo();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.warning",
            .title = "Warning Toast",
            .category = "tests.toasts",
            .icon = "$(warning)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testToastWarning();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.error",
            .title = "Error Toast",
            .category = "tests.toasts",
            .icon = "$(error)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testToastError();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.success",
            .title = "Success Toast",
            .category = "tests.toasts",
            .icon = "$(check)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testToastSuccess();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.multiple",
            .title = "Multiple Toasts",
            .category = "tests.toasts",
            .icon = "$(more)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testMultipleToasts();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.toasts.codicon",
            .title = "Codicon Toasts",
            .category = "tests.toasts",
            .icon = "$(star)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testCodiconToasts();
            }});

        // Notification Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.info",
            .title = "Info Notification",
            .category = "tests.notifications",
            .icon = "$(info)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testInfo();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.warning",
            .title = "Warning Notification",
            .category = "tests.notifications",
            .icon = "$(warning)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testWarning();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.error",
            .title = "Error Notification",
            .category = "tests.notifications",
            .icon = "$(error)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testError();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.temp.info",
            .title = "Temporary Info",
            .category = "tests.notifications",
            .icon = "$(clock)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testTemporaryInfo();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.temp.warning",
            .title = "Temporary Warning",
            .category = "tests.notifications",
            .icon = "$(clock)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testTempWarning();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.temp.error",
            .title = "Temporary Error",
            .category = "tests.notifications",
            .icon = "$(clock)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testTempError();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.progress.cancellable",
            .title = "Cancellable Progress",
            .category = "tests.notifications",
            .icon = "$(play)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testCancellableProgress();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.progress.noncancellable",
            .title = "Non-Cancellable Progress",
            .category = "tests.notifications",
            .icon = "$(gear)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testNonCancellableProgress();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.progress.indeterminate",
            .title = "Indeterminate Progress",
            .category = "tests.notifications",
            .icon = "$(search)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testIndeterminateProgress();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.progress.indeterminate.cancellable",
            .title = "Indeterminate + Cancellable",
            .category = "tests.notifications",
            .icon = "$(sync)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testIndeterminateCancellableProgress();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.panel.open",
            .title = "Open Panel",
            .category = "tests.notifications",
            .icon = "$(chevron-right)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->openNotificationPanel();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.panel.close",
            .title = "Close Panel",
            .category = "tests.notifications",
            .icon = "$(x)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->closeNotificationPanel();
            }});

        // Notification Actions Commands
        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.actions.basic",
            .title = "Notification with Actions",
            .category = "tests.notifications",
            .icon = "$(bell)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testNotificationWithActions();
            }});

        commands.emplaceLast(CommandInfo{
            .id = "tests.notifications.actions.primary",
            .title = "Notification with Primary Action",
            .category = "tests.notifications",
            .icon = "$(debug-continue)",
            .hidden = true,
            .handler = [this](CommandArguments const)
            {
                testManager->testNotificationWithPrimaryAndSecondary();
            }});

        return commands;
    }

    Vector<UI::MenuInfo> TestModule::createTestMenus()
    {
        Vector<UI::MenuInfo> menus;

        // Create the main Tests menu
        UI::MenuInfo testsMenu;
        testsMenu.id = "tests";
        testsMenu.title = "🧪 Tests";

        // Modal submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.modal.submenu",
            .label = "Modal",
            .icon = "$(zap)",
            .group = "modal",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.modal.info"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modal.warning"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modal.error"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modal.items"}}});

        // Modeless submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.modeless.submenu",
            .label = "Modeless",
            .icon = "$(loading)",
            .group = "modal",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.modeless.info"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modeless.warning"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modeless.error"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.modeless.items"}}});

        // Input submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.input.submenu",
            .label = "Input",
            .icon = "$(keyboard)",
            .group = "input",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.input.modal"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.input.modeless"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.input.options"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.input.password"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.input.cancellation"}}});

        // Status Bar submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.statusbar.submenu",
            .label = "Status Bar",
            .icon = "$(layout-statusbar)",
            .group = "ui",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.statusbar.items"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.statusbar.messages"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.statusbar.timeout"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.statusbar.promise"}}});

        // Toasts submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.toasts.submenu",
            .label = "Toasts",
            .icon = "$(bell)",
            .group = "notifications",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.info"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.warning"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.error"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.success"},
                {.type = UI::MenuItemType::Separator, .group = "advanced"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.multiple"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.toasts.codicon"}}});

        // Notifications submenu
        testsMenu.items.emplaceLast(UI::MenuItemInfo{
            .type = UI::MenuItemType::Submenu,
            .id = "tests.notifications.submenu",
            .label = "Notifications",
            .icon = "$(bell)",
            .group = "notifications",
            .children = {
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.info"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.warning"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.error"},
                {.type = UI::MenuItemType::Separator, .group = "temp"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.temp.info"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.temp.warning"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.temp.error"},
                {.type = UI::MenuItemType::Separator, .group = "progress"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.progress.cancellable"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.progress.noncancellable"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.progress.indeterminate"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.progress.indeterminate.cancellable"},
                {.type = UI::MenuItemType::Separator, .group = "actions"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.actions.basic"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.actions.primary"},
                {.type = UI::MenuItemType::Separator, .group = "panel"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.panel.open"},
                {.type = UI::MenuItemType::Command, .commandId = "tests.notifications.panel.close"}}});

        menus.append(testsMenu);
        return menus;
    }
}

#endif
