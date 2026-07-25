#pragma once

#include "Mosaic/Core/LogTarget.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    namespace Logging
    {
        // Console log target with configurable colors and emojis
        class ConsoleLogTarget : public LogTarget
        {
        public:
            enum class ColorScope
            {
                LevelOnly,     // Color only the level indicator [⚠️] or [WARNING]
                EntireMessage  // Color the entire log line
            };

            struct Settings final
            {
                bool enableColors = true;
                bool enableEmojis = true;
                ColorScope colorScope = ColorScope::EntireMessage;
            };

            ConsoleLogTarget();
            explicit ConsoleLogTarget(Settings const& settings);
            ~ConsoleLogTarget() override = default;

            void log(LogEntry const& entry) override;

            Settings const& getSettings() const
            {
                return settings;
            }
            void setSettings(Settings const& value);

            // Helper to convert string to ColorScope
            static ColorScope stringToColorScope(String const& str);

        private:
            Settings settings;
            bool canOutputColors = false;

            void detectTerminalCapabilities();
            bool isTerminalCapable() const;
            String getAnsiColor(Level level) const;
            String getAnsiReset() const;
            String getLevelIndicator(Level level) const;
            String formatLogEntry(LogEntry const& entry) const;
            String formatTimestamp(std::chrono::system_clock::time_point const& timestamp) const;
        };
    }
}
