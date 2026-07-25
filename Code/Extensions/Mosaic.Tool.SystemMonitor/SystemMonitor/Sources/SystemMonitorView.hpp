#pragma once

#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolView.hpp"
#include "ProcessSampler.hpp"
#include "ProcessTypes.hpp"

#include "Mosaic/Core/Pointers.hpp"
#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic
{
    using ProcessInfo = Mosaic::ProcessInfo;

    class SystemMonitorView final : public UI::ToolView
    {
    private:
        std::unique_ptr<ProcessSampler> sampler;
        Vector<ProcessInfo> processes;
        String searchQuery;
        Mosaic::UI::SearchBox searchBox;
        double lastSampleTime = 0.0;
        bool autoRefresh = true;
        float refreshInterval = 2.0f;
        int sortColumn = 1;
        bool sortDescending = true;
        int selectedRow = -1;
        int selectedPid = -1;
        bool pauseRefresh = false;
        enum class FilterMode
        {
            All,
            Mine,
            System,
            Active,
            Inactive,
            Gpu,
            Windowed
        };
        FilterMode filterMode = FilterMode::All;
        // Column visibility flags
        bool showColPid = true;
        bool showColCpu = true;
        bool showColMem = true;
        bool showColThreads = true;
        bool showColUser = true;
        bool showColParentPid = false;
        bool showColStart = false;
        bool showColAppPath = false;
        bool showColNice = false;

    public:
        SystemMonitorView() = default;

        bool initialize() override;
        void finalize() override;
        protected:
    void renderContent() override;
        bool refresh() override;

    private:
        void loadSettings();
        void refreshIfNeeded();
        void refreshNow();
        void renderTable();
        void renderNameCell(ProcessInfo const& p);
    };
}
