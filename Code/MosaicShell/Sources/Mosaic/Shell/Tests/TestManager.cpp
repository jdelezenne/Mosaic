#ifdef MOSAIC_DEBUG_TESTS

#include "Mosaic/Shell/Tests/TestManager.hpp"

#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/MainWindow.hpp"

#include <algorithm>

namespace Mosaic::Tests
{

    TestManager::TestManager()
        : notificationService(Mosaic::getService<NotificationService>())
        , commandService(Mosaic::getService<CommandService>())
        , windowService(Mosaic::getService<UI::IWindowService>())
    {
    }

    void TestManager::initialize(UI::MainWindow* window, UI::NotificationPanel* panel)
    {
        mainWindow = window;
        notificationPanel = panel;
    }

    void TestManager::update()
    {
        updateFakeTask();
        updateFakeProcess();
        updateFakeAnalysis();
        updateFakeIndeterminateCancellable();
    }

    void TestManager::testInfo()
    {
        notificationService.addNotification("Information", "This is a test info notification", NotificationType::Info);
        MOSAIC_LOG_DEBUG("TestManager", "Created test info notification");
    }

    void TestManager::testWarning()
    {
        notificationService.addNotification("Warning", "This is a test warning notification", NotificationType::Warning);
        MOSAIC_LOG_DEBUG("TestManager", "Created test warning notification");
    }

    void TestManager::testError()
    {
        notificationService.addNotification("Error", "This is a test error notification", NotificationType::Error);
        MOSAIC_LOG_DEBUG("TestManager", "Created test error notification");
    }

    void TestManager::testTemporaryInfo()
    {
        notificationService.showTemporaryInfo("This temporary info will disappear in 3 seconds", 3);
        MOSAIC_LOG_DEBUG("TestManager", "Created temporary info notification");
    }

    void TestManager::testTempWarning()
    {
        notificationService.showTemporaryWarning("This temporary warning will disappear in 4 seconds", 4);
        MOSAIC_LOG_DEBUG("TestManager", "Created temporary warning notification");
    }

    void TestManager::testTempError()
    {
        notificationService.showTemporaryError("This temporary error will disappear in 5 seconds", 5);
        MOSAIC_LOG_DEBUG("TestManager", "Created temporary error notification");
    }

    void TestManager::testNotificationWithActions()
    {
        NotificationData::NotificationAction remindLater;
        remindLater.id = "remind";
        remindLater.label = "Remind Me Later";
        remindLater.dismissOnClick = true;
        remindLater.callback = [&](String const&)
        {
            notificationService.showTemporaryInfo("We'll remind you later.", 3);
        };

        NotificationData::NotificationAction viewNotes;
        viewNotes.id = "notes";
        viewNotes.label = "View Notes";
        viewNotes.dismissOnClick = false;
        viewNotes.callback = [&](String const&)
        {
            notificationService.showTemporaryInfo("Opening release notes...", 2);
        };

        Vector<NotificationData::NotificationAction> actions;
        actions.append(remindLater);
        actions.append(viewNotes);

        notificationService.addNotificationWithActions("Update Available",
                                                       "A new version is ready to install.",
                                                       actions,
                                                       NotificationType::Info);
    }

    void TestManager::testNotificationWithPrimaryAndSecondary()
    {
        NotificationData::NotificationAction restartNow;
        restartNow.id = "restart";
        restartNow.label = "Restart Now";
        restartNow.isPrimary = true;
        restartNow.dismissOnClick = true;
        restartNow.callback = [&](String const&)
        {
            notificationService.showTemporarySuccess("Restarting...", 2);
        };

        NotificationData::NotificationAction later;
        later.id = "later";
        later.label = "Later";
        later.dismissOnClick = true;
        later.callback = [&](String const&)
        {
            notificationService.showTemporaryInfo("Will restart later.", 2);
        };

        Vector<NotificationData::NotificationAction> actions;
        actions.append(restartNow);
        actions.append(later);

        notificationService.addNotificationWithActions("Restart Required",
                                                       "Changes will take effect after restart.",
                                                       actions,
                                                       NotificationType::Warning);
    }

    void TestManager::testCancellableProgress()
    {
        startFakeTask();
    }

    void TestManager::testNonCancellableProgress()
    {
        startFakeProcess();
    }

