#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "TerminalService.hpp"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "Mosaic/Core/Logging.hpp"

namespace Mosaic
{
    WindowsTerminalService::WindowsTerminalService()
    {
        MOSAIC_LOG_DEBUG("Terminal", "Creating Windows terminal service");
    }

    WindowsTerminalService::~WindowsTerminalService()
    {
        cleanup();
    }

    bool WindowsTerminalService::startProcess(String const& workingDir,
                                              TerminalOutputCallback outputCb,
                                              TerminalExitCallback exitCb)
    {
        if (processRunning.load())
        {
            MOSAIC_LOG_WARNING("Terminal", "Process already running");
            return false;
        }

        workingDirectory = workingDir;
        outputCallback = outputCb;
        exitCallback = exitCb;

        // Create pipes for communication
        SECURITY_ATTRIBUTES securityAttributes;
        ZeroMemory(&securityAttributes, sizeof(SECURITY_ATTRIBUTES));
        securityAttributes.nLength = sizeof(SECURITY_ATTRIBUTES);
        securityAttributes.bInheritHandle = TRUE;
        securityAttributes.lpSecurityDescriptor = nullptr;

        HANDLE inputRead = INVALID_HANDLE_VALUE;
        HANDLE outputWrite = INVALID_HANDLE_VALUE;
        HANDLE errorWrite = INVALID_HANDLE_VALUE;

        // Create input pipe
        if (!CreatePipe(&inputRead, &inputWrite, &securityAttributes, 0))
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create input pipe: {}", GetLastError());
            return false;
        }

