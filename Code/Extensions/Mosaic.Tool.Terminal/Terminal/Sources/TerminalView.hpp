#pragma once

#include "TerminalService.hpp"

#include "Mosaic/Core/Deque.hpp"
#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    struct TerminalLine final
    {
        String text;
        bool isInput = false;
        bool isError = false;
    };

    class TerminalView final : public UI::ToolView
    {
    private:
        bool initialized = false;
        UniquePtr<TerminalService> terminalService;
        Deque<TerminalLine> outputLines;
        String inputBuffer;
        String currentWorkingDirectory;

        // UI state
        bool scrollToBottom = true;
        bool isProcessRunning = false;
        bool focusInputAfterCommand = false;
        String lastCommand; // Track last command to filter echo

        // History
        Deque<String> commandHistory;
        int historyIndex = -1;

        // Settings
        float inputHeight = 25.0f;
        float bottomPadding = 10.0f;
        int maxOutputLines = 1000;
        size_t maxHistorySize = 100;

    public:
        TerminalView();
        ~TerminalView() override;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;

    private:
        void startTerminalProcess();
        void stopTerminalProcess();

        void executeCommand(String const& command);

        void addOutputLine(String const& text, bool isError = false);
        void addInputLine(String const& text);

        void onTerminalOutput(String const& data, bool isError);
        void onTerminalExit(int exitCode);

        void addToHistory(String const& command);
        void navigateHistory(int direction);
        void renderOutput();
        void renderInput();

        float getToolBarHeight() const;

        // Utility functions
        void scrollToBottomIfNeeded();
        void limitOutputLines();
        String getCurrentDirectory() const;
        void processAnsiSequences(String& text);

        // Input handling
        bool handleInputKeyboard();
        void clearInput();
        void submitInput();

        // Settings management
        void loadSettings();
    };
}
