#include "LogView.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/LogTarget.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/StreamWriter.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ThemeManager.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <chrono>
#include <ctime>

namespace Mosaic
{
    LogView::LogView()
        : ToolView(UI::ViewLayoutFlags::ToolBar)
        , logService(getService<LogService>())
        , systemService(getService<SystemService>())
    {
    }

    bool LogView::initialize()
    {
        notificationService = tryGetService<NotificationService>();

        loadSettings();

        if (shouldAutoScroll && !logService.getEntries().isEmpty())
        {
            scrollToEnd = true;
        }

        registerSearchBox(&messageSearchBox);

        return true;
    }

    void LogView::finalize()
    {
        saveSettings();
    }

    void LogView::renderToolBar()
    {
        ImGuiStyle const& style = ImGui::getStyle();
        float const exportWidth = UI::Toolbar::calcButtonWidth("📤 Export...") + ImGui::GetFrameHeight() + style.ItemSpacing.x; // ArrowButton is square, height = width
        float const clearWidth = UI::Toolbar::calcButtonWidth("🗑️ Clear");
        float const settingsWidth = UI::Toolbar::calcButtonWidth("⚙ Settings");
        float const rightWidth = exportWidth + clearWidth + settingsWidth + style.ItemSpacing.x;

        UI::Toolbar::rowWithRightWidth(
            // Left group: settings, presentation, level filters, category filter controls
            [this]()
            {
                viewDropdownButton.render("ViewDropdownPopup",
                                          // Button renderer
                                          []() -> bool
                                          {
                                              if (ImGui::button("👁️"))
                                              {
                                                  return true; // Open dropdown
                                              }
                                              if (ImGui::isItemHovered())
                                              {
                                                  ImGui::setTooltip("View");
                                              }
                                              return false;
                                          },
                                          // Dropdown renderer
                                          [this]()
                                          {
                                              renderSettingsPopupContent();
                                          }); // No separate arrow button

                // Layout dropdown button
                ImGui::sameLine();
                layoutDropdownButton.render("LayoutDropdownPopup",
                                            // Button renderer
                                            [this]() -> bool
                                            {
                                                char const* presentationIcon = (presentationMode == PresentationMode::List) ? "📋" : "📄";
                                                if (ImGui::button(presentationIcon))
                                                {
                                                    return true; // Open dropdown
                                                }
                                                if (ImGui::isItemHovered())
                                                {
                                                    ImGui::setTooltip("Layout");
                                                }
                                                return false;
                                            },
                                            // Dropdown renderer
                                            [this]()
                                            {
                                                renderLayoutPopupContent();
                                            }); // No separate arrow button

                ImGui::sameLine();

                filterDropdownButton.render("FilterDropdownPopup",
                                            // Button renderer
                                            []() -> bool
                                            {
                                                if (ImGui::button("📊"))
                                                {
                                                    return true; // Open dropdown
                                                }
                                                if (ImGui::isItemHovered())
                                                {
                                                    ImGui::setTooltip("Log Level Filters");
                                                }
                                                return false;
                                            },
                                            // Dropdown renderer
                                            [this]()
                                            {
                                                renderLogLevelFilterPopupContent();
                                            }); // No separate arrow button

                UI::renderVerticalSeparator();

                ImGui::sameLine();
                ImGui::text("📂");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Filter by Category");
                }
                ImGui::sameLine();
                bool categoryFilterChanged = categoryDropdownSearchBox.render(
                    "##CategorySearch", categoryFilter, [this](String const& searchText) -> Vector<String>
                    {
                        return getFilteredCategories(searchText);
                    },
                    "Filter by category...",
                    140);
                if (categoryFilterChanged)
                {
                    needsFiltering = true;
                }

                UI::renderVerticalSeparator();
                ImGui::text("🔍");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Search Messages");
                }
                ImGui::sameLine();
            },
            // Stretch: message search box fills remaining space (minus rightWidth)
            [this](float stretchWidth)
            {
                ImGui::setNextItemWidth(stretchWidth);
                if (messageSearchBox.render("##MessageSearch", searchText, "Search in messages...", stretchWidth))
                {
                    needsFiltering = true;
                }
            },
            // Right reserved width
            rightWidth,
            // Right: Export and Clear buttons
            [this]()
            {
                // Export button with dropdown
                exportDropdownButton.render("ExportOptionsPopup",
                                            // Button renderer
                                            [this]() -> bool
                                            {
                                                // Main export button
                                                ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove right rounding for seamless connection
                                                if (ImGui::button("📤 Export..."))
                                                {
                                                    exportAllLogs();
                                                    ImGui::popStyleVar();
                                                    return false; // Don't open dropdown when main action is clicked
                                                }
                                                ImGui::popStyleVar();
                                                if (ImGui::isItemHovered())
                                                {
                                                    ImGui::setTooltip("Export all log entries to a file\nIgnores current filters and selection");
                                                }

                                                // Arrow button for dropdown menu
                                                ImGui::sameLine(0, 0); // No spacing between buttons

                                                // Style the arrow button to integrate better
                                                ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove left rounding
                                                bool dropdownClicked = ImGui::ArrowButton("ExportDropdownArrow", ImGuiDir_Down);
                                                ImGui::popStyleVar();
                                                if (ImGui::isItemHovered())
                                                {
                                                    ImGui::setTooltip("More export options:\n• Export filtered logs\n• Export selected logs");
                                                }

                                                return dropdownClicked;
                                            },
                                            // Dropdown renderer
                                            [this]()
                                            {
                                                renderExportPopupContent();
                                            });

                ImGui::sameLine();

                if (ImGui::button("🗑️ Clear"))
                {
                    clearLogs();
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Clear all log entries");
                }

                ImGui::sameLine();

                if (ImGui::button("⚙ Settings"))
                {
                    auto& viewService = Mosaic::getService<UI::ViewService>();
                    viewService.openViewWith("tool.settings", "Mosaic.UI.Log");
                }
            });
    }

    void LogView::renderContent()
    {
        // Check if log entries have changed
        size_t currentEntryCount = logService.getEntries().getCount();
        if (currentEntryCount != lastKnownEntryCount)
        {
            lastKnownEntryCount = currentEntryCount;
            needsFiltering = true;
            textModeContentDirty = true; // Mark text content for rebuild

            // Trigger auto-scroll to end when new entries are added
            if (shouldAutoScroll)
            {
                scrollToEnd = true;
            }
        }

        if (needsFiltering)
        {
            updateFilters();
            needsFiltering = false;
            textModeContentDirty = true; // Mark text content for rebuild
        }

        // Main log display area
        ImGui::beginChild("LogEntries", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::None);

        // Render log entries based on presentation mode
        if (presentationMode == PresentationMode::List)
        {
            renderLogEntries();
        }
        else
        {
            renderLogEntriesAsText();
        }

        // Handle keyboard shortcuts
        if (ImGui::isWindowFocused())
        {
            if (ImGui::IsKeyPressed(ImGuiKey_A) && ImGui::GetIO().KeyCtrl)
            {
                selectAllLogs();
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_C) && ImGui::GetIO().KeyCtrl && !selectedEntries.isEmpty())
            {
                copySelectedLogs();
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                clearSelection();
            }
        }

        ImGui::endChild();
    }

    void LogView::loadSettings()
    {
        showLevel = ExtensionSettings::get<bool>("ui/showLevel");
        showTimestamp = ExtensionSettings::get<bool>("ui/showTimestamp");
        showCategory = ExtensionSettings::get<bool>("ui/showCategory");
        showLevelAsIcon = ExtensionSettings::get<bool>("ui/showLevelAsIcon");

#if MOSAIC_ENABLE_SOURCE_LOCATION
        showSourceFile = ExtensionSettings::get<bool>("ui/showSourceFile");
        showSourceFunction = ExtensionSettings::get<bool>("ui/showSourceFunction");
        showSourceLine = ExtensionSettings::get<bool>("ui/showSourceLine");
#endif

        // Load level filtering mode
        String levelFilterModeStr = ExtensionSettings::get<String>("ui/levelFilterMode");
        if (levelFilterModeStr == "minimum")
        {
            levelFilterMode = LevelFilterMode::Minimum;
        }
        else
        {
            levelFilterMode = LevelFilterMode::Individual;
        }

        // Load minimum log level
        String minimumLogLevelStr = ExtensionSettings::get<String>("ui/minimumLogLevel");
        minimumLogLevel = LogService::stringToLevel(minimumLogLevelStr);

        // Load individual level filter settings
        showDebugLevel = ExtensionSettings::get<bool>("ui/showDebugLevel");
        showInfoLevel = ExtensionSettings::get<bool>("ui/showInfoLevel");
        showWarningLevel = ExtensionSettings::get<bool>("ui/showWarningLevel");
        showErrorLevel = ExtensionSettings::get<bool>("ui/showErrorLevel");
        showCriticalLevel = ExtensionSettings::get<bool>("ui/showCriticalLevel");

        String timeFormatStr = ExtensionSettings::get<String>("ui/timeFormat");
        if (timeFormatStr == "time")
        {
            timeFormat = TimeFormat::Time;
        }
        else if (timeFormatStr == "relative")
        {
            timeFormat = TimeFormat::Relative;
        }
        else
        {
            timeFormat = TimeFormat::Full;
        }

        // Load presentation mode - default to list
        String presentationModeStr = ExtensionSettings::get<String>("ui/presentationMode");
        if (presentationModeStr == "text")
        {
            presentationMode = PresentationMode::Text;
        }
        else
        {
            presentationMode = PresentationMode::List;
        }

        colors.debug = ExtensionSettings::get<Color>("ui/colors/debug");
        colors.info = ExtensionSettings::get<Color>("ui/colors/info");
        colors.warning = ExtensionSettings::get<Color>("ui/colors/warning");
        colors.error = ExtensionSettings::get<Color>("ui/colors/error");
        colors.critical = ExtensionSettings::get<Color>("ui/colors/critical");

        shouldAutoScroll = ExtensionSettings::get<bool>("ui/shouldAutoScroll");
    }

    void LogView::saveSettings()
    {
        ExtensionSettings::set("ui/showLevel", showLevel);
        ExtensionSettings::set("ui/showTimestamp", showTimestamp);
        ExtensionSettings::set("ui/showCategory", showCategory);
        ExtensionSettings::set("ui/showLevelAsIcon", showLevelAsIcon);
#if MOSAIC_ENABLE_SOURCE_LOCATION
        ExtensionSettings::set("ui/showSourceFile", showSourceFile);
        ExtensionSettings::set("ui/showSourceFunction", showSourceFunction);
        ExtensionSettings::set("ui/showSourceLine", showSourceLine);
#endif

        // Save level filtering mode
        String levelFilterModeStr = (levelFilterMode == LevelFilterMode::Minimum) ? "minimum" : "individual";
        ExtensionSettings::set("ui/levelFilterMode", levelFilterModeStr);

        // Save minimum log level
        String minimumLogLevelStr = logService.levelToString(minimumLogLevel);
        ExtensionSettings::set("ui/minimumLogLevel", StringUtilities::toLower(minimumLogLevelStr));

        // Save individual level filter settings
        ExtensionSettings::set("ui/showDebugLevel", showDebugLevel);
        ExtensionSettings::set("ui/showInfoLevel", showInfoLevel);
        ExtensionSettings::set("ui/showWarningLevel", showWarningLevel);
        ExtensionSettings::set("ui/showErrorLevel", showErrorLevel);
        ExtensionSettings::set("ui/showCriticalLevel", showCriticalLevel);

        String timeFormatStr = "full";
        if (timeFormat == TimeFormat::Time)
        {
            timeFormatStr = "time";
        }
        else if (timeFormat == TimeFormat::Relative)
        {
            timeFormatStr = "relative";
        }
        ExtensionSettings::set("ui/timeFormat", timeFormatStr);

        String presentationModeStr = (presentationMode == PresentationMode::Text) ? "text" : "list";
        ExtensionSettings::set("ui/presentationMode", presentationModeStr);

        // Save auto-scroll setting
        ExtensionSettings::set("ui/shouldAutoScroll", shouldAutoScroll);
    }

    void LogView::renderLogEntries()
    {
        auto const& entries = logService.getEntries();

        if (filteredIndices.isEmpty())
        {
            ImGui::textDisabled("No log entries match the current filters.");
            return;
        }

        ImGui::TableFlags tableFlags = ImGui::TableFlags::ScrollY | ImGui::TableFlags::RowBg | ImGui::TableFlags::Resizable | ImGui::TableFlags::NoBordersInBodyUntilResize | ImGui::TableFlags::Hideable;

#if MOSAIC_ENABLE_SOURCE_LOCATION
        int const columnCount = 7; // Level, Timestamp, Category, Message, File, Function, Line
#else
        int const columnCount = 4; // Level, Timestamp, Category, Message
#endif

        if (ImGui::beginTable("LogTable", columnCount, tableFlags))
        {
            // Always setup columns with proper widths - visibility is handled in content rendering
            ImGui::tableSetupColumn("Level", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableSetupColumn("Timestamp", ImGui::TableColumnFlags::WidthFixed, 160.0f);
            ImGui::tableSetupColumn("Category", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Message", ImGui::TableColumnFlags::WidthStretch);
#if MOSAIC_ENABLE_SOURCE_LOCATION
            ImGui::tableSetupColumn("File", ImGui::TableColumnFlags::WidthFixed, 200.0f);
            ImGui::tableSetupColumn("Function", ImGui::TableColumnFlags::WidthFixed, 150.0f);
            ImGui::tableSetupColumn("Line", ImGui::TableColumnFlags::WidthFixed, 50.0f);
#endif

            ImGui::TableSetupScrollFreeze(0, 1);

            // Use ImGui's built-in column visibility control
            ImGui::TableSetColumnEnabled(0, showLevel);
            ImGui::TableSetColumnEnabled(1, showTimestamp);
            ImGui::TableSetColumnEnabled(2, showCategory);
            ImGui::TableSetColumnEnabled(3, true); // Message column is always enabled
#if MOSAIC_ENABLE_SOURCE_LOCATION
            ImGui::TableSetColumnEnabled(4, showSourceFile);
            ImGui::TableSetColumnEnabled(5, showSourceFunction);
            ImGui::TableSetColumnEnabled(6, showSourceLine);
#endif

            // Custom table header row with right-click detection
            ImGui::tableNextRow(ImGui::TableRowFlags::Headers);

            // Level header
            ImGui::TableNextColumn();
            if (showLevel)
            {
                ImGui::TableHeader("Level");
            }
            else
            {
                // Empty invisible header for hidden column
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

            // Timestamp header
            ImGui::TableNextColumn();
            if (showTimestamp)
            {
                ImGui::TableHeader("Timestamp");
            }
            else
            {
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

            // Category header
            ImGui::TableNextColumn();
            if (showCategory)
            {
                ImGui::TableHeader("Category");
            }
            else
            {
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

            // Message header (always visible)
            ImGui::TableNextColumn();
            ImGui::TableHeader("Message");
            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

#if MOSAIC_ENABLE_SOURCE_LOCATION
            // Source File header
            ImGui::TableNextColumn();
            if (showSourceFile)
            {
                ImGui::TableHeader("File");
            }
            else
            {
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

            // Source Function header
            ImGui::TableNextColumn();
            if (showSourceFunction)
            {
                ImGui::TableHeader("Function");
            }
            else
            {
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }

            // Source Line header
            ImGui::TableNextColumn();
            if (showSourceLine)
            {
                ImGui::TableHeader("Line");
            }
            else
            {
                ImGui::text("");
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup("ColumnContextMenu");
            }
#endif

            if (ImGui::beginPopup("ColumnContextMenu"))
            {
                // Replicate ImGui's built-in table column menu style
                ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(8, 6));
                ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 2));

                // Use MenuItem style instead of Checkbox for cleaner look like built-in menu
                if (ImGui::menuItem("Level", nullptr, showLevel))
                {
                    showLevel = !showLevel;
                    saveSettings();
                }

                if (ImGui::menuItem("Timestamp", nullptr, showTimestamp))
                {
                    showTimestamp = !showTimestamp;
                    saveSettings();
                }

                if (ImGui::menuItem("Category", nullptr, showCategory))
                {
                    showCategory = !showCategory;
                    saveSettings();
                }

                // Message column is always visible (like ImGui's built-in behavior)
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getStyleColorVec4(ImGui::Color::TextDisabled));
                ImGui::menuItem("Message", nullptr, true, false); // Always checked, disabled
                ImGui::popStyleColor();

#if MOSAIC_ENABLE_SOURCE_LOCATION
                ImGui::separator();

                if (ImGui::menuItem("File", nullptr, showSourceFile))
                {
                    showSourceFile = !showSourceFile;
                    saveSettings();
                }

                if (ImGui::menuItem("Function", nullptr, showSourceFunction))
                {
                    showSourceFunction = !showSourceFunction;
                    saveSettings();
                }

                if (ImGui::menuItem("Line", nullptr, showSourceLine))
                {
                    showSourceLine = !showSourceLine;
                    saveSettings();
                }
#endif

                ImGui::popStyleVar(2); // WindowPadding, ItemSpacing
                ImGui::endPopup();
            }

            // Use clipper for performance with large lists
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(filteredIndices.getCount()));

            while (clipper.Step())
            {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
                {
                    if (i >= 0 && i < static_cast<int>(filteredIndices.getCount()))
                    {
                        size_t entryIndex = filteredIndices[i];
                        if (entryIndex < entries.getCount())
                        {
                            bool isSelected = selectedEntries.getCount(entryIndex) > 0;
                            renderEntry(entries[entryIndex], static_cast<size_t>(i), isSelected);
                        }
                    }
                }
            }

            // Handle auto-scroll to end for table mode
            if (scrollToEnd)
            {
                ImGui::SetScrollHereY(1.0f); // Scroll to bottom
                scrollToEnd = false;
            }

            ImGui::endTable();
        }
    }

    void LogView::renderEntry(LogEntry const& entry, size_t index, bool isSelected)
    {
        ImGui::pushID(static_cast<int>(index));

        if (index >= filteredIndices.getCount())
        {
            ImGui::popID();
            return;
        }

        if (filteredIndices.isEmpty())
        {
            ImGui::popID();
            return;
        }

        size_t actualEntryIndex = filteredIndices[index];

        // Begin table row with explicit height calculation
        ImGui::tableNextRow(ImGui::TableRowFlags::None, 0.0f); // Let ImGui calculate the height

        // Get level color for consistent styling
        char const* icon = Logging::levelToEmoji(entry.level);
        ImVec4 levelColor = getLevelColor(entry.level);

        // Apply error background highlighting for non-selected rows only
        if (!isSelected && entry.level >= Logging::Level::Error)
        {
            // Highlight error/critical entries
            ImU32 errorBgColor = (entry.level == Logging::Level::Critical)
                                   ? IM_COL32(200, 50, 50, 40)
                                   : IM_COL32(200, 100, 50, 30);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, errorBgColor);
        }

        // Level column (index 0)
        ImGui::tableSetColumnIndex(0);
        if (showLevel)
        {
            ImGui::pushStyleColor(ImGui::Color::Text, levelColor);
            if (showLevelAsIcon)
            {
#if MOSAIC_ENABLE_SOURCE_LOCATION
                if (entry.sourceLocation.isValid())
                {
                    ImGui::textFormat("{}•", icon);
                }
                else
                {
                    ImGui::text(icon);
                }
#else
                ImGui::text(icon);
#endif
            }
            else
            {
                ImGui::text(logService.levelToString(entry.level));
            }
            ImGui::popStyleColor();
        }

        // Timestamp column
        ImGui::tableSetColumnIndex(1);
        if (showTimestamp)
        {
            ImGui::pushStyleColor(ImGui::Color::Text, Theme::GetColor("textDisabled"));
            ImGui::text(formatTimestamp(entry.timestamp));
            ImGui::popStyleColor();
        }

        // Category column
        ImGui::tableSetColumnIndex(2);
        if (showCategory)
        {
            if (!entry.category.isEmpty())
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::Info());
                String displayName = StringUtilities::toDisplayName(entry.category);
                ImGui::text(displayName);
                ImGui::popStyleColor();
            }
        }

        // Message column (always visible)
        ImGui::tableSetColumnIndex(3);
        ImGui::pushStyleColor(ImGui::Color::Text, levelColor);

        if (!searchText.isEmpty())
        {
            // Highlight search matches
            renderHighlightedText(entry.message, searchText, IM_COL32(255, 255, 0, 100));
        }
        else
        {
            ImGui::text(entry.message);
        }
        ImGui::popStyleColor();

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Source File column
        ImGui::tableSetColumnIndex(4);
        if (showSourceFile && entry.sourceLocation.isValid() && !entry.sourceLocation.file.isEmpty())
        {
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::GetColor("textDisabled"));
                std::filesystem::path filePath{std::string(entry.sourceLocation.file)};
                String fileName = filePath.filename().string();
                ImGui::text(fileName);
                ImGui::popStyleColor();

                // Tooltip with full path
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip(entry.sourceLocation.file);
                }
            }
        }

        // Source Function column
        ImGui::tableSetColumnIndex(5);
        if (showSourceFunction && entry.sourceLocation.isValid() && !entry.sourceLocation.function.isEmpty())
        {
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::GetColor("textDisabled"));
                ImGui::text(entry.sourceLocation.function);
                ImGui::popStyleColor();
            }
        }

        // Source Line column
        ImGui::tableSetColumnIndex(6);
        if (showSourceLine && entry.sourceLocation.isValid() && entry.sourceLocation.line > 0)
        {
            {
                ImGui::pushStyleColor(ImGui::Color::Text, Theme::GetColor("textDisabled"));
                ImGui::textFormat("{}", entry.sourceLocation.line);
                ImGui::popStyleColor();
            }
        }