        // Create output pipe
        if (!CreatePipe(&outputRead, &outputWrite, &securityAttributes, 0))
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create output pipe: {}", GetLastError());
            CloseHandle(inputRead);
            CloseHandle(inputWrite);
            return false;
        }

        // Create error pipe
        if (!CreatePipe(&errorRead, &errorWrite, &securityAttributes, 0))
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create error pipe: {}", GetLastError());
            CloseHandle(inputRead);
            CloseHandle(inputWrite);
            CloseHandle(outputRead);
            CloseHandle(outputWrite);
            return false;
        }

        // Ensure the read handles are not inherited
        SetHandleInformation(inputWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(outputRead, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(errorRead, HANDLE_FLAG_INHERIT, 0);

        // Set up startup info
        STARTUPINFOA startupInfo;
        ZeroMemory(&startupInfo, sizeof(STARTUPINFOA));
        startupInfo.cb = sizeof(STARTUPINFOA);
        startupInfo.hStdError = errorWrite;
        startupInfo.hStdOutput = outputWrite;
        startupInfo.hStdInput = inputRead;
        startupInfo.dwFlags |= STARTF_USESTDHANDLES;

        // Create process
        PROCESS_INFORMATION processInfo;
        ZeroMemory(&processInfo, sizeof(PROCESS_INFORMATION));

        // Use cmd.exe as the shell
        String commandLine = "cmd.exe";

        BOOL result = CreateProcessA(
            nullptr,                                      // lpApplicationName
            &commandLine[0],                              // lpCommandLine
            nullptr,                                      // lpProcessAttributes
            nullptr,                                      // lpThreadAttributes
            TRUE,                                         // bInheritHandles
            CREATE_NEW_CONSOLE,                           // dwCreationFlags
            nullptr,                                      // lpEnvironment
            workingDir.isEmpty() ? nullptr : workingDir,  // lpCurrentDirectory
            &startupInfo,                                 // lpStartupInfo
            &processInfo                                  // lpProcessInformation
        );

        // Close handles we don't need
        CloseHandle(inputRead);
        CloseHandle(outputWrite);
        CloseHandle(errorWrite);

        if (!result)
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create process: {}", GetLastError());
            CloseHandle(inputWrite);
            CloseHandle(outputRead);
            CloseHandle(errorRead);
            return false;
        }

        processHandle = processInfo.hProcess;
        threadHandle = processInfo.hThread;
        processRunning.store(true);

        // Start output monitoring threads
        outputThread = std::thread([this]()
                                   {
                                       outputThreadFunction(outputRead, false);
                                   });
        errorThread = std::thread([this]()
                                  {
                                      outputThreadFunction(errorRead, true);
                                  });

        // Start process monitoring thread
        std::thread([this]()
                    {
                        processMonitorFunction();
                    })
            .detach();

        MOSAIC_LOG_INFO("Terminal", "Terminal process started with PID: {}", processInfo.dwProcessId);
        return true;
    }

    void WindowsTerminalService::sendInput(String const& input)
    {
        if (!processRunning.load() || inputWrite == INVALID_HANDLE_VALUE)
        {
            return;
        }

        DWORD bytesWritten;
        if (!WriteFile(inputWrite, input, static_cast<DWORD>(input.getCount()), &bytesWritten, nullptr))
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to write to terminal: {}", GetLastError());
        }
    }

    void WindowsTerminalService::terminateProcess()
    {
        if (!processRunning.load() || processHandle == INVALID_HANDLE_VALUE)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Terminating terminal process");

        // Terminate the process
        TerminateProcess(processHandle, 0);

        // Wait for it to terminate
        WaitForSingleObject(processHandle, 1000);  // 1 second timeout

        cleanup();
    }

    bool WindowsTerminalService::isProcessRunning() const
    {
        return processRunning.load();
    }

    String WindowsTerminalService::getCurrentWorkingDirectory() const
    {
        return workingDirectory;
    }

    void WindowsTerminalService::outputThreadFunction(HANDLE readHandle, bool isError)
    {
        char buffer[4096];
        DWORD bytesRead;

        while (processRunning.load() && readHandle != INVALID_HANDLE_VALUE)
        {
            if (ReadFile(readHandle, buffer, sizeof(buffer) - 1, &bytesRead, nullptr))
            {
                if (bytesRead > 0)
                {
                    buffer[bytesRead] = '\0';

                    if (outputCallback)
                    {
                        outputCallback(String(buffer, bytesRead), isError);
                    }
                }
            }
            else
            {
                DWORD error = GetLastError();
                if (error == ERROR_BROKEN_PIPE)
                {
                    // Process terminated
                    break;
                }
                else if (error != ERROR_NO_DATA)
                {
                    MOSAIC_LOG_ERROR("Terminal", "Read error: {}", error);
                    break;
                }
            }

            Sleep(10);  // Small delay to prevent busy waiting
        }

        MOSAIC_LOG_DEBUG("Terminal", "Output thread terminated (error: {})", isError);
    }

    void WindowsTerminalService::processMonitorFunction()
    {
        if (processHandle != INVALID_HANDLE_VALUE)
        {
            WaitForSingleObject(processHandle, INFINITE);

            DWORD exitCode;
            GetExitCodeProcess(processHandle, &exitCode);

            processRunning.store(false);

            if (exitCallback)
            {
                exitCallback(static_cast<int>(exitCode));
            }

            MOSAIC_LOG_INFO("Terminal", "Terminal process exited with code: {}", exitCode);
        }
    }

    void WindowsTerminalService::cleanup()
    {
        processRunning.store(false);

        if (outputThread.joinable())
        {
            outputThread.join();
        }

        if (errorThread.joinable())
        {
            errorThread.join();
        }

        if (inputWrite != INVALID_HANDLE_VALUE)
        {
            CloseHandle(inputWrite);
            inputWrite = INVALID_HANDLE_VALUE;
        }

        if (outputRead != INVALID_HANDLE_VALUE)
        {
            CloseHandle(outputRead);
            outputRead = INVALID_HANDLE_VALUE;
        }

        if (errorRead != INVALID_HANDLE_VALUE)
        {
            CloseHandle(errorRead);
            errorRead = INVALID_HANDLE_VALUE;
        }

        if (threadHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(threadHandle);
            threadHandle = INVALID_HANDLE_VALUE;
        }

        if (processHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(processHandle);
            processHandle = INVALID_HANDLE_VALUE;
        }
    }
}

#endif  // _WIN32
