#pragma once

#if defined(MOSAIC_PLATFORM_WINDOWS)

#include "../../TerminalService.hpp"

#include <atomic>
#include <thread>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace Mosaic
{
    /// @brief Windows-specific terminal service implementation using named pipes
    class WindowsTerminalService final : public TerminalService
    {
    private:
        HANDLE processHandle = INVALID_HANDLE_VALUE;
        HANDLE threadHandle = INVALID_HANDLE_VALUE;
        HANDLE inputWrite = INVALID_HANDLE_VALUE;
        HANDLE outputRead = INVALID_HANDLE_VALUE;
        HANDLE errorRead = INVALID_HANDLE_VALUE;

        std::atomic<bool> processRunning{false};
        std::thread outputThread;
        std::thread errorThread;
        String workingDirectory;

        TerminalOutputCallback outputCallback;
        TerminalExitCallback exitCallback;

    public:
        WindowsTerminalService();
        ~WindowsTerminalService() override;

        // TerminalService interface
        bool startProcess(String const& workingDirectory,
                          TerminalOutputCallback outputCallback,
                          TerminalExitCallback exitCallback) override;

        void sendInput(String const& input) override;
        void terminateProcess() override;
        bool isProcessRunning() const override;
        String getCurrentWorkingDirectory() const override;

    private:
        void outputThreadFunction(HANDLE readHandle, bool isError);
        void processMonitorFunction();
        void cleanup();
    };
}

#endif  // _WIN32