    void TestManager::testIndeterminateProgress()
    {
        startFakeAnalysis();
    }

    void TestManager::testIndeterminateCancellableProgress()
    {
        startFakeIndeterminateCancellable();
    }

    void TestManager::openNotificationPanel()
    {
        commandService.executeCommand("notification.openPanel");

        MOSAIC_LOG_DEBUG("TestManager", "Opened notification panel via menu");
    }

    void TestManager::closeNotificationPanel()
    {
        commandService.executeCommand("notification.closePanel");

        MOSAIC_LOG_DEBUG("TestManager", "Closed notification panel via menu");
    }

    void TestManager::testToastInfo()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->showToastMessage("This is an info toast message", NotificationType::Info);
        MOSAIC_LOG_DEBUG("TestManager", "Created info toast");
    }

    void TestManager::testToastWarning()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->showToastMessage("This is a warning toast message", NotificationType::Warning);
        MOSAIC_LOG_DEBUG("TestManager", "Created warning toast");
    }

    void TestManager::testToastError()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->showToastMessage("This is an error toast message", NotificationType::Error);
        MOSAIC_LOG_DEBUG("TestManager", "Created error toast");
    }

    void TestManager::testToastSuccess()
    {
        if (!notificationPanel)
        {
            return;
        }

        notificationPanel->showToastMessage("This is a success toast message", NotificationType::Success);
        MOSAIC_LOG_DEBUG("TestManager", "Created success toast");
    }

    void TestManager::testMultipleToasts()
    {
        if (!notificationPanel)
        {
            return;
        }

        // Create multiple toasts with slight delays to demonstrate stacking
        notificationPanel->showToastMessage("First toast - Info", NotificationType::Info);

        // Use a small delay to show stacking behavior
        auto start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 100)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("Second toast - Warning", NotificationType::Warning);

        start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 100)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("Third toast - Success", NotificationType::Success);

        start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 100)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("Fourth toast - Error", NotificationType::Error);

        MOSAIC_LOG_DEBUG("TestManager", "Created multiple toasts for stacking test");
    }

    void TestManager::testCodiconToasts()
    {
        if (!notificationPanel)
        {
            return;
        }

        // Test various codicons in toast messages
        notificationPanel->showToastMessage("File $(save) saved successfully", NotificationType::Success);

        // Add a small delay between toasts to see them better
        auto start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 200)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("$(warning) Configuration issue detected", NotificationType::Warning);

        start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 200)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("$(error) Failed to $(open) file", NotificationType::Error);

        start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 200)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("$(play) Starting process $(gear)", NotificationType::Info);

        start = std::chrono::steady_clock::now();
        while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count() < 200)
        {
            // Brief pause
        }

        notificationPanel->showToastMessage("$(check) Task completed $(star)", NotificationType::Success);

        MOSAIC_LOG_DEBUG("TestManager", "Created codicon test toasts");
    }

    void TestManager::startFakeTask()
    {
        if (fakeTaskRunning)
        {
            // Cancel existing task
            cancelFakeTask();
        }

        // Start new fake task
        fakeTaskRunning = true;
        fakeTaskStartTime = std::chrono::steady_clock::now();

        currentFakeTaskId = notificationService.addProgressNotificationWithCancel(
            "Processing Data",
            "Starting fake task for demonstration...",
            0.0f,
            [this](String const& taskId)
            {
                this->cancelFakeTask(taskId);

                MOSAIC_LOG_DEBUG("TestManager", "Started cancellable fake task with notification ID: {}", currentFakeTaskId);
            });
    }

    void TestManager::updateFakeTask()
    {
        if (!fakeTaskRunning)
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - fakeTaskStartTime).count() / 1000.0f;
        float progress = std::clamp(elapsed / fakeTaskDuration, 0.0f, 1.0f);

        // Update progress with different messages based on progress
        String message;
        if (progress < 0.3f)
        {
            message = "Initializing components...";
        }
        else if (progress < 0.6f)
        {
            message = "Processing data files...";
        }
        else if (progress < 0.9f)
        {
            message = "Finalizing operations...";
        }
        else
        {
            message = "Almost complete...";
        }

        notificationService.updateProgressWithMessage(currentFakeTaskId, progress, message);

        if (progress >= 1.0f)
        {
            notificationService.updateProgressWithMessage(currentFakeTaskId, 1.0f, "Task completed successfully!");

            notificationService.showTemporarySuccess("Fake task has finished processing", 4);

            fakeTaskRunning = false;
            currentFakeTaskId.removeAll();

            MOSAIC_LOG_DEBUG("TestManager", "Fake task completed");
        }
    }

    void TestManager::cancelFakeTask(String const& taskId)
    {
        if (!fakeTaskRunning || taskId != currentFakeTaskId)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("TestManager", "Cancelling fake task with notification ID: {}", taskId);

        // Stop the fake task
        fakeTaskRunning = false;
        currentFakeTaskId.removeAll();

        notificationService.cancelNotification(taskId);
    }

    void TestManager::cancelFakeTask()
    {
        // Call the callback version with the current task ID
        cancelFakeTask(currentFakeTaskId);
    }

    void TestManager::startFakeProcess()
    {
        // Don't start if already running
        if (fakeProcessRunning)
        {
            MOSAIC_LOG_WARNING("TestManager", "Fake process already running");
            return;
        }

        // Start new fake process
        fakeProcessRunning = true;
        fakeProcessStartTime = std::chrono::steady_clock::now();

        currentFakeProcessId = notificationService.addProgressNotification(
            "Processing Files",
            "Starting file processing operation...",
            0.0f);

        MOSAIC_LOG_DEBUG("TestManager", "Started non-cancellable fake process with notification ID: {}", currentFakeProcessId);
    }

    void TestManager::updateFakeProcess()
    {
        if (!fakeProcessRunning)
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - fakeProcessStartTime).count() / 1000.0f;
        float progress = std::clamp(elapsed / fakeProcessDuration, 0.0f, 1.0f);

        // Update progress with different messages based on progress
        String message;
        if (progress < 0.2f)
        {
            message = "Scanning directory structure...";
        }
        else if (progress < 0.4f)
        {
            message = "Analyzing file metadata...";
        }
        else if (progress < 0.6f)
        {
            message = "Processing file contents...";
        }
        else if (progress < 0.8f)
        {
            message = "Optimizing data structures...";
        }
        else
        {
            message = "Finalizing process...";
        }

        notificationService.updateProgressWithMessage(currentFakeProcessId, progress, message);

        if (progress >= 1.0f)
        {
            notificationService.updateProgressWithMessage(currentFakeProcessId, 1.0f, "File processing failed!");

            notificationService.showTemporaryError("Fake task has failed!", 6);

            fakeProcessRunning = false;
            currentFakeProcessId.removeAll();

            MOSAIC_LOG_DEBUG("TestManager", "Fake process completed");
        }
    }

    void TestManager::startFakeAnalysis()
    {
        // Don't start if already running
        if (fakeAnalysisRunning)
        {
            MOSAIC_LOG_WARNING("TestManager", "Fake analysis already running");
            return;
        }

        // Start new fake analysis
        fakeAnalysisRunning = true;
        fakeAnalysisStartTime = std::chrono::steady_clock::now();

        currentFakeAnalysisId = notificationService.addIndeterminateProgressNotification(
            "Analyzing Data",
            "Starting data analysis process...");

        MOSAIC_LOG_DEBUG("TestManager", "Started indeterminate fake analysis with notification ID: {}", currentFakeAnalysisId);
    }

    void TestManager::updateFakeAnalysis()
    {
        if (!fakeAnalysisRunning)
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - fakeAnalysisStartTime).count() / 1000.0f;

        // Phase 1: Indeterminate progress for the first 4 seconds
        if (elapsed < fakeAnalysisDuration)
        {
            // Update message periodically during indeterminate phase
            String message;
            float cycleTime = fmod(elapsed, 2.0f); // 2 second message cycle

            if (cycleTime < 0.5f)
            {
                message = "Initializing analysis engine...";
            }
            else if (cycleTime < 1.0f)
            {
                message = "Loading data structures...";
            }
            else if (cycleTime < 1.5f)
            {
                message = "Scanning for patterns...";
            }
            else
            {
                message = "Preparing analysis algorithms...";
            }

            notificationService.updateNotification(currentFakeAnalysisId, "Analyzing Data", message);
        }
        // Phase 2: Convert to determinate progress and complete over next 3 seconds
        else
        {
            float determinateElapsed = elapsed - fakeAnalysisDuration;
            float determinateDuration = 3.0f; // 3 seconds for determinate phase
            float progress = std::clamp(determinateElapsed / determinateDuration, 0.0f, 1.0f);

            if (determinateElapsed < 0.1f)
            {
                notificationService.convertToDeterminateProgress(currentFakeAnalysisId, 0.0f);
                MOSAIC_LOG_DEBUG("TestManager", "Converted to determinate progress");
            }

            // Update determinate progress with different messages
            String message;
            if (progress < 0.3f)
            {
                message = "Processing core algorithms...";
            }
            else if (progress < 0.6f)
            {
                message = "Computing statistical models...";
            }
            else if (progress < 0.9f)
            {
                message = "Generating analysis report...";
            }
            else
            {
                message = "Finalizing results...";
            }

            notificationService.updateProgressWithMessage(currentFakeAnalysisId, progress, message);

            if (progress >= 1.0f)
            {
                notificationService.updateProgressWithMessage(currentFakeAnalysisId, 1.0f, "Analysis completed successfully!");

                notificationService.showTemporarySuccess("Data analysis has finished successfully", 5);

                fakeAnalysisRunning = false;
                currentFakeAnalysisId.removeAll();

                MOSAIC_LOG_DEBUG("TestManager", "Fake analysis completed");
            }
        }
    }

    void TestManager::cancelFakeAnalysis(String const& taskId)
    {
        if (!fakeAnalysisRunning || taskId != currentFakeAnalysisId)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("TestManager", "Cancelling fake analysis with notification ID: {}", taskId);

        // Stop the fake analysis
        fakeAnalysisRunning = false;
        currentFakeAnalysisId.removeAll();

        notificationService.cancelNotification(taskId);
    }

    void TestManager::cancelFakeAnalysis()
    {
        // Call the callback version with the current analysis ID
        cancelFakeAnalysis(currentFakeAnalysisId);
    }

    void TestManager::startFakeIndeterminateCancellable()
    {
        if (fakeIndeterminateCancellableRunning)
        {
            // Cancel existing task
            cancelFakeIndeterminateCancellable();
        }

        // Start new fake indeterminate cancellable task
        fakeIndeterminateCancellableRunning = true;
        fakeIndeterminateCancellableStartTime = std::chrono::steady_clock::now();

        currentFakeIndeterminateCancellableId = notificationService.addIndeterminateProgressNotificationWithCancel(
            "Processing Complex Data",
            "Starting complex indeterminate processing with cancel option...",
            [this](String const& taskId)
            {
                this->cancelFakeIndeterminateCancellable(taskId);

                MOSAIC_LOG_DEBUG("TestManager", "Started indeterminate cancellable fake task with notification ID: {}", currentFakeIndeterminateCancellableId);
            });
    }

    void TestManager::updateFakeIndeterminateCancellable()
    {
        if (!fakeIndeterminateCancellableRunning)
        {
            return;
        }

        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - fakeIndeterminateCancellableStartTime).count() / 1000.0f;

        // Keep it indeterminate for the entire duration
        if (elapsed < fakeIndeterminateCancellableDuration)
        {
            // Update message periodically during indeterminate phase
            String message;
            float cycleTime = fmod(elapsed, 3.0f); // 3 second message cycle

            if (cycleTime < 0.75f)
            {
                message = "Analyzing complex data patterns...";
            }
            else if (cycleTime < 1.5f)
            {
                message = "Processing neural network layers...";
            }
            else if (cycleTime < 2.25f)
            {
                message = "Optimizing decision matrices...";
            }
            else
            {
                message = "Validating computational models...";
            }

            notificationService.updateNotification(currentFakeIndeterminateCancellableId, "Processing Complex Data", message);
        }
        else
        {
            notificationService.updateNotification(currentFakeIndeterminateCancellableId, "Processing Complete", "Complex data processing completed successfully!");

            notificationService.showTemporarySuccess("Complex indeterminate processing completed", 4);

            fakeIndeterminateCancellableRunning = false;
            currentFakeIndeterminateCancellableId.removeAll();

            MOSAIC_LOG_DEBUG("TestManager", "Fake indeterminate cancellable task completed");
        }
    }

    void TestManager::cancelFakeIndeterminateCancellable(String const& taskId)
    {
        if (!fakeIndeterminateCancellableRunning || taskId != currentFakeIndeterminateCancellableId)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("TestManager", "Cancelling fake indeterminate cancellable task with notification ID: {}", taskId);

        // Stop the fake task
        fakeIndeterminateCancellableRunning = false;
        currentFakeIndeterminateCancellableId.removeAll();

        notificationService.cancelNotification(taskId);
    }

    void TestManager::cancelFakeIndeterminateCancellable()
    {
        // Call the callback version with the current task ID
        cancelFakeIndeterminateCancellable(currentFakeIndeterminateCancellableId);
    }
