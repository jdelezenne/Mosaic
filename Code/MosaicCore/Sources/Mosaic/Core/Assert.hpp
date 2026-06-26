#pragma once

#include "Mosaic/Core/AssertHandler.hpp"

/// @brief Assert macros for the Mosaic project that integrate with the logging system
///
/// The assert system provides multiple levels:
/// - MOSAIC_ASSERT: Debug-only assertions (compile out in release)
/// - MOSAIC_VERIFY: Always-enabled assertions (remain in release builds)
/// - MOSAIC_REQUIRE: Critical assertions that always terminate on failure
///
/// Always-triggering variants (no condition check):
/// - MOSAIC_ASSERT_ALWAYS: Debug-only, always triggers (compiles out in release)
/// - MOSAIC_VERIFY_ALWAYS: Always-enabled, always triggers (remains in release)
/// - MOSAIC_REQUIRE_ALWAYS: Critical, always triggers and terminates program
///
/// All assertions support:
/// - Custom messages with std::format syntax
/// - Automatic source location capture in debug builds
/// - Integration with existing logging categories
/// - Configurable behavior (log, break, abort)

// Assert behavior can be configured through AssertHandler
namespace Mosaic
{
    namespace Assert
    {
        /// @brief Type alias for assertion failure callbacks
        using FailureCallback = std::function<void(AssertFailureInfo const& info)>;

        inline void handleAssertFailure(AssertFailureInfo const& info);
        inline void setActions(AssertAction actions);
        inline void setActionsForLevel(AssertLevel level, AssertAction actions);
        inline void setFailureCallback(FailureCallback callback);
        inline void setLogAssertFailures(bool enable);
        inline void setBreakOnAssertFailure(bool enable);
    }
}

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)

// Debug builds - all assertions enabled

/// @brief Debug-only assertion that compiles out in release builds
/// @param condition The condition that must be true
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_ASSERT(condition, category, ...)        \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Debug,    \
                __FILE__,                              \
                __FUNCTION__,                          \
                __LINE__                               \
                    __VA_OPT__(, ) __VA_ARGS__);       \
            Mosaic::Assert::handleAssertFailure(info); \
        }                                              \
    }                                                  \
    while (0)

/// @brief Always-enabled assertion (remains in release builds)
/// @param condition The condition that must be true
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_VERIFY(condition, category, ...)        \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Verify,   \
                __FILE__,                              \
                __FUNCTION__,                          \
                __LINE__                               \
                    __VA_OPT__(, ) __VA_ARGS__);       \
            Mosaic::Assert::handleAssertFailure(info); \
        }                                              \
    }                                                  \
    while (0)

/// @brief Critical assertion that always terminates the program on failure
/// @param condition The condition that must be true
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_REQUIRE(condition, category, ...)       \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Require,  \
                __FILE__,                              \
                __FUNCTION__,                          \
                __LINE__                               \
                    __VA_OPT__(, ) __VA_ARGS__);       \
            Mosaic::Assert::handleAssertFailure(info); \
        }                                              \
    }                                                  \
    while (0)

#else

// Release builds - only VERIFY and REQUIRE enabled

/// @brief Debug-only assertion (compiled out in release builds)
#define MOSAIC_ASSERT(condition, category, ...) ((void)0)

/// @brief Always-enabled assertion (remains in release builds)
#define MOSAIC_VERIFY(condition, category, ...)        \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Verify,   \
                nullptr,                               \
                nullptr,                               \
                0 __VA_OPT__(, ) __VA_ARGS__);         \
            Mosaic::Assert::handleAssertFailure(info); \
        }                                              \
    }                                                  \
    while (0)

/// @brief Critical assertion that always terminates the program on failure
#define MOSAIC_REQUIRE(condition, category, ...)       \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Require,  \
                nullptr,                               \
                nullptr,                               \
                0 __VA_OPT__(, ) __VA_ARGS__);         \
            Mosaic::Assert::handleAssertFailure(info); \
        }                                              \
    }                                                  \
    while (0)

