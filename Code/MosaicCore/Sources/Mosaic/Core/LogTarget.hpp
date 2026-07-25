#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

#include <chrono>
#include <iomanip>
#include <sstream>

#if defined(DEBUG) || defined(_DEBUG) || !defined(NDEBUG) || defined(MOSAIC_DEBUG_TESTS)
#define MOSAIC_ENABLE_SOURCE_LOCATION 1
#else
#define MOSAIC_ENABLE_SOURCE_LOCATION 0
#endif

namespace Mosaic::Logging
{
    /// @brief Log levels
    enum class Level
    {
        Debug,
        Info,
        Warning,
        Error,
        Critical,
    };

#if MOSAIC_ENABLE_SOURCE_LOCATION
    /// @brief Source location information for log entries
    struct SourceLocation final
    {
        const char* file = nullptr;
        const char* function = nullptr;
        int line = 0;

        SourceLocation() = default;

        SourceLocation(const char* file, const char* function, int line)
            : file(file)
            , function(function)
            , line(line)
        {
        }

        /// @brief Check if this source location contains valid information
        bool isValid() const
        {
            return file != nullptr && line > 0;
        }

        /// @brief Get the filename from the full file path
        String getFileName() const
        {
            if (!file)
            {
                return "";
            }

            String const filePath(file);
            return Mosaic::Path(filePath).filename();
        }
    };
#endif

    /// @brief Log entry structure
    struct LogEntry final
    {
        std::chrono::system_clock::time_point timestamp;
        Level level;
        String category;
        String message;
#if MOSAIC_ENABLE_SOURCE_LOCATION
        SourceLocation sourceLocation;
#endif

        LogEntry(Level level, String const& category, String const& message)
            : timestamp(std::chrono::system_clock::now())
            , level(level)
            , category(category)
            , message(message)
        {
        }

#if MOSAIC_ENABLE_SOURCE_LOCATION
        LogEntry(Level level, String const& category, String const& message, SourceLocation const& location)
            : timestamp(std::chrono::system_clock::now())
            , level(level)
            , category(category)
            , message(message)
            , sourceLocation(location)
        {
        }
#endif
    };

    /// @brief Abstract base class for all log targets
    class LogTarget
    {
    protected:
        Level minimumLevel = Level::Debug;

    public:
        virtual ~LogTarget() = default;

        /// @brief Log a message
        virtual void log(LogEntry const& entry) = 0;

        virtual void setMinimumLevel(Level level)
        {
            minimumLevel = level;
        }

        virtual Level getMinimumLevel() const
        {
            return minimumLevel;
        }

        // Utility method to check if a level should be logged
        virtual bool shouldLog(Level level) const
        {
            return level >= minimumLevel;
        }
    };

    // Convert level to emoji icons
    inline const char* levelToEmoji(Level level)
    {
        switch (level)
        {
            case Level::Debug:
                return "🐞";  // Bug emoji for debug
            case Level::Info:
                return "📰";  // Newspaper for info
            case Level::Warning:
                return "⚠️";  // Warning triangle
            case Level::Error:
                return "❌";  // Red X for errors
            case Level::Critical:
                return "💥";  // Explosion for critical
            default:
                return "•";  // Bullet point fallback
        }
    }

    // Convert level to text string
    inline const char* levelToString(Level level)
    {
        switch (level)
        {
            case Level::Debug:
                return "Debug";
            case Level::Info:
                return "Info";
            case Level::Warning:
                return "Warning";
            case Level::Error:
                return "Error";
            case Level::Critical:
                return "Critical";
            default:
                return "";
        }
    }

    // Get current timestamp as string
    inline String getCurrentTimestamp()
    {
        auto now = std::chrono::system_clock::now();
        auto time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now.time_since_epoch()) %
                  1000;

        std::ostringstream ss;
        ss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
        ss << "." << std::setfill('0') << std::setw(3) << ms.count();
        return ss.str();
    }
}