#pragma region Messages

    void TestManager::testInfoMessageModal()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showInformationMessage()...");
        auto thenable = windowService.showInformationMessage(
            "$(info) Information Dialog",
            {"$(check) OK", "$(info) Details"});
        thenable->onResolve(
            [](String const& result)
            {
                MOSAIC_LOG_INFO("TestManager", "Information dialog resolved with result: '{}'", result);
            });
    }

    void TestManager::testWarningMessageModal()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showWarningMessage()...");

        auto thenable = windowService.showWarningMessage(
            "$(warning) Warning Dialog",
            {"$(check) Proceed", "$(x) Cancel"});
        thenable->onResolve(
            [](String const& result)
            {
                MOSAIC_LOG_INFO("TestManager", "Warning dialog resolved with result: '{}'", result);
            });
    }

    void TestManager::testErrorMessageModal()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showErrorMessage()...");

        auto thenable = windowService.showErrorMessage(
            "$(error) Error Dialog",
            {"$(refresh) Retry", "$(x) Cancel"});
        thenable->onResolve(
            [](String const& result)
            {
                MOSAIC_LOG_INFO("TestManager", "Error dialog resolved with result: '{}'", result);
            });
    }

    void TestManager::testInfoMessageModeless()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showInformationMessage() (modeless)...");

        UI::MessageOptions options;
        options.modal = false;

        auto thenable = windowService.showInformationMessage(
            "$(info) Information Dialog (Modeless)",
            options,
            {});

        thenable->onResolve(
            [](UI::MessageItem const* result)
            {
                if (result)
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless information dialog resolved with item: '{}'", result->title);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless information dialog was dismissed");
                }
            });
    }

    void TestManager::testWarningMessageModeless()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showWarningMessage() (modeless)...");

        UI::MessageOptions options;
        options.modal = false;

        Vector<UI::MessageItem> items = {
            {"$(check) Proceed", false},
            {"$(x) Cancel", true}};

        auto thenable = windowService.showWarningMessage(
            "$(warning) Warning Dialog (Modeless)",
            options,
            items);

        thenable->onResolve(
            [](UI::MessageItem const* result)
            {
                if (result)
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless warning dialog resolved with item: '{}'", result->title);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless warning dialog was dismissed");
                }
            });
    }

    void TestManager::testErrorMessageModeless()
    {
        MOSAIC_LOG_INFO("TestManager", "Calling showErrorMessage() (modeless)...");

        UI::MessageOptions options;
        options.modal = false;

        Vector<UI::MessageItem> items = {
            {"$(refresh) Retry", false},
            {"$(x) Cancel", true}};

        auto thenable = windowService.showErrorMessage(
            "$(error) Error Dialog (Modeless)",
            options,
            items);

        thenable->onResolve(
            [](UI::MessageItem const* result)
            {
                if (result)
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless error dialog resolved with item: '{}'", result->title);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "Modeless error dialog was dismissed");
                }
            });
    }

    void TestManager::testMessageItems(bool modal)
    {
        Vector<UI::MessageItem> items = {
            {"$(save) Save Changes", false},
            {"$(trash) Don't Save", false},
            {"$(x) Cancel", true},
        };

        UI::MessageOptions options;
        options.detail = "$(warning) You have $(edit) unsaved changes in multiple files. What would you like to do?";
        options.modal = modal;

        auto thenable = windowService.showWarningMessage(
            "$(file) Unsaved Changes",
            options,
            items);

        thenable->onResolve(
            [](UI::MessageItem const* result)
            {
                if (result)
                {
                    MOSAIC_LOG_INFO("TestManager", "MessageItems dialog resolved with item: '{}' (close affordance: {})", result->title, result->isCloseAffordance);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "MessageItems dialog was dismissed (null result)");
                }
            });
    }

    void TestManager::testMessageItemsModeless()
    {
        Vector<UI::MessageItem> items = {
            {"$(save) Save Changes", false},
            {"$(trash) Don't Save", false},
            {"$(x) Cancel", true},
        };

        UI::MessageOptions options;
        options.detail = "$(warning) You have $(edit) unsaved changes in multiple files. What would you like to do?";
        options.modal = false;

        auto thenable = windowService.showWarningMessage(
            "$(file) Unsaved Changes",
            options,
            items);

        thenable->onResolve(
            [](UI::MessageItem const* selectedItem)
            {
                if (selectedItem)
                {
                    MOSAIC_LOG_INFO("TestManager", "MessageItems dialog resolved with item: '{}' (close affordance: {})", selectedItem->title, selectedItem->isCloseAffordance);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "MessageItems dialog was dismissed (null result)");
                }
            });
    }