#endif

        // Ensure selection highlight spans the full wrapped row height by using row background color
        if (isSelected)
        {
            ImU32 const selColor = ImGui::getColorU32(ImGui::Color::HeaderActive);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, selColor);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, selColor);
        }

        // Selectable spans all columns
        String selectableId = "##row_" + StringUtilities::toString(actualEntryIndex);
        ImGui::SelectableFlags selectableFlags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap;

        // Position selectable at the beginning of the row
        ImGui::tableSetColumnIndex(0);
        // Suppress the Selectable's own header highlight so we rely solely on the full-row background above
        ImGui::pushStyleColor(ImGui::Color::Header, ImVec4(0, 0, 0, 0));
        ImGui::pushStyleColor(ImGui::Color::HeaderHovered, ImVec4(0, 0, 0, 0));
        ImGui::pushStyleColor(ImGui::Color::HeaderActive, ImVec4(0, 0, 0, 0));
        bool rowClicked = ImGui::selectable(selectableId, isSelected, selectableFlags);
        ImGui::popStyleColor(3);

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Handle double-click to open source location (check independently of single click)
        if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left) && entry.sourceLocation.isValid())
        {
            // Check if file exists before trying to open it
            if (FileUtilities::exists(Path(entry.sourceLocation.file)))
            {
                openSourceLocation(entry.sourceLocation.file, entry.sourceLocation.line);
            }
            else
            {
                if (notificationService)
                {
                    String message = String("Source file not found: ") + entry.sourceLocation.file;
                    notificationService->showTemporaryWarning(message, 3);
                }
            }
        }
