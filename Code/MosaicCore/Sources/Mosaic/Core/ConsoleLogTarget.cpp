#include "Mosaic/Core/ConsoleLogTarget.hpp"
#include "Mosaic/Core/StringUtilities.hpp"

#include <cstring>
#include <iomanip>
#include <print>
#include <sstream>

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include <io.h>
#include <windows.h>
#define isatty _isatty
#define fileno _fileno
#else
#include <unistd.h>
#endif

namespace Mosaic
{
    namespace Logging
    {
        ConsoleLogTarget::ConsoleLogTarget()
            : ConsoleLogTarget(Settings{})
        {
        }

        ConsoleLogTarget::ConsoleLogTarget(Settings const& settings)
            : settings(settings)
        {
            detectTerminalCapabilities();
        }

        void ConsoleLogTarget::log(LogEntry const& entry)
        {
            if (!shouldLog(entry.level))
            {
                return;
            }

            std::println("{}", formatLogEntry(entry));
        }

        void ConsoleLogTarget::setSettings(Settings const& value)
        {
            this->settings = value;
            detectTerminalCapabilities();
        }

        ConsoleLogTarget::ColorScope ConsoleLogTarget::stringToColorScope(String const& str)
        {
            if (str == "level" || str == "LevelOnly")
                return ColorScope::LevelOnly;
            if (str == "message" || str == "EntireMessage")
                return ColorScope::EntireMessage;

            // Default to entire message if unrecognized
            return ColorScope::EntireMessage;
        }

        void ConsoleLogTarget::detectTerminalCapabilities()
        {
            bool terminalCapable = isTerminalCapable();
            canOutputColors = settings.enableColors && terminalCapable;
        }

        bool ConsoleLogTarget::isTerminalCapable() const
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            // Check if stdout is connected to a terminal
            if (!isatty(fileno(stdout)))
            {
                return false;
            }

            // Enable virtual terminal processing on Windows 10+
            HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
            if (hOut == INVALID_HANDLE_VALUE)
            {
                return false;
            }

            DWORD dwMode = 0;
            if (!GetConsoleMode(hOut, &dwMode))
            {
                return false;
            }

            dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
            return SetConsoleMode(hOut, dwMode);
#else
            // Unix-like systems: check if stdout is a terminal and TERM is set
            if (!isatty(fileno(stdout)))
            {
                return false;
            }

            const char* term = getenv("TERM");
            return term != nullptr && StringUtilities::compare(term, "dumb") != 0;
#endif
        }

        String ConsoleLogTarget::getAnsiColor(Level level) const
        {
            if (!canOutputColors)
            {
                return "";
            }

            switch (level)
            {
                case Level::Debug:
                    return "\033[90m";  // Bright black (gray)
                case Level::Info:
                    return "\033[37m";  // White
                case Level::Warning:
                    return "\033[93m";  // Bright yellow
                case Level::Error:
                    return "\033[91m";  // Bright red
                case Level::Critical:
                    return "\033[97;41m";  // White on red background
                default:
                    return "\033[37m";  // Default white
            }
        }

        String ConsoleLogTarget::getAnsiReset() const
        {
            return canOutputColors ? "\033[0m" : "";
        }

        String ConsoleLogTarget::getLevelIndicator(Level level) const
        {
            if (settings.enableEmojis)
            {
                return levelToEmoji(level);
            }
            else
            {
                return levelToString(level);
            }
        }

        String ConsoleLogTarget::formatLogEntry(LogEntry const& entry) const
        {
            std::ostringstream stream;

            String const color = getAnsiColor(entry.level);
            String const reset = getAnsiReset();
            String const levelIndicator = getLevelIndicator(entry.level);

            // Format: [timestamp] [level_indicator] category: message
            stream << "[" << formatTimestamp(entry.timestamp) << "] ";

            if (settings.colorScope == ColorScope::EntireMessage)
            {
                // Color the entire log line (works better with emojis)
                stream << color;
                stream << "[" << levelIndicator;
                // Add extra space after ⚠️ emoji to prevent bracket overlap
                if (settings.enableEmojis && levelIndicator == String("⚠️"))
                    stream << " ";
                stream << "] ";
                stream << entry.category << ": " << entry.message;
                stream << reset;
            }
            else  // ColorScope::LevelOnly
            {
                // Color only the level indicator
                stream << color << "[" << levelIndicator;
                if (settings.enableEmojis && levelIndicator == String("⚠️"))
                    stream << " ";
                stream << "]" << reset << " ";
                stream << entry.category << ": " << entry.message;
            }

            return stream.str();
        }

        String ConsoleLogTarget::formatTimestamp(std::chrono::system_clock::time_point const& timestamp) const
        {
            auto time_t = std::chrono::system_clock::to_time_t(timestamp);
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                          timestamp.time_since_epoch()) %
                      1000;

            std::ostringstream stream;
            stream << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
            stream << "." << std::setfill('0') << std::setw(3) << ms.count();
            return stream.str();
        }
    }
}
