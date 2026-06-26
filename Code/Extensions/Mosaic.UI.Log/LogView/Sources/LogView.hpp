#pragma once

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/SortedSet.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/LogService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/UI/Common.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/DropdownSearchBox.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class LogView final : public UI::ToolView
    {
    private:
        LogService& logService;
        SystemService& systemService;
        NotificationService* notificationService = nullptr;

        // UI state
        bool showLevel = false;
        bool showTimestamp = false;
        bool showCategory = false;
        bool showLevelAsIcon = false;
#if MOSAIC_ENABLE_SOURCE_LOCATION
        bool showSourceFile = false;
        bool showSourceFunction = false;
        bool showSourceLine = false;
#endif

        // Level filtering modes
        enum class LevelFilterMode
        {
            Individual, // Individual checkboxes for each level
            Minimum     // Show logs from minimum level and above
        };
        LevelFilterMode levelFilterMode = LevelFilterMode::Individual;
        Logging::Level minimumLogLevel = Logging::Level::Debug;

        // Individual level filters (checkboxes)
        bool showDebugLevel = false;
        bool showInfoLevel = false;
        bool showWarningLevel = false;
        bool showErrorLevel = false;
        bool showCriticalLevel = false;

        String categoryFilter;
        String searchText;

        // UI components
        UI::DropdownSearchBox categoryDropdownSearchBox;
        UI::SearchBox messageSearchBox;
        UI::DropdownButton exportDropdownButton;
        UI::DropdownButton viewDropdownButton;
        UI::DropdownButton layoutDropdownButton;
        UI::DropdownButton filterDropdownButton;

        // Selection state
        SortedSet<size_t> selectedEntries;

        // Display formatting
        enum class TimeFormat
        {
            Full,     // Full date and time
            Time,     // Time only
            Relative, // Relative to now
        };
        TimeFormat timeFormat = TimeFormat::Full;

        // Presentation mode
        enum class PresentationMode
        {
            List, // Current list view with rows
            Text, // Rich text view with colors
        };
        PresentationMode presentationMode = PresentationMode::List;

        // Colors for different log levels
        struct LevelColors
        {
            Color debug = Color(153, 153, 153, 255);
            Color info = Color(204, 204, 204, 255);
            Color warning = Color(255, 204, 0, 255);
            Color error = Color(255, 102, 102, 255);
            Color critical = Color(255, 51, 51, 255);
        } colors;

        // Filtering state
        Vector<size_t> filteredIndices; // Indices of entries that pass filters
        bool needsFiltering = true;
        size_t lastKnownEntryCount = 0; // Track entry count to detect new entries

        // Text mode content
        mutable String textModeContent;           // Cached formatted text for text mode
        mutable String textModeBuffer;            // Mutable buffer for InputTextMultiline
        mutable bool textModeContentDirty = true; // Flag to rebuild text content

        // Auto-scroll state
        bool shouldAutoScroll = true; // Flag to enable/disable auto-scroll to end
        bool scrollToEnd = false;     // Flag to trigger scroll to end on next frame

    public:
        LogView();
        ~LogView() override = default;

        bool initialize() override;
        void finalize() override;

    protected:
        void renderContent() override;
        void renderToolBar() override;

    private:
        void loadSettings();
        void saveSettings();

        void renderLogEntries();
        void renderLogEntriesAsText();
        void renderEntry(LogEntry const& entry, size_t index, bool isSelected);
        void renderSettingsPopup();
        void renderSettingsPopupContent();
        void renderLayoutPopupContent();
        void renderContextMenu();

        void renderLogLevelFilterPopup();
        void renderLogLevelFilterPopupContent();
        void renderExportPopupContent();

        void exportAllLogs();
        void exportFilteredLogs();
        void exportSelectedLogs();
        void exportLogsToFile(Vector<LogEntry> const& entries, String const& filePath);

        // Text highlighting for search
        void renderHighlightedText(String const& text, String const& searchTerm, ImU32 highlightColor);

        void updateFilters();
        bool passesFilter(LogEntry const& entry) const;
        Vector<String> getUniqueCategories() const;
        Vector<String> getFilteredCategories(String const& searchText) const;

        String formatTimestamp(std::chrono::system_clock::time_point const& timestamp) const;
        ImVec4 getLevelColor(Logging::Level level) const;

        void clearLogs();
        void copySelectedLogs();
        void copyAllVisibleLogs();
        void selectAllLogs();
        void clearSelection();

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Source location helpers
        void openSourceLocation(StringView filePath, int lineNumber);
        void openSourceLocationForSelected();
#endif
    };
}