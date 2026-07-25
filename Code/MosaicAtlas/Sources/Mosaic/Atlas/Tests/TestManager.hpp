#pragma once

#ifdef MOSAIC_DEBUG_TESTS

#include "Mosaic/UI/NotificationPanel.hpp"

#include <chrono>

namespace Mosaic
{
    class NotificationService;
    class CommandService;

    namespace UI
    {
        class MainWindow;
        class IWindowService;
    }
}

namespace Mosaic::Tests
{
    /// @brief Test manager for debugging and development testing
    /// Only available in DEBUG builds
    class TestManager final
    {
    private:
        UI::MainWindow* mainWindow = nullptr;
        UI::NotificationPanel* notificationPanel = nullptr;

        NotificationService& notificationService;
        CommandService& commandService;
        UI::IWindowService& windowService;

        // Fake task system for testing notifications
        bool fakeTaskRunning = false;
        String currentFakeTaskId;
        std::chrono::steady_clock::time_point fakeTaskStartTime;
        float fakeTaskDuration = 5.0f;  // 5 seconds

        // Second fake task system (non-cancellable) for testing
        bool fakeProcessRunning = false;
        String currentFakeProcessId;
        std::chrono::steady_clock::time_point fakeProcessStartTime;
        float fakeProcessDuration = 7.0f;  // 7 seconds

        // Third fake task system (indeterminate progress) for testing
        bool fakeAnalysisRunning = false;
        String currentFakeAnalysisId;
        std::chrono::steady_clock::time_point fakeAnalysisStartTime;
        float fakeAnalysisDuration = 4.0f;  // 4 seconds before converting to determinate

        // Fourth fake task system (indeterminate + cancellable progress) for testing
        bool fakeIndeterminateCancellableRunning = false;
        String currentFakeIndeterminateCancellableId;
        std::chrono::steady_clock::time_point fakeIndeterminateCancellableStartTime;
        float fakeIndeterminateCancellableDuration = 6.0f;  // 6 seconds of indeterminate

    public:
        TestManager();
        ~TestManager() = default;

        void initialize(UI::MainWindow* window, UI::NotificationPanel* panel);

        void update();  // Call from main update loop to update test tasks

        // Modal messages tests
        void testInfoMessageModal();
        void testWarningMessageModal();
        void testErrorMessageModal();
        void testMessageItems(bool modal);

        // Modeless message tests
        void testInfoMessageModeless();
        void testWarningMessageModeless();
        void testErrorMessageModeless();
        void testMessageItemsModeless();

        // Input tests
        void testInputBoxModal();
        void testInputBoxWithOptions();
        void testInputBoxPassword();
        void testInputBoxCancellation();
        void testInputBoxModeless();

        // Status Bar tests
        void testStatusBarItems();
        void testStatusBarMessages();
        void testStatusBarMessageTimeout();
        void testStatusBarMessageThenable();

        // Toast tests
        void testToastInfo();
        void testToastWarning();
        void testToastError();
        void testToastSuccess();
        void testMultipleToasts();
        void testCodiconToasts();

        // Notifications tests
        void testInfo();
        void testWarning();
        void testError();
        void testTemporaryInfo();
        void testTempWarning();
        void testTempError();
        void testNotificationWithActions();
        void testNotificationWithPrimaryAndSecondary();

        // Progress tests
        void testCancellableProgress();
        void testNonCancellableProgress();
        void testIndeterminateProgress();
        void testIndeterminateCancellableProgress();

        // Panel controls
        void openNotificationPanel();
        void closeNotificationPanel();

        // Internal fake task management
        void updateFakeTask();
        void updateFakeProcess();
        void updateFakeAnalysis();
        void updateFakeIndeterminateCancellable();

        void cancelFakeTask();
        void cancelFakeTask(String const& taskId);
        void cancelFakeAnalysis();
        void cancelFakeAnalysis(String const& taskId);
        void cancelFakeIndeterminateCancellable();
        void cancelFakeIndeterminateCancellable(String const& taskId);

    private:
        void startFakeTask();
        void startFakeProcess();
        void startFakeAnalysis();
        void startFakeIndeterminateCancellable();
    };
}

#endif
