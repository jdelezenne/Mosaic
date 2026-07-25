#include "ConsoleView.hpp"

#include "Mosaic/Core/DirectoryUtilities.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/Path.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    ConsoleView::ConsoleView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
        MOSAIC_LOG_DEBUG("Console", "Creating console view");
    }

    ConsoleView::~ConsoleView()
    {
        finalize();
    }

    bool ConsoleView::initialize()
    {
        if (initialized)
        {
            return true;
        }

        // Load history before adding welcome message
        loadHistory();

        // Add welcome message if no history was loaded
        if (outputLines.empty())
        {
            addOutputLine("Mosaic Console initialized", false);
            addOutputLine("Type 'help' for available commands", false);
        }

        initialized = true;
        return true;
    }

    void ConsoleView::finalize()
    {
        if (!initialized)
        {
            return;
        }

        // Save history before cleanup
        saveHistory();

        consoleService.reset();
        initialized = false;
    }

    void ConsoleView::renderContent()
    {
        if (!initialized)
        {
            return;
        }

        updateTempNotification();

        ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(4, 4));

        if (ImGui::beginChild("ConsoleContent", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar))
        {
            renderOutput();
            renderInput();
        }
        ImGui::endChild();

        ImGui::popStyleVar();
    }

    void ConsoleView::executeCommand(String const& command)
    {
        if (command.isEmpty())
        {
            return;
        }

        // Add command to input display
        addInputLine(command);

        // Add to history
        addToHistory(command);

        // Execute command
        auto result = consoleService->execute(command);

        // Display output
        if (!result.output.isEmpty())
        {
            if (result.output == "__CLEAR__")
            {
                clearConsole();
            }
            else if (result.output == "__CLEAR_HISTORY__")
            {
                commandHistory.clear();
                outputLines.clear();
                consoleService->clearCustomVariables();
                saveHistory();
                addOutputLine("Console history and custom variables cleared", false);
            }
            else
            {
                addOutputLine(result.output, false);
            }
        }

        if (!result.error.isEmpty())
        {
            addOutputLine(result.error, true);
        }

        // Only request focus if the console is currently focused to avoid stealing focus
        if (ImGui::isWindowFocused())
        {
            focusInputAfterCommand = true;
        }
    }

    void ConsoleView::addOutputLine(String const& text, bool isError)
    {
        // Split multi-line text
        std::istringstream stream{std::string(text)};
        std::string sline;

        while (std::getline(stream, sline))
        {
            String line = sline.c_str();
            bool hasDescription = line.findFirst(" - ") != String::InvalidIndex ||
                                  (line.findFirst("  ") != String::InvalidIndex && line.getCount() > 15);
            outputLines.push_back({line, false, isError, hasDescription});
        }

        limitOutputLines();
        scrollToBottom = true;
    }

    void ConsoleView::addInputLine(String const& text)
    {
        outputLines.push_back({"$ " + text, true, false, false});
        limitOutputLines();
        scrollToBottom = true;
    }

    void ConsoleView::clearConsole()
    {
        outputLines.clear();
        scrollToBottom = true;
        // Save empty history after clearing
        saveHistory();
        showTempNotification("Console cleared");
        MOSAIC_LOG_DEBUG("Console", "Console cleared and history saved");
    }

    void ConsoleView::onConsoleOutput(String const& message, bool isError)
    {
        if (message == "CLEAR_CONSOLE")
        {
            clearConsole();
        }
        else
        {
            addOutputLine(message, isError);
        }
    }

    void ConsoleView::addToHistory(String const& command)
    {
        if (command.isEmpty())
        {
            return;
        }

        // Remove command if it already exists in history
        commandHistory.erase(
            std::remove(commandHistory.begin(), commandHistory.end(), command),
            commandHistory.end());

        // Add to front
        commandHistory.push_front(command);

        // Limit history size
        while (commandHistory.size() > maxHistorySize)
        {
            commandHistory.pop_back();
        }

        // Reset history navigation
        historyIndex = -1;
    }

    void ConsoleView::navigateHistory(int direction)
    {
        if (commandHistory.empty())
        {
            return;
        }

        historyIndex += direction;
        historyIndex = std::clamp(historyIndex, -1, static_cast<int>(commandHistory.size()) - 1);

        if (historyIndex >= 0)
        {
            inputBuffer = commandHistory[historyIndex];
        }
        else
        {
            inputBuffer.removeAll();
        }
    }

    void ConsoleView::renderToolBar()
    {
        if (!initialized)
        {
            return;
        }

        if (UI::Toolbar::ToolbarScope toolbar{"ConsoleToolBar"})
        {
            UI::Toolbar::rowWithRightButtons(
                []()
                {
                }, // Left content
                [](float)
                {
                },                        // Width calculation
                {"Clear", "Help", "..."}, // button labels
                [this]()                  // Right content
                {
                    if (ImGui::button("Clear"))
                    {
                        clearConsole();
                    }

                    if (ImGui::button("Help"))
                    {
                        executeCommand("help");
                    }

                    // Operations dropdown menu
                    renderOperationsDropdown();
                });
        }
    }

    void ConsoleView::renderOutput()
    {
        float const statusHeight = ImGui::GetTextLineHeightWithSpacing() + 4;
        float const availableHeight = ImGui::getContentSize().y - inputHeight - bottomPadding - statusHeight;

        if (ImGui::beginChild("Output", ImVec2(0, availableHeight), ImGui::ChildFlags::Borders))
        {
            // Handle right-click context menu
            if (ImGui::beginPopupContextWindow("ConsoleContextMenu"))
            {
                renderContextMenu();
                ImGui::endPopup();
            }

            ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]); // Monospace font

            for (auto const& line : outputLines)
            {
                if (line.hasDescription)
                {
                    renderTextWithGreenDescription(line.text);
                }
                else
                {
                    ImVec4 color = ImVec4(1.0f, 1.0f, 1.0f, 1.0f); // Default white

                    if (line.isInput)
                    {
                        color = ImVec4(0.7f, 0.9f, 1.0f, 1.0f); // Light blue for input
                    }
                    else if (line.isError)
                    {
                        color = ImVec4(1.0f, 0.4f, 0.4f, 1.0f); // Red for errors
                    }

                    ImGui::pushStyleColor(ImGui::Color::Text, color);
                    ImGui::textWrapped(line.text);
                    ImGui::popStyleColor();
                }
            }

            ImGui::PopFont();

            scrollToBottomIfNeeded();
        }
        ImGui::endChild();
    }

    void ConsoleView::renderInput()
    {
        ImGui::PushItemWidth(-1);

        ImGui::InputTextFlags flags = ImGui::InputTextFlags::EnterReturnsTrue |
                                      ImGui::InputTextFlags::CallbackHistory;

        bool enterPressed = ImGui::inputTextWithHint(
            "##ConsoleInput",
            "Enter command...",
            inputBuffer,
            flags,
            [](ImGuiInputTextCallbackData* data) -> int
            {
                ConsoleView* view = static_cast<ConsoleView*>(data->UserData);

                if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory)
                {
                    int direction = (data->EventKey == ImGuiKey_UpArrow) ? 1 : -1;
                    view->navigateHistory(direction);

                    data->DeleteChars(0, data->BufTextLen);
                    data->InsertChars(0, view->inputBuffer.asPointer());
                }

                return 0;
            },
            this);

        ImGui::PopItemWidth();

        if (focusInputAfterCommand && ImGui::isWindowFocused())
        {
            ImGui::SetKeyboardFocusHere(-1);
            focusInputAfterCommand = false;
        }
        else if (focusInputAfterCommand)
        {
            // Clear the flag even if window isn't focused to prevent accumulation
            focusInputAfterCommand = false;
        }

        // Handle input submission
        if (enterPressed)
        {
            submitInput();
        }

        // Handle tab completion
        if (ImGui::isItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Tab))
        {
            handleTabCompletion();
        }

        // Auto-focus input when console window is focused (but don't steal from other windows)
        if (ImGui::isWindowFocused() && !ImGui::isItemActive() && !ImGui::IsAnyItemActive())
        {
            ImGui::SetKeyboardFocusHere(-1);
        }

        // Special case: Focus input on first render after console opens
        static bool hasEverFocused = false;
        if (!hasEverFocused && ImGui::IsWindowAppearing())
        {
            ImGui::SetKeyboardFocusHere(-1);
            hasEverFocused = true;
        }
    }

    void ConsoleView::renderStatusBar()
    {
        if (!initialized)
        {
            return;
        }

        ImGui::separator();

        // Show temporary notification if active
        if (!tempNotification.isEmpty() && tempNotificationTime > 0.0f)
        {
            ImGui::textColored(ImVec4(0.0f, 0.8f, 0.0f, 1.0f), tempNotification);
            ImGui::sameLine();
        }

        auto commands = consoleService->getAvailableCommands();
        ImGui::textFormat("Commands available: {}", commands.getCount());

        ImGui::sameLine();
        ImGui::textFormat(" | History: {}", commandHistory.size());
    }

    float ConsoleView::getToolBarHeight() const
    {
        return ImGui::GetTextLineHeightWithSpacing() + ImGui::getStyle().FramePadding.y * 2;
    }

    void ConsoleView::scrollToBottomIfNeeded()
    {
        if (scrollToBottom)
        {
            ImGui::SetScrollHereY(1.0f);
            scrollToBottom = false;
        }
    }

    void ConsoleView::limitOutputLines()
    {
        while (static_cast<int>(outputLines.size()) > maxOutputLines)
        {
            outputLines.pop_front();
        }
    }

    bool ConsoleView::handleInputKeyboard()
    {
        // Handle special key combinations
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))
        {
            navigateHistory(1);
            return true;
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))
        {
            navigateHistory(-1);
            return true;
        }

        return false;
    }

    void ConsoleView::clearInput()
    {
        inputBuffer.removeAll();
        historyIndex = -1;
    }

    void ConsoleView::submitInput()
    {
        String command = StringUtilities::trimmed(inputBuffer);
        clearInput();

        if (!command.isEmpty())
        {
            executeCommand(command);
        }
    }

    void ConsoleView::handleTabCompletion()
    {
        if (inputBuffer.isEmpty())
        {
            return;
        }

        auto completions = getCommandCompletions(inputBuffer);

        if (completions.getCount() == 1)
        {
            // Single completion - use it
            inputBuffer = completions[0];
        }
        else if (completions.getCount() > 1)
        {
            // Multiple completions - show them
            addOutputLine("Available completions:", false);

            for (auto const& completion : completions)
            {
                addOutputLine("  " + completion, false);
            }
        }
    }

    Vector<String> ConsoleView::getCommandCompletions(String const& partial) const
    {
        return consoleService->getCommandSuggestions(partial);
    }

    void ConsoleView::loadHistory()
    {
        try
        {
            String historyDir = getHistoryDirectory();
            if (historyDir.isEmpty())
            {
                MOSAIC_LOG_WARNING("Console", "Unable to determine history directory");
                return;
            }

            // Load output history
            String outputHistoryPath = (Path(historyDir) / "console_output.json").string();
            std::ifstream outputFile{std::string(outputHistoryPath)};
            if (outputFile.is_open())
            {
                nlohmann::json outputJson;
                outputFile >> outputJson;
                outputFile.close();

                if (outputJson.is_array())
                {
                    for (auto const& item : outputJson)
                    {
                        if (item.contains("text") && item.contains("isInput") && item.contains("isError"))
                        {
                            ConsoleLine line;
                            line.text = item["text"].get<String>();
                            line.isInput = item["isInput"].get<bool>();
                            line.isError = item["isError"].get<bool>();
                            outputLines.push_back(line);
                        }
                    }
                    // Limit loaded output lines
                    while (outputLines.size() > static_cast<size_t>(maxOutputLines))
                    {
                        outputLines.pop_front();
                    }
                    MOSAIC_LOG_DEBUG("Console", "Loaded {} output lines from history", outputLines.size());
                }
            }

            // Load command history
            String commandHistoryPath = (Path(historyDir) / "console_commands.json").string();
            std::ifstream commandFile{std::string(commandHistoryPath)};
            if (commandFile.is_open())
            {
                nlohmann::json commandJson;
                commandFile >> commandJson;
                commandFile.close();

                if (commandJson.is_array())
                {
                    for (auto const& command : commandJson)
                    {
                        if (command.is_string())
                        {
                            commandHistory.push_back(command.get<String>());
                        }
                    }
                    // Limit loaded command history
                    while (commandHistory.size() > maxHistorySize)
                    {
                        commandHistory.pop_front();
                    }
                    MOSAIC_LOG_DEBUG("Console", "Loaded {} commands from history", commandHistory.size());
                }
            }

            // Load custom console variables
            String variablesPath = (Path(historyDir) / "console_variables.json").string();
            std::ifstream variablesFile{std::string(variablesPath)};
            if (variablesFile.is_open())
            {
                nlohmann::json variablesJson;
                variablesFile >> variablesJson;
                variablesFile.close();

                if (variablesJson.is_object())
                {
                    // Restore variables via console execution (variable access)
                    for (auto const& [key, value] : variablesJson.items())
                    {
                        if (value.is_string())
                        {
                            consoleService->execute(String(key) + " " + value.get<String>());
                        }
                    }
                    MOSAIC_LOG_DEBUG("Console", "Loaded {} custom variables from history", variablesJson.size());
                }
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Console", "Failed to load history: {}", e.what());
        }
    }

    void ConsoleView::saveHistory()
    {
        try
        {
            String historyDir = getHistoryDirectory();
            if (historyDir.isEmpty())
            {
                MOSAIC_LOG_WARNING("Console", "Unable to determine history directory");
                return;
            }

            // Ensure directory exists
            FileUtilities::createDirectories(Mosaic::Path(historyDir));

            // Save output history
            nlohmann::json outputJson = nlohmann::json::array();

            for (auto const& line : outputLines)
            {
                nlohmann::json lineJson;
                lineJson["text"] = line.text;
                lineJson["isInput"] = line.isInput;
                lineJson["isError"] = line.isError;
                outputJson.push_back(lineJson);
            }

            String outputHistoryPath = (Path(historyDir) / "console_output.json").string();
            std::ofstream outputFile{std::string(outputHistoryPath)};
            if (outputFile.is_open())
            {
                outputFile << outputJson.dump(2);
                outputFile.close();
                MOSAIC_LOG_DEBUG("Console", "Saved {} output lines to history", outputLines.size());
            }

            // Save command history
            nlohmann::json commandJson = nlohmann::json::array();

            for (auto const& command : commandHistory)
            {
                commandJson.push_back(command);
            }

            String commandHistoryPath = (Path(historyDir) / "console_commands.json").string();
            std::ofstream commandFile{std::string(commandHistoryPath)};
            if (commandFile.is_open())
            {
                commandFile << commandJson.dump(2);
                commandFile.close();
                MOSAIC_LOG_DEBUG("Console", "Saved {} commands to history", commandHistory.size());
            }

            // Save custom console variables
            auto customVars = consoleService->getCustomVariables();
            if (!customVars.isEmpty())
            {
                nlohmann::json variablesJson;
                for (auto const& varName : customVars)
                {
                    String value = consoleService->lookupVariableValue(varName);

                    if (!value.isEmpty())
                    {
                        variablesJson[std::string(varName)] = std::string(value);
                    }
                }

                String variablesPath = (Path(historyDir) / "console_variables.json").string();
                std::ofstream variablesFile{std::string(variablesPath)};
                if (variablesFile.is_open())
                {
                    variablesFile << variablesJson.dump(2);
                    variablesFile.close();
                    MOSAIC_LOG_DEBUG("Console", "Saved {} custom variables to history", variablesJson.size());
                }
            }
        }
        catch (std::exception const& e)
        {
            MOSAIC_LOG_WARNING("Console", "Failed to save history: {}", e.what());
        }
    }

    String ConsoleView::getHistoryDirectory() const
    {
        return DirectoryUtilities::getAppDataSubdirectory(".console-history");
    }

    void ConsoleView::showTempNotification(String const& message)
    {
        tempNotification = message;
        tempNotificationTime = notificationDuration;
    }

    void ConsoleView::updateTempNotification()
    {
        if (tempNotificationTime > 0.0f)
        {
            tempNotificationTime -= ImGui::GetIO().DeltaTime;
            if (tempNotificationTime <= 0.0f)
            {
                tempNotification.removeAll();
                tempNotificationTime = 0.0f;
            }
        }
    }

    void ConsoleView::renderTextWithGreenDescription(String const& text)
    {
        size_t descStart = String::InvalidIndex;
        bool isDashFormat = false;

        // Look for " - " first (help/variables commands)
        size_t dashPos = text.findFirst(" - ");
        if (dashPos != String::InvalidIndex)
        {
            descStart = dashPos + 3; // Skip " - "
            isDashFormat = true;
        }
        else
        {
            // Look for commands format: "  command.name [args] Description starts here"
            // Find the last space before an uppercase letter (start of description)
            for (size_t i = text.findFirst("  ") + 2; i < text.getCount() - 1; i++)
            {
                if (text[i] == ' ' && i + 1 < text.getCount() && std::isupper(static_cast<unsigned char>(text[i + 1])) != 0)
                {
                    descStart = i + 1;
                    break;
                }
            }
        }

        if (descStart == String::InvalidIndex)
        {
            // No description found, render as normal white text
            ImGui::textColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), text);
            return;
        }

        // Split text at description start
        String beforeDesc;
        if (isDashFormat)
        {
            beforeDesc = text.substring(0, dashPos); // Don't include the " - "
        }
        else
        {
            beforeDesc = text.substring(0, descStart - 1); // Don't include the space
        }
        String afterDesc = text.substring(descStart);

        // Render command part in white
        ImGui::textColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), beforeDesc + " ");
        ImGui::sameLine(0, 0); // No spacing

        // Render description part in green
        ImGui::textColored(ImVec4(0.0f, 0.8f, 0.0f, 1.0f), afterDesc);
    }

    void ConsoleView::renderOperationsDropdown()
    {
        if (ImGui::button("..."))
        {
            ImGui::openPopup("ConsoleOperations");
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Console Operations");
        }

        if (ImGui::beginPopup("ConsoleOperations"))
        {
            renderContextMenu();
            ImGui::endPopup();
        }
    }

    void ConsoleView::renderContextMenu()
    {
        if (ImGui::menuItem("Clear All", UI::formatShortcut("K")))
        {
            clearConsole();
        }

        if (ImGui::menuItem("Clear Line", UI::formatShortcut("L")))
        {
            clearLine();
        }

        ImGui::separator();

#ifdef __APPLE__
        if (ImGui::menuItem("Delete Previous Word", "⌘Backspace"))
#else
        if (ImGui::menuItem("Delete Previous Word", "Ctrl+Backspace"))
#endif
        {
            deletePreviousWord();
        }

#ifdef __APPLE__
        if (ImGui::menuItem("Delete Next Word", "⌘Delete"))
#else
        if (ImGui::menuItem("Delete Next Word", "Ctrl+Delete"))
#endif
        {
            deleteNextWord();
        }

        ImGui::separator();

        if (ImGui::menuItem("Cut", UI::formatShortcut("X")))
        {
            cutText();
        }

        if (ImGui::menuItem("Copy", UI::formatShortcut("C")))
        {
            copyText();
        }

        if (ImGui::menuItem("Paste", UI::formatShortcut("V")))
        {
            pasteText();
        }

        ImGui::separator();

        if (ImGui::menuItem("Backward in History", "Up Arrow"))
        {
            goBackwardInHistory();
        }

        if (ImGui::menuItem("Forward in History", "Down Arrow"))
        {
            goForwardInHistory();
        }

        ImGui::separator();

        if (ImGui::menuItem("Autocomplete", "Tab"))
        {
            triggerAutocomplete();
        }
    }

    void ConsoleView::clearLine()
    {
        inputBuffer.removeAll();
        historyIndex = -1;
    }

    void ConsoleView::deletePreviousWord()
    {
        if (inputBuffer.isEmpty())
        {
            return;
        }

        size_t end = inputBuffer.getCount();
        while (end > 0 && std::isspace(static_cast<unsigned char>(inputBuffer[end - 1])) != 0)
        {
            end--;
        }

        size_t start = end;
        while (start > 0 && std::isspace(static_cast<unsigned char>(inputBuffer[start - 1])) == 0)
        {
            start--;
        }

        if (start < end)
        {
            inputBuffer.removeRange(start, end - start);
        }
    }

    void ConsoleView::deleteNextWord()
    {
        if (inputBuffer.isEmpty())
        {
            return;
        }

        size_t start = 0;
        while (start < inputBuffer.getCount() && std::isspace(static_cast<unsigned char>(inputBuffer[start])) != 0)
        {
            start++;
        }

        size_t end = start;
        while (end < inputBuffer.getCount() && std::isspace(static_cast<unsigned char>(inputBuffer[end])) == 0)
        {
            end++;
        }

        if (start < end && start < inputBuffer.getCount())
        {
            inputBuffer.removeRange(start, end - start);
        }
    }

    void ConsoleView::cutText()
    {
        if (!inputBuffer.isEmpty())
        {
            if (auto* service = MOSAIC_SERVICE(SystemService))
            {
                service->copyToClipboard(inputBuffer);
            }
            inputBuffer.removeAll();
            historyIndex = -1;
        }
    }

    void ConsoleView::copyText()
    {
        if (!inputBuffer.isEmpty())
        {
            if (auto* service = MOSAIC_SERVICE(SystemService))
            {
                service->copyToClipboard(inputBuffer);
            }
        }
    }

    void ConsoleView::pasteText()
    {
        String text;
        if (auto* service = MOSAIC_SERVICE(SystemService))
        {
            text = service->getClipboardText();
        }
        if (!text.isEmpty())
        {
            // Replace newlines with spaces for single-line input
            for (char& c : text)
            {
                if (c == '\n' || c == '\r')
                {
                    c = ' ';
                }
            }
            inputBuffer += text;
        }
    }

    void ConsoleView::goBackwardInHistory()
    {
        if (!commandHistory.empty())
        {
            if (historyIndex == -1)
            {
                historyIndex = static_cast<int>(commandHistory.size()) - 1;
            }
            else if (historyIndex < static_cast<int>(commandHistory.size()) - 1)
            {
                historyIndex++;
            }

            if (historyIndex >= 0 && historyIndex < static_cast<int>(commandHistory.size()))
            {
                inputBuffer = commandHistory[static_cast<size_t>(historyIndex)];
            }
        }
    }

    void ConsoleView::goForwardInHistory()
    {
        if (!commandHistory.empty() && historyIndex != -1)
        {
            if (historyIndex > 0)
            {
                historyIndex--;
                inputBuffer = commandHistory[static_cast<size_t>(historyIndex)];
            }
            else
            {
                historyIndex = -1;
                inputBuffer.removeAll();
            }
        }
    }

    void ConsoleView::triggerAutocomplete()
    {
        if (inputBuffer.isEmpty())
        {
            return;
        }

        handleTabCompletion();
    }
}
