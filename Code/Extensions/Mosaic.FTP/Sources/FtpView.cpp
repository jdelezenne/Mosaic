#include "FtpView.hpp"
#include "FtpService.hpp"

#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/Codicon/Constants.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/LoadingSpinner.hpp"
#include "Mosaic/UI/SplitButton.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace Mosaic
{
    FtpView::FtpView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
    {
    }

    bool FtpView::initialize()
    {
        if (initialized)
        {
            return true;
        }

        // Register local panels once
        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "content",
            .title = "Content",
            .icon = "📂",
            .preferredDock = UI::DockPosition::Center,
            .togglable = false,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderContentPanel();
            },
        });

        registerLocalPanel(UI::LocalPanelDefinition{
            .id = "log",
            .title = "Log",
            .icon = "🧾",
            .preferredDock = UI::DockPosition::Bottom,
            .togglable = true,
            .visibleByDefault = true,
            .renderer = [this]()
            {
                renderLogPanel();
            },
        });

        Mosaic::ExtensionSettings::with(
            [&](Mosaic::SettingsService* settings)
            {
                settings->registerSetting(Mosaic::SettingsPath(MOSAIC_EXTENSION_NAME "/last/host"));
                settings->registerSetting(Mosaic::SettingsPath(MOSAIC_EXTENSION_NAME "/last/port"), 21);
                settings->registerSetting(Mosaic::SettingsPath(MOSAIC_EXTENSION_NAME "/last/user"));
            });

        host = Mosaic::ExtensionSettings::get<String>("last/host");
        port = Mosaic::ExtensionSettings::get<int>("last/port");
        user = Mosaic::ExtensionSettings::get<String>("last/user");
        path = "/";
        portStr.removeAll();

        initialized = true;
        return true;
    }

    void FtpView::finalize()
    {
        if (!initialized)
        {
            return;
        }

        joinWorker();

        Mosaic::ExtensionSettings::set("last/host", host);
        Mosaic::ExtensionSettings::set("last/port", port);
        Mosaic::ExtensionSettings::set("last/user", user);

        initialized = false;
    }

    void FtpView::renderContent()
    {
        renderLocalDockspaceAndPanels(ImVec2(0, 0));

        if (pendingAutoList && connected && !isWorking)
        {
            pendingAutoList = false;
            startListAsync(pendingListPath.isEmpty() ? String("/") : pendingListPath);
        }
    }

    void FtpView::renderStatusBar()
    {
        float const statusBarHeight = ImGui::GetFrameHeight();
        renderStatusbar(statusBarHeight);
    }

    void FtpView::renderStatusbar(float statusBarHeight)
    {
        if (ImGui::beginChild("FtpStatusBar", ImVec2(0, statusBarHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            ImVec4 statusColor = connected ? ImVec4(0.2f, 0.75f, 0.2f, 1.0f) : ImVec4(0.85f, 0.25f, 0.25f, 1.0f);
            ImGui::pushStyleColor(ImGui::Color::Text, ImGui::ColorConvertFloat4ToU32(statusColor));
            if (connected)
            {
                ImGui::text("$(plug) Connected");
            }
            else
            {
                ImGui::text("$(debug-disconnect) Disconnected");
            }
            ImGui::popStyleColor();
            ImGui::sameLine(0, 0);

            float const avail = ImGui::getContentSize().x;
            float const rightWidth = 160.0f; // room for spinner + text
            float const pad = ImMax(0.0f, avail - rightWidth);
            if (pad > 0.0f)
            {
                ImGui::dummy(ImVec2(pad, 0.0f));
                ImGui::sameLine(0, 0);
            }

            ImVec4 color = ImVec4(150.0f / 255.0f, 150.0f / 255.0f, 150.0f / 255.0f, 1.0f);
            char const* icon = Mosaic::UI::Codicon::Info;
            const char* msg = "";

            if (isWorking)
            {
                if (currentOp == Operation::Connecting)
                {
                    color = ImVec4(0.0f, 0.6f, 1.0f, 1.0f);
                    icon = Mosaic::UI::Codicon::Sync;
                    msg = "Connecting...";
                }
                else if (currentOp == Operation::Listing)
                {
                    color = ImVec4(0.0f, 0.6f, 1.0f, 1.0f);
                    icon = Mosaic::UI::Codicon::Sync;
                    msg = "Loading...";
                }
            }

            ImGui::pushStyleColor(ImGui::Color::Text, ImGui::ColorConvertFloat4ToU32(color));

            if (msg[0] != '\0')
            {
                float const radius = 5.0f;
                ImVec2 const cur = ImGui::GetCursorScreenPos();
                ImVec2 const spinnerCenter = ImVec2(cur.x + radius + ImGui::getStyle().FramePadding.x,
                                                    cur.y + statusBarHeight * 0.5f);
                Mosaic::renderLoadingSpinner("ftp-status-spinner", spinnerCenter, radius, Mosaic::SpinnerStyle::RotatingDots);
                float const spinnerWidth = radius * 2.0f + ImGui::getStyle().FramePadding.x * 2.0f;
                ImGui::dummy(ImVec2(spinnerWidth, 0.0f));
                ImGui::sameLine(0, 0);

                ImGui::text(icon);
                ImGui::sameLine();

                ImGui::text(msg);
            }

            ImGui::popStyleColor();
        }

        ImGui::endChild();
    }

    void FtpView::renderContentPanel()
    {
        ImGui::setNextItemWidth(240);

        if (!connected)
        {
            ImGui::beginDisabled();
        }

        bool pathEnter = ImGui::inputTextWithHint("##path", "/", path, ImGui::InputTextFlags::EnterReturnsTrue);

        if (!connected)
        {
            ImGui::endDisabled();
        }

        if (pathEnter && connected && loggedIn && !isWorking && !path.isEmpty())
        {
            startListAsync(path);
        }

        ImGui::sameLine();

        bool canGo = connected && loggedIn && !isWorking && !path.isEmpty();
        if (!canGo)
        {
            ImGui::beginDisabled();
        }

        if (ImGui::button(Mosaic::UI::Codicon::ArrowRight + String(" Go")))
        {
            startListAsync(path);
        }

        if (!canGo)
        {
            ImGui::endDisabled();
        }

        ImGui::separator();

        if (ImGui::beginChild("FtpList", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
        {
            if (ImGui::beginTable("list", 4, ImGui::TableFlags::Resizable | ImGui::TableFlags::SizingStretchProp))
            {
                ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch, 0.6f);
                ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthStretch, 0.2f);
                ImGui::tableSetupColumn("Date", ImGui::TableColumnFlags::WidthStretch, 0.2f);
                ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 80.0f);
                ImGui::tableHeadersRow();

                Vector<FtpService::FtpEntry> currentEntries;
                {
                    std::lock_guard<std::mutex> lock(entriesMutex);
                    currentEntries = entries;
                }

                for (auto const& e : currentEntries)
                {
                    ImGui::tableNextRow();

                    ImGui::tableSetColumnIndex(0);
                    bool hovered = false;
                    bool doubleClicked = false;
                    String displayedName = String(e.isDirectory ? "📁 " : "📄 ") + e.name;
                    ImGui::selectable(displayedName, false, ImGui::SelectableFlags::SpanAllColumns);

                    hovered = ImGui::isItemHovered();
                    doubleClicked = hovered && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left);

                    ImGui::tableSetColumnIndex(1);
                    ImGui::text(StringUtilities::toString(static_cast<uint64>(e.size)));

                    ImGui::tableSetColumnIndex(2);
                    ImGui::text(e.date);

                    ImGui::tableSetColumnIndex(3);
                    ImGui::text(e.isDirectory ? "📁" : "📄");

                    if (doubleClicked && e.isDirectory)
                    {
                        String newPath = path;

                        if (newPath.isEmpty() || newPath.back() != '/')
                        {
                            newPath += "/";
                        }

                        newPath += e.name;

                        if (service.cwd(newPath))
                        {
                            path = service.pwd();
                            startListAsync(path);
                        }
                    }
                }

                ImGui::endTable();
            }

            ImGui::endChild();
        }
    }

    void FtpView::renderToolBar()
    {
        float const toolbarHeight = ImGui::GetFrameHeight();

        if (ImGui::beginChild("FtpTopToolbar", ImVec2(0, toolbarHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoScrollWithMouse))
        {
            bool refreshRequested = false;

            // Refresh
            if (!connected)
            {
                ImGui::beginDisabled();
            }

            if (ImGui::button(Mosaic::UI::Codicon::Refresh + String(" Refresh")))
            {
                refreshRequested = true;
            }

            if (!connected)
            {
                ImGui::endDisabled();
            }
            ImGui::sameLine();

            // Split Connect button with dropdown to configure connection
            bool hasPortStr = !portStr.isEmpty();
            if (!hasPortStr)
            {
                portStr = StringUtilities::toString(port);
            }

            bool validConnInfo = !host.isEmpty() && port > 0 && port <= 65535;
            Mosaic::UI::SplitButtonResult splitRes = Mosaic::UI::renderSplitButton("$(plug) Connect", validConnInfo, "Edit connection", validConnInfo ? "Connect" : "Enter connection details");

            if (splitRes.mainClicked && validConnInfo && !isWorking && !connected)
            {
                startConnectAsync();
            }

            if (splitRes.arrowClicked)
            {
                ImGui::openPopup("FtpConnectPopup");
            }

            if (ImGui::beginPopup("FtpConnectPopup"))
            {
                ImGui::text((Mosaic::UI::Codicon::Plug + String(" Connection")));

                ImGui::separator();

                float const labelWidth = 140.0f;
                float const fieldWidth = 240.0f;

                ImGui::alignTextToFramePadding();
                ImGui::text("$(globe) Host:");

                ImGui::sameLine(0, 0);
                ImGui::dummy(ImVec2(labelWidth - ImGui::measureText("$(globe) Host:").x, 0));

                ImGui::sameLine();

                ImGui::setNextItemWidth(fieldWidth);
                ImGui::inputTextWithHint("##hostPopup", "host", host);

                ImGui::alignTextToFramePadding();
                ImGui::text("$(server) Port:");

                ImGui::sameLine(0, 0);
                ImGui::dummy(ImVec2(labelWidth - ImGui::measureText("$(server) Port:").x, 0));

                ImGui::sameLine();

                ImGui::setNextItemWidth(120);
                ImGui::inputTextWithHint(
                    "##portPopup",
                    "port",
                    portStr,
                    ImGui::InputTextFlags::CallbackAlways,
                    [](ImGuiInputTextCallbackData* data) -> int
                    {
                        for (int i = 0; i < data->BufTextLen; ++i)
                        {
                            if (data->Buf[i] < '0' || data->Buf[i] > '9')
                            {
                                data->DeleteChars(i, 1);
                                --i;
                            }
                        }

                        return 0;
                    });

                if (!portStr.isEmpty())
                {
                    try
                    {
                        if (auto v = StringUtilities::tryParseInt32(portStr))
                        {
                            port = *v;
                        }
                    }
                    catch (...)
                    {
                        port = 21;
                    }
                }

                ImGui::alignTextToFramePadding();
                ImGui::text("$(account) User:");

                ImGui::sameLine(0, 0);
                ImGui::dummy(ImVec2(labelWidth - ImGui::measureText("$(account) User:").x, 0));

                ImGui::sameLine();
                ImGui::setNextItemWidth(fieldWidth);
                ImGui::inputTextWithHint("##userPopup", "user", user);

                ImGui::alignTextToFramePadding();
                ImGui::text("$(lock) Password:");

                ImGui::sameLine(0, 0);
                ImGui::dummy(ImVec2(labelWidth - ImGui::measureText("$(lock) Password:").x, 0));

                ImGui::sameLine();
                ImGui::setNextItemWidth(fieldWidth);
                ImGui::inputTextWithHint("##passPopup", "password", pass, ImGui::InputTextFlags::Password);

                ImGui::separator();

                bool canQuickConnect = !host.isEmpty() && port > 0 && port <= 65535 && !isWorking && !connected;
                float const popupWidth = ImGui::GetWindowContentRegionMax().x - ImGui::GetWindowContentRegionMin().x;
                float const btnWidth = ImGui::measureText("Connect").x + ImGui::getStyle().FramePadding.x * 2.0f;
                float const btnPad = ImMax(0.0f, (popupWidth - btnWidth) * 0.5f);
                ImGui::dummy(ImVec2(btnPad, 0.0f));

                ImGui::sameLine(0, 0);

                if (!canQuickConnect)
                {
                    ImGui::beginDisabled();
                }

                if (ImGui::button("Connect"))
                {
                    startConnectAsync();
                    ImGui::CloseCurrentPopup();
                }

                if (!canQuickConnect)
                {
                    ImGui::endDisabled();
                }

                ImGui::endPopup();
            }

            ImGui::sameLine();

            if (!connected)
            {
                if (isWorking && currentOp == Operation::Connecting)
                {
                    ImGui::sameLine();

                    if (ImGui::button(Mosaic::UI::Codicon::Close + String(" Cancel")))
                    {
                        service.requestCancel();
                        joinWorker();
                        service.clearCancel();
                    }
                }
            }
            else
            {
                if (ImGui::button(Mosaic::UI::Codicon::DebugDisconnect + String(" Disconnect")) && !isWorking)
                {
                    startDisconnect();
                }

                if (isWorking)
                {
                    ImGui::sameLine();

                    if (ImGui::button(Mosaic::UI::Codicon::Close + String(" Cancel")))
                    {
                        service.requestCancel();
                        joinWorker();
                        service.clearCancel();
                    }
                }
            }

            {
                float const btnWidth = ImGui::measureText("👁 Views").x + ImGui::getStyle().FramePadding.x * 2.0f;
                float const avail = ImGui::getContentSize().x;
                ImGui::sameLine();
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, avail - btnWidth));

                renderLocalViewsButton();
            }

            if (refreshRequested && connected && !isWorking)
            {
                startListAsync(path);
            }
        }

        ImGui::endChild();
    }

    void FtpView::renderLogPanel()
    {
        auto logLines = service.copyLog();

        ImGui::beginChild("FtpLog", ImVec2(0, 0), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar);
        bool stickToBottom = ImGui::GetScrollY() >= (ImGui::GetScrollMaxY() - 2.0f);
        if (logSelected.getCount() != logLines.getCount())
        {
            logSelected.replaceAll(logLines.getCount(), false);
        }

        UI::withMonospaceFont(
            [&]()
            {
                for (size_t i = 0; i < logLines.getCount(); ++i)
                {
                    bool highlight = false;

                    if (logLines[i].findLast("5", 0) == 0)
                    {
                        highlight = true;
                    }

                    if (logLines[i].findLast("4", 0) == 0)
                    {
                        highlight = true;
                    }

                    if (highlight)
                    {
                        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(1, 0.3f, 0.3f, 1));
                    }

                    ImGui::pushID(static_cast<int>(i));
                    bool sel = (i < logSelected.getCount()) ? logSelected[i] : false;

                    if (ImGui::selectable(logLines[i], sel))
                    {
                        logSelected[i] = !sel;
                    }
                    ImGui::popID();

                    if (highlight)
                    {
                        ImGui::popStyleColor();
                    }
                }
            });

        if (ImGui::beginPopupContextWindow("FtpLogContext", ImGui::PopupFlags::MouseButtonRight))
        {
            if (ImGui::menuItem(Mosaic::UI::Codicon::Copy + String(" Copy Selected")))
            {
                String text;
                for (size_t i = 0; i < logLines.getCount(); ++i)
                {
                    if (i < logSelected.getCount() && logSelected[i])
                    {
                        text += logLines[i];
                        text += '\n';
                    }
                }

                if (!text.isEmpty())
                {
                    MOSAIC_WITH_SERVICE(SystemService, {
                        service->copyToClipboard(text);
                    });
                }
            }

            if (ImGui::menuItem(Mosaic::UI::Codicon::Copy + String(" Copy All")))
            {
                String text;
                for (auto const& ln : logLines)
                {
                    text += ln;
                    text += '\n';
                }

                MOSAIC_WITH_SERVICE(SystemService, {
                    service->copyToClipboard(text);
                });
            }

            if (ImGui::menuItem((Mosaic::UI::Codicon::Trashcan + String(" Clear"))))
            {
                service.clearLog();
                logSelected.removeAll();
            }
            ImGui::endPopup();
        }

        if (stickToBottom)
        {
            ImGui::SetScrollHereY(1.0f);
        }

        ImGui::endChild();
    }

    bool FtpView::refresh()
    {
        if (connected && !isWorking)
        {
            startListAsync(path);
            return true;
        }

        return false;
    }

    void FtpView::joinWorker()
    {
        if (worker.joinable())
        {
            isWorking = false;
            worker.join();
        }

        currentOp = Operation::None;
    }

    void FtpView::startConnectAsync()
    {
        joinWorker();
        isWorking = true;
        currentOp = Operation::Connecting;

        Mosaic::ExtensionSettings::set("last/host", host);
        Mosaic::ExtensionSettings::set("last/port", port);
        Mosaic::ExtensionSettings::set("last/user", user);
        Mosaic::ExtensionSettings::set("last/path", path);

        String h = host;
        int p = port;
        String u = user;
        String pw = pass;

        worker = std::thread(
            [this, h, p, u, pw]()
            {
                bool ok = service.connect(h, p);
                if (ok)
                {
                    if (!u.isEmpty())
                    {
                        loggedIn = service.login(u, pw);
                    }
                    else
                    {
                        loggedIn = service.login("anonymous", "anonymous@");
                    }
                }
                connected = ok;
                isWorking = false;
                currentOp = Operation::None;
                if (connected)
                {
                    if (auto* ns = tryGetService<Mosaic::NotificationService>())
                    {
                        ns->showTemporarySuccess(String("Connected to ") + h, 3);
                    }
                    pendingAutoList = true;
                    pendingListPath = "/";
                }
                else
                {
                    if (auto* ns = tryGetService<Mosaic::NotificationService>())
                    {
                        ns->showTemporaryError(String("Failed to connect to ") + h, 6);
                    }
                }
            });
    }

    void FtpView::startDisconnect()
    {
        joinWorker();

        isWorking = true;
        currentOp = Operation::None;
        worker = std::thread(
            [this]()
            {
                service.disconnect();
                connected = false;
                loggedIn = false;
                path = "/";
                {
                    std::lock_guard<std::mutex> lock(entriesMutex);
                    entries.removeAll();
                }
                isWorking = false;
                if (auto* ns = tryGetService<Mosaic::NotificationService>())
                {
                    ns->showTemporaryInfo("Disconnected from FTP", 3);
                }
            });
    }

    void FtpView::startListAsync(String const& p)
    {
        joinWorker();

        isWorking = true;
        currentOp = Operation::Listing;
        path = p;
        String listPath = p;

        worker = std::thread(
            [this, listPath]()
            {
                auto result = service.listEntries(listPath);
                {
                    std::lock_guard<std::mutex> lock(entriesMutex);
                    entries = std::move(result);
                }
                isWorking = false;
                currentOp = Operation::None;
            });
    }
}
