#include "SystemMonitorView.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/SystemIconCache.hpp"

namespace Mosaic
{
    bool SystemMonitorView::initialize()
    {
        sampler = createProcessSampler();
        if (sampler != nullptr)
        {
            sampler->initialize();
        }

        loadSettings();

        registerSearchBox(&searchBox);

        return true;
    }

    void SystemMonitorView::finalize()
    {
        if (sampler != nullptr)
        {
            sampler->finalize();
            sampler.reset();
        }
    }

    bool SystemMonitorView::refresh()
    {
        refreshNow();
        return true;
    }

    void SystemMonitorView::loadSettings()
    {
        autoRefresh = ExtensionSettings::get<bool>("autoRefresh");
        refreshInterval = ExtensionSettings::get<float>("refreshInterval");
    }

    void SystemMonitorView::refreshIfNeeded()
    {
        double const now = ImGui::GetTime();
        if (!autoRefresh)
        {
            return;
        }

        if (now - lastSampleTime >= static_cast<double>(refreshInterval))
        {
            refreshNow();
        }
    }

    void SystemMonitorView::refreshNow()
    {
        if (sampler == nullptr)
        {
            processes.removeAll();
            return;
        }
        int keepPid = -1;
        if (selectedRow >= 0 && selectedRow < static_cast<int>(processes.getCount()))
        {
            keepPid = processes[selectedRow].pid;
        }
        processes = sampler->sampleProcesses();
        lastSampleTime = ImGui::GetTime();

        std::sort(processes.begin(), processes.end(), [this](ProcessInfo const& a, ProcessInfo const& b)
                  {
                      auto key = [this](ProcessInfo const& info) -> double
                      {
                          switch (sortColumn)
                          {
                              case 0:
                                  return static_cast<double>(info.pid);
                              case 1:
                                  return info.cpuPercent;
                              case 2:
                                  return static_cast<double>(info.memoryBytes);
                              case 3:
                                  return static_cast<double>(info.threadCount);
                              default:
                                  return info.cpuPercent;
                          }
                      };
                      double const ka = key(a);
                      double const kb = key(b);
                      if (sortDescending)
                      {
                          return ka > kb;
                      }
                      return ka < kb;
                  });
        if (keepPid > 0)
        {
            for (int idx = 0; idx < static_cast<int>(processes.getCount()); ++idx)
            {
                if (processes[idx].pid == keepPid)
                {
                    selectedRow = idx;
                    break;
                }
            }
        }
    }

    void SystemMonitorView::renderContent()
    {
        loadSettings();

        ImGui::setNextItemWidth(140.0f);
        if (ImGui::button("$(refresh) Refresh"))
        {
            refreshNow();
        }
        ImGui::sameLine();

        ImGui::text("Update:");
        ImGui::sameLine();

        // Update combo: No/1/2/5 seconds
        static char const* UpdateLabels[] = {"No updates", "1 second", "2 seconds", "5 seconds"};
        int currentUpdateIdx = 0;
        if (autoRefresh)
        {
            if (refreshInterval <= 1.0f + 1e-3f)
                currentUpdateIdx = 1;
            else if (refreshInterval <= 2.0f + 1e-3f)
                currentUpdateIdx = 2;
            else
                currentUpdateIdx = 3;
        }

        ImGui::setNextItemWidth(180.0f);
        if (ImGui::beginCombo("##update", UpdateLabels[currentUpdateIdx]))
        {
            for (int idx = 0; idx < 4; ++idx)
            {
                bool selected = (idx == currentUpdateIdx);
                if (ImGui::selectable(UpdateLabels[idx], selected))
                {
                    currentUpdateIdx = idx;
                    switch (idx)
                    {
                        case 0:
                            autoRefresh = false;
                            break;
                        case 1:
                            autoRefresh = true;
                            refreshInterval = 1.0f;
                            break;
                        case 2:
                            autoRefresh = true;
                            refreshInterval = 2.0f;
                            break;
                        case 3:
                            autoRefresh = true;
                            refreshInterval = 5.0f;
                            break;
                    }
                }
            }
            ImGui::endCombo();
        }

        ImGui::sameLine();
        searchBox.render("##procsearch", searchQuery, "Search processes...", 220.0f);

        if (!pauseRefresh)
        {
            refreshIfNeeded();
        }
        renderTable();
    }