#pragma endregion

#pragma region Input box

    void TestManager::testInputBoxModal()
    {
        UI::InputBoxOptions options;
        options.title = "$(zap) Modal Input";
        options.prompt = "This is a modal input box (currently showing async behavior until fully implemented):";
        options.value = "Modal test";

        MOSAIC_LOG_INFO("TestManager", "Calling showInputBox()...");

        auto thenable = windowService.showInputBox(options);
        thenable->onResolve(
            [](String const& result)
            {
                MOSAIC_LOG_INFO("TestManager", "Input box resolved with result: '{}'", result);
            });
    }

    void TestManager::testInputBoxWithOptions()
    {
        UI::InputBoxOptions options;
        options.title = "$(gear) Advanced Input Test";
        options.prompt = "This input box demonstrates various options including placeholder text and pre-filled values.";
        options.placeHolder = "Type your message here...";
        options.value = "Sample content";
        options.ignoreFocusOut = true;

        auto thenable = windowService.showInputBox(options);

        thenable->onResolve(
            [](String const& result)
            {
                if (!result.isEmpty())
                {
                    MOSAIC_LOG_INFO("TestManager", "Advanced input box resolved with text: '{}'", result);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "Advanced input box was cancelled or dismissed");
                }
            });
    }

    void TestManager::testInputBoxPassword()
    {
        UI::InputBoxOptions options;
        options.title = "$(lock) Password Input Test";
        options.prompt = "Enter a password to test secure input mode:";
        options.placeHolder = "Your password...";
        options.password = true;
        options.ignoreFocusOut = true;

        auto thenable = windowService.showInputBox(options);

        thenable->onResolve([](String const& result)
                            {
                                if (!result.isEmpty())
                                {
                                    MOSAIC_LOG_INFO("TestManager", "Password input box resolved with {} characters", result.getCount());
                                }
                                else
                                {
                                    MOSAIC_LOG_INFO("TestManager", "Password input box was cancelled or dismissed");
                                }
                            });
    }

    void TestManager::testInputBoxCancellation()
    {
        static auto cancellationToken = std::make_shared<CancellationToken>();
        static bool hasShownDialog = false;

        if (!hasShownDialog)
        {
            UI::InputBoxOptions options;
            options.title = "$(x) Cancellation Test";
            options.prompt = "This input box can be cancelled programmatically. Click 'Cancellation Test' again to cancel it.";
            options.value = "Type something or click menu again to cancel";

            auto thenable = windowService.showInputBox(options, cancellationToken);

            thenable->onResolve(
                [](String const& result)
                {
                    if (!result.isEmpty())
                    {
                        MOSAIC_LOG_INFO("TestManager", "Cancellation input box resolved with text: '{}'", result);
                    }
                    else
                    {
                        MOSAIC_LOG_INFO("TestManager", "Cancellation input box was cancelled (returned undefined)");
                    }

                    hasShownDialog = true;
                    MOSAIC_LOG_INFO("TestManager", "Input box shown. Click 'Cancellation Test' again to cancel it programmatically.");
                });
        }
        else
        {
            // Second click cancels the dialog
            if (!cancellationToken->isCancelled())
            {
                cancellationToken->cancel();
                MOSAIC_LOG_INFO("TestManager", "Input box cancellation triggered programmatically");
            }

            // Reset for next test
            cancellationToken = std::make_shared<CancellationToken>();
            hasShownDialog = false;
        }
    }

    void TestManager::testInputBoxModeless()
    {
        UI::InputBoxOptions options;
        options.title = "$(edit) Basic Input Test";
        options.prompt = "Enter some text to test the basic input box functionality:";
        options.value = "Default text";
        options.modal = false;

        auto thenable = windowService.showInputBox(options);

        thenable->onResolve(
            [](String const& result)
            {
                if (!result.isEmpty())
                {
                    MOSAIC_LOG_INFO("TestManager", "Basic input box resolved with text: '{}'", result);
                }
                else
                {
                    MOSAIC_LOG_INFO("TestManager", "Basic input box was cancelled or dismissed");
                }
            });
    }