#endif

        // Apply hover background across the full row height when not selected
        if (!isSelected && ImGui::isItemHovered())
        {
            ImU32 const hoverColor = ImGui::getColorU32(ImGui::Color::HeaderHovered);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, hoverColor);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg1, hoverColor);
        }

        if (rowClicked)
        {
            if (ImGui::GetIO().KeyCtrl)
            {
                if (isSelected)
                {
                    selectedEntries.remove(actualEntryIndex);
                }
                else
                {
                    selectedEntries.insert(actualEntryIndex);
                }
            }
            else if (ImGui::GetIO().KeyShift && !selectedEntries.isEmpty())
            {
                size_t lastSelected = *selectedEntries.rbegin();

                // Find the positions in the filtered list for range selection
                auto findFilteredPosition = [this](size_t entryIndex) -> int
                {
                    for (size_t i = 0; i < filteredIndices.getCount(); ++i)
                    {
                        if (filteredIndices[i] == entryIndex)
                        {
                            return static_cast<int>(i);
                        }
                    }

                    return -1;
                };

                int lastSelectedPos = findFilteredPosition(lastSelected);
                int currentPos = findFilteredPosition(actualEntryIndex);

                if (lastSelectedPos >= 0 && currentPos >= 0)
                {
                    int startPos = std::min(lastSelectedPos, currentPos);
                    int endPos = std::max(lastSelectedPos, currentPos);

                    // Select only the visible filtered entries in the range
                    for (int i = startPos; i <= endPos; ++i)
                    {
                        selectedEntries.insert(filteredIndices[i]);
                    }
                }
                else
                {
                    // Fallback to single selection if positions can't be found
                    selectedEntries.removeAll();
                    selectedEntries.insert(actualEntryIndex);
                }
            }
            else
            {
                selectedEntries.removeAll();
                selectedEntries.insert(actualEntryIndex);
            }
        }

        String contextMenuId = "LogEntryContext##" + StringUtilities::toString(actualEntryIndex);
        if (ImGui::beginPopupContextItem(contextMenuId))
        {
            if (selectedEntries.getCount(actualEntryIndex) == 0)
            {
                selectedEntries.removeAll();
                selectedEntries.insert(actualEntryIndex);
            }

            renderContextMenu();
            ImGui::endPopup();
        }

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Show source location tooltip when hovering over the row
        if (ImGui::isItemHovered() && entry.sourceLocation.isValid())
        {
            ImGui::beginTooltip();
            ImGui::text("Source Location");
            ImGui::separator();
            ImGui::textFormat("File: {}", entry.sourceLocation.getFileName());
            ImGui::textFormat("Function: {}", !entry.sourceLocation.function.isEmpty() ? entry.sourceLocation.function : "Unknown");
            ImGui::textFormat("Line: {}", entry.sourceLocation.line);
            ImGui::endTooltip();
        }
