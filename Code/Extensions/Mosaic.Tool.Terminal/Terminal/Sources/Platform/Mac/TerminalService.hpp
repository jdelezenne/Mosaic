#pragma once

#if defined(MOSAIC_PLATFORM_MACOS)

#include "../../TerminalService.hpp"

#include <atomic>
#include <thread>
#include <unistd.h>

namespace Mosaic
{
    /// @brief macOS-specific terminal service implementation using pseudo-terminal
    class MacTerminalService final : public TerminalService
    {
    private:
        pid_t processId = -1;
        int masterFd = -1;
        int slaveFd = -1;
        std::atomic<bool> processRunning{false};
        std::thread outputThread;
        std::thread inputThread;
        String workingDirectory;

        TerminalOutputCallback outputCallback;
        TerminalExitCallback exitCallback;

    public:
        MacTerminalService();
        ~MacTerminalService() override;

        // TerminalService interface
        bool startProcess(String const& workingDirectory,
                          TerminalOutputCallback outputCallback,
                          TerminalExitCallback exitCallback) override;

        void sendInput(String const& input) override;
        void terminateProcess() override;
        bool isProcessRunning() const override;
        String getCurrentWorkingDirectory() const override;

    private:
        void outputThreadFunction();
        void processMonitorFunction();
        void cleanup();
    };
}

#endif  // __APPLE__
