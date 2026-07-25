#include "Mosaic/Atlas/MainWindow.hpp"

#include "Mosaic/BuildInfo.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/ExternalLibraries.hpp"
#include "Mosaic/Network/HttpClient.hpp"
#include "Mosaic/Network/SmtpClient.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Services/HistoryService.hpp"
#include "Mosaic/Services/MarketplaceService.hpp"
#include "Mosaic/Services/SelectionService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Atlas/Application.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/UI/IWindowService.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/MenuRegistry.hpp"
#include "Mosaic/UI/MenuService.hpp"
#include "Mosaic/UI/ToolBarRegistry.hpp"
#include "Mosaic/UI/Utilities.hpp"

#include "Mosaic/Core/SortedMap.hpp"
#include <cstring>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace Mosaic::Atlas
{
    MainWindow::MainWindow()
    {
    }

    MainWindow::~MainWindow()
    {
#ifdef MOSAIC_DEBUG_TESTS
        if (testModule != nullptr)
        {
            testModule->finalize();
            testModule.reset();
        }

        testManager.reset();
#endif

        if (viewFocusedCallbackHandle != Mosaic::INVALID_CALLBACK_HANDLE)
        {
            if (auto* viewService = MOSAIC_SERVICE(Mosaic::UI::ViewService))
            {
                viewService->removeCallback(viewFocusedCallbackHandle);
            }
            viewFocusedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;
        }

        if (selectionChangedCallbackHandle != Mosaic::INVALID_CALLBACK_HANDLE)
        {
            if (auto* selection = MOSAIC_SERVICE(Mosaic::SelectionService))
            {
                selection->removeCallback(selectionChangedCallbackHandle);
            }
            selectionChangedCallbackHandle = Mosaic::INVALID_CALLBACK_HANDLE;
        }

        finalize();
    }

    bool MainWindow::onInitializing()
    {
        registerMenus();
        registerToolBars();

        return true;
    }

    bool MainWindow::onInitialized()
    {
#ifdef MOSAIC_DEBUG_TESTS
        testManager = std::make_unique<Tests::TestManager>();

        testManager->initialize(this, getNotificationPanel());

        testModule = std::make_unique<Tests::TestModule>(testManager.get());
        if (!testModule->initialize())
        {
            MOSAIC_LOG_ERROR("MainWindow", "Failed to initialize test module");
            testModule.reset();
        }
        else
        {
            MOSAIC_LOG_INFO("MainWindow", "Test module initialized successfully");
        }
#endif

        auto& viewService = Mosaic::getService<Mosaic::UI::ViewService>();

        viewFocusedCallbackHandle = viewService.onViewFocusedCallback(
            [this](String const& viewId)
            {
                auto* vs = MOSAIC_SERVICE(Mosaic::UI::ViewService);

                if (vs == nullptr)
                {
                    return;
                }

                auto* view = vs->getView(viewId);

                if (view == nullptr)
                {
                    if (focusedViewStatusItem)
                    {
                        focusedViewStatusItem->hide();
                    }

                    return;
                }

                if (!focusedViewStatusItem)
                {
                    if (auto* ws = MOSAIC_SERVICE(Mosaic::UI::IWindowService))
                    {
                        focusedViewStatusItem = ws->createStatusBarItem("focused_view", Mosaic::UI::StatusBarAlignment::Left, 10);
                    }
                }

                if (focusedViewStatusItem)
                {
                    focusedViewStatusItem->setText(view->getIcon().isEmpty() ? view->getTitle() : (view->getIcon() + String(" ") + view->getTitle()));
                    focusedViewStatusItem->setTooltip(view->getViewTypeId());
                    focusedViewStatusItem->show();
                }
            });

        if (auto* ws = MOSAIC_SERVICE(Mosaic::UI::IWindowService))
        {
            // Focused view item (higher priority so it appears first)
            focusedViewStatusItem = ws->createStatusBarItem("focused_view", Mosaic::UI::StatusBarAlignment::Left, 10);
            focusedViewStatusItem->setTooltip("Active view");
            focusedViewStatusItem->hide();

            // Selection count item (second)
            selectionStatusItem = ws->createStatusBarItem("selection_status", Mosaic::UI::StatusBarAlignment::Left, 5);
            selectionStatusItem->setTooltip("Current selection");
            selectionStatusItem->hide();
        }

        if (auto* selection = MOSAIC_SERVICE(Mosaic::SelectionService))
        {
            selectionChangedCallbackHandle = selection->onSelectionChanged(
                [this](Vector<Mosaic::SelectionItem> const& items)
                {
                    if (!selectionStatusItem)
                    {
                        return;
                    }

                    if (items.isEmpty())
                    {
                        selectionStatusItem->hide();
                        return;
                    }

                    selectionStatusItem->show();

                    if (items.getCount() == 1)
                    {
                        auto const& it = items.front();

                        if (it.typeId == Mosaic::getTypeId<Mosaic::Data::DataHandle>())
                        {
                            auto* dh = static_cast<Mosaic::Data::DataHandle const*>(it.payload);
                            String label = dh ? String("1 item") : String("1 item");
                            if (label.isEmpty())
                            {
                                label = "1 item";
                            }
                            selectionStatusItem->setText(label);
                        }
                        else
                        {
                            selectionStatusItem->setText("1 item");
                        }
                    }
                    else
                    {
                        selectionStatusItem->setText(StringUtilities::toString(items.getCount()) + " items");
                    }
                });
        }

        return true;
    }

    void MainWindow::onUpdate()
    {
#ifdef MOSAIC_DEBUG_TESTS
        if (testManager != nullptr)
        {
            testManager->update();
        }
#endif
    }

    void MainWindow::onRenderTitleBarLeft()
    {
        renderAppIcon();
    }

    void MainWindow::onRenderTitleBarRight()
    {
        static bool isLoggedIn = false;
        static bool signInRequested = false;
        static bool createRequested = false;
        static bool s_serverOnlineForUi = true;
        static bool s_hasServerHealth = false;
        static bool s_healthProbeInFlight = false;
        static std::future<Network::HttpResponse> s_healthFuture;
        bool& s_attemptedSignIn = attemptedSignIn;
        ImGui::sameLine();

        float const availableWidth = ImGui::getContentSize().x;
        float const navigationButtonWidth = ImGui::measureText(Mosaic::UI::Codicon::ArrowLeft).x + ImGui::getStyle().FramePadding.x * 2.0f;
        float const accountButtonWidth = ImGui::measureText(Mosaic::UI::Codicon::Account).x + ImGui::getStyle().FramePadding.x * 2.0f;
        float const settingsButtonWidth = ImGui::measureText(Mosaic::UI::Codicon::Gear).x + ImGui::getStyle().FramePadding.x * 2.0f;
        float const totalButtonsWidth = navigationButtonWidth * 2.0f + accountButtonWidth + settingsButtonWidth + ImGui::getStyle().ItemSpacing.x * 3.0f;

        if (availableWidth > totalButtonsWidth)
        {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + availableWidth - totalButtonsWidth);
        }

        Mosaic::UI::withToolBarButton("navigation.back");
        ImGui::sameLine();

        Mosaic::UI::withToolBarButton("navigation.forward");
        ImGui::sameLine();

        // Ensure account status item exists (right-aligned, before bell)
        if (!accountStatusItem)
        {
            if (auto* ws = MOSAIC_SERVICE(Mosaic::UI::IWindowService))
            {
                accountStatusItem = ws->createStatusBarItem("account_status", Mosaic::UI::StatusBarAlignment::Right, 100);
                accountStatusItem->setTooltip("Account connection status");
                accountStatusItem->hide();
            }
        }

        // Refresh login state from settings every frame
        {
            if (auto* settings = MOSAIC_SERVICE(SettingsService))
            {
                String key = settings->get<String>("account/userKey");
                isLoggedIn = !key.isEmpty();
                if (isLoggedIn)
                {
                    s_attemptedSignIn = true;
                }
            }
        }

        // Background session health checks (server offline or user invalid)
        {
            // Only perform health checks when signed in, or when the Account popup is open
            if (!isLoggedIn)
            {
                if (!ImGui::isPopupOpen("AccountMenu"))
                {
                    goto after_session_check;
                }
            }

            static double lastSessionCheck = 0.0;
            static int serverFailCount = 0;
            static bool sentOfflineNotice = false;
            static bool sentInvalidNotice = false;
            static String savedUserKey; // kept when server goes offline, for auto re-sign-in
            // Update shared server-online flag used elsewhere in this function

            double now = ImGui::GetTime();
            // Run health check periodically; always run account status ping if we have a userKey
            if (lastSessionCheck == 0.0 || (now - lastSessionCheck) >= 5.0)
            {
                lastSessionCheck = now;

                // Resolve base URL
                String base;
                if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                {
                    base = marketplace->getServerUrl();
                }
                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                {
                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        if (settings->contains("marketplace/serverUrl"))
                        {
                            base = settings->get<String>("marketplace/serverUrl");
                        }
                    }
                }
                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                {
                    base = "httpClient://127.0.0.1:8080";
                }

                // Helper to sign out and notify once
                auto signOutAndNotify = [&](const char* msg)
                {
                    if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                    {
                        marketplace->setAuthUserKey("");
                    }

                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        settings->reset("account/userKey");
                        settings->reset("account/username");
                        settings->reset("account/email");
                    }
                    isLoggedIn = false;

                    if (auto* notify = MOSAIC_SERVICE(NotificationService))
                    {
                        notify->showWarning(msg);
                    }
                };

                // Capture current key before any potential sign-out
                String currentUserKeyBeforeHealth;
                if (auto* settings = MOSAIC_SERVICE(SettingsService))
                {
                    currentUserKeyBeforeHealth = settings->get<String>("account/userKey");
                }

                Network::HttpClient httpClient;
                httpClient.setBaseUrl(base);

                // 1) Server health
                {
                    auto h = httpClient.getRequest("/api/v1/health", {}, true);
                    s_hasServerHealth = true;
                    bool const healthOk = h.isSuccess();

                    if (!healthOk)
                    {
                        serverFailCount++;
                    }
                    else
                    {
                        serverFailCount = 0;
                        sentOfflineNotice = false; // reset
                    }
                    s_serverOnlineForUi = (serverFailCount < 2);

                    if (serverFailCount >= 2 && !sentOfflineNotice)
                    {
                        sentOfflineNotice = true;
                        savedUserKey = currentUserKeyBeforeHealth;

                        if (!currentUserKeyBeforeHealth.isEmpty() || s_attemptedSignIn)
                        {
                            signOutAndNotify("Server offline. You have been signed out.");
                        }
                        else
                        {
                            if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                            {
                                marketplace->setAuthUserKey("");
                            }
                            if (auto* settings = MOSAIC_SERVICE(SettingsService))
                            {
                                settings->reset("account/userKey");
                                settings->reset("account/username");
                                settings->reset("account/email");
                            }
                            isLoggedIn = false;
                        }

                        goto after_session_check;
                    }
                    // If health failed (even once), skip account check this cycle to avoid false "account invalid"
                    if (!healthOk)
                    {
                        goto after_session_check;
                    }
                }

                // If server is healthy again and we have a preserved key but no active key, attempt auto sign-in
                if (!savedUserKey.isEmpty())
                {
                    String activeKey;

                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        activeKey = settings->get<String>("account/userKey");
                    }

                    if (activeKey.isEmpty())
                    {
                        Network::HttpClient acct;
                        acct.setBaseUrl(base);
                        acct.setDefaultHeader("X-User-Key", savedUserKey);
                        auto rr = acct.getRequest("/api/v1/account");
                        if (rr.isSuccess())
                        {
                            try
                            {
                                String name;
                                String email;
                                if (rr.isJson())
                                {
                                    auto jj = nlohmann::json::parse(String(rr.body));
                                    if (jj.contains("data"))
                                    {
                                        auto d = jj["data"];
                                        if (d.is_string())
                                            d = nlohmann::json::parse(d.get<String>());
                                        name = d.value("username", String());
                                        email = d.value("email", String());
                                    }
                                }
                                if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                                {
                                    marketplace->setAuthUserKey(savedUserKey);
                                }
                                if (auto* settings = MOSAIC_SERVICE(SettingsService))
                                {
                                    settings->set("account/userKey", savedUserKey);
                                    settings->set("account/username", name);
                                    settings->set("account/email", email);
                                }
                                isLoggedIn = true;
                                savedUserKey.removeAll();
                                if (auto* notify = MOSAIC_SERVICE(NotificationService))
                                {
                                    notify->showSuccess("Reconnected. Signed back in.");
                                }
                            }
                            catch (...)
                            {
                            }
                        }
                    }
                }

                // 2) Account validity (ping when a userKey exists, even if UI state hasn't reflected it yet)
                String userKey;
                if (auto* settings = MOSAIC_SERVICE(SettingsService))
                {
                    userKey = settings->get<String>("account/userKey");
                }
                if (!userKey.isEmpty())
                {
                    // Use a dedicated HttpClient to add header
                    Network::HttpClient acct;
                    acct.setBaseUrl(base);
                    acct.setDefaultHeader("X-User-Key", userKey);
                    auto r = acct.getRequest("/api/v1/account");

                    if (!r.isSuccess())
                    {
                        if (!sentInvalidNotice)
                        {
                            sentInvalidNotice = true;
                            signOutAndNotify("Account is no longer valid. You have been signed out.");
                        }
                    }
                    else
                    {
                        sentInvalidNotice = false; // reset when OK
                        try
                        {
                            if (r.isJson())
                            {
                                auto j = nlohmann::json::parse(String(r.body));
                                if (j.contains("data"))
                                {
                                    auto d = j["data"];
                                    if (d.is_string())
                                        d = nlohmann::json::parse(d.get<String>());
                                    String name = d.value("username", String());
                                    String email = d.value("email", String());
                                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                                    {
                                        settings->set("account/username", name);
                                        settings->set("account/email", email);
                                    }
                                }
                            }
                        }
                        catch (...)
                        {
                        }
                    }
                }
            }
        }

    after_session_check:

        // Update account status item (username + connected/disconnected) before notification bell
        if (accountStatusItem)
        {
            String name;
            if (auto* settings = MOSAIC_SERVICE(SettingsService))
            {
                name = settings->get<String>("account/username");
                if (name.isEmpty())
                {
                    name = settings->get<String>("account/email");
                }
            }

            if (isLoggedIn && s_serverOnlineForUi)
            {
                String text = String("🟢 ") + (name.isEmpty() ? String("Connected") : name);
                accountStatusItem->setText(text);
                accountStatusItem->show();
            }
            else if (s_attemptedSignIn)
            {
                String text = String("🔴 ") + (name.isEmpty() ? String("Disconnected") : name);
                accountStatusItem->setText(text);
                accountStatusItem->show();
            }
            else
            {
                accountStatusItem->hide();
            }
        }

        Mosaic::UI::withToolBarButton(
            [&]()
            {
                if (ImGui::button(Mosaic::UI::Codicon::Account))
                {
                    // Refresh state immediately before opening
                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        if (settings->contains("account/userKey"))
                        {
                            String key = settings->get<String>("account/userKey");
                            isLoggedIn = !key.isEmpty();
                        }
                    }

                    ImGui::openPopup("AccountMenu");
                }
            });

        ImVec2 const accountBtnMin = ImGui::GetItemRectMin();
        ImVec2 const accountBtnMax = ImGui::GetItemRectMax();

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltip("Account");
        }

        if (ImGui::isPopupOpen("AccountMenu"))
        {
            ImGui::setNextWindowPos(ImVec2(accountBtnMin.x, accountBtnMax.y), ImGui::Cond::Appearing);
        }

        if (ImGui::beginPopup("AccountMenu", ImGui::WindowFlags::NoTitleBar | ImGui::WindowFlags::NoResize | ImGui::WindowFlags::NoSavedSettings | ImGui::WindowFlags::NoMove))
        {
            String currentUserKey;
            String displayName;

            if (auto* settings = MOSAIC_SERVICE(SettingsService))
            {
                currentUserKey = settings->get<String>("account/userKey");
                String name = settings->get<String>("account/username");
                String email = settings->get<String>("account/email");

                isLoggedIn = !currentUserKey.isEmpty();
                displayName = !name.isEmpty() ? name : email;
            }

            if (!isLoggedIn && !s_hasServerHealth)
            {
                if (!s_healthProbeInFlight)
                {
                    String base;

                    if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                    {
                        base = marketplace->getServerUrl();
                    }

                    if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                    {
                        if (auto* settings = MOSAIC_SERVICE(SettingsService))
                        {
                            base = settings->get<String>("marketplace/serverUrl");
                        }
                    }

                    if (!base.isEmpty() && Network::UrlUtilities::isValid(base))
                    {
                        s_healthProbeInFlight = true;
                        Network::HttpClient httpClient;
                        httpClient.setBaseUrl(base);
                        httpClient.setDefaultTimeout(2);
                        s_healthFuture = httpClient.getAsyncRequest("/api/v1/health", {}, true);
                    }
                }
            }

            // Complete async health probe if any
            if (!isLoggedIn && s_healthProbeInFlight)
            {
                using namespace std::chrono_literals;
                if (s_healthFuture.valid())
                {
                    auto status = s_healthFuture.wait_for(0ms);

                    if (status == std::future_status::ready)
                    {
                        auto h = s_healthFuture.get();
                        s_hasServerHealth = true;
                        s_serverOnlineForUi = h.isSuccess();
                        s_healthProbeInFlight = false;
                    }
                }
            }

            if (isLoggedIn)
            {
                auto header = displayName.isEmpty() ? currentUserKey : displayName;
                ImGui::textColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), header);
                ImGui::separator();
            }

            if (!isLoggedIn)
            {
                bool enableSignIn = s_hasServerHealth && s_serverOnlineForUi;
                if (!enableSignIn)
                {
                    ImGui::beginDisabled();
                }

                if (ImGui::menuItem("$(sign-in) Sign In..."))
                {
                    signInRequested = true;
                    s_attemptedSignIn = true;
                }

                if (!enableSignIn)
                {
                    ImGui::endDisabled();
                }

                ImGui::separator();

                if (ImGui::menuItem("$(account) Create Account..."))
                {
                    createRequested = true;
                }
            }
            else
            {
                if (ImGui::menuItem("$(sign-out) Sign Out"))
                {
                    if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                    {
                        marketplace->setAuthUserKey("");
                    }

                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        settings->reset("account/userKey");
                        settings->reset("account/username");
                        settings->reset("account/email");
                    }
                    isLoggedIn = false;
                }

                ImGui::separator();

                if (ImGui::menuItem("$(account) My Account $(link-external)"))
                {
                    if (auto* sys = MOSAIC_SERVICE(SystemService))
                    {
                        String base;
                        if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                        {
                            base = marketplace->getServerUrl();
                        }

                        if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                        {
                            if (auto* settings = MOSAIC_SERVICE(SettingsService))
                            {
                                if (settings->contains("marketplace/serverUrl"))
                                {
                                    base = settings->get<String>("marketplace/serverUrl");
                                }
                            }
                        }

                        if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                        {
                            base = "httpClient://127.0.0.1:8080";
                        }

                        sys->openUrl(base + "/browser/account");
                    }
                }
            }

            ImGui::endPopup();
        }

        // Open modals after menu closed to avoid conflicts
        if (signInRequested)
        {
            ImGui::openPopup("Sign In");
            signInRequested = false;
        }

        if (createRequested)
        {
            ImGui::openPopup("Create Account");
            createRequested = false;
        }

        ImGui::sameLine();

        Mosaic::UI::withToolBarButton("views.tool.settings");

        // Sign In Dialog (email + password)
        if (ImGui::beginPopupModal("Sign In", nullptr, ImGui::WindowFlags::AlwaysAutoResize))
        {
            static String emailBuf;
            static String passwordBuf;
            static String signInError;

            ImGui::textFormat("{} Sign In", Mosaic::UI::Codicon::Account);
            ImGui::separator();

            ImGui::textFormat("{} Email", Mosaic::UI::Codicon::Mail);
            ImGui::inputText("##signin_email", emailBuf);

            ImGui::textFormat("{} Password", Mosaic::UI::Codicon::Lock);
            ImGui::inputText("##signin_password", passwordBuf, ImGui::InputTextFlags::Password);

            bool canSignIn = (!emailBuf.isEmpty() && emailBuf.contains('@') && passwordBuf.getCount() >= 6);

            if (!signInError.isEmpty())
            {
                ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), signInError);
            }

            if (!canSignIn)
            {
                ImGui::beginDisabled();
            }

            if (ImGui::button("Sign In", ImVec2(100, 0)))
            {
                signInError.removeAll();
                String base;

                if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                {
                    base = marketplace->getServerUrl();
                }

                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                {
                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        if (settings->contains("marketplace/serverUrl"))
                        {
                            base = settings->get<String>("marketplace/serverUrl");
                        }
                    }
                }

                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                {
                    base = "httpClient://127.0.0.1:8080";
                }

                Network::HttpClient httpClient;
                httpClient.setBaseUrl(base);
                nlohmann::json body;
                body["email"] = String(emailBuf);
                body["password"] = String(passwordBuf);
                auto resp = httpClient.postRequest("/api/v1/account/login", body.dump(), "application/json");

                if (resp.isSuccess() && resp.isJson())
                {
                    try
                    {
                        auto json = nlohmann::json::parse(String(resp.body));
                        String userKey;
                        String username;
                        String email;

                        if (json.contains("data"))
                        {
                            auto data = json["data"];

                            if (data.is_string())
                            {
                                data = nlohmann::json::parse(data.get<String>());
                            }

                            userKey = data.value("userKey", String());
                            username = data.value("username", String());
                            email = data.value("email", String());
                        }

                        if (!userKey.isEmpty())
                        {
                            if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                            {
                                marketplace->setAuthUserKey(userKey);
                            }

                            if (auto* settings = MOSAIC_SERVICE(SettingsService))
                            {
                                settings->set("account/userKey", userKey);
                                settings->set("account/username", username);
                                settings->set("account/email", email);
                            }

                            isLoggedIn = true;
                            s_attemptedSignIn = true;
                            ImGui::CloseCurrentPopup();

                            if (auto* notify = MOSAIC_SERVICE(NotificationService))
                            {
                                notify->showSuccess("Signed in");
                            }
                        }
                        else
                        {
                            signInError = "Invalid server response";

                            if (auto* notify = MOSAIC_SERVICE(NotificationService))
                            {
                                notify->showError("Sign in failed");
                            }
                        }
                    }
                    catch (...)
                    {
                        signInError = "Invalid server response";

                        if (auto* notify = MOSAIC_SERVICE(NotificationService))
                        {
                            notify->showError("Sign in failed");
                        }
                    }
                }
                else
                {
                    signInError = resp.error.isEmpty() ? String("Failed to sign in") : resp.error;

                    if (auto* notify = MOSAIC_SERVICE(NotificationService))
                    {
                        notify->showError("Sign in failed");
                    }
                }
            }

            if (!canSignIn)
            {
                ImGui::endDisabled();
            }

            ImGui::sameLine();

            if (ImGui::button("Cancel", ImVec2(100, 0)))
            {
                signInError.removeAll();

                ImGui::closeCurrentPopup();
            }

            ImGui::endPopup();
        }

        if (ImGui::beginPopupModal("Create Account", nullptr, ImGui::WindowFlags::AlwaysAutoResize))
        {
            static String usernameBuf;
            static String emailBuf;
            static String passwordBuf;
            static bool verificationSent = false;
            static bool verified = false;
            static String createError;
            static String verifyToken;
            static double lastPollTime = 0.0;
            static bool creatingAccount = false;

            struct RegisterResult
            {
                bool hasValue = false;
                bool ok = false;
                String body;
                String error;
                int status = 0;
            };
            static RegisterResult registerResult;

            ImGui::textFormat("{} Create Account", Mosaic::UI::Codicon::Account);
            ImGui::separator();

            ImGui::textFormat("{} Username", Mosaic::UI::Codicon::Person);
            ImGui::inputText("##create_username", usernameBuf);

            ImGui::textFormat("{} Email", Mosaic::UI::Codicon::Mail);
            ImGui::inputText("##create_email", emailBuf);

            ImGui::textFormat("{} Password", Mosaic::UI::Codicon::Lock);
            ImGui::inputText("##create_password", passwordBuf, ImGui::InputTextFlags::Password);

            auto isValidUsername = [](StringView u)
            {
                size_t n = u.getCount();
                if (n < 2)
                {
                    return false;
                }

                for (size_t i = 0; i < n; ++i)
                {
                    char c = u[i];

                    if (!(std::isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.'))
                    {
                        return false;
                    }
                }
                return true;
            };

            auto isValidEmail = [](StringView e)
            {
                return e.contains('@') && e.contains('.');
            };

            const size_t usernameLen = usernameBuf.getCount();
            const size_t emailLen = emailBuf.getCount();
            const size_t passwordLen = passwordBuf.getCount();
            const bool usernameOk = isValidUsername(usernameBuf);
            const bool emailOk = isValidEmail(emailBuf);
            const bool passwordOk = passwordLen >= 8;
            bool valid = usernameOk && emailOk && passwordOk;

            if (!createError.isEmpty())
            {
                ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), createError);
            }

            // Live validation warning when inputs are invalid, but only if the field is non-empty
            if (!valid)
            {
                const char* warn = nullptr;

                if (!usernameOk && usernameLen > 0)
                {
                    warn = "Username: 2+ chars; letters, digits, _, -, . only";
                }
                else if (!emailOk && emailLen > 0)
                {
                    warn = "Enter a valid email address";
                }
                else if (!passwordOk && passwordLen > 0)
                {
                    warn = "Password must be at least 8 characters";
                }

                if (warn)
                {
                    ImGui::textColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), warn);
                }
            }

            if (!verificationSent)
            {
                if (!valid)
                {
                    ImGui::beginDisabled();
                }

                bool disableCreate = creatingAccount || !valid;

                if (disableCreate && valid)
                {
                    ImGui::beginDisabled();
                }

                if (ImGui::button("Create Account", ImVec2(140, 0)))
                {
                    createError.removeAll();
                    creatingAccount = true;

                    String host = "127.0.0.1";
                    int port = 1025;

                    bool useSSL = false;
                    String user = "";
                    String pass = "";
                    String from = "no-reply@mosaic.local";

                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                    {
                        settings->registerSetting("account/smtp/host", host);
                        settings->registerSetting("account/smtp/port", port);
                        settings->registerSetting("account/smtp/ssl", useSSL);
                        settings->registerSetting("account/smtp/username", user);
                        settings->registerSetting("account/smtp/password", pass);
                        settings->registerSetting("account/smtp/from", from);

                        host = settings->get<String>("account/smtp/host");
                        port = settings->get<int>("account/smtp/port");
                        useSSL = settings->get<bool>("account/smtp/ssl");
                        user = settings->get<String>("account/smtp/username");
                        pass = settings->get<String>("account/smtp/password");
                        from = settings->get<String>("account/smtp/from");
                    }

                    // Call server register endpoint; server sends verification email
                    if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                    {
                        String base = marketplace->getServerUrl();

                        if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                        {
                            if (auto* settings = MOSAIC_SERVICE(SettingsService))
                            {
                                if (settings->contains("marketplace/serverUrl"))
                                {
                                    base = settings->get<String>("marketplace/serverUrl");
                                }
                            }
                        }

                        if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                        {
                            base = "httpClient://127.0.0.1:8080";
                        }

                        MOSAIC_LOG_INFO("Account", "Register using server base URL: '{}'", base);

                        Network::HttpClient httpClient;
                        httpClient.setBaseUrl(base);

                        nlohmann::json reg;
                        reg["username"] = String(usernameBuf);
                        reg["email"] = String(emailBuf);
                        reg["password"] = String(passwordBuf);

                        std::thread(
                            [base, regJson = reg.dump()]()
                            {
                                Network::HttpClient httpBg;
                                httpBg.setBaseUrl(base);
                                auto resp = httpBg.postRequest("/api/v1/account/register", regJson, "application/json");
                                registerResult.ok = resp.isSuccess() && resp.isJson();
                                registerResult.body = String(resp.body);
                                registerResult.error = resp.error;
                                registerResult.status = resp.statusCode;
                                registerResult.hasValue = true;
                            })
                            .detach();
                    }
                }

                if (disableCreate && valid)
                {
                    ImGui::endDisabled();
                }

                if (creatingAccount)
                {
                    ImGui::sameLine();

                    ImGui::text("Creating your account...");

                    if (registerResult.hasValue)
                    {
                        if (registerResult.ok)
                        {
                            try
                            {
                                auto json = nlohmann::json::parse(registerResult.body);

                                if (json.contains("data"))
                                {
                                    auto data = json["data"];
                                    if (data.is_string())
                                    {
                                        data = nlohmann::json::parse(data.get<String>());
                                    }

                                    verifyToken = data.value("token", "");
                                }
                            }
                            catch (...)
                            {
                                verifyToken.removeAll();
                            }

                            verificationSent = true;
                            verified = false;
                            lastPollTime = 0.0;
                        }
                        else
                        {
                            MOSAIC_LOG_ERROR("Account", "Register request failed: status={} error='{}'", registerResult.status, registerResult.error);

                            try
                            {
                                auto j = nlohmann::json::parse(registerResult.body);

                                if (j.contains("message") && j["message"].is_string())
                                {
                                    createError = j["message"].get<String>();
                                }
                                else
                                {
                                    createError = registerResult.error.isEmpty() ? String("Failed to contact server") : registerResult.error;
                                }
                            }
                            catch (...)
                            {
                                createError = registerResult.error.isEmpty() ? String("Failed to contact server") : registerResult.error;
                            }
                        }

                        creatingAccount = false;
                        registerResult = RegisterResult{};
                    }
                }

                if (!valid)
                {
                    ImGui::endDisabled();
                }

                ImGui::sameLine();

                if (ImGui::button("Cancel", ImVec2(100, 0)))
                {
                    verificationSent = false;
                    verified = false;

                    ImGui::closeCurrentPopup();
                }
            }
            else
            {
                if (!verified)
                {
                    ImGui::textColored(ImVec4(1, 1, 0, 1), "Verification email sent. Waiting for confirmation...");

                    if (!verifyToken.isEmpty())
                    {
                        double now = ImGui::GetTime();

                        if (lastPollTime == 0.0 || (now - lastPollTime) >= 2.0)
                        {
                            lastPollTime = now;

                            if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                            {
                                String base = marketplace->getServerUrl();

                                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                                {
                                    if (auto* settings = MOSAIC_SERVICE(SettingsService))
                                    {
                                        if (settings->contains("marketplace/serverUrl"))
                                        {
                                            base = settings->get<String>("marketplace/serverUrl");
                                        }
                                    }
                                }

                                if (base.isEmpty() || !Network::UrlUtilities::isValid(base))
                                {
                                    base = "httpClient://127.0.0.1:8080";
                                }

                                Network::HttpClient httpClient;
                                httpClient.setBaseUrl(base);
                                Mosaic::SortedMap<Mosaic::String, Mosaic::String> params;
                                params["token"] = verifyToken;
                                auto vresp = httpClient.getRequest("/api/v1/account/verify/status", params);

                                if (vresp.isSuccess() && vresp.isJson())
                                {
                                    try
                                    {
                                        auto json = nlohmann::json::parse(String(vresp.body));

                                        if (json.contains("data"))
                                        {
                                            auto data = json["data"];

                                            if (data.is_string())
                                            {
                                                data = nlohmann::json::parse(data.get<String>());
                                            }

                                            if (data.value("verified", false))
                                            {
                                                verified = true;
                                            }
                                        }
                                    }
                                    catch (...)
                                    {
                                    }
                                }
                            }
                        }
                    }

                    if (ImGui::button("Cancel", ImVec2(100, 0)))
                    {
                        verificationSent = false;
                        verified = false;
                        verifyToken.removeAll();

                        ImGui::closeCurrentPopup();
                    }
                }
                else
                {
                    ImGui::textColored(ImVec4(0.4f, 1, 0.4f, 1), "Verification complete");

                    if (ImGui::button("Close", ImVec2(100, 0)))
                    {
                        // Create a user key and persist, then mark logged in
                        String userKey = String(emailBuf);

                        if (auto* marketplace = tryGetService<Mosaic::MarketplaceService>())
                        {
                            marketplace->setAuthUserKey(userKey);
                        }

                        if (auto* settings = MOSAIC_SERVICE(SettingsService))
                        {
                            settings->registerSetting("account/userKey", userKey);
                            settings->set("account/userKey", userKey);
                        }

                        isLoggedIn = true;
                        verificationSent = false;
                        verified = false;
                        verifyToken.removeAll();

                        ImGui::closeCurrentPopup();
                    }
                }
            }

            ImGui::endPopup();
        }
    }

    void MainWindow::registerMenus()
    {
        auto menuService = Mosaic::tryGetService<UI::MenuService>();
        if (menuService == nullptr)
        {
            return;
        }

        auto registry = menuService->getRegistry();

        registry->registerMenu({
            .id = "file",
            .title = "File",
            .icon = "📁",
        });
        auto fileMenu = registry->forMenu("file");
        fileMenu.addCommand("file.openFileDialog", "file");
        fileMenu.addCommand("file.openFolderDialog", "file");
        fileMenu.addCommand("file.openLocationDialog", "file");
        {
            UI::MenuItem recent;
            recent.type = UI::MenuItemType::Custom;
            recent.id = "file.openRecent";
            recent.group = "file";
            recent.customRenderer = []()
            {
                auto* commandService = MOSAIC_SERVICE(CommandService);
                auto* historyService = MOSAIC_SERVICE(HistoryService);
                auto* viewService = MOSAIC_SERVICE(UI::ViewService);

                if (commandService == nullptr || historyService == nullptr)
                {
                    return;
                }

                if (ImGui::beginMenu("Open Recent"))
                {
                    auto const& entries = historyService->getEntries();
                    if (entries.isEmpty())
                    {
                        ImGui::menuItem("No recent items", "", false, false);
                    }
                    else
                    {
                        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
                        {
                            if (it->location.kind != Data::ResourceKind::File)
                            {
                                continue;
                            }

                            auto const& fileLocation = std::get<Data::FileLocation>(it->location.value);
                            String const& path = fileLocation.absolutePath;

                            if (path.isEmpty())
                            {
                                continue;
                            }

                            bool const isFolder = FileUtilities::isDirectory(path);
                            String const name = Path(path).filename();
                            String icon = isFolder ? String("📁") : String("📄");
                            if (!isFolder && viewService != nullptr && !it->documentViewId.isEmpty())
                            {
                                auto const& registry = viewService->getRegistry();
                                if (auto* info = registry.getDocumentView(it->documentViewId))
                                {
                                    if (!info->icon.isEmpty())
                                    {
                                        icon = info->icon;
                                    }
                                }
                            }
                            String const label = icon + String(" ") + (name.isEmpty() ? path : name);
                            if (ImGui::menuItem(label))
                            {
                                if (isFolder)
                                {
                                    commandService->executeCommand("folder.open", {path});
                                }
                                else
                                {
                                    if (!it->documentViewId.isEmpty())
                                    {
                                        commandService->executeCommand("file.openWith", {path, it->documentViewId});
                                    }
                                    else
                                    {
                                        // If entry looks like a URL, route to openLocation
                                        if (path.startsWith("httpClient://") || path.startsWith("https://"))
                                        {
                                            commandService->executeCommand("file.openLocation", {path});
                                        }
                                        else
                                        {
                                            commandService->executeCommand("file.open", {path});
                                        }
                                    }
                                }
                            }
                        }
                        ImGui::separator();

                        if (ImGui::menuItem("Clear Recently Opened..."))
                        {
                            if (commandService)
                            {
                                commandService->executeCommand("file.clearRecent");
                            }
                        }
                    }
                    ImGui::endMenu();
                }
            };
            registry->addMenuItem("file", recent);
        }
        fileMenu.addCommand("application.exit");

        registry->registerMenu({
            .id = "edit",
            .title = "Edit",
            .icon = "✏️",
        });
        auto editMenu = registry->forMenu("edit");
        editMenu.addCommand("edit.copy");
        editMenu.addCommand("edit.paste");

        registry->registerMenu({
            .id = "go",
            .title = "Go",
            .icon = "🚀",
        });
        auto goMenu = registry->forMenu("go");
        goMenu.addCommand("navigation.back", "navigation");
        goMenu.addCommand("navigation.forward", "navigation");

        Mosaic::UI::Menu viewMenu{
            .id = "view",
            .title = "View",
            .icon = "👁️",
            .items = {},
            .visibleWhen = nullptr,
            .sortItemsAlphabetically = true,
            .emptyMessage = "No views available",
        };
        registry->registerMenu(viewMenu);
        auto view = registry->forMenu("view");

        view.addCommand("view.refresh", "refresh");

        Mosaic::UI::Menu windowsMenu{
            .id = "windows",
            .title = "Windows",
            .icon = "🪟",
            .items = {},
            .visibleWhen = nullptr,
            .sortItemsAlphabetically = true,
            .emptyMessage = "No windows open",
        };
        registry->registerMenu(windowsMenu);

        Mosaic::UI::Menu layoutMenu{
            .id = "layout",
            .title = "Layout",
            .icon = "📐",
            .items = {},
            .visibleWhen = nullptr,
            .emptyMessage = "No layout commands available",
        };
        registry->registerMenu(layoutMenu);
        auto layout = registry->forMenu("layout");
        layout.addCommand("view.close.current", "close");
        layout.addCommand("view.close.all", "close");
        layout.addCommand("layout.close.document", "close");
        layout.addCommand("layout.close.all.documents", "close");
        layout.addCommand("view.fullscreen.enter", "window");
        layout.addCommand("view.fullscreen.exit", "window");
        layout.addSeparator();
        layout.addCommand("view.zen.group.enter", "window");
        layout.addCommand("view.zen.group.exit", "window");
        layout.addCommand("layout.manage", "user");
        layout.addCommand("layout.save", "user");
        layout.addCommand("layout.reset", "user");

        registry->registerMenu({
            .id = "help",
            .title = "Help",
            .icon = "❓",
        });
        auto help = registry->forMenu("help");
        help.addCommand("application.keybindings");
        help.addSeparator();
        help.addCommand("application.about");
    }

    void MainWindow::registerToolBars()
    {
        auto toolBarService = Mosaic::tryGetService<UI::ToolBarService>();
        if (toolBarService == nullptr)
        {
            return;
        }

        auto registry = toolBarService->getRegistry();

        if (!registry->hasToolBar("main"))
        {
            UI::ToolBar mainBar;
            mainBar.id = "main";
            mainBar.title = "Main";
            mainBar.area = "main"; // used by service if rendering by area
            mainBar.priority = 0;

            // Left group: navigation
            UI::ToolBarItem back{};
            back.type = UI::ToolBarItemType::Command;
            back.id = "nav.back";
            back.commandId = "navigation.back";
            back.group = "nav";
            back.size = UI::ToolBarItemSize::Small;
            mainBar.items.append(back);

            UI::ToolBarItem forward{};

            forward.type = UI::ToolBarItemType::Command;
            forward.id = "nav.forward";
            forward.commandId = "navigation.forward";
            forward.group = "nav";
            forward.size = UI::ToolBarItemSize::Small;
            mainBar.items.append(forward);

            // Spacer pushes trailing items to the right
            UI::ToolBarItem spacer{};
            spacer.type = UI::ToolBarItemType::Spacer;
            spacer.id = "spacer.main";
            mainBar.items.append(spacer);

            // Right group: settings
            UI::ToolBarItem settings{};
            settings.type = UI::ToolBarItemType::Command;
            settings.id = "settings";
            settings.commandId = "views.tool.settings";
            settings.group = "sys";
            settings.size = UI::ToolBarItemSize::Small;
            mainBar.items.append(settings);

            registry->registerToolBar(mainBar);
        }
    }

    BuildInfoData MainWindow::getBuildInfo() const
    {
        return BuildInfoData{
            .version = BuildInfo::getVersionString(),
            .buildTimestamp = BuildInfo::BuildTimestamp,
            .buildYear = BuildInfo::BuildYear,
            .gitHash = BuildInfo::GitHash,
            .gitBranch = BuildInfo::GitBranch,
            .gitTag = BuildInfo::GitTag,
        };
    }

    ExternalLibrariesData MainWindow::getExternalLibrariesData() const
    {
        ExternalLibrariesData data;
        data.count = std::min(ExternalLibraries::getCount(), data.libraries.getCount());

        for (size_t i = 0; i < data.count; ++i)
        {
            auto const& lib = ExternalLibraries::getLibrary(i);
            data.libraries[i] = ExternalLibraryEntry{
                .name = lib.name,
                .description = lib.description,
            };
        }

        return data;
    }
}