#endif

        ImGui::popID();
    }

    void LogView::renderLogEntriesAsText()
    {
        auto const& entries = logService.getEntries();

        if (filteredIndices.isEmpty())
        {
            ImGui::textDisabled("No log entries match the current filters.");
            return;
        }

        if (textModeContentDirty)
        {
            textModeContent.removeAll();

            for (size_t i = 0; i < filteredIndices.getCount(); ++i)
            {
                size_t entryIndex = filteredIndices[i];
                if (entryIndex < entries.getCount())
                {
                    const auto& entry = entries[entryIndex];

                    // Add timestamp if enabled
                    if (showTimestamp)
                    {
                        textModeContent += formatTimestamp(entry.timestamp);
                        textModeContent += " ";
                    }

                    // Add level text if enabled
                    if (showLevel)
                    {
                        if (showLevelAsIcon)
                        {
                            textModeContent += String(Logging::levelToEmoji(entry.level)) + " ";
                        }
                        else
                        {
                            textModeContent += "[" + logService.levelToString(entry.level) + "] ";
                        }
                    }

                    // Add category if enabled and not empty
                    if (showCategory && !entry.category.isEmpty())
                    {
                        String displayName = StringUtilities::toDisplayName(entry.category);
                        textModeContent += "(" + displayName + ") ";
                    }

                    // Add message
                    textModeContent += entry.message;
                    textModeContent += "\n";
                }
            }

            textModeContentDirty = false;
        }

        // Use InputTextMultiline for selectable text display
        ImVec2 textSize = ImGui::getContentSize();

        ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(4.0f, 2.0f));

        // Customize current line background color for better visibility
        ImVec4 textSelectedBg = ImGui::getStyleColorVec4(ImGui::Color::TextSelectedBg);
        textSelectedBg.w = 0.15f; // More subtle highlight
        ImGui::pushStyleColor(ImGui::Color::TextSelectedBg, textSelectedBg);

        // InputTextMultiline flags: ReadOnly + allow text selection
        ImGui::InputTextFlags flags = ImGui::InputTextFlags::ReadOnly;

        // Update the buffer when content changes
        if (textModeContentDirty || textModeBuffer != textModeContent)
        {
            textModeBuffer = textModeContent;
        }

        ImGui::inputTextMultiline(
            "##LogTextInput",
            textModeBuffer,
            textSize,
            flags);

        // Auto-scroll to the bottom if requested
        if (scrollToEnd)
        {
            ImGui::SetKeyboardFocusHere(-1);
            ImGui::SetScrollHereY(1.0f);
            scrollToEnd = false;
        }

        // Handle context menu for text area
        if (ImGui::beginPopupContextItem("LogTextContextMenu"))
        {
            if (ImGui::selectable("📋 Copy All Visible"))
            {
                copyAllVisibleLogs();
            }

            if (ImGui::selectable("🗑️ Clear All Logs"))
            {
                clearLogs();
            }
            ImGui::endPopup();
        }

        ImGui::popStyleColor(); // TextSelectedBg
        ImGui::popStyleVar();   // FramePadding
    }

    void LogView::updateFilters()
    {
        filteredIndices.removeAll();

        auto const& entries = logService.getEntries();
        for (size_t i = 0; i < entries.getCount(); ++i)
        {
            if (passesFilter(entries[i]))
            {
                filteredIndices.append(i);
            }
        }
    }

    bool LogView::passesFilter(LogEntry const& entry) const
    {
        bool levelEnabled = false;

        if (levelFilterMode == LevelFilterMode::Minimum)
        {
            // Minimum level filtering: show this level and above
            levelEnabled = entry.level >= minimumLogLevel;
        }
        else
        {
            // Individual level filtering: check specific level checkboxes
            switch (entry.level)
            {
                case Logging::Level::Debug:
                    levelEnabled = showDebugLevel;
                    break;
                case Logging::Level::Info:
                    levelEnabled = showInfoLevel;
                    break;
                case Logging::Level::Warning:
                    levelEnabled = showWarningLevel;
                    break;
                case Logging::Level::Error:
                    levelEnabled = showErrorLevel;
                    break;
                case Logging::Level::Critical:
                    levelEnabled = showCriticalLevel;
                    break;
            }
        }

        if (!levelEnabled)
            return false;

        if (!categoryFilter.isEmpty())
        {
            String lowerCategory = entry.category;
            String lowerFilter = categoryFilter;
            lowerCategory = StringUtilities::toLower(lowerCategory);
            lowerFilter = StringUtilities::toLower(lowerFilter);
            if (lowerCategory.findFirst(lowerFilter) == String::InvalidIndex)
                return false;
        }

        if (!searchText.isEmpty())
        {
            String lowerMessage = entry.message;
            String lowerSearch = searchText;
            lowerMessage = StringUtilities::toLower(lowerMessage);
            lowerSearch = StringUtilities::toLower(lowerSearch);
            if (lowerMessage.findFirst(lowerSearch) == String::InvalidIndex)
                return false;
        }

        return true;
    }

    String LogView::formatTimestamp(std::chrono::system_clock::time_point const& timestamp) const
    {
        auto time_t = std::chrono::system_clock::to_time_t(timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      timestamp.time_since_epoch()) %
                  1000;

        StringBuilder sb;

        switch (timeFormat)
        {
            case TimeFormat::Full:
            {
                char buffer[32]{};
                std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", std::localtime(&time_t));
                sb.append(buffer);
            }
                sb.append('.');
                sb.appendFormat("{:03}", static_cast<int>(ms.count()));
                break;

            case TimeFormat::Time:
            {
                char buffer[16]{};
                std::strftime(buffer, sizeof(buffer), "%H:%M:%S", std::localtime(&time_t));
                sb.append(buffer);
            }
                sb.append('.');
                sb.appendFormat("{:03}", static_cast<int>(ms.count()));
                break;

            case TimeFormat::Relative:
            {
                auto now = std::chrono::system_clock::now();
                auto diff = std::chrono::duration_cast<std::chrono::seconds>(now - timestamp);
                auto diffSeconds = diff.count();

                if (diffSeconds < 60)
                    sb.appendFormat("{}s ago", static_cast<int>(diffSeconds));
                else if (diffSeconds < 3600)
                    sb.appendFormat("{}m ago", static_cast<int>(diffSeconds / 60));
                else if (diffSeconds < 86400)
                    sb.appendFormat("{}h ago", static_cast<int>(diffSeconds / 3600));
                else
                    sb.appendFormat("{}d ago", static_cast<int>(diffSeconds / 86400));
                break;
            }
        }

        return sb.takeString();
    }

    ImVec4 LogView::getLevelColor(Logging::Level level) const
    {
        switch (level)
        {
            case Logging::Level::Debug:
                return UI::toImVec4(colors.debug);
                
            case Logging::Level::Info:
                return UI::toImVec4(colors.info);
                
            case Logging::Level::Warning:
                return UI::toImVec4(colors.warning);
                
            case Logging::Level::Error:
                return UI::toImVec4(colors.error);
                
            case Logging::Level::Critical:
                return UI::toImVec4(colors.critical);
                
            default:
                MOSAIC_UNREACHABLE("UI");
                return UI::toImVec4(colors.info);
        }
    }

    void LogView::clearLogs()
    {
        logService.clearEntries();

        filteredIndices.removeAll();
        selectedEntries.removeAll();
        lastKnownEntryCount = 0;
        needsFiltering = true;
        textModeContentDirty = true;
    }

    void LogView::renderSettingsPopup()
    {
        if (ImGui::beginPopup("View"))
        {
            renderSettingsPopupContent();
            ImGui::endPopup();
        }
    }

    void LogView::renderSettingsPopupContent()
    {
        ImGui::text("View");
        ImGui::separator();

        if (ImGui::checkbox("Show Level", &showLevel))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (ImGui::checkbox("Show Timestamp", &showTimestamp))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (ImGui::checkbox("Show Category", &showCategory))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (showLevel)
        {
            ImGui::separator();
            if (ImGui::checkbox("Level as Icons", &showLevelAsIcon))
            {
                saveSettings();
                textModeContentDirty = true;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Show log levels as icons (🔴) instead of text (ERROR)");
            }
        }

#if MOSAIC_ENABLE_SOURCE_LOCATION
        ImGui::separator();
        ImGui::text("Source Information");

        if (ImGui::checkbox("Show Source File", &showSourceFile))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Show source file name for each log entry (DEBUG only)");
        }

        if (ImGui::checkbox("Show Source Function", &showSourceFunction))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Show source function name for each log entry (DEBUG only)");
        }

        if (ImGui::checkbox("Show Source Line", &showSourceLine))
        {
            saveSettings();
            textModeContentDirty = true;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Show source line number for each log entry (DEBUG only)");
        }
