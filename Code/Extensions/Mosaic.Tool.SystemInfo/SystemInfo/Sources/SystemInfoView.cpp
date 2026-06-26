#include "SystemInfoView.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

#include <functional>

namespace Mosaic
{
    bool SystemInfoView::initialize()
    {
        sys = SystemInformation::create();
        loadSettings();

        return true;
    }

    void SystemInfoView::finalize()
    {
        sys.reset();
    }

    void SystemInfoView::renderContent()
    {
        loadSettings();

        // Simple tab-based UI instead of panels
        if (ImGui::beginTabBar("SystemInfoTabs"))
        {
            String hardwareLabel = showIcons ? "🧩 Hardware" : "Hardware";
            String softwareLabel = showIcons ? "💾 Software" : "Software";

            if (ImGui::beginTabItem(hardwareLabel.asPointer()))
            {
                renderHardwarePanel();
                ImGui::endTabItem();
            }

            if (ImGui::beginTabItem(softwareLabel.asPointer()))
            {
                renderSoftwarePanel();
                ImGui::endTabItem();
            }
            ImGui::endTabBar();
        }
    }

    void SystemInfoView::renderSplit(Function<void()> const& left, Function<void()> const& right)
    {
        float const splitterThickness = 4.0f;
        float const minLeft = 160.0f;
        float const minRight = 240.0f;
        float const fullW = ImGui::getContentSize().x;
        float const fullH = ImGui::getContentSize().y;

        leftWidth = std::min(std::max(leftWidth, minLeft), std::max(0.0f, fullW - splitterThickness - minRight));
        float const leftW = leftWidth;
        float const rightW = std::max(minRight, fullW - splitterThickness - leftW);

        ImGui::beginChild("SysInfoLeft", ImVec2(leftW, fullH), ImGui::ChildFlags::None);
        left();
        ImGui::endChild();

        ImGui::sameLine(0.0f, 0.0f);
        ImGui::invisibleButton("##sysinfo_split", ImVec2(splitterThickness, fullH));
        if (ImGui::isItemActive())
        {
            leftWidth += ImGui::GetIO().MouseDelta.x;
        }
        ImVec2 const splitMin = ImGui::GetItemRectMin();
        ImVec2 const splitMax = ImGui::GetItemRectMax();
        ImU32 splitCol = ImGui::getColorU32(ImGui::Color::Separator);
        ImGui::GetWindowDrawList()->AddRectFilled(splitMin, splitMax, splitCol);
        if (ImGui::isItemHovered())
            ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);