    void SystemMonitorView::renderTable()
    {
        ImGui::TableFlags flags = ImGui::TableFlags::RowBg |
                                  ImGui::TableFlags::BordersInnerV |
                                  ImGui::TableFlags::SizingStretchProp |
                                  ImGui::TableFlags::Resizable |
                                  ImGui::TableFlags::Sortable;

        int cols = 1 + (showColPid ? 1 : 0) + (showColCpu ? 1 : 0) + (showColMem ? 1 : 0) + (showColThreads ? 1 : 0) + (showColUser ? 1 : 0) + (showColParentPid ? 1 : 0) + (showColStart ? 1 : 0) + (showColAppPath ? 1 : 0) + (showColNice ? 1 : 0);
        if (ImGui::beginTable("SysMonTable", cols, flags))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::DefaultSort | ImGui::TableColumnFlags::WidthStretch, 0.0f, 5);
            if (showColPid)
                ImGui::tableSetupColumn("PID", ImGui::TableColumnFlags::None, 0.0f, 0);
            if (showColCpu)
                ImGui::tableSetupColumn("CPU %", ImGui::TableColumnFlags::PreferSortDescending, 0.0f, 1);
            if (showColMem)
                ImGui::tableSetupColumn("Memory", ImGui::TableColumnFlags::None, 0.0f, 2);
            if (showColThreads)
                ImGui::tableSetupColumn("Threads", ImGui::TableColumnFlags::None, 0.0f, 3);
            if (showColUser)
                ImGui::tableSetupColumn("User", ImGui::TableColumnFlags::NoSort, 0.0f, 4);
            if (showColParentPid)
                ImGui::tableSetupColumn("PPID", ImGui::TableColumnFlags::None);
            if (showColStart)
                ImGui::tableSetupColumn("Start Time", ImGui::TableColumnFlags::None);
            if (showColAppPath)
                ImGui::tableSetupColumn("App Path", ImGui::TableColumnFlags::NoSort);
            if (showColNice)
                ImGui::tableSetupColumn("Nice", ImGui::TableColumnFlags::None);
            ImGui::tableHeadersRow();

            // Header/context menu to toggle columns
            if (ImGui::beginPopupContextWindow("SysMonTableCtx", ImGui::PopupFlags::MouseButtonRight | ImGui::PopupFlags::NoOpenOverItems))
            {
                if (ImGui::beginMenu("Columns"))
                {
                    ImGui::menuItem("PID", "", &showColPid);
                    ImGui::menuItem("CPU %", "", &showColCpu);
                    ImGui::menuItem("Memory", "", &showColMem);
                    ImGui::menuItem("Threads", "", &showColThreads);
                    ImGui::menuItem("User", "", &showColUser);
                    ImGui::separator();
                    ImGui::menuItem("Parent PID", "", &showColParentPid);
                    ImGui::menuItem("Start Time", "", &showColStart);
                    ImGui::menuItem("App Path", "", &showColAppPath);
                    ImGui::menuItem("Nice/Priority", "", &showColNice);
                    ImGui::endMenu();
                }
                ImGui::endPopup();
            }

            if (ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs())
            {
                if (sortSpecs->SpecsCount > 0)
                {
                    sortColumn = static_cast<int>(sortSpecs->Specs[0].ColumnUserID);
                    sortDescending = (sortSpecs->Specs[0].SortDirection == ImGuiSortDirection_Descending);
                    std::stable_sort(
                        processes.begin(),
                        processes.end(),
                        [this](ProcessInfo const& a, ProcessInfo const& b)
                        {
                            auto key = [this](ProcessInfo const& info) -> double
                            {
                                switch (sortColumn)
                                {
                                    case 0:
                                        return static_cast<double>(info.pid);
                                    case 1:
                                        return info.cpuPercent;
                                    case 2:
                                        return static_cast<double>(info.memoryBytes);
                                    case 3:
                                        return static_cast<double>(info.threadCount);
                                    case 5:
                                        return 0.0;
                                    default:
                                        return info.cpuPercent;
                                }
                            };

                            if (sortColumn == 5)
                            {
                                int cmp = ImStricmp(a.name.asPointer(), b.name.asPointer());
                                return sortDescending ? (cmp > 0) : (cmp < 0);
                            }
                            double const ka = key(a);
                            double const kb = key(b);

                            if (sortDescending)
                            {
                                return ka > kb;
                            }
                            return ka < kb;
                        });
                }
            }