#endif

        ImGui::separator();
        ImGui::text("Time Format");

        bool timeFormatChanged = false;
        if (ImGui::RadioButton("Full Date & Time", timeFormat == TimeFormat::Full))
        {
            timeFormat = TimeFormat::Full;
            timeFormatChanged = true;
        }

        if (ImGui::RadioButton("Time Only", timeFormat == TimeFormat::Time))
        {
            timeFormat = TimeFormat::Time;
            timeFormatChanged = true;
        }

        if (ImGui::RadioButton("Relative Time", timeFormat == TimeFormat::Relative))
        {
            timeFormat = TimeFormat::Relative;
            timeFormatChanged = true;
        }

        if (timeFormatChanged)
        {
            saveSettings();
            textModeContentDirty = true;
        }

        ImGui::separator();

        if (ImGui::checkbox("Auto-scroll to end", &shouldAutoScroll))
        {
            saveSettings();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Automatically scroll to the end when new log entries are added");
        }
    }

    void LogView::renderLayoutPopupContent()
    {
        if (ImGui::selectable("📋 List", presentationMode == PresentationMode::List))
        {
            presentationMode = PresentationMode::List;
            selectedEntries.removeAll();
            if (shouldAutoScroll)
            {
                scrollToEnd = true;
            }
            saveSettings();
        }

        if (ImGui::selectable("📄 Text", presentationMode == PresentationMode::Text))
        {
            presentationMode = PresentationMode::Text;
            selectedEntries.removeAll();
            textModeContentDirty = true;
            if (shouldAutoScroll)
            {
                scrollToEnd = true;
            }
            saveSettings();
        }
    }

    void LogView::renderContextMenu()
    {
        bool hasSelection = !selectedEntries.isEmpty();

#if MOSAIC_ENABLE_SOURCE_LOCATION
        // Check if any selected entry has valid source location with existing file
        bool hasSourceLocation = false;
        bool hasExistingSourceFile = false;
        if (hasSelection)
        {
            auto const& entries = logService.getEntries();

            for (size_t entryIndex : selectedEntries)
            {
                if (entryIndex < entries.getCount() && entries[entryIndex].sourceLocation.isValid())
                {
                    hasSourceLocation = true;
                    // Check if the source file exists
                    if (FileUtilities::exists(Path(entries[entryIndex].sourceLocation.file)))
                    {
                        hasExistingSourceFile = true;
                        break;
                    }
                }
            }
        }

        // Count unique source locations for display
        size_t uniqueSourceCount = 0;
        if (hasSelection)
        {
            SortedSet<std::pair<String, int>> uniqueLocations;
            auto const& entries = logService.getEntries();

            for (size_t entryIndex : selectedEntries)
            {
                if (entryIndex < entries.getCount() && entries[entryIndex].sourceLocation.isValid())
                {
                    if (FileUtilities::exists(Path(entries[entryIndex].sourceLocation.file)))
                    {
                        uniqueLocations.insert({entries[entryIndex].sourceLocation.file, entries[entryIndex].sourceLocation.line});
                    }
                }
            }
            uniqueSourceCount = uniqueLocations.getCount();
        }

        String menuText = uniqueSourceCount > 1
                            ? "📂 Open Source Locations (" + StringUtilities::toString(uniqueSourceCount) + ")"
                            : "📂 Open Source Location";

        if (ImGui::menuItem(menuText, "", false, hasExistingSourceFile))
        {
            openSourceLocationForSelected();
        }

        // Show grayed out option if has source location but file doesn't exist
        if (hasSourceLocation && !hasExistingSourceFile)
        {
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
            ImGui::menuItem("📂 Open Source Location");
            ImGui::popStyleColor();
        }

        if (hasSourceLocation)
        {
            ImGui::separator();
        }
#endif

        if (ImGui::menuItem("📋 Copy", UI::formatShortcut("C"), false, hasSelection))
        {
            copySelectedLogs();
        }

        ImGui::separator();

        if (ImGui::menuItem("🔘 Select All", UI::formatShortcut("A")))
        {
            selectAllLogs();
        }

        ImGui::separator();

        // Export submenu
        if (ImGui::beginMenu("📤 Export"))
        {
            auto const& allEntries = logService.getEntries();

            if (ImGui::menuItem("📄 Export All..."))
            {
                exportAllLogs();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltipFormat("Export all {} log entries to file\nIgnores current filters and selection", allEntries.getCount());
            }

            if (ImGui::menuItem("🔍 Export Filtered..."))
            {
                exportFilteredLogs();
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltipFormat("Export {} currently visible log entries to file\nRespects active filters (level, category, search)", filteredIndices.getCount());
            }

            ImGui::beginDisabled(selectedEntries.isEmpty());
            if (ImGui::menuItem("✅ Export Selected..."))
            {
                exportSelectedLogs();
            }

            if (ImGui::isItemHovered())
            {
                if (selectedEntries.isEmpty())
                {
                    ImGui::setTooltip("No log entries selected\nSelect entries in the log table to enable this option");
                }
                else
                {
                    ImGui::setTooltipFormat("Export {} selected log entries to file\nOnly exports the entries you have selected", selectedEntries.getCount());
                }
            }
            ImGui::endDisabled();

            ImGui::endMenu();
        }

        ImGui::separator();

        if (ImGui::menuItem("🗑️ Clear All Logs", "", false, !logService.getEntries().isEmpty()))
        {
            clearLogs();
        }
    }

    void LogView::renderHighlightedText(String const& text, String const& searchTerm, ImU32 highlightColor)
    {
        if (searchTerm.isEmpty())
        {
            ImGui::text(text);
            return;
        }

        String lowerText = text;
        String lowerSearch = searchTerm;
        lowerText = StringUtilities::toLower(lowerText);
        lowerSearch = StringUtilities::toLower(lowerSearch);

        size_t pos = 0;
        size_t lastPos = 0;

        while ((pos = lowerText.findFirst(lowerSearch, lastPos)) != String::InvalidIndex)
        {
            // Render text before match
            if (pos > lastPos)
            {
                String beforeMatch = text.substring(lastPos, pos - lastPos);
                ImGui::text(beforeMatch);
                ImGui::sameLine(0, 0);
            }

            // Render highlighted match
            String match = text.substring(pos, searchTerm.getCount());
            ImVec2 textPos = ImGui::GetCursorScreenPos();
            ImVec2 textSize = ImGui::measureText(match);

            ImGui::GetWindowDrawList()->AddRectFilled(
                textPos,
                ImVec2(textPos.x + textSize.x, textPos.y + textSize.y),
                highlightColor);

            ImGui::text(match);
            ImGui::sameLine(0, 0);

            lastPos = pos + searchTerm.getCount();
        }

        // Render remaining text
        if (lastPos < text.getCount())
        {
            String remainingText = text.substring(lastPos);
            ImGui::text(remainingText);
        }
    }

    void LogView::copySelectedLogs()
    {
        if (selectedEntries.isEmpty())
        {
            return;
        }

        auto const& entries = logService.getEntries();
        String clipboardText;

        for (size_t entryIndex : selectedEntries)
        {
            if (entryIndex < entries.getCount())
            {
                if (!clipboardText.isEmpty())
                    clipboardText += "\n";

                clipboardText += logService.formatEntry(entries[entryIndex]);
            }
        }

        if (!clipboardText.isEmpty())
        {
            systemService.copyToClipboard(clipboardText);
        }
    }

    void LogView::copyAllVisibleLogs()
    {
        auto const& entries = logService.getEntries();
        String clipboardText;

        for (size_t entryIndex : filteredIndices)
        {
            if (entryIndex < entries.getCount())
            {
                if (!clipboardText.isEmpty())
                {
                    clipboardText += "\n";
                }

                clipboardText += logService.formatEntry(entries[entryIndex]);
            }
        }

        if (!clipboardText.isEmpty())
        {
            systemService.copyToClipboard(clipboardText);
        }
    }

    void LogView::selectAllLogs()
    {
        selectedEntries.removeAll();

        for (size_t entryIndex : filteredIndices)
        {
            selectedEntries.insert(entryIndex);
        }
    }

    void LogView::clearSelection()
    {
        selectedEntries.removeAll();
    }

    void LogView::renderExportPopupContent()
    {
        if (ImGui::selectable("📄 Export All..."))
        {
            exportAllLogs();
        }

        if (ImGui::isItemHovered())
        {
            auto const& entries = logService.getEntries();
            ImGui::setTooltipFormat("Export all {} log entries to file\nIgnores current filters and selection", entries.getCount());
        }

        if (ImGui::selectable("🔍 Export Filtered..."))
        {
            exportFilteredLogs();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltipFormat("Export {} currently visible log entries to file\nRespects active filters (level, category, search)", filteredIndices.getCount());
        }

        ImGui::beginDisabled(selectedEntries.isEmpty());

        if (ImGui::selectable("✅ Export Selected..."))
        {
            exportSelectedLogs();
        }

        if (ImGui::isItemHovered())
        {
            if (selectedEntries.isEmpty())
            {
                ImGui::setTooltip("No log entries selected\nSelect entries in the log table to enable this option");
            }
            else
            {
                ImGui::setTooltipFormat("Export {} selected log entries to file\nOnly exports the entries you have selected", selectedEntries.getCount());
            }
        }

        ImGui::endDisabled();
    }

    void LogView::exportAllLogs()
    {
        auto const& entries = logService.getEntries();
        if (entries.isEmpty())
        {
            return;
        }

        String const filePath = systemService.showSaveFileDialog(
            "Export All Logs",
            "Mosaic.log");

        if (!filePath.isEmpty())
        {
            exportLogsToFile(entries, filePath);
        }
    }

    void LogView::exportFilteredLogs()
    {
        if (filteredIndices.isEmpty())
        {
            return;
        }

        auto const& entries = logService.getEntries();
        Vector<LogEntry> filteredEntries;

        for (size_t index : filteredIndices)
        {
            if (index < entries.getCount())
            {
                filteredEntries.append(entries[index]);
            }
        }

        if (filteredEntries.isEmpty())
        {
            return;
        }

        String const filePath = systemService.showSaveFileDialog(
            "Export Filtered Logs",
            "Mosaic.log");

        if (!filePath.isEmpty())
        {
            exportLogsToFile(filteredEntries, filePath);
        }
    }

    void LogView::exportSelectedLogs()
    {
        if (selectedEntries.isEmpty())
        {
            return;
        }

        auto const& entries = logService.getEntries();
        Vector<LogEntry> selectedLogEntries;

        for (size_t index : selectedEntries)
        {
            if (index < entries.getCount())
            {
                selectedLogEntries.append(entries[index]);
            }
        }

        if (selectedLogEntries.isEmpty())
        {
            return;
        }

        String const filePath = systemService.showSaveFileDialog(
            "Export Selected Logs",
            "Mosaic.log");

        if (!filePath.isEmpty())
        {
            exportLogsToFile(selectedLogEntries, filePath);
        }
    }

    void LogView::exportLogsToFile(Vector<LogEntry> const& entries, String const& filePath)
    {
        try
        {
            FileStream file;
            if (!file.open(filePath, FileMode::Write))
            {
                if (notificationService)
                {
                    String message = String("Failed to open file for writing: ") + filePath;
                    notificationService->showTemporaryError(message, 4);
                }
                return;
            }

            StreamWriter writer(file);
            for (auto const& entry : entries)
            {
                String const timestamp = formatTimestamp(entry.timestamp);
                String const levelStr = [](Logging::Level level) -> String
                {
                    switch (level)
                    {
                        case Logging::Level::Debug:
                            return "DEBUG";
                            
                        case Logging::Level::Info:
                            return "INFO";
                            
                        case Logging::Level::Warning:
                            return "WARNING";
                            
                        case Logging::Level::Error:
                            return "ERROR";
                            
                        case Logging::Level::Critical:
                            return "CRITICAL";
                            
                        default:
                            MOSAIC_UNREACHABLE("UI");
                            return "UNKNOWN";
                    }
                }(entry.level);

                writer.write(timestamp + " [" + levelStr + "] ");
                if (!entry.category.isEmpty())
                {
                    writer.write("(" + entry.category + ") ");
                }
                writer.writeLine(entry.message);
            }

            file.close();

            if (notificationService)
            {
                String message = "Exported " + StringUtilities::toString(entries.getCount()) + " log entries to: " + filePath;
                notificationService->showTemporarySuccess(message, 3);
            }
        }
        catch (std::exception const& e)
        {
            if (notificationService)
            {
                String message = String("Failed to export logs to file ") + filePath + ": " + e.what();
                notificationService->showTemporaryError(message, 4);
            }
        }
    }

    Vector<String> LogView::getUniqueCategories() const
    {
        SortedSet<String> uniqueCategories;
        auto const& entries = logService.getEntries();

        for (auto const& entry : entries)
        {
            if (!entry.category.isEmpty())
            {
                uniqueCategories.insert(entry.category);
            }
        }

        Vector<String> categories(uniqueCategories.begin(), uniqueCategories.end());
        std::sort(categories.begin(), categories.end());
        return categories;
    }

    Vector<String> LogView::getFilteredCategories(String const& searchText) const
    {
        auto allCategories = getUniqueCategories();

        if (searchText.isEmpty())
        {
            return allCategories;
        }

        // Filter categories based on the search text
        Vector<String> filteredCategories;
        String searchLower = searchText;
        std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);

        for (const auto& category : allCategories)
        {
            String categoryLower = category;
            std::transform(categoryLower.begin(), categoryLower.end(), categoryLower.begin(), ::tolower);
            if (categoryLower.findFirst(searchLower) != String::InvalidIndex)
            {
                filteredCategories.append(category);
            }
        }

        return filteredCategories;
    }

    void LogView::renderLogLevelFilterPopup()
    {
        if (ImGui::beginPopup("LogLevelFilters"))
        {
            renderLogLevelFilterPopupContent();
            ImGui::endPopup();
        }
    }

    void LogView::renderLogLevelFilterPopupContent()
    {
        ImGui::text("Log Level Filters");
        ImGui::separator();

        // Filter mode selection
        ImGui::text("Filter Mode:");
        if (ImGui::RadioButton("Individual Levels", levelFilterMode == LevelFilterMode::Individual))
        {
            levelFilterMode = LevelFilterMode::Individual;
            needsFiltering = true;
            saveSettings();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Select specific log levels to show");
        }

        if (ImGui::RadioButton("Minimum Level", levelFilterMode == LevelFilterMode::Minimum))
        {
            levelFilterMode = LevelFilterMode::Minimum;
            needsFiltering = true;
            saveSettings();
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Show logs from selected level and above");
        }

        ImGui::separator();

        if (levelFilterMode == LevelFilterMode::Individual)
        {
            // Individual level checkboxes
            auto renderLevelCheckbox = [this](Logging::Level level, bool& showFlag)
            {
                String label = String(Logging::levelToEmoji(level)) + " " + Logging::levelToString(level);
                if (ImGui::checkbox(label, &showFlag))
                {
                    needsFiltering = true;
                    saveSettings();
                    return true;
                }
                return false;
            };

            renderLevelCheckbox(Logging::Level::Debug, showDebugLevel);
            renderLevelCheckbox(Logging::Level::Info, showInfoLevel);
            renderLevelCheckbox(Logging::Level::Warning, showWarningLevel);
            renderLevelCheckbox(Logging::Level::Error, showErrorLevel);
            renderLevelCheckbox(Logging::Level::Critical, showCriticalLevel);

            ImGui::separator();

            // Quick selection buttons with improved styling
            float const buttonWidth = 60.0f;
            float const buttonHeight = 24.0f;
            ImVec2 const buttonSize(buttonWidth, buttonHeight);

            // Center the buttons
            float totalButtonWidth = (buttonWidth * 2) + ImGui::getStyle().ItemSpacing.x;
            float contentWidth = ImGui::getContentSize().x;
            float buttonStartX = (contentWidth - totalButtonWidth) * 0.5f;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + buttonStartX);

            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);
            if (ImGui::button("All", buttonSize))
            {
                showDebugLevel = showInfoLevel = showWarningLevel = showErrorLevel = showCriticalLevel = true;
                needsFiltering = true;
                saveSettings();
            }

            ImGui::sameLine();
            if (ImGui::button("None", buttonSize))
            {
                showDebugLevel = showInfoLevel = showWarningLevel = showErrorLevel = showCriticalLevel = false;
                needsFiltering = true;
                saveSettings();
            }

            ImGui::popStyleVar();
        }
        else
        {
            // Minimum level dropdown using helper functions
            String currentLevelName = logService.levelToString(minimumLogLevel);
            char const* currentLevelIcon = Logging::levelToEmoji(minimumLogLevel);

            String comboLabel = String(currentLevelIcon) + " " + currentLevelName;
            if (ImGui::beginCombo("##MinimumLevel", comboLabel.asPointer()))
            {
                // Helper function to render level option
                auto renderLevelOption = [this](Logging::Level level)
                {
                    String levelName = logService.levelToString(level);
                    char const* levelIcon = Logging::levelToEmoji(level);
                    String optionLabel = String(levelIcon) + " " + levelName;

                    if (ImGui::selectable(optionLabel, minimumLogLevel == level))
                    {
                        minimumLogLevel = level;
                        needsFiltering = true;
                        saveSettings();
                    }
                };

                renderLevelOption(Logging::Level::Debug);
                renderLevelOption(Logging::Level::Info);
                renderLevelOption(Logging::Level::Warning);
                renderLevelOption(Logging::Level::Error);
                renderLevelOption(Logging::Level::Critical);

                ImGui::endCombo();
            }
        }
    }