        ImGui::sameLine(0.0f, 0.0f);
        ImGui::beginChild("SysInfoRight", ImVec2(rightW, fullH), ImGui::ChildFlags::None);
        right();
        ImGui::endChild();
    }

    void SystemInfoView::renderHardwarePanel()
    {
        renderSplit(
            [this]()
            {
                struct Item
                {
                    const char* icon;
                    const char* label;
                } items[] = {
                    {"🖥️", "Overview"},
                    {"🧠", "CPU"},
                    {"🧮", "Memory"},
                    {"🎮", "GPU"},
                    {"💽", "Storage"},
                };

                for (int i = 0; i < (int)(sizeof(items) / sizeof(items[0])); ++i)
                {
                    ImGui::SelectableFlags selectableFlags = ImGui::SelectableFlags::SpanAllColumns;
                    bool const selected = (selHardware == i);
                    String const text = String(items[i].icon) + "  " + items[i].label;

                    if (ImGui::selectable(text, selected, selectableFlags))
                    {
                        selHardware = i;
                    }

                    if (ImGui::beginPopupContextItem((String("HardwareCategoryCtx") + StringUtilities::toString(i))))
                    {
                        if (ImGui::menuItem("📋 Copy"))
                        {
                            auto rows = buildHardwareRows(i);
                            copyRowsWithHeader(text.asPointer(), rows);
                        }
                        ImGui::endPopup();
                    }
                }
            },
            [this]()
            {
                if (selHardware == 4)
                {
                    auto disks = sys ? sys->getStorageDevices() : Vector<StorageInfo>{};

                    ImGui::beginChild("StorageTableRegion", ImVec2(0, storageTableHeight), ImGui::ChildFlags::None);

                    if (ImGui::beginTable("StorageTable", 4, ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::Resizable))
                    {
                        ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch);
                        ImGui::tableSetupColumn("Mount", ImGui::TableColumnFlags::WidthStretch);
                        ImGui::tableSetupColumn("FS", ImGui::TableColumnFlags::WidthFixed, 80.0f);
                        ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthFixed, 120.0f);
                        ImGui::tableHeadersRow();

                        for (int i = 0; i < (int)disks.getCount(); ++i)
                        {
                            ImGui::tableNextRow();
                            ImGui::pushID(i);
                            ImGui::tableSetColumnIndex(0);
                            bool selected = (selStorageRow == i);
                            String name = disks[i].name.isEmpty() ? (String("Disk ") + StringUtilities::toString(i + 1)) : disks[i].name;

                            if (ImGui::selectable(name, selected, ImGui::SelectableFlags::SpanAllColumns))
                                selStorageRow = i;
                            ImGui::tableSetColumnIndex(1);
                            ImGui::text(disks[i].mountPoint);
                            ImGui::tableSetColumnIndex(2);
                            ImGui::text(disks[i].filesystem);
                            ImGui::tableSetColumnIndex(3);
                            char tb[64];
                            StringUtilities::safeFormat(tb, sizeof(tb), "%.2f GB", (double)disks[i].totalBytes / (1024.0 * 1024.0 * 1024.0));
                            ImGui::text(tb);
                            ImGui::popID();
                        }
                        ImGui::endTable();
                    }
                    ImGui::endChild();

                    // Splitter between table and properties
                    ImGui::invisibleButton("##storage_splitter", ImVec2(ImGui::getContentSize().x, 6.0f));

                    if (ImGui::isItemActive())
                    {
                        storageTableHeight = std::max(100.0f, storageTableHeight + ImGui::GetIO().MouseDelta.y);
                    }
                    ImVec2 spMin = ImGui::GetItemRectMin();
                    ImVec2 spMax = ImGui::GetItemRectMax();
                    ImGui::GetWindowDrawList()->AddRectFilled(spMin, spMax, ImGui::getColorU32(ImGui::Color::Separator));

                    if (ImGui::isItemHovered())
                        ImGui::setMouseCursor(ImGui::MouseCursor::ResizeNS);

                    // Properties for selected disk
                    Vector<std::pair<String, String>> props;

                    if (selStorageRow >= 0 && selStorageRow < (int)disks.getCount())
                    {
                        auto const& d = disks[selStorageRow];
                        String prefix = d.name.isEmpty() ? String("Disk ") + StringUtilities::toString(selStorageRow + 1) : d.name;
                        ImGui::text(prefix);
                        ImGui::separator();
                        if (!d.mountPoint.isEmpty())
                            props.emplaceLast("Mount", d.mountPoint);
                        if (!d.filesystem.isEmpty())
                            props.emplaceLast("Filesystem", d.filesystem);
                        if (d.totalBytes > 0)
                        {
                            char tb[64];
                            StringUtilities::safeFormat(tb, sizeof(tb), "%.2f GB", (double)d.totalBytes / (1024.0 * 1024.0 * 1024.0));
                            props.emplaceLast("Total", tb);
                        }

                        if (d.freeBytes > 0)
                        {
                            char fb[64];
                            StringUtilities::safeFormat(fb, sizeof(fb), "%.2f GB", (double)d.freeBytes / (1024.0 * 1024.0 * 1024.0));
                            props.emplaceLast("Free", fb);
                            uint64 used = d.totalBytes > d.freeBytes ? d.totalBytes - d.freeBytes : 0;
                            char ub[64];
                            StringUtilities::safeFormat(ub, sizeof(ub), "%.2f GB", (double)used / (1024.0 * 1024.0 * 1024.0));
                            props.emplaceLast("Used", ub);
                        }
                        renderInspectorLikeTable(prefix.asPointer(), props, [prefix, props]()
                                                 {
                                                     copyRowsWithHeader(prefix.asPointer(), props);
                                                 });
                    }
                    else
                    {
                        renderInspectorLikeTable(
                            "Storage", {{"Status", "No selection"}}, []()
                            {
                            });
                    }
                }
                else if (selHardware == 3)
                {
                    // GPU: table of devices and properties
                    auto gpus = sys ? sys->getGpus() : Vector<GpuInfo>{};

                    if (ImGui::beginTable("GpuTable", 3, ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::Resizable))
                    {
                        ImGui::tableSetupColumn("Model", ImGui::TableColumnFlags::WidthStretch);
                        ImGui::tableSetupColumn("Vendor", ImGui::TableColumnFlags::WidthFixed, 140.0f);
                        ImGui::tableSetupColumn("VRAM", ImGui::TableColumnFlags::WidthFixed, 120.0f);
                        ImGui::tableHeadersRow();

                        for (int i = 0; i < (int)gpus.getCount(); ++i)
                        {
                            ImGui::tableNextRow();
                            ImGui::pushID(i);
                            ImGui::tableSetColumnIndex(0);
                            bool selected = (selGpuRow == i);
                            String model = gpus[i].model.isEmpty() ? String("GPU ") + StringUtilities::toString(i + 1) : gpus[i].model;

                            if (ImGui::selectable(model, selected, ImGui::SelectableFlags::SpanAllColumns))
                                selGpuRow = i;
                            ImGui::tableSetColumnIndex(1);
                            ImGui::text(gpus[i].vendor);
                            ImGui::tableSetColumnIndex(2);

                            if (gpus[i].vramBytes > 0)
                            {
                                char v[64];
                                StringUtilities::safeFormat(v, sizeof(v), "%.2f GB", (double)gpus[i].vramBytes / (1024.0 * 1024.0 * 1024.0));
                                ImGui::text(v);
                            }
                            else
                            {
                                ImGui::text("-");
                            }
                            ImGui::popID();
                        }
                        ImGui::endTable();
                    }
                    Vector<std::pair<String, String>> props;

                    if (selGpuRow >= 0 && selGpuRow < (int)gpus.getCount())
                    {
                        auto const& g = gpus[selGpuRow];
                        if (!g.model.isEmpty())
                            props.emplaceLast("Model", g.model);
                        if (!g.vendor.isEmpty())
                            props.emplaceLast("Vendor", g.vendor);
                        if (!g.driverVersion.isEmpty())
                            props.emplaceLast("Driver", g.driverVersion);
                        if (g.vramBytes > 0)
                        {
                            char v[64];
                            StringUtilities::safeFormat(v, sizeof(v), "%.2f GB", (double)g.vramBytes / (1024.0 * 1024.0 * 1024.0));
                            props.emplaceLast("VRAM", v);
                        }
                        renderInspectorLikeTable("GPU", props, [props]()
                                                 {
                                                     copyRowsWithHeader("GPU", props);
                                                 });
                    }
                    else
                    {
                        renderInspectorLikeTable("GPU", {{"Status", "No selection"}}, []()
                                                 {
                                                 });
                    }
                }
                else
                {
                    auto rows = buildHardwareRows(selHardware);
                    const char* label = selHardware == 0 ? "Overview" : selHardware == 1 ? "CPU"
                                                                  : selHardware == 2     ? "Memory"
                                                                  : selHardware == 3     ? "GPU"
                                                                                         : "Storage";
                    // Insert header row when appropriate (machine info for Overview)
                    if (selHardware == 0)
                    {
                        // Overview: only machine identity
                        rows.removeAll();
                        if (sys)
                        {
                            auto m = sys->getMachineInfo();

                            if (!m.modelName.isEmpty())
                                rows.emplaceLast("Model Name", m.modelName);

                            if (!m.modelIdentifier.isEmpty())
                                rows.emplaceLast("Model Identifier", m.modelIdentifier);

                            if (!m.modelNumber.isEmpty())
                                rows.emplaceLast("Model Number", m.modelNumber);
                        }
                    }
                    renderInspectorLikeTable(
                        label, rows, [this, label]()
                        {
                            auto r = buildHardwareRows(selHardware);

                            if (selHardware == 0 && sys)
                            {
                                Vector<std::pair<String, String>> head;
                                auto m = sys->getMachineInfo();
                                if (!m.modelName.isEmpty())
                                    head.emplaceLast("Model Name", m.modelName);
                                if (!m.modelIdentifier.isEmpty())
                                    head.emplaceLast("Model Identifier", m.modelIdentifier);
                                if (!m.modelNumber.isEmpty())
                                    head.emplaceLast("Model Number", m.modelNumber);
                                copyRowsWithHeader(label, head);
                            }
                            else
                            {
                                copyRowsWithHeader(label, r);
                            }
                        });
                }
            });
    }

    void SystemInfoView::renderSoftwarePanel()
    {
        renderSplit([this]()
                    {
                        struct Item
                        {
                            const char* icon;
                            const char* label;
                        } items[] = {
                            {"💻", "Operating System"}, {"🔧", "Environment"}, {"📦", "Paths"}};
                        for (int i = 0; i < (int)(sizeof(items) / sizeof(items[0])); ++i)
                        {
                            ImGui::SelectableFlags selectableFlags = ImGui::SelectableFlags::SpanAllColumns;
                            bool const selected = (selSoftware == i);
                            String const text = String(items[i].icon) + "  " + items[i].label;

                            if (ImGui::selectable(text, selected, selectableFlags))
                            {
                                selSoftware = i;
                                if (i == 1)
                                    envDirty = true;
                            }
                            if (ImGui::beginPopupContextItem((String("SoftwareCategoryCtx") + StringUtilities::toString(i))))
                            {
                                if (ImGui::menuItem("📋 Copy"))
                                {
                                    auto rows = buildSoftwareRows(i);
                                    copyRowsWithHeader(text.asPointer(), rows);
                                }
                                ImGui::endPopup();
                            }
                        }
                    },
                    [this]()
                    {
                        auto rows = buildSoftwareRows(selSoftware);
                        const char* label = selSoftware == 0 ? "Operating System" : selSoftware == 1 ? "Environment"
                                                                                                     : "Paths";
                        renderInspectorLikeTable(
                            label, rows, [this, label]()
                            {
                                auto r = buildSoftwareRows(selSoftware);
                                copyRowsWithHeader(label, r);
                            });
                    });
    }

    Vector<std::pair<String, String>> SystemInfoView::buildHardwareRows(int category) const
    {
        Vector<std::pair<String, String>> rows;
        if (!sys)
            return rows;
        // Overview and CPU
        if (category == 0 || category == 1)
        {
            CpuInfo const cpu = sys->getCpuInfo();
            rows.emplaceLast("CPU Model", cpu.model);
            if (!cpu.vendor.isEmpty())
                rows.emplaceLast("Vendor", cpu.vendor);
            rows.emplaceLast("Cores", StringUtilities::toString(cpu.coreCount));
            rows.emplaceLast("Threads", StringUtilities::toString(cpu.threadCount));
            char buf[64];
            StringUtilities::safeFormat(buf, sizeof(buf), "%.2f GHz", cpu.maxFrequencyGhz);
            rows.emplaceLast("Max Frequency", buf);
        }
        // Overview and Memory
        if (category == 0 || category == 2)
        {
            MemoryInfo const mem = sys->getMemoryInfo();
            auto gb = [](uint64 b)
            {
                return (double)b / (1024.0 * 1024.0 * 1024.0);
            };
            char total[64];
            StringUtilities::safeFormat(total, sizeof(total), "%.2f GB", gb(mem.totalBytes));
            rows.emplaceLast("Memory Total", total);
            if (mem.freeBytes > 0)
            {
                char freeb[64];
                StringUtilities::safeFormat(freeb, sizeof(freeb), "%.2f GB", gb(mem.freeBytes));
                rows.emplaceLast("Memory Free", freeb);
                uint64 used = mem.totalBytes > mem.freeBytes ? mem.totalBytes - mem.freeBytes : 0;
                char usedb[64];
                StringUtilities::safeFormat(usedb, sizeof(usedb), "%.2f GB", gb(used));
                rows.emplaceLast("Memory Used", usedb);
            }
        }
        // Overview and GPU
        if (category == 0 || category == 3)
        {
            auto gpus = sys->getGpus();
            if (gpus.isEmpty())
            {
                if (category != 0)
                    rows.emplaceLast("GPUs", "No information");
            }
            for (size_t i = 0; i < gpus.getCount(); ++i)
            {
                GpuInfo const& g = gpus[i];
                String idx = StringUtilities::toString(i + 1);
                if (!g.model.isEmpty())
                    rows.emplaceLast(String("GPU ").append(idx).append(" Model"), g.model);
                if (!g.vendor.isEmpty())
                    rows.emplaceLast(String("GPU ").append(idx).append(" Vendor"), g.vendor);
                if (g.vramBytes > 0)
                {
                    char vram[64];
                    StringUtilities::safeFormat(vram, sizeof(vram), "%.2f GB", (double)g.vramBytes / (1024.0 * 1024.0 * 1024.0));
                    rows.emplaceLast(String("GPU ").append(idx).append(" VRAM"), vram);
                }
            }
        }
        // Overview and Storage
        if (category == 0 || category == 4)
        {
            auto disks = sys->getStorageDevices();
            if (disks.isEmpty())
            {
                if (category != 0)
                    rows.emplaceLast("Storage", "No devices");
            }
            uint64 totalAll = 0, freeAll = 0;

            for (size_t i = 0; i < disks.getCount(); ++i)
            {
                StorageInfo const& d = disks[i];
                totalAll += d.totalBytes;
                freeAll += d.freeBytes;
                String prefix = d.name.isEmpty() ? String("Disk ") + StringUtilities::toString(i + 1) : d.name;
                if (!d.mountPoint.isEmpty())
                    rows.emplaceLast(prefix + " Mount", d.mountPoint);
                if (!d.filesystem.isEmpty())
                    rows.emplaceLast(prefix + " FS", d.filesystem);
                if (d.totalBytes > 0)
                {
                    char tb[64];
                    snprintf(tb, sizeof(tb), "%.2f GB", (double)d.totalBytes / (1024.0 * 1024.0 * 1024.0));
                    rows.emplaceLast(prefix + " Total", tb);
                }
                if (d.freeBytes > 0)
                {
                    char fb[64];
                    snprintf(fb, sizeof(fb), "%.2f GB", (double)d.freeBytes / (1024.0 * 1024.0 * 1024.0));
                    rows.emplaceLast(prefix + " Free", fb);
                }
            }

            if (category == 0 && totalAll > 0)
            {
                char tt[64], ff[64];
                snprintf(tt, sizeof(tt), "%.2f GB", (double)totalAll / (1024.0 * 1024.0 * 1024.0));
                snprintf(ff, sizeof(ff), "%.2f GB", (double)freeAll / (1024.0 * 1024.0 * 1024.0));
                rows.emplaceLast("Storage Total", tt);
                rows.emplaceLast("Storage Free", ff);
            }
        }
        return rows;
    }

    Vector<std::pair<String, String>> SystemInfoView::buildSoftwareRows(int category) const
    {
        Vector<std::pair<String, String>> rows;
        if (!sys)
            return rows;
        if (category == 0)
        {
            OSInfo const os = sys->getOSInfo();
            rows.emplaceLast("OS", os.name);
            rows.emplaceLast("Version", os.version);
            rows.emplaceLast("Build", os.build);
        }
        else if (category == 1)
        {
            // Environment variables: cache once per view unless user changes tab
            if (envDirty)
            {
                cachedEnvRows.removeAll();
                auto* sysService = tryGetService<SystemService>();
                Vector<String> env = sysService ? sysService->getEnvironmentVariables() : Vector<String>{};
                int n = 0;
                for (auto const& e : env)
                {
                    size_t eq = e.findFirstOf('=');

                    if (eq != String::noPosition)
                        cachedEnvRows.emplaceLast(e.substring(0, eq), e.substring(eq + 1));
                    else
                        cachedEnvRows.emplaceLast(e, "");

                    if (++n >= 50)
                        break;
                }
                if (cachedEnvRows.isEmpty())
                    cachedEnvRows.emplaceLast("Environment", "No variables");
                envDirty = false;
            }
            rows = cachedEnvRows;
        }
        else if (category == 2)
        {
            // Common system paths
            auto* sysService = tryGetService<Mosaic::SystemService>();
            if (sysService)
            {
                rows.emplaceLast("Home", sysService->getEnvironmentVariable("HOME"));
                rows.emplaceLast("Temp", sysService->getTempDirectory());
                rows.emplaceLast("System", sysService->getSystemDirectory());
                rows.emplaceLast("Executable", sysService->getExecutableDirectory());
            }
        }
        return rows;
    }

    void SystemInfoView::copyRowsWithHeader(char const* header, Vector<std::pair<String, String>> const& rows)
    {
        String out;
        if (header && *header)
        {
            out += header;
            out += '\n';
        }
        for (auto const& kv : rows)
        {
            out += kv.first;
            out += ": ";
            out += kv.second;
            out += '\n';
        }
        MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(out); });
    }

    void SystemInfoView::renderInspectorLikeTable(
        char const* categoryLabel,
        Vector<std::pair<String, String>> const& rows,
        Function<void()> const& copyCategory)
    {
        if (ImGui::beginTable("InspectorTable", 2, ImGui::TableFlags::SizingStretchProp | ImGui::TableFlags::RowBg | ImGui::TableFlags::BordersInnerV | ImGui::TableFlags::NoSavedSettings))
        {
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableHeadersRow();

            // Context menu on empty space: copy all rows with header
            if (ImGui::beginPopupContextWindow("InspectorAllCtx", ImGui::PopupFlags::MouseButtonRight | ImGui::PopupFlags::NoOpenOverItems))
            {
                // Deselect any selected row when opening empty-area menu
                inspectorSelectedRow = -1;
                if (ImGui::menuItem("📋 Copy All"))
                {
                    if (copyCategory)
                        copyCategory();
                }
                ImGui::endPopup();
            }

            int rowIndex = 0;

            for (auto const& kv : rows)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::pushID(rowIndex);
                ImGui::SelectableFlags selectableFlags = ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowDoubleClick | ImGui::SelectableFlags::AllowOverlap;
                if (ImGui::selectable(kv.first, inspectorSelectedRow == rowIndex, selectableFlags))
                    inspectorSelectedRow = rowIndex;
                if (ImGui::beginPopupContextItem("InspectorTypeCtx"))
                {
                    if (ImGui::menuItem("📋 Copy"))
                    {
                        String s = kv.first + String(": ") + kv.second;
                        MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(s); });
                    }
                    ImGui::endPopup();
                }
                ImGui::tableSetColumnIndex(1);
                ImGui::text(kv.second);
                if (ImGui::beginPopupContextItem("InspectorValueCtx"))
                {
                    if (ImGui::menuItem("📋 Copy"))
                    {
                        String s = kv.first + String(": ") + kv.second;
                        MOSAIC_WITH_SERVICE(SystemService, { service->copyToClipboard(s); });
                    }
                    ImGui::endPopup();
                }
                ImGui::popID();
                ++rowIndex;
            }
            ImGui::endTable();
        }
    }

    void SystemInfoView::loadSettings()
    {
        showIcons = ExtensionSettings::get<bool>("showIcons");
        autoRefresh = ExtensionSettings::get<bool>("autoRefresh");
        refreshInterval = ExtensionSettings::get<float>("refreshInterval");
    }
}
