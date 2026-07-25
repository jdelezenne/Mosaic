#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/Foundation.hpp"

#include <chrono>
#include <mutex>

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG) || defined(MOSAIC_DEBUG_TESTS)
#define MOSAIC_ENABLE_SOURCE_LOCATION 1
#else
#define MOSAIC_ENABLE_SOURCE_LOCATION 0
#endif

#if MOSAIC_ENABLE_SOURCE_LOCATION
#include "Mosaic/Core/LogTarget.hpp"
#endif

namespace Mosaic
{
#if MOSAIC_ENABLE_SOURCE_LOCATION
    // Stored version of SourceLocation that owns string data
    // Used by LogService to safely store source location info beyond DLL lifetime
    struct StoredSourceLocation final
    {
        String file;
        String function;
        int line = 0;

        StoredSourceLocation() = default;

        // Convert from Logging::SourceLocation (with raw pointers) to owned strings
        StoredSourceLocation(Logging::SourceLocation const& source)
            : file(source.file ? source.file : "")
            , function(source.function ? source.function : "")
            , line(source.line)
        {
        }

        // Check if this source location contains valid information
        bool isValid() const
        {
            return !file.isEmpty() && line > 0;
        }

        // Extract just the filename from full path
        String getFileName() const
        {
            if (file.isEmpty())
            {
                return "";
            }

            auto pos = file.findLastOf("/\\");
            if (pos != String::InvalidIndex)
            {
                return file.substring(pos + 1);
            }

            return file;
        }
    };
#endif

    struct LogEntry final
    {
        std::chrono::system_clock::time_point timestamp;
        Logging::Level level;
        String category;
        String message;
#if MOSAIC_ENABLE_SOURCE_LOCATION
        StoredSourceLocation sourceLocation;
#endif

        LogEntry(Logging::Level level, String const& category, String const& message)
            : timestamp(std::chrono::system_clock::now())
            , level(level)
            , category(category)
            , message(message)
        {
        }

#if MOSAIC_ENABLE_SOURCE_LOCATION
        LogEntry(Logging::Level level, String const& category, String const& message, Logging::SourceLocation const& location)
            : timestamp(std::chrono::system_clock::now())
            , level(level)
            , category(category)
            , message(message)
            , sourceLocation(location) // Automatic conversion from Logging::SourceLocation to StoredSourceLocation
        {
        }
#endif
    };

    class LogService final
    {
    public:
        using LogListener = std::function<void(LogEntry const&)>;

    private:
        mutable std::mutex mutex;
        Vector<LogEntry> entries;
        Vector<LogListener> listeners;
        Logging::Level minimumLevel = Logging::Level::Debug;
        size_t maxEntries = 10000; // Limit to prevent memory bloat

    public:
        LogService() = default;
        ~LogService() = default;

        // Configuration
        void setMinimumLevel(Logging::Level level)
        {
            std::lock_guard<std::mutex> lock(mutex);
            minimumLevel = level;
        }
        Logging::Level getMinimumLevel() const
        {
            std::lock_guard<std::mutex> lock(mutex);
            return minimumLevel;
        }

        void setMaximumEntries(size_t max)
        {
            std::lock_guard<std::mutex> lock(mutex);
            maxEntries = max;
        }
        size_t getMaxEntries() const
        {
            std::lock_guard<std::mutex> lock(mutex);
            return maxEntries;
        }

        // Logging methods
        void log(Logging::Level level, String const& category, String const& message);
        void logDebug(String const& category, String const& message);
        void logInfo(String const& category, String const& message);
        void logWarning(String const& category, String const& message);
        void logError(String const& category, String const& message);
        void logCritical(String const& category, String const& message);

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Logging methods with source location (debug builds only)
        void log(Logging::Level level, String const& category, String const& message, Logging::SourceLocation const& location);
        void logDebug(String const& category, String const& message, Logging::SourceLocation const& location);
        void logInfo(String const& category, String const& message, Logging::SourceLocation const& location);
        void logWarning(String const& category, String const& message, Logging::SourceLocation const& location);
        void logError(String const& category, String const& message, Logging::SourceLocation const& location);
        void logCritical(String const& category, String const& message, Logging::SourceLocation const& location);
#endif

        // Template overloads for std::format style logging
        template <typename... Args>
        void log(Logging::Level level, String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            log(level, category, formattedMessage);
        }

        template <typename... Args>
        void logDebug(String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            logDebug(category, formattedMessage);
        }

        template <typename... Args>
        void logInfo(String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            logInfo(category, formattedMessage);
        }

        template <typename... Args>
        void logWarning(String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            logWarning(category, formattedMessage);
        }

        template <typename... Args>
        void logError(String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            logError(category, formattedMessage);
        }

        template <typename... Args>
        void logCritical(String const& category, std::format_string<Args...> fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            logCritical(category, formattedMessage);
        }

        // Entry access. Returns a snapshot; safe to use across threads.
        Vector<LogEntry> getEntries() const
        {
            std::lock_guard<std::mutex> lock(mutex);
            return entries;
        }
        void clearEntries();

        // Listener management
        void addListener(LogListener listener);
        void removeAllListeners();

        // Utility methods
        static String levelToString(Logging::Level level);
        static Logging::Level stringToLevel(String const& levelStr);
        String formatEntry(LogEntry const& entry) const;

    private:
        void addEntry(LogEntry const& entry);
        void trimEntries();
    };

    namespace SystemLogging
    {
        enum class Level;
        void tryAddToLogService(Level level, String const& category, String const& message);
    }
}
