#pragma once

#include "Mosaic/Core/LogTarget.hpp"
#include "Mosaic/Core/Singleton.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <format>
#include <mutex>

namespace Mosaic
{
    namespace Logging
    {
        // Main logging system that manages targets
        class Logger final
        {
            MOSAIC_THREAD_SAFE_SINGLETON(Logger);

        private:
            Vector<std::shared_ptr<LogTarget>> targets;
            mutable std::mutex targetsMutex;

        public:
            // Add a log target
            void addTarget(std::shared_ptr<LogTarget> target)
            {
                std::lock_guard<std::mutex> lock(targetsMutex);

                targets.append(target);
            }

            // Remove all targets
            void clearTargets()
            {
                std::lock_guard<std::mutex> lock(targetsMutex);

                targets.removeAll();
            }

            // Get all targets (for inspection/configuration)
            Vector<std::shared_ptr<LogTarget>> getTargets() const
            {
                std::lock_guard<std::mutex> lock(targetsMutex);

                return targets;
            }

            // Main logging method
            void log(Level level, String const& category, String const& message)
            {
                LogEntry entry(level, category, message);

                Vector<std::shared_ptr<LogTarget>> localTargets;
                {
                    std::lock_guard<std::mutex> lock(targetsMutex);
                    localTargets = targets;
                }

                for (auto& target : localTargets)
                {
                    if (target && target->shouldLog(level))
                    {
                        target->log(entry);
                    }
                }
            }

#if MOSAIC_ENABLE_SOURCE_LOCATION
            // Main logging method with source location
            void log(Level level, String const& category, String const& message, SourceLocation const& location)
            {
                LogEntry entry(level, category, message, location);

                Vector<std::shared_ptr<LogTarget>> localTargets;
                {
                    std::lock_guard<std::mutex> lock(targetsMutex);
                    localTargets = targets;
                }

                for (auto& target : localTargets)
                {
                    if (target && target->shouldLog(level))
                    {
                        target->log(entry);
                    }
                }
            }
#endif

            // Template overload for std::format style logging
            template <typename... Args>
            void log(Level level, String const& category, std::format_string<Args...> const fmt, Args&&... args)
            {
                String formattedMessage = std::format(fmt, std::forward<Args>(args)...);

                log(level, category, formattedMessage);
            }
        };

        // Global convenience functions
        inline void log(Level level, String const& category, String const& message)
        {
            Logger::get().log(level, category, message);
        }

        template <typename... Args>
        inline void log(Level level, String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            Logger::get().log(level, category, fmt, std::forward<Args>(args)...);
        }

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Global convenience functions with source location
        inline void log(Level level, String const& category, String const& message, SourceLocation const& location)
        {
            Logger::get().log(level, category, message, location);
        }

        template <typename... Args>
        inline void log(Level level, String const& category, SourceLocation const& location, std::format_string<Args...> const fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);

            Logger::get().log(level, category, formattedMessage, location);
        }
#endif

        // Convenience functions for each level
        inline void logDebug(String const& category, String const& message)
        {
            log(Level::Debug, category, message);
        }

        template <typename... Args>
        inline void logDebug(String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            log(Level::Debug, category, fmt, std::forward<Args>(args)...);
        }

        inline void logInfo(String const& category, String const& message)
        {
            log(Level::Info, category, message);
        }

        template <typename... Args>
        inline void logInfo(String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            log(Level::Info, category, fmt, std::forward<Args>(args)...);
        }

        inline void logWarning(String const& category, String const& message)
        {
            log(Level::Warning, category, message);
        }

        template <typename... Args>
        inline void logWarning(String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            log(Level::Warning, category, fmt, std::forward<Args>(args)...);
        }

        inline void logError(String const& category, String const& message)
        {
            log(Level::Error, category, message);
        }

        template <typename... Args>
        inline void logError(String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            log(Level::Error, category, fmt, std::forward<Args>(args)...);
        }

        inline void logCritical(String const& category, String const& message)
        {
            log(Level::Critical, category, message);
        }

        template <typename... Args>
        inline void logCritical(String const& category, std::format_string<Args...> const fmt, Args&&... args)
        {
            log(Level::Critical, category, fmt, std::forward<Args>(args)...);
        }
    }
}

