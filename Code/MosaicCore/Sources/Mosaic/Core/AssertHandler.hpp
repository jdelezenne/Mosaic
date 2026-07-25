#pragma once

#include "Mosaic/Core/Singleton.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <format>
#include <functional>

namespace Mosaic
{
    namespace Assert
    {
        /// @brief Assertion severity levels
        enum class AssertLevel
        {
            Debug,    ///< Debug-only assertions (compiled out in release)
            Verify,   ///< Always-enabled assertions that continue execution
            Require,  ///< Critical assertions that terminate the program
        };

        /// @brief Information about an assertion failure
        struct AssertFailureInfo final
        {
            String condition;   ///< The failed condition as string
            String category;    ///< Logging category for the assertion
            AssertLevel level;  ///< Severity level of the assertion
            String message;     ///< Optional formatted message

            // Source location information (may be null in release builds)
            char const* file = nullptr;      ///< Source file name
            char const* function = nullptr;  ///< Function name
            int line = 0;                    ///< Line number

            /// @brief Constructor for assertions with custom message
            template <typename... Args>
            AssertFailureInfo(char const* condition,
                              String const& category,
                              AssertLevel level,
                              char const* file,
                              char const* function,
                              int line,
                              std::format_string<Args...> const fmt,
                              Args&&... args)
                : condition(condition)
                , category(category)
                , level(level)
                , message(std::format(fmt, std::forward<Args>(args)...))
                , file(file)
                , function(function)
                , line(line)
            {
            }

            /// @brief Constructor for assertions without custom message
            AssertFailureInfo(char const* condition,
                              String const& category,
                              AssertLevel level,
                              char const* file,
                              char const* function,
                              int line)
                : condition(condition)
                , category(category)
                , level(level)
                , file(file)
                , function(function)
                , line(line)
            {
            }

            /// @brief Get just the filename from full path
            char const* getFileName() const;

            /// @brief Check if source location is available
            bool hasSourceLocation() const;

            /// @brief Get formatted assertion message for logging
            String getFormattedMessage() const;
        };

        /// @brief Type alias for assertion failure callbacks
        using FailureCallback = std::function<void(AssertFailureInfo const& info)>;

        /// @brief Actions that can be taken when an assertion fails
        enum class AssertAction : uint32
        {
            None = 0,           ///< No action (silent failure)
            Log = 1 << 0,       ///< Log the failure to logging system
            Abort = 1 << 1,     ///< Abort program (for REQUIRE level)
            Break = 1 << 2,     ///< Trigger debugger break
            Callback = 1 << 3,  ///< Invoke custom callback
        };

        /// @brief Enable bitwise operations for AssertAction flags
        constexpr AssertAction operator|(AssertAction lhs, AssertAction rhs)
        {
            return static_cast<AssertAction>(static_cast<uint32>(lhs) | static_cast<uint32>(rhs));
        }

        constexpr AssertAction operator&(AssertAction lhs, AssertAction rhs)
        {
            return static_cast<AssertAction>(static_cast<uint32>(lhs) & static_cast<uint32>(rhs));
        }

        constexpr AssertAction operator~(AssertAction action)
        {
            return static_cast<AssertAction>(~static_cast<uint32>(action));
        }

        constexpr bool hasAction(AssertAction flags, AssertAction action)
        {
            return (flags & action) == action;
        }

        /// @brief Handles assertion failures with configurable behavior
        class AssertHandler final
        {
            MOSAIC_THREAD_SAFE_SINGLETON(AssertHandler);

        private:
            FailureCallback customCallback;
            AssertAction debugActions = AssertAction::Log | AssertAction::Break | AssertAction::Callback;                          ///< Actions for Debug level
            AssertAction verifyActions = AssertAction::Log | AssertAction::Break | AssertAction::Callback;                         ///< Actions for Verify level
            AssertAction requireActions = AssertAction::Log | AssertAction::Break | AssertAction::Abort | AssertAction::Callback;  ///< Actions for Require level

        public:
            /// @brief Handle an assertion failure
            /// @param info Information about the failed assertion
            void handleFailure(AssertFailureInfo const& info);

            /// @brief Set actions for all assertion levels
            /// @param actions Combination of AssertAction flags
            void setActions(AssertAction actions);

            /// @brief Set actions for specific assertion level
            /// @param level The assertion level to configure
            /// @param actions Combination of AssertAction flags
            void setActionsForLevel(AssertLevel level, AssertAction actions);

            /// @brief Set custom callback for assertion failures
            /// @param callback Callback to invoke on assertion failure (can be null)
            void setFailureCallback(FailureCallback callback);

            /// @brief Get current actions for assertion level
            /// @param level The assertion level to query
            AssertAction getActionsForLevel(AssertLevel level) const;

            // Convenience functions for backward compatibility and simple usage
            /// @brief Enable or disable logging of assertion failures
            /// @param enable Whether to log assertion failures to the logging system
            void setLogFailures(bool enable);

            /// @brief Enable or disable breaking into debugger on assertion failure
            /// @param enable Whether to trigger debugger break on assertion failure
            void setBreakOnFailure(bool enable);

            /// @brief Enable or disable program termination on REQUIRE assertion failure
            /// @param enable Whether REQUIRE assertions should abort the program
            void setAbortOnRequire(bool enable);

            /// @brief Get current configuration (convenience functions)
            bool getLogFailures() const;
            bool getBreakOnFailure() const;
            bool getAbortOnRequire() const;

        private:
            /// @brief Log the assertion failure using the logging system
            void logFailure(AssertFailureInfo const& info);

            /// @brief Trigger debugger break if available
            void triggerDebuggerBreak();

            /// @brief Get string representation of assert level
            char const* getLevelString(AssertLevel level) const;
        };
    }
}