#endif

// Always-triggering assertion variants (no condition check)

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)

/// @brief Debug-only assertion that always triggers (compiles out in release builds)
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_ASSERT_ALWAYS(category, ...)                                 \
    do                                                                      \
    {                                                                       \
        Mosaic::Assert::AssertFailureInfo MOSAIC_CONCAT(info, __LINE__)(    \
            nullptr,                                                        \
            category,                                                       \
            Mosaic::Assert::AssertLevel::Debug,                             \
            __FILE__,                                                       \
            __FUNCTION__,                                                   \
            __LINE__                                                        \
                __VA_OPT__(, ) __VA_ARGS__);                                \
        Mosaic::Assert::handleAssertFailure(MOSAIC_CONCAT(info, __LINE__)); \
    }                                                                       \
    while (0)

/// @brief Always-enabled assertion that always triggers (remains in release builds)
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_VERIFY_ALWAYS(category, ...)        \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Verify,   \
            __FILE__,                              \
            __FUNCTION__,                          \
            __LINE__                               \
                __VA_OPT__(, ) __VA_ARGS__);       \
        Mosaic::Assert::handleAssertFailure(info); \
    }                                              \
    while (0)

/// @brief Critical assertion that always triggers and terminates the program
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_REQUIRE_ALWAYS(category, ...)       \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Require,  \
            __FILE__,                              \
            __FUNCTION__,                          \
            __LINE__                               \
                __VA_OPT__(, ) __VA_ARGS__);       \
        Mosaic::Assert::handleAssertFailure(info); \
    }                                              \
    while (0)

#else

// Release builds - only VERIFY_ALWAYS and REQUIRE_ALWAYS enabled

/// @brief Debug-only assertion that always triggers (compiled out in release builds)
#define MOSAIC_ASSERT_ALWAYS(category, ...) ((void)0)

/// @brief Always-enabled assertion that always triggers (remains in release builds)
#define MOSAIC_VERIFY_ALWAYS(category, ...)        \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Verify,   \
            nullptr,                               \
            nullptr,                               \
            0 __VA_OPT__(, ) __VA_ARGS__);         \
        Mosaic::Assert::handleAssertFailure(info); \
    }                                              \
    while (0)

/// @brief Critical assertion that always triggers and terminates the program
#define MOSAIC_REQUIRE_ALWAYS(category, ...)       \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Require,  \
            nullptr,                               \
            nullptr,                               \
            0 __VA_OPT__(, ) __VA_ARGS__);         \
        Mosaic::Assert::handleAssertFailure(info); \
    }                                              \
    while (0)

#endif

// Explicit abort assertion variants (always abort program)

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)

/// @brief Abort program when condition is false (always aborts after handling)
/// @param condition The condition that must be true
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_ABORT(condition, category, ...)         \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Require,  \
                __FILE__,                              \
                __FUNCTION__,                          \
                __LINE__                               \
                    __VA_OPT__(, ) __VA_ARGS__);       \
            Mosaic::Assert::handleAssertFailure(info); \
            std::abort();                              \
        }                                              \
    }                                                  \
    while (0)

/// @brief Unconditionally abort program (always aborts after handling)
/// @param category Logging category for the assertion
/// @param ... Optional message with std::format syntax
#define MOSAIC_ABORT_ALWAYS(category, ...)         \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Require,  \
            __FILE__,                              \
            __FUNCTION__,                          \
            __LINE__                               \
                __VA_OPT__(, ) __VA_ARGS__);       \
        Mosaic::Assert::handleAssertFailure(info); \
        std::abort();                              \
    }                                              \
    while (0)

#else