            String q = Mosaic::StringUtilities::toLower(searchQuery);

            for (int i = 0; i < static_cast<int>(processes.getCount()); ++i)
            {
                if (!q.isEmpty())
                {
                    String n = Mosaic::StringUtilities::toLower(processes[i].name);

                    if (n.findFirst(q) == String::InvalidIndex)
                    {
                        continue;
                    }
                }
                // Filter modes
                switch (filterMode)
                {
                    case FilterMode::Mine:
                        if (processes[i].user != MOSAIC_SERVICE(SystemService)->getUserName())
                            continue;
                        break;
                    case FilterMode::System:
                        if (processes[i].user == MOSAIC_SERVICE(SystemService)->getUserName())
                            continue;
                        break;
                    default:
                        break;
                }
                ImGui::tableNextRow();
                ImGui::pushID(i);
                ImGui::tableSetColumnIndex(0);
                bool selected = (selectedRow == i);
                if (ImGui::selectable("##name", selected, ImGui::SelectableFlags::SpanAllColumns))
                {
                    selectedRow = i;
                }
                ImGui::sameLine();

                renderNameCell(processes[i]);
                if (ImGui::beginPopupContextItem("SysMonRowCtx"))
                {
                    pauseRefresh = true;
                    selectedRow = i;
                    String path = processes[i].execPath;
                    String revealTitle;
#if defined(MOSAIC_PLATFORM_WINDOWS)
                    revealTitle = "$(folder-opened) Reveal in Explorer";
#elif defined(MOSAIC_PLATFORM_MACOS)
                    revealTitle = "$(folder-opened) Reveal in Finder";
#else
                    revealTitle = "$(folder-opened) Reveal in File Manager";
#endif
                    MOSAIC_WITH_SERVICE(
                        SystemService,
                        {
                            if (ImGui::menuItem(revealTitle, "", false, !path.isEmpty()))
                            {
                                service->showInFileExplorer(path);
                            }

                            ImGui::separator();

                            if (ImGui::menuItem("$(symbol-key) Copy Process Name"))
                            {
                                service->copyToClipboard(processes[i].name);
                            }

                            if (ImGui::menuItem("$(symbol-number) Copy PID"))
                            {
                                service->copyToClipboard(StringUtilities::toString(processes[i].pid));
                            }

                            if (ImGui::menuItem("$(link) Copy Path", "", false, !path.isEmpty()))
                            {
                                service->copyToClipboard(path);
                            }

                            ImGui::separator();

                            if (ImGui::menuItem("$(x) Quit"))
                            {
                                service->quitProcess(processes[i].pid);
                            }
                            if (ImGui::menuItem("$(trash) Force Quit"))
                            {
                                service->forceQuitProcess(processes[i].pid);
                            }
                        });
                    ImGui::endPopup();
                    pauseRefresh = false;
                }

                int col = 1;
                if (showColPid)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{}", processes[i].pid);
                }
                if (showColCpu)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{:.1f}", processes[i].cpuPercent);
                }
                if (showColMem)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{:.2f} GB", static_cast<double>(processes[i].memoryBytes) / (1024.0 * 1024.0 * 1024.0));
                }
                if (showColThreads)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{}", processes[i].threadCount);
                }
                if (showColUser)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::text(processes[i].user);
                }
                if (showColParentPid)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{}", processes[i].parentPid);
                }
                if (showColStart)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{}", processes[i].startTimeSec);
                }
                if (showColAppPath)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::text(processes[i].appPath);
                }
                if (showColNice)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::textFormat("{}", processes[i].nice);
                }

                ImGui::popID();
            }

            ImGui::endTable();
        }
    }

    void SystemMonitorView::renderNameCell(ProcessInfo const& info)
    {
        auto systemIconService = MOSAIC_SERVICE(SystemIconService);

        String const path = !info.appPath.isEmpty() ? info.appPath : info.execPath;

        systemIconService->renderIcon({
            .path = path,
            .type = SystemIconType::Process,
            .useSystemIcons = true,
            .iconSize = SystemIconSize::Small,
        });

        ImGui::sameLine();

        ImGui::text(info.name);
    }
}