// Logging macros - these work everywhere, no service dependencies
#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG)

#if MOSAIC_ENABLE_SOURCE_LOCATION
// Debug builds with source location capture
#define MOSAIC_LOG_DEBUG(category, ...) \
    Mosaic::Logging::log(Mosaic::Logging::Level::Debug, category, Mosaic::Logging::SourceLocation(__FILE__, __FUNCTION__, __LINE__), __VA_ARGS__)

#define MOSAIC_LOG_INFO(category, ...) \
    Mosaic::Logging::log(Mosaic::Logging::Level::Info, category, Mosaic::Logging::SourceLocation(__FILE__, __FUNCTION__, __LINE__), __VA_ARGS__)

#define MOSAIC_LOG_WARNING(category, ...) \
    Mosaic::Logging::log(Mosaic::Logging::Level::Warning, category, Mosaic::Logging::SourceLocation(__FILE__, __FUNCTION__, __LINE__), __VA_ARGS__)

#define MOSAIC_LOG_ERROR(category, ...) \
    Mosaic::Logging::log(Mosaic::Logging::Level::Error, category, Mosaic::Logging::SourceLocation(__FILE__, __FUNCTION__, __LINE__), __VA_ARGS__)

#define MOSAIC_LOG_CRITICAL(category, ...) \
    Mosaic::Logging::log(Mosaic::Logging::Level::Critical, category, Mosaic::Logging::SourceLocation(__FILE__, __FUNCTION__, __LINE__), __VA_ARGS__)

#else
// Debug builds without source location
#define MOSAIC_LOG_DEBUG(category, ...) \
    Mosaic::Logging::logDebug(category, __VA_ARGS__)

#define MOSAIC_LOG_INFO(category, ...) \
    Mosaic::Logging::logInfo(category, __VA_ARGS__)

#define MOSAIC_LOG_WARNING(category, ...) \
    Mosaic::Logging::logWarning(category, __VA_ARGS__)

#define MOSAIC_LOG_ERROR(category, ...) \
    Mosaic::Logging::logError(category, __VA_ARGS__)

#define MOSAIC_LOG_CRITICAL(category, ...) \
    Mosaic::Logging::logCritical(category, __VA_ARGS__)
#endif

// Convenience macros with file/line info
#define MOSAIC_DEBUG_TRACE(category, ...) \
    MOSAIC_LOG_DEBUG(category, "{} [{}:{}]", std::format(__VA_ARGS__), __FILE__, __LINE__)

#define MOSAIC_DEBUG_FUNCTION_ENTRY(category) \
    MOSAIC_LOG_DEBUG(category, "Entering {}", __FUNCTION__)

#define MOSAIC_DEBUG_FUNCTION_EXIT(category) \
    MOSAIC_LOG_DEBUG(category, "Exiting {}", __FUNCTION__)
#else
// In release builds, debug macros compile to nothing
#define MOSAIC_LOG_DEBUG(category, ...) ((void)0)
#define MOSAIC_LOG_INFO(category, ...) ((void)0)
#define MOSAIC_LOG_WARNING(category, ...) ((void)0)
#define MOSAIC_LOG_ERROR(category, ...) ((void)0)
#define MOSAIC_LOG_CRITICAL(category, ...) ((void)0)
#define MOSAIC_DEBUG_TRACE(category, ...) ((void)0)
#define MOSAIC_DEBUG_FUNCTION_ENTRY(category) ((void)0)
#define MOSAIC_DEBUG_FUNCTION_EXIT(category) ((void)0)
#endif

// Always-enabled logging (for important messages that should appear in release)
#define MOSAIC_LOG_ALWAYS_INFO(category, ...) \
    Mosaic::Logging::logInfo(category, __VA_ARGS__)

#define MOSAIC_LOG_ALWAYS_WARNING(category, ...) \
    Mosaic::Logging::logWarning(category, __VA_ARGS__)

#define MOSAIC_LOG_ALWAYS_ERROR(category, ...) \
    Mosaic::Logging::logError(category, __VA_ARGS__)

#define MOSAIC_LOG_ALWAYS_CRITICAL(category, ...) \
    Mosaic::Logging::logCritical(category, __VA_ARGS__)
