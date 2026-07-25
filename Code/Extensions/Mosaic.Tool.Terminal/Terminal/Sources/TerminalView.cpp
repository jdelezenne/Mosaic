#include "TerminalView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <filesystem>
#include <regex>
#include <sstream>

namespace Mosaic
{
    TerminalView::TerminalView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
        try
        {
            currentWorkingDirectory = std::filesystem::current_path().string().c_str();
        }
        catch (...)
        {
            currentWorkingDirectory = ".";
        }

        loadSettings();
    }

    TerminalView::~TerminalView()
    {
        finalize();
    }

    bool TerminalView::initialize()
    {
        if (initialized)
        {
            return true;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Initializing terminal view");

        loadSettings();

        // Create platform-specific terminal service
        auto terminalService = TerminalService::make();
        if (!terminalService)
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create terminal service");
            return false;
        }

        // Start the terminal process
        startTerminalProcess();

        initialized = true;
        return true;
    }

    void TerminalView::finalize()
    {
        if (!initialized)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Finalizing terminal view");

        stopTerminalProcess();
        terminalService.reset();

        initialized = false;
    }

    void TerminalView::renderContent()
    {
        loadSettings();

        if (!initialized)
        {
            return;
        }

        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(4, 4));

        if (ImGui::beginChild("TerminalContent", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar))
        {
            renderOutput();
            renderInput();
        }
        ImGui::endChild();

        ImGui::popStyleVar();
    }

    void TerminalView::startTerminalProcess()
    {
        if (!terminalService || isProcessRunning)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Starting terminal process in: {}", currentWorkingDirectory);

        // Set up callbacks
        auto outputCallback = [this](String const& data, bool isError)
        {
            onTerminalOutput(data, isError);
        };

        auto exitCallback = [this](int exitCode)
        {
            onTerminalExit(exitCode);
        };

        bool success = terminalService->startProcess(currentWorkingDirectory, outputCallback, exitCallback);
        if (success)
        {
            isProcessRunning = true;
            addOutputLine("Terminal started in: " + currentWorkingDirectory, false);
        }
        else
        {
            addOutputLine("Failed to start terminal process", true);
        }
    }

    void TerminalView::stopTerminalProcess()
    {
        if (!terminalService || !isProcessRunning)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Stopping terminal process");

        terminalService->terminateProcess();
        isProcessRunning = false;
        addOutputLine("Terminal process terminated", false);
    }

    void TerminalView::executeCommand(String const& command)
    {
        if (!terminalService || !isProcessRunning)
        {
            addOutputLine("Terminal not running", true);
            return;
        }

        // Add command to history
        if (!command.isEmpty() && command != "\n")
        {
            addToHistory(command);
            lastCommand = command; // Track for echo filtering
        }

        // Send command to terminal - don't duplicate the command display
        // since we already show it in the input prompt below
        String commandWithNewline = command + "\n";
        terminalService->sendInput(commandWithNewline);
    }

    void TerminalView::addOutputLine(String const& text, bool isError)
    {
        // Process ANSI escape sequences
        String processedText = text;
        processAnsiSequences(processedText);

        // Split multi-line text
        std::istringstream stream{std::string(processedText)};
        std::string sline;

        while (std::getline(stream, sline))
        {
            String line = sline.c_str();
            // Trim whitespace for better matching
            String trimmed = line;
            trimmed = Mosaic::StringUtilities::trimmed(trimmed);

            // Skip empty lines, standalone prompts, and shell prompts
            if (trimmed.isEmpty() ||
                trimmed == "%" ||
                trimmed == "$" ||
                // Skip lines that look like shell prompts (contain @ and end with $ or %)
                (trimmed.getCount() < 100 && trimmed.getCount() > 5 &&
                 (trimmed.back() == '$' || trimmed.back() == '%') &&
                 trimmed.findFirst('@') != String::InvalidIndex) ||
                // Skip single character lines that might be echo artifacts
                (trimmed.getCount() == 1 && std::isalnum(trimmed[0])))
            {
                continue;
            }

            outputLines.append({line, false, isError});
        }

        limitOutputLines();
        scrollToBottom = true;
    }

    void TerminalView::addInputLine(String const& text)
    {
        outputLines.append({text, true, false});
        limitOutputLines();
        scrollToBottom = true;
    }

    void TerminalView::onTerminalOutput(String const& data, bool isError)
    {
        if (!data.isEmpty())
        {
            // Check if this looks like output from a clear command
            // Clear command typically sends escape sequences to clear screen
            String processedData = data;
            processAnsiSequences(processedData);

            // If after processing ANSI sequences we have very little or no content,
            // and the original data had clear-screen sequences, clear our output
            if (data.findFirst("\x1b[2J") != String::InvalidIndex ||               // Clear entire screen
                data.findFirst("\x1b[H") != String::InvalidIndex ||                // Move cursor to home
                (data.getCount() > 5 && processedData.getCount() < 3)) // Mostly escape sequences
            {
                // This looks like a clear screen command, so clear our output buffer
                outputLines.removeAll();
                // Don't add the escape sequences to output
                return;
            }

            // Clear lastCommand after we get substantial output (command finished executing)
            if (processedData.getCount() > 10)
            {
                lastCommand.removeAll();
            }

            addOutputLine(data, isError);
        }
    }

    void TerminalView::onTerminalExit(int exitCode)
    {
        isProcessRunning = false;
        addOutputLine("Process exited with code: " + StringUtilities::toString(exitCode), exitCode != 0);
    }

    void TerminalView::addToHistory(String const& command)
    {
        // Don't add empty commands or duplicates
        if (command.isEmpty() || (!commandHistory.isEmpty() && commandHistory.back() == command))
        {
            return;
        }

        commandHistory.append(command);

        // Limit history size
        while (commandHistory.getCount() > maxHistorySize)
        {
            commandHistory.popFront();
        }

        historyIndex = -1; // Reset history navigation
    }

    void TerminalView::navigateHistory(int direction)
    {
        if (commandHistory.isEmpty())
        {
            return;
        }

        if (direction > 0) // Up arrow
        {
            if (historyIndex < static_cast<int>(commandHistory.getCount()) - 1)
            {
                ++historyIndex;
            }
        }
        else if (direction < 0) // Down arrow
        {
            if (historyIndex > -1)
            {
                --historyIndex;
            }
        }

        if (historyIndex >= 0 && historyIndex < static_cast<int>(commandHistory.getCount()))
        {
            inputBuffer = commandHistory[commandHistory.getCount() - 1 - historyIndex];
        }
        else
        {
            inputBuffer.removeAll();
        }
    }

    void TerminalView::renderToolBar()
    {
        if (!initialized)
        {
            return;
        }

        UI::Toolbar::begin("TerminalToolbar");

        // Control buttons with icons - no directory display
        if (ImGui::button("🗑")) // Clear (trash can)
        {
            outputLines.removeAll();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Clear Output");
        }

        ImGui::sameLine();
        if (isProcessRunning)
        {
            if (ImGui::button("⏹")) // Stop (stop symbol)
            {
                stopTerminalProcess();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Stop Terminal");
            }
        }
        else
        {
            if (ImGui::button("▶")) // Start (play symbol)
            {
                startTerminalProcess();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Start Terminal");
            }
        }

        UI::Toolbar::end();
    }

    void TerminalView::renderOutput()
    {
        ImVec2 const availableSize = ImGui::getContentSize();
        float const statusBarHeight = getToolBarHeight();
        float const outputHeight = availableSize.y - inputHeight - bottomPadding - statusBarHeight - ImGui::getStyle().ItemSpacing.y * 2;

        if (ImGui::beginChild("Output", ImVec2(0, outputHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
        {
            // Use monospace font and remove line spacing
            UI::withMonospaceFont([this]()
                                  {
                                      ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(0, 0));
                                      ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));

                                      for (auto const& line : outputLines)
                                      {
                                          ImVec4 textColor = ImVec4(1.0f, 1.0f, 1.0f, 1.0f); // Default white

                                          if (line.isInput)
                                          {
                                              textColor = ImVec4(0.0f, 1.0f, 0.0f, 1.0f); // Green for input
                                          }
                                          else if (line.isError)
                                          {
                                              textColor = ImVec4(1.0f, 0.3f, 0.3f, 1.0f); // Red for errors
                                          }

                                          ImGui::textColored(textColor, line.text);
                                      }

                                      ImGui::popStyleColor();
                                      ImGui::popStyleVar();
                                  });

            // Auto-scroll to bottom
            if (scrollToBottom && ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
            {
                ImGui::SetScrollHereY(1.0f);
            }
            scrollToBottom = false;
        }
        ImGui::endChild();
    }

    void TerminalView::renderInput()
    {
        // Use monospace font for input as well
        UI::withMonospaceFont(
            [this]()
            {
                // Input field with proper vertical alignment
                String prompt = getCurrentDirectory() + "$ ";

                // Calculate vertical alignment
                float const contentHeight = ImGui::getContentSize().y;
                float const textHeight = ImGui::GetTextLineHeight();
                float const inputHeight = ImGui::GetFrameHeight();
                float const yOffset = (contentHeight - std::max(textHeight, inputHeight)) * 0.5f;

                if (yOffset > 0)
                {
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + yOffset);
                }

                ImGui::alignTextToFramePadding();
                ImGui::text(prompt);

                ImGui::sameLine();
                ImGui::setNextItemWidth(-1);
                ImGui::pushStyleColor(ImGui::Color::FrameBg, ImVec4(0.1f, 0.1f, 0.1f, 1.0f));

                bool enterPressed = ImGui::inputText(
                    "##Input",
                    inputBuffer,
                    ImGui::InputTextFlags::EnterReturnsTrue | ImGui::InputTextFlags::CallbackHistory,
                    [](ImGuiInputTextCallbackData* data) -> int
                    {
                        auto* view = static_cast<TerminalView*>(data->UserData);
                        if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory)
                        {
                            view->navigateHistory(data->EventKey == ImGuiKey_UpArrow ? 1 : -1);
                            data->DeleteChars(0, data->BufTextLen);
                            data->InsertChars(0, view->inputBuffer.asPointer());
                        }

                        return 0;
                    },
                    this);

                ImGui::popStyleColor();

                // Handle input submission
                if (enterPressed && isProcessRunning)
                {
                    submitInput();
                }

                // Focus the input field initially or after command execution
                if (ImGui::IsWindowAppearing() || focusInputAfterCommand)
                {
                    ImGui::SetKeyboardFocusHere(-1);
                    focusInputAfterCommand = false;
                }
            });
    }

    void TerminalView::scrollToBottomIfNeeded()
    {
        if (scrollToBottom)
        {
            scrollToBottom = false;
        }
    }

    void TerminalView::limitOutputLines()
    {
        while (static_cast<int>(outputLines.getCount()) > maxOutputLines)
        {
            outputLines.popFront();
        }
    }

    String TerminalView::getCurrentDirectory() const
    {
        if (terminalService)
        {
            return terminalService->getCurrentWorkingDirectory();
        }
        return currentWorkingDirectory;
    }

    void TerminalView::processAnsiSequences(String& text)
    {
        // More conservative ANSI escape sequence removal
        try
        {
            // CSI sequences: ESC [ followed by parameters and final character
            // Covers most terminal control sequences including bracketed paste mode
            std::regex csiRegex(R"(\x1b\[[0-9;?=]*[A-Za-z])");
            text = std::regex_replace(std::string(text), csiRegex, "").c_str();

            // OSC sequences: ESC ] followed by text terminated by BEL or ST
            std::regex oscRegex(R"(\x1b\].*?(\x07|\x1b\\))");
            text = std::regex_replace(std::string(text), oscRegex, "").c_str();

            // Simple escape sequences: ESC followed by single character
            std::regex simpleEscRegex(R"(\x1b[A-Za-z])");
            text = std::regex_replace(std::string(text), simpleEscRegex, "").c_str();

            // Only remove specific unwanted control characters, preserve \n and \r
            // Remove: NUL, BEL, BS, VT, FF, SO, SI, DLE, DC1-4, NAK, SYN, ETB, CAN, EM, SUB, ESC, FS, GS, RS, US, DEL
            std::regex controlRegex(R"([\x00\x07\x08\x0b\x0c\x0e-\x1f\x7f])");
            text = std::regex_replace(std::string(text), controlRegex, "").c_str();
        }
        catch (...)
        {
            // Fallback: manual removal of common escape sequences only
            size_t pos = 0;
            while (true)
            {
                auto found = text.findFirst('\x1b', pos);
                if (found == String::InvalidIndex)
                    break;
                size_t end = found + 1;
                if (end < text.getCount() && text[end] == '[')
                {
                    // Find end of CSI sequence
                    end++;
                    while (end < text.getCount() &&
                           (std::isdigit(text[end]) || text[end] == ';' || text[end] == '?' || text[end] == '='))
                    {
                        end++;
                    }

                    if (end < text.getCount() && std::isalpha(text[end]))
                    {
                        end++;
                    }
                }
                else if (end < text.getCount())
                {
                    // Simple escape sequence
                    end++;
                }
                text.removeRange(found, end - found);
            }
        }
    }

    void TerminalView::clearInput()
    {
        inputBuffer.removeAll();
        historyIndex = -1;
    }

    void TerminalView::submitInput()
    {
        String command = inputBuffer;
        clearInput();
        executeCommand(command);
        focusInputAfterCommand = true; // Set focus back to input after command
    }

    void TerminalView::renderStatusBar()
    {
        if (!initialized)
        {
            return;
        }

        UI::Toolbar::begin("TerminalStatusBar", true);

        // Terminal status with colored indicator
        ImVec4 statusColor = isProcessRunning ? ImVec4(0, 1, 0, 1) : ImVec4(1, 0, 0, 1);
        ImGui::textColored(statusColor, "●");
        ImGui::sameLine();
        ImGui::textFormat("Terminal {}", isProcessRunning ? "Running" : "Stopped");

        // Show output line count
        UI::Toolbar::spring();
        ImGui::textFormat("Lines: {}", outputLines.getCount());

        UI::Toolbar::end();
    }

    float TerminalView::getToolBarHeight() const
    {
        return UI::Toolbar::getHeight(true);
    }

    void TerminalView::loadSettings()
    {
        inputHeight = ExtensionSettings::get<float>("inputHeight");
        bottomPadding = ExtensionSettings::get<float>("bottomPadding");
        maxOutputLines = ExtensionSettings::get<int>("maxOutputLines");
        maxHistorySize = static_cast<size_t>(ExtensionSettings::get<int>("maxHistorySize"));
    }

}