/// @brief Abort program when condition is false (always aborts after handling)
#define MOSAIC_ABORT_IF(condition, category, ...)      \
    do                                                 \
    {                                                  \
        if (!(condition))                              \
        {                                              \
            Mosaic::Assert::AssertFailureInfo info(    \
                #condition,                            \
                category,                              \
                Mosaic::Assert::AssertLevel::Require,  \
                nullptr,                               \
                nullptr,                               \
                0 __VA_OPT__(, ) __VA_ARGS__);         \
            Mosaic::Assert::handleAssertFailure(info); \
            std::abort();                              \
        }                                              \
    }                                                  \
    while (0)

/// @brief Unconditionally abort program (always aborts after handling)
#define MOSAIC_ABORT_ALWAYS(category, ...)         \
    do                                             \
    {                                              \
        Mosaic::Assert::AssertFailureInfo info(    \
            "ALWAYS",                              \
            category,                              \
            Mosaic::Assert::AssertLevel::Require,  \
            nullptr,                               \
            nullptr,                               \
            0 __VA_OPT__(, ) __VA_ARGS__);         \
        Mosaic::Assert::handleAssertFailure(info); \
        std::abort();                              \
    }                                              \
    while (0)

#endif

// Convenience macros for common assertion patterns

/// @brief Assert that a pointer is not null
#define MOSAIC_ASSERT_NOT_NULL(ptr, category) \
    MOSAIC_ASSERT((ptr) != nullptr, category, "Pointer {} must not be null", #ptr)

/// @brief Assert that a value is within a specific range
#define MOSAIC_ASSERT_RANGE(value, min, max, category) \
    MOSAIC_ASSERT((value) >= (min) && (value) <= (max), category, "Value {} ({}) must be in range [{}, {}]", #value, value, min, max)

/// @brief Assert that a container is not empty
#define MOSAIC_ASSERT_NOT_EMPTY(container, category) \
    MOSAIC_ASSERT(!(container).isEmpty(), category, "Container {} must not be empty", #container)

/// @brief Assert that an index is valid for a container
#define MOSAIC_ASSERT_VALID_INDEX(index, container, category) \
    MOSAIC_ASSERT((index) >= 0 && (index) < (container).getCount(), category, "Index {} is out of bounds for container of size {}", index, (container).getCount())

/// @brief Verify that a service from ServiceLocator is available
#define MOSAIC_VERIFY_SERVICE(service, category) \
    MOSAIC_VERIFY(ServiceLocator::service != nullptr, category, "Service {} is not available", #service)

/// @brief Require that initialization was successful
#define MOSAIC_REQUIRE_INIT(condition, category, component) \
    MOSAIC_REQUIRE(condition, category, "Failed to initialize {}", component)

/// @brief Mark code that should never be reached
#define MOSAIC_UNREACHABLE(category) \
    MOSAIC_VERIFY_ALWAYS(category, "This code should never be reached")

// Convenience functions for assert configuration (implementations in AssertHandler.cpp)
namespace Mosaic
{
    namespace Assert
    {
        /// @brief Handle an assertion failure using the configured handler
        inline void handleAssertFailure(AssertFailureInfo const& info)
        {
            AssertHandler::get().handleFailure(info);
        }

        /// @brief Set actions for all assertion levels
        inline void setActions(AssertAction actions)
        {
            AssertHandler::get().setActions(actions);
        }

        /// @brief Set actions for specific assertion level
        inline void setActionsForLevel(AssertLevel level, AssertAction actions)
        {
            AssertHandler::get().setActionsForLevel(level, actions);
        }

        /// @brief Set a custom callback for assertion failures
        inline void setFailureCallback(FailureCallback callback)
        {
            AssertHandler::get().setFailureCallback(std::move(callback));
        }

        /// @brief Enable or disable logging of assertion failures
        inline void setLogAssertFailures(bool enable)
        {
            AssertHandler::get().setLogFailures(enable);
        }

        /// @brief Enable or disable breaking into debugger on assertion failure
        inline void setBreakOnAssertFailure(bool enable)
        {
            AssertHandler::get().setBreakOnFailure(enable);
        }
    }
}
