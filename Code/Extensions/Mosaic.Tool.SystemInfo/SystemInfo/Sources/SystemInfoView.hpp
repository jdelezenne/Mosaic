#pragma once

#include "Mosaic/Core/Function.hpp"
#include "Mosaic/Core/SystemInformation.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class SystemInfoView final : public UI::ToolView
    {
    private:
        std::unique_ptr<SystemInformation> sys;
        float leftWidth = 260.0f;

        // Categories and selection per panel
        int selHardware = 0;
        int selSoftware = 0;
        int inspectorSelectedRow = -1;
        int selStorageRow = -1;
        int selGpuRow = -1;
        float storageTableHeight = 200.0f;

        // Cached software data to avoid UI churn
        mutable bool envDirty = true;
        mutable Vector<std::pair<String, String>> cachedEnvRows;

        // Settings (loaded from ExtensionSettings)
        bool showIcons = true;
        bool autoRefresh = true;
        float refreshInterval = 5.0f;

    public:
        SystemInfoView() = default; // Default constructor for ViewService-managed creation

        bool initialize() override;
        void finalize() override;
        protected:
    void renderContent() override;

    private:
        void renderHardwarePanel();
        void renderSoftwarePanel();
        void renderSplit(Function<void()> const& left, Function<void()> const& right);
        void renderInspectorLikeTable(
            char const* categoryLabel,
            Vector<std::pair<String, String>> const& rows,
            Function<void()> const& copyCategory);

        static void copyRowsWithHeader(char const* header, Vector<std::pair<String, String>> const& rows);

        Vector<std::pair<String, String>> buildHardwareRows(int category) const;
        Vector<std::pair<String, String>> buildSoftwareRows(int category) const;

        // Settings management
        void loadSettings();
    };
}