#pragma endregion

#pragma region Status bar

    void TestManager::testStatusBarItems()
    {
        MOSAIC_LOG_INFO("TestManager", "Creating status bar items...");

        // Create left-aligned status bar item
        auto leftItem = windowService.createStatusBarItem(
            "test-left-item", UI::StatusBarAlignment::Left, 100);
        leftItem->setText("$(gear) Left Item");
        leftItem->setTooltip("This is a left-aligned status bar item");

        leftItem->setCommand(
            []()
            {
                MOSAIC_LOG_INFO("TestManager", "Left status bar item clicked!");
            });
        leftItem->show();
        MOSAIC_LOG_INFO("TestManager", "Created left item: '{}', visible: {}", leftItem->getText(), leftItem->isVisible());

        // Create right-aligned status bar item
        auto rightItem = windowService.createStatusBarItem(
            "test-right-item", UI::StatusBarAlignment::Right, 50);
        rightItem->setText("$(info) Right Item");
        rightItem->setTooltip("This is a right-aligned status bar item");
        rightItem->setCommand(
            []()
            {
                MOSAIC_LOG_INFO("TestManager", "Right status bar item clicked!");
            });
        rightItem->show();
        MOSAIC_LOG_INFO("TestManager", "Created right item: '{}', visible: {}", rightItem->getText(), rightItem->isVisible());

        // Create another left item with higher priority
        auto highPriorityItem = windowService.createStatusBarItem(
            "test-high-priority", UI::StatusBarAlignment::Left, 200);
        highPriorityItem->setText("$(star) Priority");
        highPriorityItem->setTooltip("High priority item (appears more to the left)");
        highPriorityItem->setCommand(
            []()
            {
                MOSAIC_LOG_INFO("TestManager", "High priority status bar item clicked!");
            });
        highPriorityItem->show();
        MOSAIC_LOG_INFO("TestManager", "Created high priority item: '{}', visible: {}", highPriorityItem->getText(), highPriorityItem->isVisible());

        MOSAIC_LOG_INFO("TestManager", "All status bar items created - check the bottom status bar!");
    }

    void TestManager::testStatusBarMessages()
    {
        auto disposable = windowService.setStatusBarMessage("$(info) Test status message");

        MOSAIC_LOG_INFO("TestManager", "Status bar message created - check the status bar! Message will persist until disposed.");
    }

    void TestManager::testStatusBarMessageTimeout()
    {
        auto disposable = windowService.setStatusBarMessage(
            "$(clock) This message will disappear in 5 seconds", 5000);

        MOSAIC_LOG_INFO("TestManager", "Timed status bar message created - will auto-disappear in 5 seconds!");
    }

    void TestManager::testStatusBarMessageThenable()
    {
        // Create a fake async operation using a simple thenable
        auto fakeModeless = std::make_shared<Thenable<String>>();

        auto disposable = windowService.setStatusBarMessage(
            "$(sync) Processing fake operation...", fakeModeless);

        MOSAIC_LOG_INFO("TestManager", "Status bar message tied to thenable created - will complete in 3 seconds");

        // Simulate async operation completion after 3 seconds
        static auto startTime = std::chrono::steady_clock::now();
        static bool completed = false;

        if (!completed && std::chrono::steady_clock::now() - startTime > std::chrono::seconds(3))
        {
            fakeModeless->resolve("Operation completed successfully!");
            completed = true;
            MOSAIC_LOG_INFO("TestManager", "Fake async operation completed - status message should disappear");

            // Reset for next test
            startTime = std::chrono::steady_clock::now();
            completed = false;
        }
    }

#pragma endregion
}

#endif
