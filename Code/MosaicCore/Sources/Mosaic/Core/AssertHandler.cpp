#include "Mosaic/Core/AssertHandler.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include <windows.h>
#elif defined(MOSAIC_PLATFORM_LINUX)
#include <signal.h>
#include <unistd.h>
#endif

namespace Mosaic
{
    namespace Assert
    {
        // Singleton implementation
        MOSAIC_THREAD_SAFE_SINGLETON_IMPL(AssertHandler);
        char const* AssertFailureInfo::getFileName() const
        {
            if (!file)
            {
                return nullptr;
            }

            // Find the last path separator in the static file string
            char const* lastSlash = nullptr;

            for (char const* p = file; *p != '\0'; ++p)
            {
                if (*p == '/' || *p == '\\')
                {
                    lastSlash = p;
                }
            }

            // Return pointer to character after last separator, or full path if no separator
            return lastSlash ? lastSlash + 1 : file;
        }

        bool AssertFailureInfo::hasSourceLocation() const
        {
            return file != nullptr && line > 0;
        }

        String AssertFailureInfo::getFormattedMessage() const
        {
            String result = std::format("Assertion failed: {}", condition);

            if (!message.isEmpty())
            {
                result += std::format(" - {}", message);
            }

            if (hasSourceLocation())
            {
                char const* filename = getFileName();
                result += std::format(
                    " [{}:{} in {}]",
                    filename ? filename : file,
                    line,
                    function ? function : "unknown");
            }

            return result;
        }

        void AssertHandler::handleFailure(AssertFailureInfo const& info)
        {
            // Get actions for this assertion level
            AssertAction actions;
            switch (info.level)
            {
                case AssertLevel::Debug:
                    actions = debugActions;
                    break;
                case AssertLevel::Verify:
                    actions = verifyActions;
                    break;
                case AssertLevel::Require:
                    actions = requireActions;
                    break;
            }

            // Execute enabled actions
            if (hasAction(actions, AssertAction::Log))
            {
                logFailure(info);
            }

            if (hasAction(actions, AssertAction::Callback) && customCallback)
            {
                customCallback(info);
            }

            if (hasAction(actions, AssertAction::Break))
            {
                triggerDebuggerBreak();
            }

            if (hasAction(actions, AssertAction::Abort))
            {
                std::abort();
            }
        }

        void AssertHandler::setActions(AssertAction actions)
        {
            debugActions = actions;
            verifyActions = actions;
            requireActions = actions;
        }

        void AssertHandler::setActionsForLevel(AssertLevel level, AssertAction actions)
        {
            switch (level)
            {
                case AssertLevel::Debug:
                    debugActions = actions;
                    break;
                case AssertLevel::Verify:
                    verifyActions = actions;
                    break;
                case AssertLevel::Require:
                    requireActions = actions;
                    break;
            }
        }

        void AssertHandler::setFailureCallback(FailureCallback callback)
        {
            customCallback = std::move(callback);
        }

        AssertAction AssertHandler::getActionsForLevel(AssertLevel level) const
        {
            switch (level)
            {
                case AssertLevel::Debug:
                    return debugActions;
                case AssertLevel::Verify:
                    return verifyActions;
                case AssertLevel::Require:
                    return requireActions;
                default:
                    return AssertAction::None;
            }
        }

        // Convenience functions for backward compatibility
        void AssertHandler::setLogFailures(bool enable)
        {
            if (enable)
            {
                debugActions = debugActions | AssertAction::Log;
                verifyActions = verifyActions | AssertAction::Log;
                requireActions = requireActions | AssertAction::Log;
            }
            else
            {
                debugActions = debugActions & ~AssertAction::Log;
                verifyActions = verifyActions & ~AssertAction::Log;
                requireActions = requireActions & ~AssertAction::Log;
            }
        }

        void AssertHandler::setBreakOnFailure(bool enable)
        {
            if (enable)
            {
                debugActions = debugActions | AssertAction::Break;
                verifyActions = verifyActions | AssertAction::Break;
                requireActions = requireActions | AssertAction::Break;
            }
            else
            {
                debugActions = debugActions & ~AssertAction::Break;
                verifyActions = verifyActions & ~AssertAction::Break;
                requireActions = requireActions & ~AssertAction::Break;
            }
        }

        void AssertHandler::setAbortOnRequire(bool enable)
        {
            if (enable)
            {
                requireActions = requireActions | AssertAction::Abort;
            }
            else
            {
                requireActions = requireActions & ~AssertAction::Abort;
            }
        }

        bool AssertHandler::getLogFailures() const
        {
            return hasAction(debugActions, AssertAction::Log) &&
                   hasAction(verifyActions, AssertAction::Log) &&
                   hasAction(requireActions, AssertAction::Log);
        }

        bool AssertHandler::getBreakOnFailure() const
        {
            return hasAction(debugActions, AssertAction::Break) &&
                   hasAction(verifyActions, AssertAction::Break) &&
                   hasAction(requireActions, AssertAction::Break);
        }

        bool AssertHandler::getAbortOnRequire() const
        {
            return hasAction(requireActions, AssertAction::Abort);
        }

        void AssertHandler::logFailure(AssertFailureInfo const& info)
        {
            // Use appropriate log level based on assertion level
            Mosaic::Logging::Level logLevel;
            switch (info.level)
            {
                case AssertLevel::Debug:
                    logLevel = Mosaic::Logging::Level::Debug;
                    break;
                case AssertLevel::Verify:
                    logLevel = Mosaic::Logging::Level::Warning;
                    break;
                case AssertLevel::Require:
                    logLevel = Mosaic::Logging::Level::Critical;
                    break;
            }

            // Create detailed log message
            String logMessage = info.getFormattedMessage();

            // Log using the existing logging system
            Mosaic::Logging::log(logLevel, info.category, logMessage);
        }

        void AssertHandler::triggerDebuggerBreak()
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            // Windows: Use DebugBreak if debugger is attached
            if (IsDebuggerPresent())
            {
                DebugBreak();
            }
#elif defined(MOSAIC_PLATFORM_MACOS)
            // macOS: Use __builtin_debugtrap() for better stack preservation
            // This generates a breakpoint instruction that preserves the call stack
            __builtin_debugtrap();
#elif defined(__linux__)
            // Linux: Use SIGTRAP
            raise(SIGTRAP);
#endif
        }

        char const* AssertHandler::getLevelString(AssertLevel level) const
        {
            switch (level)
            {
                case AssertLevel::Debug:
                    return "DEBUG";
                case AssertLevel::Verify:
                    return "VERIFY";
                case AssertLevel::Require:
                    return "REQUIRE";
                default:
                    return "UNKNOWN";
            }
        }
    }
}