#if MOSAIC_ENABLE_SOURCE_LOCATION
    void LogView::openSourceLocation(StringView filePath, int lineNumber)
    {
        if (filePath.isEmpty() || lineNumber <= 0)
        {
            if (notificationService)
            {
                String message = std::format(
                    "Invalid source location: file={}, line={}",
                    (filePath.isEmpty() ? "null" : filePath),
                    lineNumber);
                notificationService->showTemporaryWarning(message, 3);
            }

            return;
        }

        if (!systemService.openFileAtLine(String(filePath), lineNumber))
        {
            if (notificationService)
            {
                String message = std::format("Failed to open source file at {}: line {}", filePath, lineNumber);
                notificationService->showTemporaryWarning(message, 4);
            }
        }
        else
        {
            if (notificationService)
            {
                String message = std::format("Opened source file: {} at line {}", filePath, lineNumber);
                notificationService->showTemporaryInfo(message, 2);
            }
        }
    }

    void LogView::openSourceLocationForSelected()
    {
        if (selectedEntries.isEmpty())
        {
            return;
        }

        auto const& entries = logService.getEntries();

        // Collect unique source locations to avoid duplicates
        SortedSet<std::pair<String, int>> uniqueLocations;
        Vector<std::pair<String, int>> locationsToOpen;

        for (size_t entryIndex : selectedEntries)
        {
            if (entryIndex < entries.getCount() && entries[entryIndex].sourceLocation.isValid())
            {
                const auto& sourceLocation = entries[entryIndex].sourceLocation;

                // Check if file exists
                if (FileUtilities::exists(Path(sourceLocation.file)))
                {
                    std::pair<String, int> location = {sourceLocation.file, sourceLocation.line};

                    // Only add if not already seen (deduplication)
                    if (uniqueLocations.find(location) == uniqueLocations.end())
                    {
                        uniqueLocations.insert(location);
                        locationsToOpen.append(location);

                        // Reasonable limit to avoid overwhelming the user/system
                        if (locationsToOpen.getCount() >= 10)
                        {
                            if (notificationService)
                            {
                                String message = "Opening first 10 source locations (out of " + StringUtilities::toString(selectedEntries.getCount()) + " selected entries)";
                                notificationService->showTemporaryInfo(message, 3);
                            }
                            break;
                        }
                    }
                }
                else
                {
                    if (notificationService)
                    {
                        String message = String("Source file not found: ") + sourceLocation.file;
                        notificationService->showTemporaryWarning(message, 3);
                    }
                }
            }
        }

        // Open all unique locations
        if (locationsToOpen.getCount() > 1)
        {
            if (notificationService)
            {
                String message = "Opening " + StringUtilities::toString(locationsToOpen.getCount()) + " unique source locations";
                notificationService->showTemporaryInfo(message, 2);
            }
        }

        for (const auto& location : locationsToOpen)
        {
            openSourceLocation(location.first, location.second);
        }
    }
#endif
}
