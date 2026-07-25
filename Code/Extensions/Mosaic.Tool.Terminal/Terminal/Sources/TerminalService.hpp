#pragma once

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <functional>

namespace Mosaic
{
    /// @brief Callback function for handling terminal output data
    using TerminalOutputCallback = std::function<void(String const& data, bool isError)>;

    /// @brief Callback function for handling terminal process exit
    using TerminalExitCallback = std::function<void(int exitCode)>;

    /// @brief Platform-independent interface for terminal process management
    class TerminalService
    {
    public:
        virtual ~TerminalService() = default;

        /// @brief Start a terminal process with the specified working directory
        /// @param workingDirectory Directory to start the process in
        /// @param outputCallback Callback for receiving output data
        /// @param exitCallback Callback for process termination
        /// @return True if process started successfully
        virtual bool startProcess(String const& workingDirectory,
                                  TerminalOutputCallback outputCallback,
                                  TerminalExitCallback exitCallback) = 0;

        /// @brief Send input to the terminal process
        /// @param input The input string to send (including newlines if needed)
        virtual void sendInput(String const& input) = 0;

        /// @brief Terminate the terminal process
        virtual void terminateProcess() = 0;

        /// @brief Check if the terminal process is currently running
        /// @return True if process is active
        virtual bool isProcessRunning() const = 0;

        /// @brief Get the current working directory of the terminal
        /// @return Current working directory path
        virtual String getCurrentWorkingDirectory() const = 0;

        /// @brief Factory method to create platform-specific terminal service
        /// @return Platform-appropriate terminal service instance
        static std::unique_ptr<TerminalService> make();

    protected:
        TerminalService() = default;
    };
}
