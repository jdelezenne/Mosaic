#if defined(MOSAIC_PLATFORM_MACOS)

#include "TerminalService.hpp"

#include "Mosaic/Core/Logging.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <util.h>

namespace Mosaic
{
    MacTerminalService::MacTerminalService()
    {
        MOSAIC_LOG_DEBUG("Terminal", "Creating Mac terminal service");
    }

    MacTerminalService::~MacTerminalService()
    {
        cleanup();
    }

    bool MacTerminalService::startProcess(String const& workingDir,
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

        // Create pseudo-terminal
        char slaveName[256];
        if (openpty(&masterFd, &slaveFd, slaveName, nullptr, nullptr) == -1)
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to create pseudo-terminal: {}", strerror(errno));
            return false;
        }

        // Configure terminal attributes to disable echo
        struct termios terminalAttributes;
        if (tcgetattr(slaveFd, &terminalAttributes) == 0)
        {
            // Disable echo
            terminalAttributes.c_lflag &= ~ECHO;
            tcsetattr(slaveFd, TCSANOW, &terminalAttributes);
        }

        // Fork process
        processId = fork();
        if (processId == -1)
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to fork process: {}", strerror(errno));
            close(masterFd);
            close(slaveFd);
            masterFd = -1;
            slaveFd = -1;
            return false;
        }

        if (processId == 0)
        {
            // Child process
            // Use the slave file descriptor from openpty
            // Make this the controlling terminal
            setsid();
            ioctl(slaveFd, TIOCSCTTY, 0);

            // Redirect stdio
            dup2(slaveFd, STDIN_FILENO);
            dup2(slaveFd, STDOUT_FILENO);
            dup2(slaveFd, STDERR_FILENO);
            close(slaveFd);
            close(masterFd);

            // Change to working directory
            if (!workingDir.isEmpty() && chdir(workingDir.asPointer()) != 0)
            {
                MOSAIC_LOG_WARNING("Terminal", "Failed to change to directory: {}", workingDir);
            }

            // Set environment
            setenv("TERM", "xterm-256color", 1);
            setenv("PS1", "$ ", 1);

            // Start shell
            char const* shell = getenv("SHELL");
            if (shell == nullptr)
            {
                shell = "/bin/bash";
            }

            execl(shell, shell, nullptr);
            _exit(1);
        }

        // Parent process
        processRunning.store(true);

        // Start output monitoring thread
        outputThread = std::thread([this]()
                                   {
                                       outputThreadFunction();
                                   });

        // Start process monitoring thread
        std::thread([this]()
                    {
                        processMonitorFunction();
                    })
            .detach();

        MOSAIC_LOG_INFO("Terminal", "Terminal process started with PID: {}", processId);
        return true;
    }

    void MacTerminalService::sendInput(String const& input)
    {
        if (!processRunning.load() || masterFd == -1)
        {
            return;
        }

        ssize_t bytesWritten = write(masterFd, input.asPointer(), input.getCount());
        if (bytesWritten == -1)
        {
            MOSAIC_LOG_ERROR("Terminal", "Failed to write to terminal: {}", strerror(errno));
        }
    }

    void MacTerminalService::terminateProcess()
    {
        if (!processRunning.load() || processId == -1)
        {
            return;
        }

        MOSAIC_LOG_DEBUG("Terminal", "Terminating terminal process");

        // Send SIGTERM first
        kill(processId, SIGTERM);

        // Give it time to terminate gracefully
        usleep(100000);  // 100ms

        // Force kill if still running
        if (processRunning.load())
        {
            kill(processId, SIGKILL);
        }

        cleanup();
    }

    bool MacTerminalService::isProcessRunning() const
    {
        return processRunning.load();
    }

    String MacTerminalService::getCurrentWorkingDirectory() const
    {
        return workingDirectory;
    }

    void MacTerminalService::outputThreadFunction()
    {
        char buffer[4096];
        fd_set readSet;

        while (processRunning.load() && masterFd != -1)
        {
            FD_ZERO(&readSet);
            FD_SET(masterFd, &readSet);

            struct timeval timeout;
            timeout.tv_sec = 0;
            timeout.tv_usec = 100000;  // 100ms timeout

            int result = select(masterFd + 1, &readSet, nullptr, nullptr, &timeout);

            if (result > 0 && FD_ISSET(masterFd, &readSet))
            {
                ssize_t bytesRead = read(masterFd, buffer, sizeof(buffer) - 1);
                if (bytesRead > 0)
                {
                    buffer[bytesRead] = '\0';

                    if (outputCallback)
                    {
                        outputCallback(String(buffer, bytesRead), false);
                    }
                }
                else if (bytesRead == 0)
                {
                    // EOF - process terminated
                    break;
                }
                else if (errno != EAGAIN && errno != EWOULDBLOCK)
                {
                    MOSAIC_LOG_ERROR("Terminal", "Read error: {}", strerror(errno));
                    break;
                }
            }
            else if (result == -1 && errno != EINTR)
            {
                MOSAIC_LOG_ERROR("Terminal", "Select error: {}", strerror(errno));
                break;
            }
        }

        MOSAIC_LOG_DEBUG("Terminal", "Output thread terminated");
    }

    void MacTerminalService::processMonitorFunction()
    {
        int status;
        waitpid(processId, &status, 0);

        int exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;

        processRunning.store(false);

        if (exitCallback)
        {
            exitCallback(exitCode);
        }

        MOSAIC_LOG_INFO("Terminal", "Terminal process exited with code: {}", exitCode);
    }

    void MacTerminalService::cleanup()
    {
        processRunning.store(false);

        if (outputThread.joinable())
        {
            outputThread.join();
        }

        if (masterFd != -1)
        {
            close(masterFd);
            masterFd = -1;
        }

        if (slaveFd != -1)
        {
            close(slaveFd);
            slaveFd = -1;
        }

        if (processId != -1)
        {
            processId = -1;
        }
    }
}

#endif  // __APPLE__
