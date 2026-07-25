#pragma once

#include "Mosaic/Services/ConsoleService.hpp"

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <deque>
#include <functional>

namespace Mosaic
{
    struct ConsoleLine
    {
        String text;
        bool isInput = false;
        bool isError = false;
        bool hasDescription = false;
    };

    // Console operation callback type
    using ConsoleOperationCallback = std::function<void()>;

    class ConsoleView final : public UI::ToolView
    {
    private:
        bool initialized = false;
        std::unique_ptr<Mosaic::Console::ConsoleService> consoleService;
        std::deque<ConsoleLine> outputLines;
        String inputBuffer;

        // UI state
        bool scrollToBottom = true;
        int maxOutputLines = 1000;
        bool focusInputAfterCommand = false;

        // History
        std::deque<String> commandHistory;
        int historyIndex = -1;
        size_t maxHistorySize = 100;

        // UI constants
        static constexpr float inputHeight = 25.0f;
        static constexpr float bottomPadding = 10.0f;

        // Temporary notification system
        String tempNotification;
        float tempNotificationTime = 0.0f;
        static constexpr float notificationDuration = 2.0f;

    public:
        ConsoleView();
        ~ConsoleView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void executeCommand(String const& command);
        void addOutputLine(String const& text, bool isError = false);
        void addInputLine(String const& text);
        void clearConsole();

        void onConsoleOutput(String const& message, bool isError);

        void addToHistory(String const& command);
        void navigateHistory(int direction);
        void renderOutput();
        void renderInput();
        void renderTextWithGreenDescription(String const& text);
        void showTempNotification(String const& message);
        void updateTempNotification();
        float getToolBarHeight() const;

        // Console operations dropdown and context menu
        void renderOperationsDropdown();
        void renderContextMenu();

        // Console operations
        void clearLine();
        void deletePreviousWord();
        void deleteNextWord();
        void cutText();
        void copyText();
        void pasteText();
        void goBackwardInHistory();
        void goForwardInHistory();
        void triggerAutocomplete();

        // Utility functions
        void scrollToBottomIfNeeded();
        void limitOutputLines();

        // Input handling
        bool handleInputKeyboard();
        void clearInput();
        void submitInput();

        // Command completion
        void handleTabCompletion();
        Vector<String> getCommandCompletions(String const& partial) const;

        // History persistence
        void loadHistory();
        void saveHistory();
        String getHistoryDirectory() const;
    };
}
