#include "Mosaic/Services/LogService.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#if MOSAIC_ENABLE_SOURCE_LOCATION
#include "Mosaic/Core/LogTarget.hpp"  // For SourceLocation
#endif

#include <iomanip>
#include <mutex>
#include <sstream>

namespace Mosaic
{
    void LogService::log(Logging::Level level, String const& category, String const& message)
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (level < minimumLevel)
            {
                return;
            }
        }

        LogEntry entry(level, category, message);
        addEntry(entry);
    }

    void LogService::logDebug(String const& category, String const& message)
    {
        log(Logging::Level::Debug, category, message);
    }

    void LogService::logInfo(String const& category, String const& message)
    {
        log(Logging::Level::Info, category, message);
    }

    void LogService::logWarning(String const& category, String const& message)
    {
        log(Logging::Level::Warning, category, message);
    }

    void LogService::logError(String const& category, String const& message)
    {
        log(Logging::Level::Error, category, message);
    }

    void LogService::logCritical(String const& category, String const& message)
    {
        log(Logging::Level::Critical, category, message);
    }

#if MOSAIC_ENABLE_SOURCE_LOCATION
    void LogService::log(Logging::Level level, String const& category, String const& message, Logging::SourceLocation const& location)
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (level < minimumLevel)
            {
                return;
            }
        }

        LogEntry entry(level, category, message, location);
        addEntry(entry);
    }

    void LogService::logDebug(String const& category, String const& message, Logging::SourceLocation const& location)
    {
        log(Logging::Level::Debug, category, message, location);
    }

    void LogService::logInfo(String const& category, String const& message, Logging::SourceLocation const& location)
    {
        log(Logging::Level::Info, category, message, location);
    }

    void LogService::logWarning(String const& category, String const& message, Logging::SourceLocation const& location)
    {
        log(Logging::Level::Warning, category, message, location);
    }

    void LogService::logError(String const& category, String const& message, Logging::SourceLocation const& location)
    {
        log(Logging::Level::Error, category, message, location);
    }

    void LogService::logCritical(String const& category, String const& message, Logging::SourceLocation const& location)
    {
        log(Logging::Level::Critical, category, message, location);
    }
#endif

    void LogService::clearEntries()
    {
        std::lock_guard<std::mutex> lock(mutex);
        entries.removeAll();
    }

    void LogService::addListener(LogListener listener)
    {
        std::lock_guard<std::mutex> lock(mutex);
        listeners.append(listener);
    }

    void LogService::removeAllListeners()
    {
        std::lock_guard<std::mutex> lock(mutex);
        listeners.removeAll();
    }

    String LogService::levelToString(Logging::Level level)
    {
        return Logging::levelToString(level);
    }

    Logging::Level LogService::stringToLevel(String const& levelStr)
    {
        String upper = StringUtilities::toUpper(levelStr);

        if (upper == "DEBUG")
            return Logging::Level::Debug;
        if (upper == "INFO")
            return Logging::Level::Info;
        if (upper == "WARNING")
            return Logging::Level::Warning;
        if (upper == "ERROR")
            return Logging::Level::Error;
        if (upper == "CRITICAL")
            return Logging::Level::Critical;

        return Logging::Level::Info;
    }

    String LogService::formatEntry(LogEntry const& entry) const
    {
        auto time_t = std::chrono::system_clock::to_time_t(entry.timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      entry.timestamp.time_since_epoch()) %
                  1000;

        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
        oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        oss << " [" << Logging::levelToString(entry.level) << "] ";
        oss << "[" << entry.category << "] ";
        oss << entry.message;

        return oss.str();
    }

    void LogService::addEntry(LogEntry const& entry)
    {
        Vector<LogListener> listenersCopy;

        {
            std::lock_guard<std::mutex> lock(mutex);
            trimEntries();
            entries.append(entry);
            listenersCopy = listeners;
        }

        for (auto const& listener : listenersCopy)
        {
            listener(entry);
        }
    }

    void LogService::trimEntries()
    {
        if (entries.getCount() >= maxEntries)
        {
            usize excess = entries.getCount() - maxEntries + 1;
            entries.removeRange(entries.begin(), entries.begin() + static_cast<Vector<LogEntry>::difference_type>(excess));
        }
    }
}
