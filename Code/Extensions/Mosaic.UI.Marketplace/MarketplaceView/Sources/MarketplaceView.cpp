#include "MarketplaceView.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/SortedSet.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/UI/DropdownSearchBox.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/SearchBox.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include <chrono>
#include <future>

#include <nlohmann/json.hpp>
#include <stb_image.h>

namespace Mosaic
{
    MarketplaceView::MarketplaceView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
        , loadingSpinner(SpinnerStyle::RotatingDots)
        , isLoadingExtensions(false)
        , isLoadingCategories(false)
        , isServerConnected(false)
    {
        connectionStatus = "Not connected";
    }

    MarketplaceView::~MarketplaceView()
    {
        if (loadingThread.joinable())
        {
            loadingThread.join();
        }
    }

    bool MarketplaceView::initialize()
    {
        MOSAIC_LOG_INFO("MarketplaceView", "Initializing MarketplaceView");

        // Get services from ServiceContainer
        marketplaceService = tryGetService<MarketplaceService>();
        if (!marketplaceService)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Failed to retrieve MarketplaceService");
            return false;
        }

        extensionService = tryGetService<ExtensionService>();
        if (!extensionService)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Failed to retrieve ExtensionService");
            return false;
        }

        settingsService = tryGetService<SettingsService>();
        if (settingsService == nullptr)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Failed to retrieve SettingsService");
            return false;
        }

        MOSAIC_LOG_INFO("MarketplaceView", "Retrieved services - MarketplaceService: {}, ExtensionService: {}, SettingsService: {}", (void*)marketplaceService, (void*)extensionService, (void*)settingsService);

        // Clear image cache on view creation to ensure fresh images
        if (marketplaceService)
        {
            marketplaceService->clearImageCache();
            MOSAIC_LOG_INFO("MarketplaceView", "Cleared image cache on view creation");
        }

        loadSettings();

        registerSearchBox(&searchBox);

        // Initialize image cache for attachments preview
        if (SystemService* systemService = MOSAIC_SERVICE(SystemService))
        {
            imageCache = std::make_unique<ImageCache>(systemService);
        }

        // Load server URL from MarketplaceService first
        if (marketplaceService)
        {
            serverUrl = marketplaceService->getServerUrl();
            MOSAIC_LOG_INFO("MarketplaceView", "Initial server URL from MarketplaceService: {}", serverUrl);
        }

        // Load server URL from settings if not already set
        if (settingsService && serverUrl.isEmpty())
        {
            serverUrl = ExtensionSettings::get<String>("marketplace/serverUrl");
            MOSAIC_LOG_INFO("MarketplaceView", "Loaded server URL from settings: {}", serverUrl);

            if (marketplaceService && !serverUrl.isEmpty())
            {
                marketplaceService->setServerUrl(serverUrl);
                MOSAIC_LOG_INFO("MarketplaceView", "Set server URL in MarketplaceService: {}", serverUrl);
            }
        }
        else
        {
            MOSAIC_LOG_INFO("MarketplaceView", "Server URL already set or no settings service: {}", serverUrl);
        }

        // Test connection if we have a server URL
        if (marketplaceService && !serverUrl.isEmpty())
        {
            MOSAIC_LOG_INFO("MarketplaceView", "Testing connection to server: {}", serverUrl);
            checkServerConnection();
        }
        else
        {
            MOSAIC_LOG_INFO("MarketplaceView", "Skipping connection test - MarketplaceService: {}, serverUrl: '{}', empty: {}", (void*)marketplaceService, serverUrl, serverUrl.isEmpty());

            // Set default server URL if empty
            if (marketplaceService && serverUrl.isEmpty())
            {
                serverUrl = "http://127.0.0.1:8080";
                marketplaceService->setServerUrl(serverUrl);
                MOSAIC_LOG_INFO("MarketplaceView", "Set default server URL: {}", serverUrl);
                checkServerConnection();
            }
        }

        MOSAIC_LOG_INFO("MarketplaceView", "MarketplaceView initialized successfully");

        // Subscribe to extension availability refreshes to keep marketplace view in sync
        if (extensionService)
        {
            availableRefreshedCallbackHandle = extensionService->addAvailableExtensionsRefreshedCallback([this]()
                                                                                                         {
                                                                                                             scheduleRefresh(true);
                                                                                                         });
        }
        return true;
    }

    void MarketplaceView::finalize()
    {
        if (extensionService && availableRefreshedCallbackHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService->removeAvailableExtensionsRefreshedCallback(availableRefreshedCallbackHandle);
            availableRefreshedCallbackHandle = INVALID_CALLBACK_HANDLE;
        }

        if (loadingThread.joinable())
        {
            loadingThread.join();
        }

        saveSettings();
    }

    bool MarketplaceView::refresh()
    {
        scheduleRefresh(true);
        refreshExtensions();
        refreshCategories();
        return true;
    }

    bool MarketplaceView::openContext(String const& context)
    {
        // Supported contexts:
        //  - "name:<extensionName>" (Mosaic extension name)
        //  - raw value treated as name
        if (context.startsWith("name:"))
        {
            pendingOpenByName = context.substring(5);
            scheduleRefresh(false);
            return true;
        }
        pendingOpenByName = context;
        scheduleRefresh(false);
        return true;
    }

    void MarketplaceView::renderToolBar()
    {
        if (UI::Toolbar::ToolbarScope toolbar{"MarketplaceToolBar"})
        {
            // Return button when in detail view
            if (currentView == MarketplaceViewMode::ExtensionDetail)
            {
                if (ImGui::button("$(arrow-left) Back to Extensions"))
                {
                    currentView = MarketplaceViewMode::ExtensionList;
                    selectedIndex = -1;

                    // Force refresh when returning to gallery to show updated ratings/downloads
                    extensionsNeedRefresh = true;
                }

                // Add some spacing and then the uninstall button
                if (selectedIndex >= 0 && selectedIndex < static_cast<int>(cachedExtensions.getCount()))
                {
                    const auto& extension = cachedExtensions[selectedIndex];

                    ImGui::sameLine();
                    ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
                    ImGui::sameLine();

                    // Toolbar actions reflect current operation state and update availability
                    bool isActive = activeInstalls.find(extension.id) != activeInstalls.end();

                    if (isActive)
                    {
                        if (ImGui::button("Cancel"))
                        {
                            cancelInstallation(extension.id);
                        }
                    }
                    else if (extension.isInstalled && extension.hasUpdate)
                    {
                        if (ImGui::button("Update"))
                        {
                            updateExtension(extension.id);
                        }
                        ImGui::sameLine();
                        if (ImGui::button("Uninstall"))
                        {
                            uninstallExtension(extension.id);
                        }
                    }
                    else if (extension.isInstalled)
                    {
                        if (ImGui::button("Uninstall"))
                        {
                            uninstallExtension(extension.id);
                        }
                    }
                    else
                    {
                        if (ImGui::button("Install"))
                        {
                            installExtension(extension.id);
                        }
                    }
                }

                return; // Don't show other toolbar items in detail view
            }

            // Direct ImGui layout: Refresh | Stretch UI::SearchBox | Right Controls

            // Left: Refresh button
            bool isLoading = isLoadingExtensions.load();
            if (isLoading)
            {
                ImGui::beginDisabled();
            }

            if (ImGui::button("🔄 Refresh"))
            {
                refresh();
            }

            if (isLoading)
            {
                ImGui::endDisabled();
            }

            ImGui::sameLine();
            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
            ImGui::sameLine();

            // Calculate right content width more precisely
            float rightContentWidth = 0;
            float spacing = ImGui::getStyle().ItemSpacing.x;

            // Separator before right content
            rightContentWidth += ImGui::GetFrameHeight() + spacing;

            // Author: Text + UI::DropdownSearchBox + Spacing
            rightContentWidth += ImGui::measureText("Author:").x + spacing + 160.0f + spacing;

            // Platform: Text + Dropdown + Spacing
            rightContentWidth += ImGui::measureText("Platform:").x + spacing + 120.0f + spacing;

            // Category: Text + Dropdown + Spacing
            rightContentWidth += ImGui::measureText("Category:").x + spacing + 120.0f + spacing;

            // Sort: Text + Dropdown + Spacing
            rightContentWidth += ImGui::measureText("Sort:").x + spacing + 150.0f + spacing;

            // Separator before buttons
            rightContentWidth += ImGui::GetFrameHeight() + spacing;

            // Publish button + Spacing
            rightContentWidth += ImGui::measureText("📦 Publish Extension...").x + ImGui::getStyle().FramePadding.x * 2 + spacing;

            // Settings button (no trailing spacing)
            rightContentWidth += ImGui::measureText("⚙️ Settings").x + ImGui::getStyle().FramePadding.x * 2;

            // Middle: Stretching UI::SearchBox
            float availableWidth = ImGui::getContentSize().x - rightContentWidth;
            if (availableWidth < 200.0f)
            {
                availableWidth = 200.0f;
            }

            if (searchBox.render("##MarketplaceSearch", searchText, "Search extensions...", availableWidth))
            {
                extensionsNeedRefresh = true;
            }

            ImGui::sameLine();

            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);

            ImGui::sameLine();

            // Author filter: UI::DropdownSearchBox aligned with label
            ImGui::alignTextToFramePadding();
            ImGui::text("Author:");

            ImGui::sameLine();

            {
                if (cachedAuthors.isEmpty())
                {
                    HashSet<String> authors;

                    for (auto const& ext : cachedExtensions)
                    {
                        if (!ext.author.isEmpty())
                        {
                            authors.insert(ext.author);
                        }
                    }

                    cachedAuthors.replaceAll(authors.begin(), authors.end());
                    std::sort(cachedAuthors.begin(), cachedAuthors.end());
                }

                static UI::DropdownSearchBox authorDropdown;
                auto provider = [this](String const& q) -> Vector<String>
                {
                    Vector<String> out;
                    String lowerQ = q;
                    std::transform(lowerQ.begin(), lowerQ.end(), lowerQ.begin(), ::tolower);

                    for (auto const& a : cachedAuthors)
                    {
                        if (lowerQ.isEmpty())
                        {
                            out.append(a);
                            continue;
                        }
                        String lowerA = a;
                        std::transform(lowerA.begin(), lowerA.end(), lowerA.begin(), ::tolower);
                        if (lowerA.findFirst(lowerQ) != String::InvalidIndex)
                        {
                            out.append(a);
                        }
                    }

                    return out;
                };

                String before = selectedAuthor;
                if (authorDropdown.render("##author", selectedAuthor, provider, selectedAuthor.isEmpty() ? "All authors" : selectedAuthor.asPointer(), 160.0f))
                {
                    extensionsNeedRefresh = true;
                }
                // Enable clear function already built into UI::DropdownSearchBox via empty selection on Enter
            }

            ImGui::sameLine();

            // Right: Filters and buttons
            // Platform filter dropdown
            ImGui::alignTextToFramePadding(); // Align text with frame elements
            ImGui::text("Platform:");

            ImGui::sameLine();

            ImGui::setNextItemWidth(120.0f);

            if (ImGui::beginCombo("##platform", selectedPlatform.isEmpty() ? "All" : selectedPlatform.asPointer()))
            {
                if (ImGui::selectable("All", selectedPlatform.isEmpty()))
                {
                    selectedPlatform.removeAll();
                    extensionsNeedRefresh = true;
                }

                const char* platforms[] = {"macOS", "Windows", "Linux"};

                for (int i = 0; i < 3; i++)
                {
                    ImGui::pushID(i);

                    bool isSelected = (selectedPlatform == platforms[i]);

                    if (ImGui::selectable(platforms[i], isSelected))
                    {
                        selectedPlatform = platforms[i];
                        extensionsNeedRefresh = true;
                    }

                    ImGui::popID();
                }

                ImGui::endCombo();
            }

            ImGui::sameLine();

            // Category filter dropdown
            ImGui::alignTextToFramePadding(); // Align text with frame elements
            ImGui::text("Category:");

            ImGui::sameLine();

            ImGui::setNextItemWidth(120.0f);

            if (ImGui::beginCombo("##category", selectedCategory.isEmpty() ? "All" : selectedCategory.asPointer()))
            {
                if (ImGui::selectable("All", selectedCategory.isEmpty()))
                {
                    selectedCategory.removeAll();
                    extensionsNeedRefresh = true;
                }

                for (size_t i = 0; i < cachedCategories.getCount(); ++i)
                {
                    ImGui::pushID(static_cast<int>(i));

                    bool isSelected = (selectedCategory == cachedCategories[i]);

                    if (ImGui::selectable(cachedCategories[i], isSelected))
                    {
                        selectedCategory = cachedCategories[i];
                        extensionsNeedRefresh = true;
                    }

                    ImGui::popID();
                }

                ImGui::endCombo();
            }

            ImGui::sameLine();

            // Sort dropdown
            ImGui::alignTextToFramePadding();
            ImGui::text("Sort:");
            ImGui::sameLine();
            ImGui::setNextItemWidth(150.0f);

            if (ImGui::beginCombo("##sort", getSortByName(currentSort)))
            {
                const char* sortOptions[] = {"Title", "Rating", "Installs", "Updated"};
                MarketplaceSortBy sortTypes[] = {MarketplaceSortBy::Name, MarketplaceSortBy::Rating, MarketplaceSortBy::Downloads, MarketplaceSortBy::Updated};

                for (int i = 0; i < 4; i++)
                {
                    ImGui::pushID(i);
                    bool isSelected = (currentSort == sortTypes[i]);

                    if (ImGui::selectable(sortOptions[i], isSelected))
                    {
                        currentSort = sortTypes[i];
                        extensionsNeedRefresh = true;
                    }
                    ImGui::popID();
                }
                ImGui::endCombo();
            }

            ImGui::sameLine();
            ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
            ImGui::sameLine();

            // Publish Extension button
            if (ImGui::button("📦 Publish Extension..."))
            {
                showPublishDialog = true;
                showCreateMarketplaceForm = true;
            }

            ImGui::sameLine();

            // Settings button
            if (ImGui::button("⚙️ Settings"))
            {
                MOSAIC_LOG_INFO("MarketplaceView", "Settings button clicked, opening marketplace settings");
                openMarketplaceSettings();
            }
        }
    }

    void MarketplaceView::renderContent()
    {
        // Handle pending deep-link selection once we have data
        if (!pendingOpenByName.isEmpty() && !cachedExtensions.isEmpty())
        {
            int found = -1;
            if (found < 0)
            {
                for (int i = 0; i < static_cast<int>(cachedExtensions.getCount()); ++i)
                {
                    if (cachedExtensions[i].name == pendingOpenByName)
                    {
                        found = i;
                        break;
                    }
                }
            }

            if (found >= 0)
            {
                selectedIndex = found;
                currentView = MarketplaceViewMode::ExtensionDetail;
                pendingOpenByName.removeAll();
            }
        }

        // Render publish dialog if active (modal)
        if (showPublishDialog)
        {
            renderPublishDialog();
        }

        // Check if extensions need refresh and refresh them
        if (extensionsNeedRefresh && marketplaceService)
        {
            try
            {
                // Fetch fresh data from server
                MarketplaceFilter filter;
                auto extensions = marketplaceService->getExtensions(filter);
                cachedExtensions = extensions;
                extensionsNeedRefresh = false;
                iconCacheDirty = true;
            }
            catch (const std::exception& e)
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Failed to refresh extensions: {}", e.what());
            }
        }

        // Check connection status periodically
        static float lastConnectionCheck = 0.0f;
        float currentTime = ImGui::GetTime();
        if (currentTime - lastConnectionCheck > 5.0f) // Check every 5 seconds
        {
            if (marketplaceService && !serverUrl.isEmpty())
            {
                bool currentlyConnected = isServerConnected.load();
                bool actuallyConnected = marketplaceService->isServerAvailable();
                if (currentlyConnected != actuallyConnected)
                {
                    isServerConnected.store(actuallyConnected);
                    connectionStatus = actuallyConnected ? "Connected to Mosaic Server" : "Server not responding";

                    if (actuallyConnected)
                    {
                        showNotification("Connected to marketplace server");
                        startBackgroundRefresh();
                    }
                    else
                    {
                        showNotification("Disconnected from marketplace server", true);
                    }
                }
            }
            lastConnectionCheck = currentTime;
        }

        if (!isConnectedToServer())
        {
            static bool loggedWelcomeScreen = false;
            if (!loggedWelcomeScreen)
            {
                MOSAIC_LOG_INFO("MarketplaceView", "Showing welcome screen (not connected to server)");
                loggedWelcomeScreen = true;
            }

            // Show connection prompt - centered without cursor position manipulation
            ImVec2 contentRegion = ImGui::getContentSize();

            // Use dummy spacing for vertical centering
            float contentHeight = 150.0f; // Approximate height of our content
            float verticalSpace = (contentRegion.y - contentHeight) * 0.4f;

            if (verticalSpace > 0)
            {
                ImGui::dummy(ImVec2(0, verticalSpace));
            }

            // Use centered text and buttons with safe ImGui methods
            ImGui::beginGroup();

            // Center the title text using Dummy + SameLine
            const char* titleText = "🏪 Welcome to Mosaic Marketplace";
            float titleWidth = ImGui::measureText(titleText).x;
            float availableWidth = ImGui::getContentSize().x;
            if (titleWidth < availableWidth)
            {
                float centerSpace = (availableWidth - titleWidth) * 0.5f;
                ImGui::dummy(ImVec2(centerSpace, 0));
                ImGui::sameLine();
            }
            ImGui::text(titleText);

            ImGui::spacing();

            // Center the description text using Dummy + SameLine
            const char* descText = "Connect to a marketplace server to browse and install extensions.";
            float descWidth = ImGui::measureText(descText).x;
            if (descWidth < availableWidth)
            {
                float centerSpace = (availableWidth - descWidth) * 0.5f;
                ImGui::dummy(ImVec2(centerSpace, 0));
                ImGui::sameLine();
            }
            ImGui::text(descText);

            ImGui::spacing();

            // Validate settings first - only reject empty or clearly invalid URLs
            bool hasValidSettings = !serverUrl.isEmpty() &&
                                    (serverUrl.startsWith("http://") || serverUrl.startsWith("https://"));
            String buttonText = hasValidSettings ? "Connect to Server" : "Configure Settings";

            if (!hasValidSettings)
            {
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(180, 90, 0, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(200, 100, 0, 255));
            }

            // Center the button using Dummy + SameLine
            float buttonWidth = 400.0f;
            if (buttonWidth < availableWidth)
            {
                float centerSpace = (availableWidth - buttonWidth) * 0.5f;
                ImGui::dummy(ImVec2(centerSpace, 0));
                ImGui::sameLine();
            }

            if (ImGui::button(buttonText, ImVec2(buttonWidth, 40)))
            {
                MOSAIC_LOG_INFO("MarketplaceView", "button clicked from welcome screen: {}", buttonText);
                if (hasValidSettings)
                {
                    // Try to connect
                    checkServerConnection();
                }
                else
                {
                    // Open settings
                    openMarketplaceSettings();
                }
            }

            if (!hasValidSettings)
            {
                ImGui::popStyleColor(2);
                ImGui::spacing();

                // Center the warning message
                String warningText = "⚠️  Server URL not configured properly";
                float textWidth = ImGui::measureText(warningText).x;
                float windowWidth = ImGui::getContentSize().x;
                if (textWidth < windowWidth)
                {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (windowWidth - textWidth) * 0.5f);
                }
                ImGui::textColored(ImVec4(1.0f, 0.8f, 0.3f, 1.0f), warningText);
            }
            else if (!connectionStatus.isEmpty() && connectionStatus != "Connected to Mosaic Server")
            {
                ImGui::spacing();

                // Center the connection status message
                String statusMessage = "❌ " + connectionStatus;
                float textWidth = ImGui::measureText(statusMessage).x;
                float windowWidth = ImGui::getContentSize().x;
                if (textWidth < windowWidth)
                {
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (windowWidth - textWidth) * 0.5f);
                }
                ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), statusMessage);
            }

            ImGui::endGroup();
            return;
        }

        if (isLoadingExtensions.load())
        {
            // Show loading state
            ImGui::separator();

            float windowWidth = ImGui::getContentSize().x;
            float centerX = windowWidth * 0.5f;

            loadingSpinner.update();

            ImVec2 spinnerPos(centerX - 8.0f, ImGui::GetCursorPosY() + 8.0f);
            loadingSpinner.render(spinnerPos, 8.0f);

            ImGui::SetCursorPosX(centerX - 75.0f);
            ImGui::text("Loading extensions...");
            return;
        }

        // Render based on current view mode
        switch (currentView)
        {
            case MarketplaceViewMode::ExtensionList:
                renderExtensionGrid();
                break;

            case MarketplaceViewMode::ExtensionDetail:
                renderExtensionDetails();
                break;
        }
    }

    void MarketplaceView::renderExtensionGrid()
    {
        if (cachedExtensions.isEmpty())
        {
            // Empty state
            ImGui::separator();

            float windowWidth = ImGui::getContentSize().x;
            float centerX = windowWidth * 0.5f;

            ImGui::SetCursorPosX(centerX - 100.0f);
            ImGui::text("📦 No extensions found");
            ImGui::spacing();
            ImGui::SetCursorPosX(centerX - 120.0f);
            ImGui::text("Try refreshing or adjusting your filters");
            return;
        }

        // Results header with count
        auto filteredIndices = getFilteredAndSortedIndices();
        ImGui::textFormat("{} Results", filteredIndices.getCount());

        ImGui::separator();
        ImGui::spacing();

        // Calculate grid dimensions
        float contentWidth = ImGui::getContentSize().x;
        columnsCount = std::max(1, static_cast<int>((contentWidth + cardSpacing) / (cardWidth + cardSpacing)));

        // Calculate total grid height for proper scrolling
        int totalRows = static_cast<int>((filteredIndices.getCount() + columnsCount - 1) / columnsCount);
        float totalGridHeight = totalRows * (cardHeight + cardSpacing) - cardSpacing;

        // Create a child window for scrollable grid content
        ImVec2 gridSize = ImVec2(-1, ImGui::getContentSize().y);
        if (ImGui::beginChild("##grid_scroll", gridSize, ImGui::ChildFlags::None, ImGui::WindowFlags::None))
        {
            // Store the starting position for relative positioning
            ImVec2 startPos = ImGui::GetCursorPos();

            // Render extensions in proper grid layout
            for (size_t i = 0; i < filteredIndices.getCount(); i++)
            {
                size_t extensionIdx = filteredIndices[i];
                const auto& extension = cachedExtensions[extensionIdx];

                // Calculate grid position
                int row = static_cast<int>(i / columnsCount);
                int col = static_cast<int>(i % columnsCount);

                // Calculate card position
                float posX = startPos.x + col * (cardWidth + cardSpacing);
                float posY = startPos.y + row * (cardHeight + cardSpacing);

                // Set cursor position for this card
                ImGui::SetCursorPos(ImVec2(posX, posY));

                ImGui::pushID(static_cast<int>(i));
                renderExtensionCard(extension, static_cast<int>(extensionIdx));
                ImGui::popID();
            }

            // Reserve space for the entire grid to enable proper scrolling
            ImGui::SetCursorPos(ImVec2(startPos.x, startPos.y + totalGridHeight));
            ImGui::dummy(ImVec2(contentWidth, 0));
        }
        ImGui::endChild();
    }

    void MarketplaceView::renderExtensionList()
    {
        if (cachedExtensions.isEmpty())
        {
            ImGui::text("No extensions found.");
            ImGui::spacing();
            ImGui::text("Try refreshing or adjusting your filters.");
            return;
        }

        // Stats overview
        renderStatsOverview();

        ImGui::separator();

        // Sort options
        renderSortOptions();

        ImGui::separator();

        // Extension cards
        auto indices = getFilteredAndSortedIndices();

        ImGui::textFormat("Found {} extensions", indices.getCount());
        ImGui::spacing();

        for (size_t i = 0; i < indices.getCount(); ++i)
        {
            const auto& extension = cachedExtensions[indices[i]];

            ImGui::pushID(static_cast<int>(i));

            bool isSelected = (selectedIndex == static_cast<int>(i));
            if (ImGui::selectable(("##" + StringUtilities::toString(i)), isSelected, ImGui::SelectableFlags::None, ImVec2(-1, 80)))
            {
                selectedIndex = static_cast<int>(i);
            }

            // Draw extension info over the selectable
            ImVec2 currentPos = ImGui::GetCursorPos();
            ImGui::SetCursorPos(ImVec2(currentPos.x, currentPos.y - 80));
            renderExtensionCard(extension, static_cast<int>(i));

            ImGui::popID();
        }
    }

    void MarketplaceView::renderExtensionCard(const MarketplaceExtension& extension, int index)
    {
        // VS Code-style extension card
        ImVec2 cardPos = ImGui::GetCursorScreenPos();
        ImDrawList* drawList = ImGui::GetWindowDrawList();

        // Store initial position for later click handling
        ImVec2 cardStartPos = cardPos;

        // Reserve space for the entire card first
        ImGui::dummy(ImVec2(cardWidth, cardHeight));

        // Check hover state using proper window-relative detection
        ImVec2 cardMin = cardStartPos;
        ImVec2 cardMax = ImVec2(cardStartPos.x + cardWidth, cardStartPos.y + cardHeight);
        ImVec2 mousePos = ImGui::GetMousePos();

        bool isCardHovered = (mousePos.x >= cardMin.x && mousePos.x <= cardMax.x &&
                              mousePos.y >= cardMin.y && mousePos.y <= cardMax.y) &&
                             ImGui::isWindowHovered(ImGui::HoveredFlags::ChildWindows);

        // Card background with proper hover effect
        ImU32 cardBg = isCardHovered ? IM_COL32(55, 55, 65, 255) : IM_COL32(40, 40, 50, 255);
        ImU32 cardBorder = isCardHovered ? IM_COL32(85, 85, 95, 255) : IM_COL32(70, 70, 80, 255);

        drawList->AddRectFilled(cardStartPos, ImVec2(cardStartPos.x + cardWidth, cardStartPos.y + cardHeight), cardBg, 6.0f);
        drawList->AddRect(cardStartPos, ImVec2(cardStartPos.x + cardWidth, cardStartPos.y + cardHeight), cardBorder, 6.0f, 0, 1.0f);

        // Position cursor to render content over the card
        ImGui::setCursorScreenPos(ImVec2(cardStartPos.x + 12.0f, cardStartPos.y + 12.0f));

        // Check for clicks on the card area (but not on interactive elements)
        bool cardClicked = false;

        if (isCardHovered && ImGui::isMouseClicked(ImGui::MouseButton::Left))
        {
            cardClicked = true;
        }

        // Variables for button state tracking (declare outside child scope)
        bool installButtonClicked = false;
        bool uninstallButtonClicked = false;
        bool updateButtonClicked = false;
        bool installButtonHovered = false;
        bool authorButtonHovered = false;

        // Content area within the card bounds (more height for content)
        if (ImGui::beginChild((
                                  "##cardcontent_" + extension.id),
                              ImVec2(cardWidth - 24, cardHeight - 24),
                              ImGui::ChildFlags::None,
                              ImGui::WindowFlags::NoScrollbar | ImGui::WindowFlags::NoBackground))
        {
            float iconSize = 52.0f;              // Slightly larger for better visual impact
            float contentWidth = cardWidth - 24; // Available content width inside child

            // Action buttons rendered at the bottom of the card
            float buttonWidth = 92.0f;
            float buttonHeight = 24.0f;

            // Top row: Icon + Text info (constrained properly)
            ImGui::beginGroup();
            {
                // Icon on the left
                if (!drawExtensionIcon(extension, iconSize))
                {
                    // Fallback icon
                    ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(80, 80, 90, 255));
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(80, 80, 90, 255));
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, IM_COL32(80, 80, 90, 255));
                    ImGui::button("📦", ImVec2(iconSize, iconSize));
                    ImGui::popStyleColor(3);
                }

                // Text content on the right of icon (width-constrained)
                ImGui::sameLine();
                ImGui::dummy(ImVec2(8, 0)); // Spacing
                ImGui::sameLine();

                float textWidth = contentWidth - iconSize - 16.0f; // Remaining width after icon and spacing
                ImGui::beginGroup();
                {
                    ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 4));

                    ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(255, 255, 255, 255));
                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);
                    {
                        ImGui::textWrapped(extension.title);
                        if (ImGui::isItemHovered())
                        {
                            ImGui::setTooltip(extension.name);
                        }
                    }
                    ImGui::PopTextWrapPos();
                    ImGui::popStyleColor();

                    // Clickable author name
                    ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(0, 120, 215, 255));
                    ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(0, 0, 0, 0));             // Transparent background
                    ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(0, 120, 215, 50)); // Light blue on hover
                    ImGui::pushStyleColor(ImGui::Color::ButtonActive, IM_COL32(0, 120, 215, 100)); // Darker blue on click
                    ImGui::pushStyleVar(ImGui::StyleVar::ButtonTextAlign, ImVec2(0.0f, 0.5f));     // Left align

                    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + textWidth);

                    if (ImGui::button(extension.author, ImVec2(textWidth, 0)))
                    {
                        filterByAuthor(extension.author);
                    }
                    authorButtonHovered = ImGui::isItemHovered();

                    if (authorButtonHovered)
                    {
                        ImGui::setTooltip(String("Click to filter by ") + extension.author);
                        ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                    }
                    ImGui::PopTextWrapPos();

                    ImGui::popStyleVar();
                    ImGui::popStyleColor(4);

                    ImGui::beginGroup();
                    renderRatingStars(extension.rating, extension.ratingCount);
                    ImGui::sameLine();
                    ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(150, 150, 150, 255));
                    ImGui::textFormat("({:.1f})", extension.rating);
                    ImGui::popStyleColor();
                    ImGui::endGroup();

                    ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(150, 150, 150, 255));
                    ImGui::textFormat("📥 {} {}", formatDownloadCount(extension.downloadCount).asPointer(), downloadWord(extension.downloadCount));
                    ImGui::popStyleColor();

                    ImGui::popStyleVar();
                }

                ImGui::endGroup();
            }

            ImGui::endGroup();

            // Compact single-line description under title (ellipsis)
            if (!extension.description.isEmpty())
            {
                float maxWidth = contentWidth;
                String text = extension.description;
                ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(180, 180, 180, 255));
                ImVec2 textSize = ImGui::measureText(text);
                bool showTooltip = false;

                if (textSize.x > maxWidth)
                {
                    int left = 0;
                    int right = static_cast<int>(text.getCount());
                    String candidate;

                    while (left < right)
                    {
                        int mid = (left + right + 1) / 2;
                        candidate = text.substring(0, mid) + "...";
                        ImVec2 size = ImGui::measureText(candidate);

                        if (size.x <= maxWidth)
                        {
                            left = mid;
                        }
                        else
                        {
                            right = mid - 1;
                        }
                    }

                    text = text.substring(0, left) + "...";
                    showTooltip = true;
                }
                ImGui::text(text);
                if (showTooltip && ImGui::isItemHovered())
                {
                    ImGui::setTooltip(extension.description);
                }
                ImGui::popStyleColor();
            }

            ImGui::spacing();

            ImGui::pushID(("##installbtn_" + extension.id));
            if (activeInstalls.find(extension.id) != activeInstalls.end())
            {
                if (ImGui::button("Cancel", ImVec2(buttonWidth, buttonHeight)))
                {
                    cancelInstallation(extension.id);
                }
                installButtonHovered = ImGui::isItemHovered();
            }
            else if (extension.isInstalled && extension.hasUpdate)
            {
                // Update button (primary/blue)
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(0, 120, 215, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(0, 100, 195, 255));
                ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(255, 255, 255, 255));
                updateButtonClicked = ImGui::button("Update", ImVec2(buttonWidth, buttonHeight));
                bool hoveredUpdate = ImGui::isItemHovered();
                ImGui::popStyleColor(3);

                ImGui::sameLine();

                // Uninstall button (danger/red)
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(180, 60, 60, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(200, 80, 80, 255));
                ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(255, 255, 255, 255));
                uninstallButtonClicked = ImGui::button("Uninstall", ImVec2(buttonWidth, buttonHeight));
                bool hoveredUninstall = ImGui::isItemHovered();
                ImGui::popStyleColor(3);

                installButtonHovered = hoveredUpdate || hoveredUninstall;
            }
            else if (extension.isInstalled)
            {
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(180, 60, 60, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(200, 80, 80, 255));
                ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(255, 255, 255, 255));
                uninstallButtonClicked = ImGui::button("Uninstall", ImVec2(buttonWidth, buttonHeight));
                installButtonHovered = ImGui::isItemHovered();
                ImGui::popStyleColor(3);
            }
            else
            {
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(0, 120, 215, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(0, 100, 195, 255));
                ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(255, 255, 255, 255));
                installButtonClicked = ImGui::button("Install", ImVec2(buttonWidth, buttonHeight));
                installButtonHovered = ImGui::isItemHovered();
                ImGui::popStyleColor(3);
            }
            ImGui::popID();
        }
        ImGui::endChild(); // End card content child

        // Handle clicks after all UI elements are processed
        if (updateButtonClicked)
        {
            updateExtension(extension.id);
        }
        else if (uninstallButtonClicked)
        {
            uninstallExtension(extension.id);
        }
        else if (installButtonClicked)
        {
            installExtension(extension.id);
        }
        else if (cardClicked && !installButtonHovered && !authorButtonHovered)
        {
            // Only handle card click if not hovering over the install/uninstall button
            currentView = MarketplaceViewMode::ExtensionDetail;
            selectedIndex = index;
        }
    }

    void MarketplaceView::renderExtensionDetails()
    {
        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(cachedExtensions.getCount()))
        {
            ImGui::text("No extension selected.");
            return;
        }

        const auto& extension = cachedExtensions[selectedIndex];

        // Header section
        renderDetailHeader(extension);

        ImGui::separator();
        ImGui::spacing();

        // Tabs section
        renderDetailTabs(extension);
    }

    // New VS Code-style detail view methods
    void MarketplaceView::renderDetailHeader(const MarketplaceExtension& extension)
    {
        // Large icon and title section
        float iconSize = 64.0f;

        if (!drawExtensionIcon(extension, iconSize))
        {
            // Fallback icon
            ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(80, 80, 90, 255));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(80, 80, 90, 255));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, IM_COL32(80, 80, 90, 255));
            ImGui::button("📦", ImVec2(iconSize, iconSize));
            ImGui::popStyleColor(3);
        }

        ImGui::sameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 16);

        // Calculate available width and position for right-side details
        float contentWidth = ImGui::getContentSize().x;
        float detailsWidth = 300.0f; // Width for the extension details section

        // Left side: Main extension info
        ImGui::beginGroup();
        ImGui::PushItemWidth(contentWidth - detailsWidth - 32); // Leave space for details

        // Extension title
        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(8, 4));
        {
            String const& displayName = !extension.title.isEmpty() ? extension.title : extension.name;
            ImGui::text(displayName);
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip(extension.name);
            }
        }

        // Clickable author name with verification badge
        ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(0, 120, 215, 255));
        ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(0, 0, 0, 0));             // Transparent background
        ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(0, 120, 215, 50)); // Light blue on hover
        ImGui::pushStyleColor(ImGui::Color::ButtonActive, IM_COL32(0, 120, 215, 100)); // Darker blue on click
        ImGui::pushStyleVar(ImGui::StyleVar::ButtonTextAlign, ImVec2(0.0f, 0.5f));     // Left align

        String authorText = extension.author;
        if (ImGui::button(authorText))
        {
            filterByAuthor(extension.author);
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setTooltipFormat("Click to filter by {}", extension.author);
            ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
        }

        ImGui::popStyleVar();
        ImGui::popStyleColor(4);

        ImGui::sameLine();
        ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(150, 150, 150, 255));
        ImGui::textFormat("📥 {} {}", formatDownloadCount(extension.downloadCount).asPointer(), downloadWord(extension.downloadCount));
        ImGui::popStyleColor();

        // Interactive rating stars with count
        renderInteractiveRatingStars(extension);
        ImGui::sameLine();
        ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(150, 150, 150, 255));
        ImGui::textFormat("({})", extension.ratingCount);
        ImGui::popStyleColor();

        ImGui::popStyleVar();
        ImGui::PopItemWidth();
        ImGui::endGroup();

        // Right side: Extension details
        ImGui::sameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 16);

        ImGui::beginGroup();
        ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(150, 150, 150, 255));

        // Two-column layout for extension details
        ImGui::Columns(2, "HeaderExtensionInfo", false);
        ImGui::SetColumnWidth(0, 100);

        ImGui::text("Version:");
        ImGui::NextColumn();
        ImGui::text(extension.version);
        ImGui::NextColumn();

        ImGui::text("Updated:");
        ImGui::NextColumn();
        ImGui::text(formatDate(extension.updatedAt));
        ImGui::NextColumn();

        ImGui::text("Published:");
        ImGui::NextColumn();
        ImGui::text(formatDate(extension.createdAt));
        ImGui::NextColumn();

        if (extension.packageSize > 0)
        {
            ImGui::text("Size:");
            ImGui::NextColumn();
            ImGui::text(formatFileSize(extension.packageSize));
            ImGui::NextColumn();
        }

        ImGui::Columns(1);
        ImGui::popStyleColor();
        ImGui::endGroup();

        ImGui::spacing();

        // Short description
        ImGui::pushStyleColor(ImGui::Color::Text, IM_COL32(200, 200, 200, 255));
        ImGui::textWrapped(extension.description);
        ImGui::popStyleColor();
    }

    void MarketplaceView::renderDetailTabs(const MarketplaceExtension& extension)
    {
        renderOverviewTab(extension);
    }

    void MarketplaceView::renderOverviewTab(const MarketplaceExtension& extension)
    {
        // Categories/Tags section
        if (!extension.categories.isEmpty())
        {
            ImGui::text("Categories");
            ImGui::spacing();

            for (const auto& category : extension.categories)
            {
                ImGui::sameLine();
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(0, 120, 215, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(0, 100, 195, 255));
                ImGui::button(category);
                ImGui::popStyleColor(2);
            }

            ImGui::spacing();
            ImGui::spacing();
        }

        // Detailed description
        ImGui::text("Description");
        ImGui::separator();
        ImGui::spacing();

        // For now, just show the description. In a real implementation,
        ImGui::textWrapped(extension.description);

        ImGui::spacing();
        ImGui::spacing();

        // Image gallery section
        if (!extension.images.isEmpty())
        {
            ImGui::text("Images");
            ImGui::separator();
            ImGui::spacing();

            renderImageGallery(extension);

            ImGui::spacing();
            ImGui::spacing();
        }
    }

    void MarketplaceView::renderImageGallery(const MarketplaceExtension& extension)
    {
        if (extension.images.isEmpty())
            return;

        float thumbnailSize = 120.0f;
        float spacing = 10.0f;
        float availableWidth = ImGui::getContentSize().x;
        int imagesPerRow = std::max(1, (int)((availableWidth + spacing) / (thumbnailSize + spacing)));

        // Static variables for image modal
        static bool showImageModal = false;
        static int selectedImageIndex = 0;
        static String selectedImagePath;

        // Render thumbnail grid
        for (int i = 0; i < static_cast<int>(extension.images.getCount()); i++)
        {
            if (i > 0 && (i % imagesPerRow) != 0)
            {
                ImGui::sameLine();
            }

            ImGui::pushID(i);

            String const& imagePath = extension.images[i];

            // Try to draw the cached image thumbnail
            bool imageDrawn = false;
            if (marketplaceService)
            {
                size_t lastSlash = imagePath.findLastOf('/');
                String filename = (lastSlash != String::InvalidIndex) ? String(imagePath.substring(lastSlash + 1)) : String(imagePath);

                if (marketplaceService->hasImageInCache(extension.id, filename))
                {
                    String cachedPath = marketplaceService->getCachedImagePath(extension.id, filename);

                    // Try to create/load texture for this image
                    static Vector<ImageUtilities::TextureData> imageTextures;

                    if (i >= static_cast<int>(imageTextures.getCount()))
                    {
                        imageTextures.resize(i + 1);
                    }

                    auto& imageData = imageTextures[i];

                    if (ImageUtilities::ensureTextureLoaded(imageData, cachedPath))
                    {
                        // Display actual image as clickable button with preserved aspect ratio
                        ImGui::pushID(("imageBuffer_" + StringUtilities::toString(i)));

                        // Calculate display dimensions while preserving aspect ratio
                        float drawW = thumbnailSize;
                        float drawH = thumbnailSize;
                        if (imageData.getWidth() > 0 && imageData.getHeight() > 0)
                        {
                            float const aspect = static_cast<float>(imageData.getWidth()) / static_cast<float>(imageData.getHeight());

                            if (aspect >= 1.0f)
                            {
                                drawH = drawW / aspect;
                            }
                            else
                            {
                                drawW = drawH * aspect;
                            }
                        }

                        if (ImGui::ImageButton(("imageBuffer_" + StringUtilities::toString(i)).asPointer(), reinterpret_cast<void*>(imageData.getId()), ImVec2(drawW, drawH)))
                        {
                            selectedImageIndex = i;
                            selectedImagePath = imagePath;
                            showImageModal = true;
                        }
                        ImGui::popID();
                        imageDrawn = true;
                    }
                    else
                    {
                        // Fallback to button with text if texture loading fails
                        if (ImGui::button(("🖼️ " + StringUtilities::toString(i + 1)), ImVec2(thumbnailSize, thumbnailSize)))
                        {
                            selectedImageIndex = i;
                            selectedImagePath = imagePath;
                            showImageModal = true;
                        }
                        imageDrawn = true;
                    }
                }
            }

            if (imageDrawn)
            {
                // Start downloading the image automatically
                static SortedSet<String> downloadingImages;
                String imageKey = extension.id + ":" + imagePath;

                if (downloadingImages.find(imageKey) == downloadingImages.end() && marketplaceService)
                {
                    downloadingImages.insert(imageKey);
                    marketplaceService->downloadExtensionImage(extension.id, imagePath, [imageKey](bool success, String const& localPath)
                                                               {
                                                                   // Note: We don't remove from downloadingImages here to avoid capture issues
                                                                   // Images will be re-attempted on next render if they fail
                                                                   if (success)
                                                                   {
                                                                       MOSAIC_LOG_INFO("MarketplaceView", "Image downloaded successfully: {}", localPath);
                                                                   }
                                                                   else
                                                                   {
                                                                       MOSAIC_LOG_WARNING("MarketplaceView", "Failed to download image: {}", imageKey);
                                                                   }
                                                               });
                }

                // Placeholder button that will show modal
                if (ImGui::button(("📷 " + StringUtilities::toString(i + 1)), ImVec2(thumbnailSize, thumbnailSize)))
                {
                    selectedImageIndex = i;
                    selectedImagePath = imagePath;
                    showImageModal = true;
                }

                // Show tooltip
                if (ImGui::isItemHovered())
                {
                    bool isDownloading = downloadingImages.find(imageKey) != downloadingImages.end();

                    if (isDownloading)
                    {
                        ImGui::setTooltip("Downloading image... Click to view when ready");
                    }
                    else
                    {
                        ImGui::setTooltip("Click to view full image");
                    }
                }
            }

            ImGui::popID();
        }

        // Simple image overlay - just the image, no UI chrome
        if (showImageModal && marketplaceService && !selectedImagePath.isEmpty())
        {
            // Extract filename for cache lookup
            size_t lastSlash = selectedImagePath.findLastOf('/');
            String filename = (lastSlash != String::InvalidIndex) ? String(selectedImagePath.substring(lastSlash + 1)) : String(selectedImagePath);

            if (marketplaceService->hasImageInCache(extension.id, filename))
            {
                String cachedPath = marketplaceService->getCachedImagePath(extension.id, filename);

                // Use non-static texture data and force reload for correct image
                static ImageUtilities::TextureData modalImageData;
                static String lastLoadedPath;

                // Force reload if different image
                if (lastLoadedPath != cachedPath)
                {
                    modalImageData = ImageUtilities::TextureData(); // Reset texture
                    lastLoadedPath = cachedPath;
                }

                if (ImageUtilities::ensureTextureLoaded(modalImageData, cachedPath))
                {
                    // Get main window bounds for proper centering
                    ImVec2 mainWindowPos = ImGui::GetMainViewport()->Pos;
                    ImVec2 mainWindowSize = ImGui::GetMainViewport()->Size;

                    // Calculate max size based on main window, not full screen
                    float maxSize = std::min(mainWindowSize.x * 0.8f, mainWindowSize.y * 0.8f);

                    // Calculate aspect-preserving size
                    float drawW = maxSize;
                    float drawH = maxSize;

                    if (modalImageData.getWidth() > 0 && modalImageData.getHeight() > 0)
                    {
                        float aspect = static_cast<float>(modalImageData.getWidth()) / static_cast<float>(modalImageData.getHeight());
                        if (aspect > 1.0f)
                        {
                            drawH = maxSize / aspect;
                        }
                        else
                        {
                            drawW = maxSize * aspect;
                        }
                    }

                    // Center relative to main window
                    ImVec2 center = ImVec2(
                        mainWindowPos.x + mainWindowSize.x * 0.5f,
                        mainWindowPos.y + mainWindowSize.y * 0.5f);
                    ImGui::setNextWindowPos(center, ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
                    ImGui::setNextWindowSize(ImVec2(drawW, drawH), ImGui::Cond::Always);

                    // No decorations - just the image
                    ImGui::WindowFlags flags = ImGui::WindowFlags::NoDecoration | ImGui::WindowFlags::NoMove |
                                               ImGui::WindowFlags::NoResize | ImGui::WindowFlags::NoSavedSettings |
                                               ImGui::WindowFlags::NoBackground;

                    ImGui::pushStyleVar(ImGui::StyleVar::WindowPadding, ImVec2(0, 0));

                    if (ImGui::begin("##ImageOverlay", nullptr, flags))
                    {
                        // Display image - clicking iter closes
                        if (ImGui::ImageButton("##overlayimage", reinterpret_cast<void*>(modalImageData.getId()), ImVec2(drawW, drawH), ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0)))
                        {
                            showImageModal = false;
                        }

                        ImGui::end();
                    }
                    ImGui::popStyleVar();

                    // Close on escape or click outside
                    if (ImGui::IsKeyPressed(ImGuiKey_Escape) ||
                        (ImGui::isMouseClicked(ImGui::MouseButton::Left) && !ImGui::IsAnyItemHovered()))
                    {
                        showImageModal = false;
                    }
                }
                else
                {
                    showImageModal = false; // Close if load fails
                }
            }
            else
            {
                showImageModal = false; // Close if not cached
            }
        }
    }

    void MarketplaceView::renderVersionHistoryTab(const MarketplaceExtension& extension)
    {
        ImGui::textFormat("Current Version: {}", extension.version);
        ImGui::spacing();

        ImGui::text("Version history functionality coming soon...");
        ImGui::text("This will show previous versions, changelogs, and release notes.");
    }

    void MarketplaceView::renderRatingsTab(const MarketplaceExtension& extension)
    {
        // Rating overview
        ImGui::text("Overall Rating");
        ImGui::spacing();

        renderInteractiveRatingStars(extension);
        ImGui::sameLine();
        ImGui::textFormat("{:.1f} out of 5", extension.rating);
        ImGui::textFormat("({} ratings)", extension.ratingCount);
    }

    void MarketplaceView::renderRatingStars(double rating, int count)
    {
        for (int i = 0; i < 5; ++i)
        {
            if (i > 0)
            {
                ImGui::sameLine();
            }

            if (rating >= i + 1.0)
            {
                ImGui::textColored(ImVec4(1.0f, 0.8f, 0.0f, 1.0f), UI::Codicon::StarFull);
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltipFormat("{:.1f}", rating);
                }
            }
            else if (rating >= i + 0.5)
            {
                ImGui::textColored(ImVec4(1.0f, 0.8f, 0.0f, 1.0f), UI::Codicon::StarHalf);
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltipFormat("{:.1f}", rating);
                }
            }
            else
            {
                ImGui::textColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), UI::Codicon::StarEmpty);
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltipFormat("{:.1f}", rating);
                }
            }
        }

        if (count > 0)
        {
            ImGui::sameLine();
            ImGui::textFormat("({})", count);
        }
    }

    bool MarketplaceView::renderInteractiveRatingStars(const MarketplaceExtension& extension)
    {
        bool ratingChanged = false;

        bool isSubmittingRating = submittingRatings.find(extension.id) != submittingRatings.end();

        bool loggedIn = false;
        if (settingsService)
        {
            String userKey = settingsService->get<String>("account/userKey");
            loggedIn = !userKey.isEmpty();
        }

        if (!loggedIn)
        {
            renderRatingStars(extension.rating, extension.ratingCount);

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Sign in to rate");
            }

            return false;
        }

        // Interactive rating
        // Pre-compute hovered index based on current cursor, glyph size and spacing
        int hoveredStar = 0; // 0 means none
        const ImVec2 basePos = ImGui::GetCursorScreenPos();
        const ImVec2 glyphSize = ImGui::measureText(UI::Codicon::StarEmpty);
        const float spacingX = ImGui::getStyle().ItemSpacing.x;
        const ImVec2 mousePos = ImGui::GetMousePos();
        for (int i = 0; i < 5; ++i)
        {
            const float x0 = basePos.x + i * (glyphSize.x + (i > 0 ? spacingX : 0.0f));
            const float y0 = basePos.y;
            const float x1 = x0 + glyphSize.x;
            const float y1 = y0 + glyphSize.y;
            if (mousePos.x >= x0 && mousePos.x <= x1 && mousePos.y >= y0 && mousePos.y <= y1)
            {
                hoveredStar = i + 1;
                break;
            }
        }

        for (int i = 0; i < 5; ++i)
        {
            if (i > 0)
            {
                ImGui::sameLine();
            }

            ImGui::pushID(i);

            const ImVec4 yellow = ImVec4(1.0f, 0.8f, 0.0f, 1.0f);
            const ImVec4 gray = ImVec4(0.5f, 0.5f, 0.5f, 1.0f);

            if (hoveredStar > 0)
            {
                const bool highlight = i < hoveredStar;
                ImGui::textColored(highlight ? yellow : gray, UI::Codicon::StarEmpty);
            }
            else
            {
                if (extension.rating >= i + 1.0)
                {
                    ImGui::textColored(yellow, UI::Codicon::StarFull);
                }
                else if (extension.rating >= i + 0.5)
                {
                    ImGui::textColored(yellow, UI::Codicon::StarHalf);
                }
                else
                {
                    ImGui::textColored(gray, UI::Codicon::StarEmpty);
                }
            }

            if (ImGui::isItemHovered())
            {
                ImGui::textFormat("{:.1f}", extension.rating);
                ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Left) && !isSubmittingRating)
            {
                ratingChanged = true;
                submitUserRating(extension.id, i + 1);
            }

            if (ImGui::isItemClicked(ImGui::MouseButton::Right))
            {
                ImGui::openPopup(("RatingContextMenu_" + extension.id));
            }

            ImGui::popID();
        }

        // Render context menu (outside the loop)
        if (ImGui::beginPopup(("RatingContextMenu_" + extension.id).asPointer()))
        {
            if (ImGui::menuItem("Clear Review"))
            {
                if (!isSubmittingRating)
                {
                    removeUserRating(extension.id);
                    ratingChanged = true;
                }
            }
            ImGui::endPopup();
        }

        return ratingChanged;
    }

    void MarketplaceView::renderDownloadStats(int downloadCount)
    {
        ImGui::textFormat("⬇️ {} {}", formatDownloadCount(downloadCount), downloadWord(downloadCount));
    }

    bool MarketplaceView::drawExtensionIcon(const MarketplaceExtension& extension, float iconSize) const
    {
        // Check if we have a cached icon texture
        if (!extension.id.isEmpty())
        {
            auto iter = extensionIconCache.find(extension.id);
            if (iter != extensionIconCache.end())
            {
                const auto& iconData = iter->second;
                if (iconData.isLoaded())
                {
                    return ImageUtilities::drawImageWithFallback(iconData.getId(), iconData.getWidth(), iconData.getHeight(), iconSize, "🧩");
                }
            }
        }

        // If no icon URL provided, use fallback
        if (extension.iconUrl.isEmpty())
        {
            return false;
        }

        // Check if we have the image file cached locally
        if (marketplaceService)
        {
            size_t lastSlash = extension.iconUrl.findLastOf('/');
            String filename = (lastSlash != String::InvalidIndex) ? String(extension.iconUrl.substring(lastSlash + 1)) : String(extension.iconUrl);

            if (marketplaceService->hasImageInCache(extension.id, filename))
            {
                // Load the image into texture cache
                String cachedPath = marketplaceService->getCachedImagePath(extension.id, filename);

                // Try to load the texture for this extension id
                auto& iconData = const_cast<HashMap<String, ImageUtilities::TextureData>&>(extensionIconCache)[extension.id];
                if (ImageUtilities::ensureTextureLoaded(iconData, cachedPath))
                {
                    return ImageUtilities::drawImageWithFallback(iconData.getId(), iconData.getWidth(), iconData.getHeight(), iconSize, "🧩");
                }
            }
            else
            {
                // Start downloading the icon asynchronously
                const_cast<MarketplaceView*>(this)->startIconDownload(extension.id, extension.iconUrl);
            }
        }

        // Use fallback
        return false;
    }

    void MarketplaceView::startIconDownload(String const& extensionId, String const& iconPath)
    {
        if (!marketplaceService || iconPath.isEmpty())
        {
            return;
        }

        // Avoid duplicate downloads
        String downloadKey = extensionId + "|" + iconPath;
        if (downloadingIconKeys.find(downloadKey) != downloadingIconKeys.end())
        {
            return;
        }

        downloadingIconKeys.insert(downloadKey);

        // Start async download
        marketplaceService->downloadExtensionImage(
            extensionId,
            iconPath,
            [this, extensionId, iconPath](bool success, String const& localPath)
            {
                if (success)
                {
                    MOSAIC_LOG_INFO("MarketplaceView", "Icon downloaded for {}: {}", extensionId, localPath);

                    // Load texture on main thread (next render cycle will pick iter up)
                    // The drawExtensionIcon method will handle loading the texture
                }
                else
                {
                    MOSAIC_LOG_WARNING("MarketplaceView", "Failed to download icon for {}: {}", extensionId, localPath);
                }

                // Remove from downloading set
                String downloadKey = extensionId + String("|") + iconPath;
                downloadingIconKeys.remove(downloadKey);
            });
    }

    void MarketplaceView::renderStatusBar()
    {
        if (UI::Toolbar::ToolbarScope statusBar{"MarketplaceStatusBar"})
        {
            // Connection status with proper styling
            if (isServerConnected.load())
            {
                ImGui::textColored(ImVec4(0.0f, 0.8f, 0.0f, 1.0f), "🟢 Connected");
                ImGui::sameLine();
                ImGui::textFormat("to: {}", serverUrl);

                if (isLoadingExtensions.load())
                {
                    ImGui::sameLine();
                    ImGui::text("| Loading...");
                }
                else if (!cachedExtensions.isEmpty())
                {
                    ImGui::sameLine();
                    ImGui::textFormat("| {} extension{}", cachedExtensions.getCount(), cachedExtensions.getCount() == 1 ? "" : "s");
                }
            }
            else
            {
                ImGui::textColored(ImVec4(0.8f, 0.0f, 0.0f, 1.0f), "🔴 Disconnected");
                ImGui::sameLine();
                ImGui::text("from marketplace server");
            }

            // Show any active installations on the right
            if (!activeInstalls.isEmpty())
            {
                ImGui::sameLine(ImGui::getContentSize().x - 200.0f);
                ImGui::textFormat("Installing {} extension{}", activeInstalls.getCount(), activeInstalls.getCount() == 1 ? "" : "s");
            }
        }
    }

    void MarketplaceView::renderQuickFilters()
    { /* TODO */
    }
    void MarketplaceView::renderSortOptions()
    { /* TODO */
    }
    void MarketplaceView::renderSearchAndFilters()
    { /* TODO */
    }
    void MarketplaceView::renderStatsOverview()
    { /* TODO */
    }
    void MarketplaceView::renderExtensionScreenshots(const MarketplaceExtension& extension)
    { /* TODO */
    }

    // Data management methods
    void MarketplaceView::refreshExtensions()
    {
        if (!marketplaceService || isLoadingExtensions.load())
            return;

        // Check connection first
        if (!isConnectedToServer())
        {
            // Try to reconnect
            checkServerConnection();
            if (!isConnectedToServer())
            {
                showNotification("Cannot refresh - not connected to server", true);
                return;
            }
        }

        if (invalidateImagesOnNextRefresh)
        {
            // Defer GL deletion to render thread: do not clear vectors here, only mark dirty
            if (marketplaceService)
            {
                marketplaceService->clearImageCache();
            }
            iconCacheDirty = true;
        }

        isLoadingExtensions.store(true);

        // Start async refresh
        if (loadingThread.joinable())
        {
            loadingThread.join();
        }

        loadingThread = std::thread(
            [this]()
            {
                try
                {
                    // Get extensions from marketplace
                    MarketplaceFilter filter;
                    auto extensions = marketplaceService->getExtensions(filter);

                    // Update cache on main thread would be better, but for now:
                    cachedExtensions = extensions;
                    extensionsNeedRefresh = false;
                    iconCacheDirty = true;

                    if (invalidateImagesOnNextRefresh)
                    {
                        for (int i = 0; i < static_cast<int>(cachedExtensions.getCount()); ++i)
                        {
                            const auto& ext = cachedExtensions[i];

                            if (!ext.iconUrl.isEmpty())
                            {
                                startIconDownload(ext.id, ext.iconUrl);
                            }
                        }
                        invalidateImagesOnNextRefresh = false;
                    }
                }
                catch (const std::exception& e)
                {
                    logError("refreshExtensions", e.what());
                    // Mark as disconnected if we can't fetch data
                    isServerConnected.store(false);
                    connectionStatus = "Connection lost: " + String(e.what());
                }

                isLoadingExtensions.store(false);
            });
    }

    void MarketplaceView::refreshCategories()
    {
        if (!marketplaceService || isLoadingCategories.load())
            return;

        isLoadingCategories.store(true);

        try
        {
            cachedCategories = marketplaceService->getCategories();
            categoriesNeedRefresh = false;
        }
        catch (const std::exception& e)
        {
            logError("refreshCategories", e.what());
        }

        isLoadingCategories.store(false);
    }

    void MarketplaceView::refreshStats()
    {
        if (!marketplaceService)
            return;

        try
        {
            cachedStats = marketplaceService->getStats();
            statsNeedRefresh = false;
        }
        catch (const std::exception& e)
        {
            logError("refreshStats", e.what());
        }
    }

    // Installation methods (simplified)
    void MarketplaceView::installExtension(String const& extensionId)
    {
        if (!marketplaceService)
            return;

        // Create a progress notification via NotificationService
        auto notificationService = MOSAIC_SERVICE(NotificationService);
        if (notificationService)
        {
            String notifId = notificationService->addIndeterminateProgressNotification(
                "Installing",
                String("Installing ") + extensionId);
            activeInstallNotificationIds[extensionId] = notifId;
        }

        auto progressCallback = [this, extensionId](const InstallProgress& progress)
        {
            onInstallProgress(extensionId, progress);

            auto notificationServiceInner = MOSAIC_SERVICE(NotificationService);
            auto iter = activeInstallNotificationIds.find(extensionId);
            if (notificationServiceInner && iter != activeInstallNotificationIds.end())
            {
                String const& id = iter->second;
                if (progress.stage == InstallProgress::Stage::Error)
                {
                    notificationServiceInner->updateNotification(id, "Install failed", progress.errorMessage);
                }
                else if (progress.stage == InstallProgress::Stage::Complete)
                {
                    notificationServiceInner->updateNotification(id, "Installed", String("Installed ") + extensionId);
                    notificationServiceInner->dismissNotification(id);
                }
                else
                {
                    // Convert to determinate if we have progress
                    if (progress.progress > 0.0f)
                    {
                        notificationServiceInner->convertToDeterminateProgress(id, progress.progress);
                    }
                    notificationServiceInner->updateProgressWithMessage(id, progress.progress, progress.message);
                }
            }
        };

        auto completeCallback = [this, extensionId](bool success, String const& error)
        {
            onInstallComplete(extensionId, success, error);

            auto notificationServiceInner = MOSAIC_SERVICE(NotificationService);
            auto iter = activeInstallNotificationIds.find(extensionId);

            if (notificationServiceInner && iter != activeInstallNotificationIds.end())
            {
                String const& id = iter->second;

                if (success)
                {
                    notificationServiceInner->updateNotification(id, "Installed", String("Installed ") + extensionId);
                }
                else
                {
                    notificationServiceInner->updateNotification(id, "Install failed", error);
                }

                notificationServiceInner->dismissNotification(id);
                activeInstallNotificationIds.remove(iter);
            }
        };

        marketplaceService->installExtension(extensionId, progressCallback, completeCallback);
    }

    void MarketplaceView::onInstallProgress(String const& extensionId, const InstallProgress& progress)
    {
        activeInstalls[extensionId] = progress;
    }

    void MarketplaceView::onInstallComplete(String const& extensionId, bool success, String const& error)
    {
        activeInstalls.remove(extensionId);

        if (success)
        {
            showNotification("Extension installed successfully: " + extensionId);

            refreshExtensions();
        }
        else
        {
            showNotification("Failed to install extension: " + error, true);
        }
    }

    void MarketplaceView::submitUserRating(String const& extensionId, int rating)
    {
        if (rating < 1 || rating > 5)
        {
            return;
        }

        // Mark as submitting
        submittingRatings.insert(extensionId);

        // Submit rating asynchronously
        std::thread(
            [this, extensionId, rating]()
            {
                bool success = marketplaceService->submitRating(extensionId, rating);

                // Update on main thread (since ImGui requires iter)
                if (success)
                {
                    // Store user rating locally
                    userRatings[extensionId] = rating;

                    // Force refresh of extensions data to get updated ratings from server
                    extensionsNeedRefresh = true;

                    // Note: We don't try to manually calculate the new rating here
                    // because we don't have all the data. Instead, we let the next
                    // update cycle fetch the correct data from the server.
                }

                // Remove from submitting set
                submittingRatings.remove(extensionId);
            })
            .detach();
    }

    void MarketplaceView::removeUserRating(String const& extensionId)
    {
        // Mark as submitting
        submittingRatings.insert(extensionId);

        // Remove rating asynchronously
        std::thread(
            [this, extensionId]()
            {
                bool success = marketplaceService->removeLatestRating(extensionId);

                if (success)
                {
                    // Remove user rating locally
                    userRatings.remove(extensionId);

                    // Force refresh of extensions data to get updated ratings from server
                    extensionsNeedRefresh = true;
                }

                // Remove from submitting set
                submittingRatings.remove(extensionId);
            })
            .detach();
    }

    void MarketplaceView::filterByAuthor(String const& author)
    {
        // Clear existing filters
        selectedCategory.removeAll();
        selectedPlatform.removeAll();
        searchText.removeAll();
        quickFilter = MarketplaceViewFilter::All;
        showInstalledOnly = false;
        minRating = 0.0;

        // Set the author filter
        selectedAuthor = author;

        // If we're in detail view, navigate back to gallery
        if (currentView == MarketplaceViewMode::ExtensionDetail)
        {
            currentView = MarketplaceViewMode::ExtensionList;
            selectedIndex = -1;
        }

        // Refresh the extensions to apply the new filter
        extensionsNeedRefresh = true;
    }

    // Filtering and sorting
    Vector<size_t> MarketplaceView::getFilteredAndSortedIndices() const
    {
        Vector<size_t> indices;

        for (size_t i = 0; i < cachedExtensions.getCount(); ++i)
        {
            if (matchesCurrentFilters(cachedExtensions[i]))
            {
                indices.append(i);
            }
        }

        sortExtensions(indices);
        return indices;
    }

    bool MarketplaceView::matchesCurrentFilters(const MarketplaceExtension& extension) const
    {
        // Search filter
        if (!matchesSearchFilter(extension))
        {
            return false;
        }

        // Category filter
        if (!selectedCategory.isEmpty())
        {
            if (std::find(extension.categories.begin(), extension.categories.end(), selectedCategory) == extension.categories.end())
            {
                return false;
            }
        }

        // Author filter
        if (!selectedAuthor.isEmpty() && extension.author != selectedAuthor)
        {
            return false;
        }

        // Platform filter
        if (!selectedPlatform.isEmpty())
        {
            // Check if the extension supports the selected platform
            if (std::find(extension.platforms.begin(), extension.platforms.end(), selectedPlatform) == extension.platforms.end())
            {
                return false;
            }
        }

        // Rating filter
        if (extension.rating < minRating)
        {
            return false;
        }

        // Quick filters
        switch (quickFilter)
        {
            case MarketplaceViewFilter::Installed:
                return extension.isInstalled;
            case MarketplaceViewFilter::Updates:
                return extension.hasUpdate;
            default:
                break;
        }

        return true;
    }

    bool MarketplaceView::matchesSearchFilter(const MarketplaceExtension& extension) const
    {
        if (searchText.isEmpty())
        {
            return true;
        }

        String searchLower = searchText;
        std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);

        String name = extension.name;
        String desc = extension.description;
        String author = extension.author;

        std::transform(name.begin(), name.end(), name.begin(), ::tolower);
        std::transform(desc.begin(), desc.end(), desc.begin(), ::tolower);
        std::transform(author.begin(), author.end(), author.begin(), ::tolower);

        return name.findFirst(searchLower) != String::InvalidIndex ||
               desc.findFirst(searchLower) != String::InvalidIndex ||
               author.findFirst(searchLower) != String::InvalidIndex;
    }

    void MarketplaceView::sortExtensions(Vector<size_t>& indices) const
    {
        std::sort(
            indices.begin(), indices.end(), [this](size_t a, size_t b)
            {
                const auto& extA = cachedExtensions[a];
                const auto& extB = cachedExtensions[b];

                bool result = false;

                switch (currentSort)
                {
                    case MarketplaceSortBy::Name:
                    {
                        String const& aTitle = !extA.title.isEmpty() ? extA.title : extA.name;
                        String const& bTitle = !extB.title.isEmpty() ? extB.title : extB.name;
                        result = aTitle < bTitle;
                    }
                    break;
                    case MarketplaceSortBy::Rating:
                        result = extA.rating < extB.rating;
                        break;
                    case MarketplaceSortBy::Downloads:
                        result = extA.downloadCount < extB.downloadCount;
                        break;
                    case MarketplaceSortBy::Updated:
                        result = extA.updatedAt < extB.updatedAt;
                        break;
                    default:
                        break;
                }

                return sortAscending ? result : !result;
            });
    }

    String MarketplaceView::formatFileSize(size_t bytes) const
    {
        if (bytes == 0)
        {
            return "0 B";
        }

        const char* units[] = {"B", "KB", "MB", "GB"};
        int unit = 0;
        double size = static_cast<double>(bytes);

        while (size >= 1024 && unit < 3)
        {
            size /= 1024;
            unit++;
        }

        StringBuilder sb;
        sb.appendFormat("{:.1f} {}", size, units[unit]);
        return sb.takeString();
    }

    String MarketplaceView::formatDownloadCount(int count) const
    {
        if (count >= 1000000)
        {
            return StringUtilities::toString(count / 1000000) + "M";
        }
        else if (count >= 1000)
        {
            return StringUtilities::toString(count / 1000) + "K";
        }
        else
        {
            return StringUtilities::toString(count);
        }
    }

    StringView MarketplaceView::downloadWord(int count) const
    {
        return (count == 1) ? "download" : "downloads";
    }

    StringView MarketplaceView::getSortByName(MarketplaceSortBy sort) const
    {
        switch (sort)
        {
            case MarketplaceSortBy::Name:
            {
                return "Title";
            }
            case MarketplaceSortBy::Rating:
            {
                return "Rating";
            }
            case MarketplaceSortBy::Downloads:
            {
                return "Installs";
            }
            case MarketplaceSortBy::Updated:
            {
                return "Updated";
            }
            default:
            {
                return "";
            }
        }
    }

    String MarketplaceView::formatDate(String const& isoDate) const
    {
        // Simple date formatting - would need proper ISO parsing in real implementation
        if (isoDate.getCount() >= 10)
        {
            return isoDate.substring(0, 10); // Just show YYYY-MM-DD
        }

        return isoDate;
    }

    void MarketplaceView::startBackgroundRefresh()
    {
        refreshExtensions();
        refreshCategories();
        refreshStats();
    }

    bool MarketplaceView::isConnectedToServer() const
    {
        return isServerConnected.load() && marketplaceService && !serverUrl.isEmpty();
    }

    void MarketplaceView::loadSettings()
    {
        MOSAIC_LOG_INFO("MarketplaceView", "Loading settings");
    }

    void MarketplaceView::saveSettings()
    {
    }

    String MarketplaceView::getCategoryIcon(String const& category) const
    {
        // Same category icons as ExtensionsView
        static const SortedMap<String, String> categoryIcons = {
            {"AI", "🤖"}, {"Archive", "🗜️"}, {"Document", "📄"}, {"Image", "🖼️"}, {"Sound", "🔊"}, {"Game", "🎮"}, {"Tool", "🛠️"}, {"UI", "🖥️"}, {"Video", "🎬"}, {"System", "⚙️"}, {"Network", "🌐"}, {"Database", "🗄️"}};

        auto iter = categoryIcons.find(category);
        return iter != categoryIcons.end() ? iter->second : "📦";
    }

    void MarketplaceView::onKeyPressed(int key, int mods)
    {
        // Handle keyboard shortcuts
        if (mods & GLFW_MOD_CONTROL)
        {
            switch (key)
            {
                case GLFW_KEY_R: // Ctrl+R = Refresh
                    refreshExtensions();
                    break;
                case GLFW_KEY_F: // Ctrl+F = Focus search
                    // TODO: Implement search focus when available in UI::SearchBox API
                    break;
            }
        }
        else if (mods == 0) // No modifiers
        {
            switch (key)
            {
                case GLFW_KEY_ESCAPE: // Escape = Go back to gallery from detail view
                    if (currentView == MarketplaceViewMode::ExtensionDetail)
                    {
                        currentView = MarketplaceViewMode::ExtensionList;
                        selectedIndex = -1;

                        // Force refresh when returning to gallery to show updated ratings/downloads
                        extensionsNeedRefresh = true;
                    }
                    break;
            }
        }
    }

    // Stub implementations for remaining methods
    void MarketplaceView::uninstallExtension(String const& extensionId)
    {
        if (!marketplaceService)
            return;

        MOSAIC_LOG_INFO("MarketplaceView", "Starting uninstall for extension: {}", extensionId);

        // Use the MarketplaceService to uninstall the extension
        bool success = marketplaceService->uninstallExtension(extensionId);

        if (success)
        {
            showNotification("Extension uninstalled successfully: " + extensionId);
            // Refresh extension data to update installed status
            refreshExtensions();
        }
        else
        {
            showNotification("Failed to uninstall extension: " + extensionId, true);
        }
    }
    void MarketplaceView::updateExtension(String const& extensionId)
    {
        if (!marketplaceService || !extensionService)
        {
            showNotification("Marketplace or Extension service not available", true);
            return;
        }

        // Set up progress notification for update
        auto notificationService = MOSAIC_SERVICE(NotificationService);
        if (notificationService)
        {
            String notifId = notificationService->addIndeterminateProgressNotification(
                "Updating",
                String("Updating ") + extensionId);
            activeInstallNotificationIds[extensionId] = notifId;
        }

        // Delegate the dependency-aware update flow to MarketplaceService
        auto progressCallback = [this, extensionId](InstallProgress const& progress)
        {
            onInstallProgress(extensionId, progress);

            auto notificationServiceInner = MOSAIC_SERVICE(NotificationService);
            auto iter = activeInstallNotificationIds.find(extensionId);
            if (notificationServiceInner && iter != activeInstallNotificationIds.end())
            {
                String const& id = iter->second;
                if (progress.stage == InstallProgress::Stage::Error)
                {
                    notificationServiceInner->updateNotification(id, "Update failed", progress.errorMessage);
                }
                else if (progress.stage == InstallProgress::Stage::Complete)
                {
                    notificationServiceInner->updateNotification(id, "Updated", String("Updated ") + extensionId);
                    notificationServiceInner->dismissNotification(id);
                }
                else
                {
                    if (progress.progress > 0.0f)
                    {
                        notificationServiceInner->convertToDeterminateProgress(id, progress.progress);
                    }
                    notificationServiceInner->updateProgressWithMessage(id, progress.progress, progress.message);
                }
            }
        };

        auto completeCallback = [this, extensionId](bool success, String const& error)
        {
            onInstallComplete(extensionId, success, error);

            auto notificationServiceInner = MOSAIC_SERVICE(NotificationService);
            auto iter = activeInstallNotificationIds.find(extensionId);
            if (notificationServiceInner && iter != activeInstallNotificationIds.end())
            {
                String const& id = iter->second;
                if (success)
                {
                    notificationServiceInner->updateNotification(id, "Updated", String("Updated ") + extensionId);
                }
                else
                {
                    notificationServiceInner->updateNotification(id, "Update failed", error);
                }
                notificationServiceInner->dismissNotification(id);
                activeInstallNotificationIds.remove(iter);
            }
        };

        if (!marketplaceService->updateExtension(extensionId, progressCallback, completeCallback))
        {
            showNotification("Failed to start update for: " + extensionId, true);
        }
    }

    void MarketplaceView::cancelInstallation(String const& extensionId)
    {
        marketplaceService->cancelInstallation(extensionId);
    }

    void MarketplaceView::checkServerConnection()
    {
        if (serverUrl.isEmpty())
        {
            connectionStatus = "No server URL configured";
            bool wasConnected = isServerConnected.load();
            isServerConnected.store(false);
            if (wasConnected && wasServerConnected)
            {
                wasServerConnected = false;
                showNotification("Disconnected from marketplace server", true);
            }

            return;
        }

        try
        {
            connectionStatus = "Checking connection...";
            MOSAIC_LOG_INFO("MarketplaceView", "Checking connection to: {}", serverUrl);

            if (marketplaceService->isServerAvailable())
            {
                // Try to get server version for more info
                String version = marketplaceService->getServerVersion();
                if (!version.isEmpty())
                {
                    connectionStatus = "Mosaic Server v" + version;
                }
                else
                {
                    connectionStatus = "Connected to Mosaic Server";
                }

                bool wasConnected = isServerConnected.load();
                isServerConnected.store(true);
                MOSAIC_LOG_INFO("MarketplaceView", "Successfully connected to server");

                // Start loading extensions once connected
                startBackgroundRefresh();
                if (!wasConnected || !wasServerConnected)
                {
                    wasServerConnected = true;
                    showNotification("Connected to marketplace server");
                }
            }
            else
            {
                connectionStatus = "Server not responding";
                bool wasConnected = isServerConnected.load();
                isServerConnected.store(false);
                MOSAIC_LOG_WARNING("MarketplaceView", "Server not responding: {}", serverUrl);
                if (wasConnected && wasServerConnected)
                {
                    wasServerConnected = false;
                    showNotification("Disconnected from marketplace server", true);
                }
                else
                {
                    showNotification("Failed to connect to marketplace server", true);
                }
            }
        }
        catch (const std::exception& e)
        {
            connectionStatus = "Connection error: " + String(e.what());
            isServerConnected.store(false);
            logError("checkServerConnection", e.what());
            showNotification("Connection error: " + String(e.what()), true);
        }
    }

    void MarketplaceView::updateCachedData()
    { /* TODO */
    }

    void MarketplaceView::updateIconCache() const
    { /* TODO */
    }

    String MarketplaceView::getIconUrl(const MarketplaceExtension& extension) const
    {
        return ""; /* TODO */
    }

    void MarketplaceView::loadAvailableCategories()
    { /* TODO */
    }

    void MarketplaceView::loadAvailableAuthors()
    { /* TODO */
    }

    void MarketplaceView::resetFilters()
    { /* TODO */
    }

    void MarketplaceView::backgroundLoadImages()
    { /* TODO */
    }

    void MarketplaceView::connectToServer(String const& url)
    {
        MOSAIC_LOG_INFO("MarketplaceView", "connectToServer called with URL: {}", url);

        try
        {
            MOSAIC_LOG_INFO("MarketplaceView", "Setting server URL in MarketplaceService");
            // Set the server URL
            marketplaceService->setServerUrl(url);
            serverUrl = url;

            // Test the connection
            connectionStatus = "Testing connection...";
            MOSAIC_LOG_INFO("MarketplaceView", "Testing connection to server: {}", url);

            if (marketplaceService->isServerAvailable())
            {
                MOSAIC_LOG_INFO("MarketplaceView", "Server is available, getting version info");
                // Try to get server version for more info
                String version = marketplaceService->getServerVersion();
                MOSAIC_LOG_INFO("MarketplaceView", "Server version: {}", version.isEmpty() ? "(empty)" : version);

                if (!version.isEmpty())
                {
                    connectionStatus = "Mosaic Server v" + version;
                }
                else
                {
                    connectionStatus = "Connected to Mosaic Server";
                }

                isServerConnected.store(true);
                MOSAIC_LOG_INFO("MarketplaceView", "Successfully connected to server");

                // Start loading extensions once connected
                MOSAIC_LOG_INFO("MarketplaceView", "Starting background refresh");
                startBackgroundRefresh();

                showNotification("Successfully connected to marketplace server!");
            }
            else
            {
                MOSAIC_LOG_WARNING("MarketplaceView", "Server is not available or not responding");
                connectionStatus = "Server not responding or incompatible";
                isServerConnected.store(false);

                showNotification("Failed to connect to marketplace server", true);
            }
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Exception during connection: {}", e.what());
            connectionStatus = "Connection error: " + String(e.what());
            isServerConnected.store(false);
            logError("connectToServer", e.what());

            showNotification("Connection failed: " + String(e.what()), true);
        }
    }

    void MarketplaceView::disconnectFromServer()
    {
        marketplaceService->setServerUrl("");

        serverUrl.removeAll();
        connectionStatus = "Disconnected";
        isServerConnected.store(false);

        // Clear cached data
        cachedExtensions.removeAll();
        cachedCategories.removeAll();
        extensionsNeedRefresh = true;
        categoriesNeedRefresh = true;
        iconCacheDirty = true;

        // Clear any active installations
        activeInstalls.removeAll();
        installMessages.removeAll();

        showNotification("Disconnected from marketplace server");
    }
    void MarketplaceView::renderServerSettings()
    { /* TODO */
    }

    void MarketplaceView::logError(String const& operation, String const& error)
    {
        MOSAIC_LOG_ERROR("MarketplaceView", "{}: {}", operation, error);
    }

    void MarketplaceView::showNotification(String const& message, bool isError)
    {
        MOSAIC_LOG_INFO("MarketplaceView", "Notification: {}", message);

        auto notificationService = MOSAIC_SERVICE(NotificationService);

        if (isError)
        {
            notificationService->showError("Marketplace: " + message);
        }
        else
        {
            notificationService->showSuccess("Marketplace: " + message);
        }
    }

    void MarketplaceView::openMarketplaceSettings()
    {
        MOSAIC_LOG_INFO("MarketplaceView", "Opening marketplace settings");

        auto* viewService = MOSAIC_SERVICE(UI::ViewService);

        viewService->openViewWith("tool.settings", "marketplace");
        MOSAIC_LOG_INFO("MarketplaceView", "Successfully opened marketplace settings category");
    }

    void MarketplaceView::renderPublishDialog()
    {
        bool closeDialog = false;
        bool attemptPublish = false;

        if (ImGui::IsKeyPressed(ImGuiKey_Escape))
        {
            closeDialog = true;
        }
        else if (ImGui::IsKeyPressed(ImGuiKey_Enter) && !selectedExtensionPath.isEmpty() && !isPublishing.load())
        {
            attemptPublish = true;
        }

        if (showPublishDialog)
        {
            ImGui::openPopup("Publish Extension");
        }

        ImGui::setNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGui::Cond::Always, ImVec2(0.5f, 0.5f));
        ImGui::setNextWindowSize(ImVec2(700, 600), ImGui::Cond::Always);

        bool modalOpen = true;
        if (ImGui::beginPopupModal("Publish Extension", &modalOpen, ImGui::WindowFlags::NoResize | ImGui::WindowFlags::NoSavedSettings))
        {
            ImGui::textColored(ImVec4(0.9f, 0.9f, 0.3f, 1.0f), "📦 Publish Extension to Marketplace");
            ImGui::separator();
            ImGui::spacing();

            ImGui::alignTextToFramePadding();
            ImGui::text("Extension Folder:");
            ImGui::sameLine(150.0f);

            if (ImGui::button("📁 Browse...", ImVec2(120, 0)))
            {
                openExtensionFolderDialog();
            }

            ImGui::spacing();

            if (!selectedExtensionPath.isEmpty())
            {
                ImGui::textColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "Selected:");
                ImGui::sameLine();

                String displayPath = selectedExtensionPath;
                if (displayPath.getCount() > 70)
                {
                    displayPath = "..." + displayPath.substring(displayPath.getCount() - 67);
                }
                ImGui::textColored(ImVec4(0.7f, 1.0f, 0.7f, 1.0f), displayPath);

                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip(selectedExtensionPath);
                }
            }
            else
            {
                ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "No extension folder selected");
            }

            bool validationSucceeded = !isValidating.load() && publishError.isEmpty() && (isPublishing.load() || !publishSuccess.isEmpty());

            // Expander 1: Extension Metadata
            if (!selectedExtensionPath.isEmpty())
            {
                if (selectedExtensionMetadata.isValid)
                {
                    showCreateMarketplaceForm = true;

                    if (editableMetadata.name.isEmpty() && editableMetadata.title.isEmpty() && editableMetadata.version.isEmpty())
                    {
                        editableMetadata.name = selectedExtensionMetadata.name;
                        editableMetadata.title = selectedExtensionMetadata.title;
                        editableMetadata.version = selectedExtensionMetadata.version;
                        editableMetadata.description = selectedExtensionMetadata.description;
                        editableMetadata.author = selectedExtensionMetadata.author;
                        editableMetadata.icon = selectedExtensionMetadata.icon;

                        auto joinList = [](Vector<String> const& items)
                        {
                            String out;
                            for (size_t i = 0; i < items.getCount(); ++i)
                            {
                                if (i > 0)
                                    out += ", ";
                                out += items[i];
                            }
                            return out;
                        };
                        editableMetadata.categoriesText = joinList(selectedExtensionMetadata.categories);
                        editableMetadata.tagsText = joinList(selectedExtensionMetadata.tags);
                        editableMetadata.platformsText = joinList(selectedExtensionMetadata.platforms);
                        editableMetadata.images = selectedExtensionMetadata.images;
                    }

                    if (validationSucceeded)
                    {
                        ImGui::setNextItemOpen(false, ImGui::Cond::Always);
                    }

                    if (ImGui::collapsingHeader("📝 Marketplace Metadata", ImGui::TreeNodeFlags::DefaultOpen))
                    {
                        renderCreateMarketplaceForm();
                    }
                }
                else
                {
                    // Show parsing error or status when folder selected but no valid metadata
                    if (!selectedExtensionMetadata.parseError.isEmpty())
                    {
                        // Check if the error is specifically about missing file
                        bool isMissingFile = (selectedExtensionMetadata.parseError == "marketplace.json file not found");

                        if (isMissingFile)
                        {
                            showCreateMarketplaceForm = true;

                            if (editableMetadata.name.isEmpty() && editableMetadata.title.isEmpty() && editableMetadata.version.isEmpty())
                            {
                                loadDataFromExtensionJson();
                            }
                            if (validationSucceeded)
                            {
                                ImGui::setNextItemOpen(false, ImGui::Cond::Always);
                            }
                            if (ImGui::collapsingHeader("📝 Marketplace Metadata", ImGui::TreeNodeFlags::DefaultOpen))
                            {
                                renderCreateMarketplaceForm();
                            }
                        }
                        else if (isMissingFile && showCreateMarketplaceForm)
                        {
                            // Show the editable form
                            if (validationSucceeded)
                            {
                                ImGui::setNextItemOpen(false, ImGui::Cond::Always);
                            }

                            if (ImGui::collapsingHeader("📝 Create Marketplace Metadata", ImGui::TreeNodeFlags::DefaultOpen))
                            {
                                renderCreateMarketplaceForm();
                            }
                        }
                        else
                        {
                            // Show parsing error for existing but invalid files
                            ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "❌ Parsing failed:");
                            ImGui::textWrapped(selectedExtensionMetadata.parseError);

                            // Show suggestion for fixing
                            ImGui::spacing();
                            ImGui::textColored(ImVec4(0.8f, 0.8f, 0.4f, 1.0f), "💡 Please ensure:");
                            ImGui::BulletText("File contains valid JSON with required fields: id, name, version");
                            ImGui::BulletText("All JSON syntax is correct (no trailing commas, proper quotes)");

                            // Add retry button
                            ImGui::spacing();

                            if (ImGui::button("🔄 Retry Parsing"))
                            {
                                MOSAIC_LOG_INFO("MarketplaceView", "Retrying metadata parsing for: {}", selectedExtensionPath);
                                parseExtensionMetadata(selectedExtensionPath);
                            }
                        }
                    }
                    else
                    {
                        // Show parsing status when folder selected but no valid metadata yet
                        ImGui::text("Parsing marketplace.json...");

                        // Show loading spinner for metadata parsing
                        ImVec2 spinnerPos = ImVec2(ImGui::GetCursorScreenPos().x + 20, ImGui::GetCursorScreenPos().y + 5);
                        loadingSpinner.update();
                        loadingSpinner.render(spinnerPos, 10.0f);
                    }
                }
            }

            // Expander 2: Server Result (shows during/after publishing)
            bool isCurrentlyPublishing = isPublishing.load();
            bool isCurrentlyValidating = isValidating.load();
            bool hasServerResult = isCurrentlyValidating || isCurrentlyPublishing || !publishSuccess.isEmpty() || !publishError.isEmpty();

            if (hasServerResult)
            {
                if (validationSucceeded)
                {
                    ImGui::setNextItemOpen(true, ImGui::Cond::Always);
                }
                bool isServerResultOpen = ImGui::collapsingHeader("🗺️ Server Result", ImGui::TreeNodeFlags::DefaultOpen);
                if (isServerResultOpen)
                {
                    ImGui::Indent(20.0f);

                    if (isCurrentlyValidating)
                    {
                        ImGui::text("Validating extension manifest...");

                        // Show loading spinner for validation
                        ImVec2 spinnerPos = ImVec2(ImGui::GetCursorScreenPos().x + 20, ImGui::GetCursorScreenPos().y + 5);
                        loadingSpinner.update();
                        loadingSpinner.render(spinnerPos, 12.0f);
                    }
                    else if (isCurrentlyPublishing)
                    {
                        ImGui::text("Publishing...");
                        ImGui::text(publishProgress);

                        // Show loading spinner
                        ImVec2 spinnerPos = ImVec2(ImGui::GetCursorScreenPos().x + 20, ImGui::GetCursorScreenPos().y + 10);
                        loadingSpinner.update();
                        loadingSpinner.render(spinnerPos, 12.0f);
                    }
                    else if (!publishSuccess.isEmpty())
                    {
                        ImGui::textColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "✅ Success!");
                        ImGui::textWrapped(publishSuccess);
                    }
                    else if (!publishError.isEmpty())
                    {
                        ParsedError parsedError = parseErrorMessage(publishError);
                        renderErrorDisplay(parsedError);
                    }

                    ImGui::Unindent(20.0f);
                }
            }

            // Push buttons to bottom of dialog
            float windowHeight = ImGui::GetWindowHeight();
            float contentHeight = ImGui::GetCursorPosY();
            float buttonAreaHeight = 60.0f; // Space for buttons, separator, and padding
            float remainingSpace = windowHeight - contentHeight - buttonAreaHeight;

            if (remainingSpace > 0)
            {
                ImGui::dummy(ImVec2(0, remainingSpace));
            }

            ImGui::separator();
            ImGui::spacing();

            float buttonWidth = 120.0f;
            float availWidth = ImGui::getContentSize().x;
            float buttonSpacing = ImGui::getStyle().ItemSpacing.x;

            // button logic - allow retry when there's an error
            bool hasError = publishCompleted && !publishError.isEmpty();
            bool hasSuccess = publishCompleted && !publishSuccess.isEmpty();
            bool canPublish = !selectedExtensionPath.isEmpty() &&
                              (selectedExtensionMetadata.isValid || (showCreateMarketplaceForm && hasValidEditableMetadata())) &&
                              !isCurrentlyValidating && !isCurrentlyPublishing && (!publishCompleted || hasError);
            bool isCompleted = hasSuccess;
            String buttonText = isCompleted ? "Close" : (hasError ? "Retry" : "Publish");

            // button layout - always use spacing approach (no columns)
            if (isCompleted)
            {
                // Single centered Close button using spacing
                float centeringSpace = (availWidth - buttonWidth) * 0.5f;
                if (centeringSpace > 0)
                {
                    ImGui::dummy(ImVec2(centeringSpace, 0));
                    ImGui::sameLine();
                }
            }
            else
            {
                // Two centered buttons using manual spacing
                float totalButtonWidth = buttonWidth * 2 + buttonSpacing;
                float centeringSpace = (availWidth - totalButtonWidth) * 0.5f;

                // Add spacing to center the buttons
                if (centeringSpace > 0)
                {
                    ImGui::dummy(ImVec2(centeringSpace, 0));
                    ImGui::sameLine();
                }

                if (ImGui::button("Cancel", ImVec2(buttonWidth, 0)) || closeDialog)
                {
                    showPublishDialog = false;
                    selectedExtensionPath.removeAll();
                    selectedExtensionMetadata = {};
                    publishError.removeAll();
                    publishSuccess.removeAll();
                    publishProgress.removeAll();
                    publishCompleted = false;
                    isValidating.store(false);
                    isPublishing.store(false);
                    showCreateMarketplaceForm = false;
                    resetEditableMetadata();
                }
                ImGui::sameLine();
            }

            // Publish/Close button with accent color and proper disabled state
            if (!canPublish && !isCompleted)
            {
                ImGui::beginDisabled();
            }

            // Use accent color for publish button or green for close button
            if (isCompleted)
            {
                ImGui::pushStyleColor(ImGui::Color::Button, IM_COL32(40, 150, 40, 255));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, IM_COL32(60, 170, 60, 255));
            }
            else if (canPublish)
            {
                ImGui::pushStyleColor(ImGui::Color::Button, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
                ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImGui::getStyleColorVec4(ImGui::Color::ButtonActive));
            }

            if ((ImGui::button(buttonText, ImVec2(buttonWidth, 0)) || (attemptPublish && canPublish)) && (canPublish || isCompleted))
            {
                if (isCompleted)
                {
                    // Close dialog when "Close" button is clicked
                    showPublishDialog = false;
                    selectedExtensionPath.removeAll();
                    selectedExtensionMetadata = {};
                    publishError.removeAll();
                    publishSuccess.removeAll();
                    publishProgress.removeAll();
                    publishCompleted = false;
                    isValidating.store(false);
                    isPublishing.store(false);
                    showCreateMarketplaceForm = false;
                    resetEditableMetadata();
                }
                else
                {
                    // Start validation and publishing process (or retry)
                    publishError.removeAll();
                    publishSuccess.removeAll();
                    publishProgress.removeAll();
                    publishCompleted = false;
                    isValidating.store(true);
                    isPublishing.store(false);

                    // Start async validation and publishing
                    publishFuture = std::async(
                        std::launch::async,
                        [this]()
                        {
                            // If we're in create form mode and have valid editable metadata, save iter first
                            if (showCreateMarketplaceForm && hasValidEditableMetadata())
                            {
                                publishProgress = "Creating marketplace.json...";
                                if (!saveMarketplaceMetadata(selectedExtensionPath))
                                {
                                    publishError = "Failed to create marketplace.json file";
                                    publishCompleted = true;
                                    isValidating.store(false);
                                    isPublishing.store(false);
                                    return false;
                                }

                                // Re-parse the metadata after creating the file
                                parseExtensionMetadata(selectedExtensionPath);
                                showCreateMarketplaceForm = false;
                                resetEditableMetadata();
                            }

                            // Validate the extension folder first
                            String errorMsg;

                            if (!validateManifestFiles(selectedExtensionPath, errorMsg))
                            {
                                publishError = errorMsg;
                                publishCompleted = true;
                                isValidating.store(false);
                                isPublishing.store(false);
                                return false;
                            }

                            isValidating.store(false);
                            isPublishing.store(true);
                            publishProgress = "Creating package...";

                            // Create package file
                            String tempPackagePath = std::tmpnam(nullptr) + String(".mosaicpkg");

                            if (!createPackageFile(selectedExtensionPath, tempPackagePath))
                            {
                                publishError = "Failed to create package file";
                                publishCompleted = true;
                                isPublishing.store(false);
                                return false;
                            }

                            // Publish the extension
                            publishExtensionAsync(tempPackagePath);
                            return true;
                        });
                }
            }

            if (!canPublish && !isCompleted)
            {
                ImGui::endDisabled();
            }

            if (canPublish || isCompleted)
            {
                ImGui::popStyleColor(2);
            }

            ImGui::endPopup(); // Move EndPopup inside the BeginPopupModal block
        }

        // Handle modal closure
        if (!modalOpen)
        {
            showPublishDialog = false;
            selectedExtensionPath.removeAll();
            selectedExtensionMetadata = {};
            publishError.removeAll();
            publishSuccess.removeAll();
            publishProgress.removeAll();
            publishCompleted = false;
            isValidating.store(false);
            isPublishing.store(false);
            showCreateMarketplaceForm = false;
            resetEditableMetadata();
        }

        // Check if async validation/publishing is complete
        if (publishFuture.valid() &&
            publishFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            bool success = publishFuture.get();
            isValidating.store(false);
            isPublishing.store(false);
            publishCompleted = true;

            if (success && publishError.isEmpty())
            {
                publishSuccess = "🎉 Extension published successfully!\n\nYour extension is now available in the marketplace and can be downloaded by other users.";
                publishProgress.removeAll();
                showNotification("Extension published successfully! 🎉");

                // Use the same refresh codepath as the toolbar Refresh button
                scheduleRefresh(true);
                refreshExtensions();
                refreshCategories();
            }
            // Error case is handled by the async function setting publishError
        }
    }

    void MarketplaceView::openExtensionFolderDialog()
    {
        // Use native system folder dialog
        auto systemService = MOSAIC_SERVICE(SystemService);
        if (systemService)
        {
            String selectedPath = systemService->showSelectDirectoryDialog("Select Extension Folder");

#ifdef __APPLE__
            // Restore focus after native dialog on macOS
            // Note: This would need access to MainWindow's restoreFocusAfterDialog method
            // For now, we'll just continue - the focus issue is minor
#endif

            if (!selectedPath.isEmpty())
            {
                selectedExtensionPath = selectedPath;
                MOSAIC_LOG_INFO("MarketplaceView", "Selected extension folder: {}", selectedPath);

                // Clear any previous publish state when selecting a new folder
                publishError.removeAll();
                publishSuccess.removeAll();
                publishProgress.removeAll();
                publishCompleted = false;
                isValidating.store(false);
                isPublishing.store(false);

                // Reset form and ensure iter is visible for prefill
                resetEditableMetadata();
                showCreateMarketplaceForm = true;

                // Parse the marketplace metadata immediately
                parseExtensionMetadata(selectedPath);
            }
        }
        else
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "SystemService not available for folder dialog");
            // Fallback to showing an error notification
            showNotification("System folder dialog not available", true);
        }
    }

    bool MarketplaceView::validateExtensionFolder(String const& folderPath)
    {
        if (folderPath.isEmpty())
            return false;

        // Check if folder exists
        if (!FileUtilities::exists(folderPath) || !FileUtilities::isDirectory(folderPath))
            return false;

        // Check for required files
        String extensionManifest = folderPath + "/extension.json";
        String marketplaceManifest = folderPath + "/marketplace.json";

        return FileUtilities::exists(extensionManifest) && FileUtilities::exists(marketplaceManifest);
    }

    bool MarketplaceView::validateManifestFiles(String const& folderPath, String& errorMsg)
    {
        if (!validateExtensionFolder(folderPath))
        {
            errorMsg = "Invalid extension folder. Missing extension.json or marketplace.json files.";
            return false;
        }

        // TODO: Add detailed JSON validation
        // For now, just check if files exist and are readable

        String extensionManifest = folderPath + "/extension.json";
        String marketplaceManifest = folderPath + "/marketplace.json";

        try
        {
            FileStream extFile = FileStream::make(extensionManifest);
            if (!extFile.isOpened())
            {
                errorMsg = "Cannot read extension.json file";
                return false;
            }

            std::ifstream mktFile{std::string(marketplaceManifest)};
            if (!mktFile.is_open())
            {
                errorMsg = "Cannot read marketplace.json file";
                return false;
            }

            // Parse marketplace.json to validate icon requirements
            String marketplaceContent((std::istreambuf_iterator<char>(mktFile)), std::istreambuf_iterator<char>());

            try
            {
                auto marketplaceJson = nlohmann::json::parse(marketplaceContent);

                // Check if icon field exists and validate iter's square
                if (marketplaceJson.contains("icon") && marketplaceJson["icon"].is_string())
                {
                    String iconPath = marketplaceJson["icon"];

                    if (!iconPath.isEmpty())
                    {
                        String fullIconPath = folderPath + "/" + iconPath;
                        String iconErrorMsg;

                        if (!validateIconIsSquare(fullIconPath, iconErrorMsg))
                        {
                            errorMsg = iconErrorMsg;
                            return false;
                        }
                    }
                }
            }
            catch (const std::exception& e)
            {
                errorMsg = "Error parsing marketplace.json: " + String(e.what());
                return false;
            }

            return true;
        }
        catch (const std::exception& e)
        {
            errorMsg = "Error validating manifest files: " + String(e.what());
            return false;
        }
    }

    bool MarketplaceView::createPackageFile(String const& folderPath, String const& outputPath)
    {
        try
        {
            publishProgress = "Creating ZIP package...";

            // Use system zip command to create the package
            // TODO: Replace with proper ZIP library implementation
            String command = "cd \"" + folderPath + "\" && zip -r \"" + outputPath + "\" .";

            int result = std::system(command.asPointer());

            if (result != 0)
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Failed to create ZIP package, command returned: {}", result);
                return false;
            }

            // Verify the package was created
            if (!FileUtilities::exists(outputPath))
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Package file was not created: {}", outputPath);
                return false;
            }

            MOSAIC_LOG_INFO("MarketplaceView", "Successfully created package: {}", outputPath);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Exception creating package: {}", e.what());
            return false;
        }
    }

    void MarketplaceView::publishExtensionAsync(String const& packagePath)
    {
        try
        {
            publishProgress = "Uploading to server...";

            if (!marketplaceService || !isConnectedToServer())
            {
                publishError = "❌ Not connected to marketplace server";
                publishCompleted = true;
                isPublishing.store(false);
                return;
            }

            // Create curl command to upload the package
            String serverUrl = marketplaceService->getServerUrl();
            String uploadUrl = serverUrl + "/api/v1/extensions";

            String curlCommand = "curl -X POST \"" + uploadUrl + "\" "
                                                                 "-H \"Content-Type: application/octet-stream\" "
                                                                 "-H \"X-API-Key: developer\" "
                                                                 "--data-binary @\"" +
                                 packagePath + "\"";

            MOSAIC_LOG_INFO("MarketplaceView", "Executing upload command: {}", curlCommand);

            FILE* pipe = popen(curlCommand.asPointer(), "r");
            if (!pipe)
            {
                publishError = "❌ Failed to execute upload command";
                publishCompleted = true;
                isPublishing.store(false);
                return;
            }

            String response;
            char buffer[128];
            while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
            {
                response += buffer;
            }

            int exitCode = pclose(pipe);

            // Clean up the temporary package file
            FileUtilities::remove(packagePath);

            // Handle connection/upload failures
            if (exitCode != 0)
            {
                publishError = "❌ Upload Failed\n• " + response;
                publishCompleted = true;
                isPublishing.store(false);
                MOSAIC_LOG_ERROR("MarketplaceView", "Upload failed with exit code {}: {}", exitCode, response);
                return;
            }

            // Parse server response
            MOSAIC_LOG_INFO("MarketplaceView", "Server response: {}", response);

            auto json = nlohmann::json::parse(response);

            if (json.contains("status") && json["status"] == "success")
            {
                publishProgress = "Upload successful!";
                MOSAIC_LOG_INFO("MarketplaceView", "Extension published successfully");

                // Clear image cache after successful publishing to ensure fresh images
                if (marketplaceService)
                {
                    marketplaceService->clearImageCache();
                    MOSAIC_LOG_INFO("MarketplaceView", "Cleared image cache after successful publishing");
                }

                // Mark extensions for refresh to show updated data
                extensionsNeedRefresh = true;
            }
            else if (json.contains("status") && json["status"] == "error")
            {
                // The message field contains a JSON string that needs to be parsed
                String messageJsonStr = json["message"].get<String>();
                auto messageJson = nlohmann::json::parse(messageJsonStr);

                String mainMessage = messageJson["message"].get<String>();
                String formattedError = "❌ " + mainMessage;

                if (messageJson.contains("errors") && messageJson["errors"].is_array())
                {
                    for (const auto& error : messageJson["errors"])
                    {
                        formattedError += "\n• " + error.get<String>();
                    }
                }

                publishError = formattedError;
                publishCompleted = true;
                isPublishing.store(false);
                MOSAIC_LOG_ERROR("MarketplaceView", "Server returned error: {}", mainMessage);
            }
            else
            {
                publishError = "❌ Unknown server response";
                publishCompleted = true;
                isPublishing.store(false);
                MOSAIC_LOG_ERROR("MarketplaceView", "Unknown server response: {}", response);
            }
        }
        catch (const std::exception& e)
        {
            publishError = "❌ Upload failed: " + String(e.what());
            publishCompleted = true;
            isPublishing.store(false);
            MOSAIC_LOG_ERROR("MarketplaceView", "Exception during upload: {}", e.what());
        }
    }

    void MarketplaceView::onPublishComplete(bool success, String const& message)
    {
        isPublishing.store(false);

        if (success)
        {
            showNotification("Extension published successfully! 🎉");
            showPublishDialog = false;
            selectedExtensionPath.removeAll();
            publishProgress.removeAll();
            publishError.removeAll();

            // Use the same refresh codepath as the toolbar Refresh button
            scheduleRefresh(true);
            refreshExtensions();
            refreshCategories();
        }
        else
        {
            publishError = message;
            showNotification("Publishing failed: " + message, true);
        }
    }

    void MarketplaceView::parseExtensionMetadata(String const& folderPath)
    {
        MOSAIC_LOG_INFO("MarketplaceView", "Starting to parse extension metadata from: {}", folderPath);

        // Reset metadata
        selectedExtensionMetadata = {};
        selectedExtensionMetadata.isValid = false;

        String marketplaceManifestPath = folderPath + "/marketplace.json";
        MOSAIC_LOG_INFO("MarketplaceView", "Looking for marketplace.json at: {}", marketplaceManifestPath);

        // Check if file exists first
        if (!FileUtilities::exists(marketplaceManifestPath))
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "marketplace.json file does not exist at: {}", marketplaceManifestPath);
            selectedExtensionMetadata.parseError = "marketplace.json file not found";
            return;
        }

        try
        {
            std::ifstream file{std::string(marketplaceManifestPath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Cannot read marketplace.json from: {}", marketplaceManifestPath);
                selectedExtensionMetadata.parseError = "Cannot read marketplace.json file";
                return;
            }

            MOSAIC_LOG_INFO("MarketplaceView", "Successfully opened marketplace.json file");

            // Read the entire file content for better error reporting
            String content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            MOSAIC_LOG_INFO("MarketplaceView", "File content length: {} characters", content.getCount());

            if (content.isEmpty())
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "marketplace.json file is empty");
                selectedExtensionMetadata.parseError = "marketplace.json file is empty";
                return;
            }

            // Parse JSON
            nlohmann::json json = nlohmann::json::parse(content);
            MOSAIC_LOG_INFO("MarketplaceView", "Successfully parsed JSON from marketplace.json");

            // Parse the flat marketplace.json structure
            selectedExtensionMetadata.name = json.value("name", "");
            selectedExtensionMetadata.title = json.value("title", "");
            selectedExtensionMetadata.version = json.value("version", "");
            selectedExtensionMetadata.description = json.value("description", "");
            selectedExtensionMetadata.author = json.value("author", "");
            selectedExtensionMetadata.icon = json.value("icon", "");

            // Parse arrays
            if (json.contains("categories") && json["categories"].is_array())
            {
                selectedExtensionMetadata.categories = json["categories"].get<Vector<String>>();
            }

            if (json.contains("images") && json["images"].is_array())
            {
                selectedExtensionMetadata.images = json["images"].get<Vector<String>>();
            }

            if (json.contains("platforms") && json["platforms"].is_array())
            {
                selectedExtensionMetadata.platforms = json["platforms"].get<Vector<String>>();
            }

            if (json.contains("tags") && json["tags"].is_array())
            {
                selectedExtensionMetadata.tags = json["tags"].get<Vector<String>>();
            }

            // Detailed validation logging
            MOSAIC_LOG_INFO("MarketplaceView", "Validation check: name: '{}' (empty: {})", selectedExtensionMetadata.name, selectedExtensionMetadata.name.isEmpty());
            MOSAIC_LOG_INFO("MarketplaceView", "Validation check: title: '{}' (empty: {})", selectedExtensionMetadata.title, selectedExtensionMetadata.title.isEmpty());
            MOSAIC_LOG_INFO("MarketplaceView", "Validation check: version: '{}' (empty: {})", selectedExtensionMetadata.version, selectedExtensionMetadata.version.isEmpty());

            // Mark as valid if we have the essential fields
            selectedExtensionMetadata.isValid = !selectedExtensionMetadata.name.isEmpty() &&
                                                !selectedExtensionMetadata.title.isEmpty() &&
                                                !selectedExtensionMetadata.version.isEmpty();

            if (!selectedExtensionMetadata.isValid)
            {
                String missing;

                if (selectedExtensionMetadata.title.isEmpty())
                {
                    missing += "title ";
                }

                if (selectedExtensionMetadata.name.isEmpty())
                {
                    missing += "name ";
                }

                if (selectedExtensionMetadata.version.isEmpty())
                {
                    missing += "version ";
                }

                selectedExtensionMetadata.parseError = "Missing required fields: " + missing;
                MOSAIC_LOG_ERROR("MarketplaceView", "Extension metadata invalid - missing fields: {}", missing);
            }

            MOSAIC_LOG_INFO("MarketplaceView", "Parsed marketplace metadata for: '{}' v'{}' - Valid: {}", selectedExtensionMetadata.name, selectedExtensionMetadata.version, selectedExtensionMetadata.isValid);

            if (selectedExtensionMetadata.isValid)
            {
                MOSAIC_LOG_INFO("MarketplaceView", "✅ Metadata parsing completed successfully");
            }
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Failed to parse marketplace.json: {}", e.what());
            selectedExtensionMetadata = {};
            selectedExtensionMetadata.parseError = "JSON parsing error: " + String(e.what());
        }
    }

    void MarketplaceView::renderMetadataPropertyGrid()
    {
        if (!selectedExtensionMetadata.isValid)
            return;

        // Property grid table with validation column
        ImGui::TableFlags flags = ImGui::TableFlags::RowBg |
                                  ImGui::TableFlags::BordersInnerV |
                                  ImGui::TableFlags::SizingStretchProp |
                                  ImGui::TableFlags::ScrollY;

        if (ImGui::beginTable("MetadataTable", 3, flags, ImVec2(0, 180)))
        {
            ImGui::tableSetupColumn("Property", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Status", ImGui::TableColumnFlags::WidthFixed, 40.0f);
            ImGui::tableHeadersRow();

            auto addValidatedRow = [this](const char* property, String const& value, bool isRequired)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text(property);
                ImGui::tableSetColumnIndex(1);

                if (!value.isEmpty())
                {
                    ImGui::textWrapped(value);
                }
                else
                {
                    ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), isRequired ? "Missing (required)" : "Not specified");
                }

                ImGui::tableSetColumnIndex(2);

                // Validate field content
                bool isValid = !value.isEmpty() && !std::all_of(value.begin(), value.end(), ::isspace);

                if (isValid)
                {
                    renderValidationIcon(isRequired, true);
                }
                else if (isRequired)
                {
                    renderValidationIcon(isRequired, false);
                }
                // Optional empty fields show nothing (no icon)
            };

            auto addValidatedArrayRow = [this](const char* property, const Vector<String>& values, bool isRequired)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text(property);
                ImGui::tableSetColumnIndex(1);

                if (!values.isEmpty())
                {
                    String combined;

                    for (size_t i = 0; i < values.getCount(); ++i)
                    {
                        if (i > 0)
                            combined += ", ";
                        combined += values[i];
                    }
                    ImGui::textWrapped(combined);
                }
                else
                {
                    ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Not specified");
                }

                ImGui::tableSetColumnIndex(2);

                // Show validation icon for non-empty arrays
                if (!values.isEmpty())
                {
                    renderValidationIcon(isRequired, true);
                }
                else if (isRequired)
                {
                    renderValidationIcon(isRequired, false);
                }
                // Optional empty arrays show nothing (no icon)
            };

            auto addFileRow = [this](const char* property, String const& filePath, bool isRequired)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text(property);
                ImGui::tableSetColumnIndex(1);

                if (!filePath.isEmpty())
                {
                    ImGui::textWrapped(filePath);
                }
                else
                {
                    ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "Not specified");
                }

                ImGui::tableSetColumnIndex(2);

                if (!filePath.isEmpty())
                {
                    bool exists = validateFileExists(filePath);
                    renderValidationIcon(isRequired, exists);
                }
                else if (isRequired)
                {
                    renderValidationIcon(isRequired, false);
                }
            };

            auto addImageArrayRow = [this](const char* property, const Vector<String>& imagePaths)
            {
                if (imagePaths.isEmpty())
                {
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::text(property);
                    ImGui::tableSetColumnIndex(1);

                    // Display image paths
                    String combined;
                    int missingCount = 0;
                    int totalCount = static_cast<int>(imagePaths.getCount());

                    for (size_t i = 0; i < imagePaths.getCount(); ++i)
                    {
                        if (i > 0)
                            combined += ", ";
                        combined += imagePaths[i];

                        if (!validateFileExists(imagePaths[i]))
                        {
                            missingCount++;
                        }
                    }
                    ImGui::textWrapped(combined);

                    ImGui::tableSetColumnIndex(2);

                    // Show overall status for image array
                    if (missingCount == 0)
                    {
                        renderValidationIcon(false, true);
                    }
                    else if (missingCount == totalCount)
                    {
                        renderValidationIcon(false, false);
                    }
                    else
                    {
                        ImGui::textColored(ImVec4(0.8f, 0.6f, 0.2f, 1.0f), "⚠️");
                        if (ImGui::isItemHovered())
                        {
                            ImGui::setTooltipFormat("Some images missing ({}/{})", missingCount, totalCount);
                        }
                    }
                }
            };

            // Display properties with validation
            addValidatedRow("Name", selectedExtensionMetadata.name, true);                   // Required
            addValidatedRow("Title", selectedExtensionMetadata.title, true);                 // Required
            addValidatedRow("Version", selectedExtensionMetadata.version, true);             // Required
            addValidatedRow("Author", selectedExtensionMetadata.author, false);              // Optional
            addValidatedRow("Description", selectedExtensionMetadata.description, false);    // Optional
            addFileRow("Icon", selectedExtensionMetadata.icon, false);                       // Icon is optional but recommended
            addValidatedArrayRow("Categories", selectedExtensionMetadata.categories, false); // Optional
            addValidatedArrayRow("Platforms", selectedExtensionMetadata.platforms, false);   // Optional
            addValidatedArrayRow("Tags", selectedExtensionMetadata.tags, false);             // Optional
            addImageArrayRow("Images", selectedExtensionMetadata.images);

            ImGui::endTable();
        }
    }

    String MarketplaceView::parseServerErrorResponse(String const& response)
    {
        try
        {
            // Try to parse the response as JSON
            nlohmann::json json = nlohmann::json::parse(response);

            if (json.contains("message") && json.contains("errors"))
            {
                String mainMessage = json["message"].get<String>();
                auto errors = json["errors"];

                String formattedError = "🚨 " + mainMessage + "\n\n";

                if (errors.is_array())
                {
                    for (const auto& error : errors)
                    {
                        if (error.is_string())
                        {
                            String errorStr = error.get<String>();
                            // Add bullet point for readability
                            formattedError += "• " + errorStr + "\n";
                        }
                    }
                }

                return formattedError;
            }
            else if (json.contains("message"))
            {
                return "🚨 " + json["message"].get<String>();
            }
        }
        catch (const std::exception& e)
        {
            // JSON parsing failed, try to extract meaningful info from raw response
            if (response.findFirst("JSON") != String::InvalidIndex && response.findFirst("parse") != String::InvalidIndex)
            {
                return "📝 JSON Format Error\n\nYour marketplace.json file contains invalid JSON syntax.\n\n🔧 Solution:\n• Check for missing or extra commas\n• Validate your JSON structure\n• Ensure all strings are properly quoted";
            }
            else if (response.findFirst("missing") != String::InvalidIndex && response.findFirst("name") != String::InvalidIndex)
            {
                return "📋 Missing Required Field\n\nYour marketplace.json is missing the required 'name' field.\n\n🔧 Solution:\n• Add a 'name' field to your marketplace.json\n• Example: {\"name\": \"com.example.myextension\", \"title\": \"My Extension\"}";
            }
            else if (response.findFirst("validation") != String::InvalidIndex && response.findFirst("failed") != String::InvalidIndex)
            {
                return "⚠️ Package Validation Failed\n\nThe server couldn't validate your extension package.\n\n🔧 Solutions:\n• Check that your .mosaicpkg file is a valid ZIP\n• Ensure extension.json and marketplace.json are present\n• Verify all required fields are included";
            }
        }

        // Fallback for unrecognized errors
        return "";
    }

    MarketplaceView::ParsedError MarketplaceView::parseErrorMessage(String const& errorMessage)
    {
        ParsedError result;

        if (errorMessage.isEmpty())
        {
            result.header = "❌ Unknown Error";
            return result;
        }

        // Split the error message into lines
        Vector<String> lines;
        std::stringstream ss{std::string(errorMessage)};
        std::string line;

        while (std::getline(ss, line))
        {
            if (!line.empty())
            {
                lines.append(line);
            }
        }

        if (lines.isEmpty())
        {
            result.header = "❌ Unknown Error";
            return result;
        }

        // First line is the header (should contain emoji + main message)
        result.header = lines[0];

        // If header doesn't start with an emoji, add ❌
        if (result.header.isEmpty() || (result.header.findFirst("🚨") == String::InvalidIndex &&
                                        result.header.findFirst("📝") == String::InvalidIndex &&
                                        result.header.findFirst("📋") == String::InvalidIndex &&
                                        result.header.findFirst("⚠️") == String::InvalidIndex &&
                                        result.header.findFirst("❌") == String::InvalidIndex))
        {
            result.header = "❌ " + result.header;
        }

        // Collect error lines (lines starting with • or other patterns)
        for (size_t i = 1; i < lines.getCount(); ++i)
        {
            String const& currentLine = lines[i];

            // Skip empty lines and section headers
            if (currentLine.isEmpty() ||
                currentLine.findFirst("🔧") != String::InvalidIndex ||
                currentLine.findFirst("Solution") != String::InvalidIndex)
            {
                continue;
            }

            // Add bullet-pointed errors and general error lines
            if (currentLine.findFirst("•") != String::InvalidIndex ||
                currentLine.findFirst("error") != String::InvalidIndex ||
                currentLine.findFirst("Error") != String::InvalidIndex ||
                currentLine.findFirst("failed") != String::InvalidIndex ||
                currentLine.findFirst("Failed") != String::InvalidIndex ||
                currentLine.findFirst("missing") != String::InvalidIndex ||
                currentLine.findFirst("Missing") != String::InvalidIndex ||
                currentLine.findFirst("invalid") != String::InvalidIndex ||
                currentLine.findFirst("Invalid") != String::InvalidIndex ||
                i <= 5) // Include first few lines as potential errors
            {
                result.errors.append(currentLine);
            }
        }

        // If no specific errors found, add a general message
        if (result.errors.isEmpty() && lines.getCount() > 1)
        {
            result.errors.append("Check the error details and try again.");
        }

        return result;
    }

    void MarketplaceView::renderErrorDisplay(const ParsedError& parsedError)
    {
        // Header with red color
        ImGui::textColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), parsedError.header);

        if (!parsedError.errors.isEmpty())
        {
            ImGui::spacing();

            // Create scrollable child window for errors
            float errorListHeight = std::min(150.0f, parsedError.errors.getCount() * ImGui::GetTextLineHeightWithSpacing() + 10.0f);

            if (ImGui::beginChild("ErrorList", ImVec2(0, errorListHeight), ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
            {
                for (const auto& error : parsedError.errors)
                {
                    // Use a slightly dimmed color for individual error lines
                    ImGui::textColored(ImVec4(0.9f, 0.6f, 0.6f, 1.0f), error);
                }
            }
            ImGui::endChild();
        }
    }

    bool MarketplaceView::validateFileExists(String const& filePath) const
    {
        if (filePath.isEmpty() || selectedExtensionPath.isEmpty())
        {
            return false;
        }

        String fullPath = selectedExtensionPath + "/" + filePath;
        return FileUtilities::exists(fullPath);
    }

    bool MarketplaceView::validateIconIsSquare(String const& iconPath, String& errorMsg) const
    {
        if (iconPath.isEmpty())
        {
            errorMsg = "Icon path is empty";
            return false;
        }

        if (!FileUtilities::exists(iconPath))
        {
            errorMsg = "Icon file not found: " + iconPath;
            return false;
        }

        // Use stb_image to get image dimensions without loading full pixel data
        int width, height, channels;
        int result = stbi_info(iconPath.asPointer(), &width, &height, &channels);

        if (result == 0)
        {
            errorMsg = "Failed to read icon image info: " + String(stbi_failure_reason());
            return false;
        }

        bool isSquare = (width == height);
        if (!isSquare)
        {
            errorMsg = "Icon must be square (width = height). Current dimensions: " +
                       StringUtilities::toString(width) + "x" + StringUtilities::toString(height) +
                       "\n\n🔧 Solution: Resize your icon to be square (e.g., 512x512, 256x256, 128x128)";
            return false;
        }

        return true;
    }

    void MarketplaceView::renderValidationIcon(bool isRequired, bool exists) const
    {
        if (isRequired)
        {
            if (exists)
            {
                ImGui::textColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "✅");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Required");
                }
            }
            else
            {
                ImGui::textColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "❌");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Required");
                }
            }
        }
        else
        {
            if (exists)
            {
                ImGui::textColored(ImVec4(0.2f, 0.7f, 0.9f, 1.0f), "☑");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Optional");
                }
            }
            else
            {
                ImGui::textColored(ImVec4(0.8f, 0.8f, 0.2f, 1.0f), "⚠️");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Optional");
                }
            }
        }
    }

    void MarketplaceView::renderCreateMarketplaceForm()
    {
        ImGui::text("Create a new marketplace.json file for this extension:");
        ImGui::spacing();

        // Create form with validation feedback
        ImGui::TableFlags flags = ImGui::TableFlags::RowBg |
                                  ImGui::TableFlags::BordersInnerV |
                                  ImGui::TableFlags::SizingFixedFit;

        if (ImGui::beginTable("CreateMetadataTable", 3, flags, ImVec2(0, 0)))
        {
            ImGui::tableSetupColumn("Field", ImGui::TableColumnFlags::WidthFixed, 100.0f);
            ImGui::tableSetupColumn("Input", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Status", ImGui::TableColumnFlags::WidthFixed, 30.0f);
            ImGui::tableHeadersRow();

            auto renderFormRow = [this](const char* label, String& value, bool isRequired, const char* hint = nullptr)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::alignTextToFramePadding();

                if (isRequired)
                {
                    ImGui::textColored(ImVec4(1.0f, 0.8f, 0.8f, 1.0f), label);
                }
                else
                {
                    ImGui::text(label);
                }

                ImGui::tableSetColumnIndex(1);
                ImGui::setNextItemWidth(-FLT_MIN);

                String inputId = String("##") + label;

                if (StringUtilities::compare(label, "Description") == 0)
                {
                    ImGui::inputTextMultiline(inputId, value, ImVec2(0, 60));
                }
                else
                {
                    ImGui::inputText(inputId, value);
                }

                if (hint && ImGui::isItemHovered())
                {
                    ImGui::setTooltip(hint);
                }

                ImGui::tableSetColumnIndex(2);

                bool hasContent = !value.isEmpty();
                if (hasContent)
                {
                    renderValidationIcon(isRequired, true);
                }
                else if (isRequired)
                {
                    renderValidationIcon(isRequired, false);
                }
            };

            renderFormRow("Name", editableMetadata.name, true, "Identifier (e.g. com.company.extension)");
            renderFormRow("Title", editableMetadata.title, true, "Display name shown in marketplace");
            renderFormRow("Version", editableMetadata.version, true, "Version number (e.g. 1.0.0)");
            renderFormRow("Description", editableMetadata.description, false, "Brief description of what your extension does");
            renderFormRow("Author", editableMetadata.author, false, "Your name or company name");
            renderFormRow("Icon", editableMetadata.icon, false, "Path to icon file relative to extension folder");
            renderFormRow("Categories", editableMetadata.categoriesText, false, "Comma-separated list (e.g. productivity, tools)");
            renderFormRow("Tags", editableMetadata.tagsText, false, "Comma-separated list of keywords");
            renderFormRow("Platforms", editableMetadata.platformsText, false, "Supported platforms (e.g. windows, macos, linux)");

            // Images row with attachments UI (same behavior as ChatView)
            ImGui::tableNextRow();

            ImGui::tableSetColumnIndex(0);
            ImGui::alignTextToFramePadding();
            ImGui::text("Images");

            ImGui::tableSetColumnIndex(1);
            {
                float const thumbSize = 48.0f;
                float const spacing = 6.0f;
                int idxToRemove = -1;

                for (int ai = 0; ai < (int)editableMetadata.images.getCount(); ++ai)
                {
                    if (ai > 0)
                    {
                        ImGui::sameLine(0.0f, spacing);
                    }

                    ImGui::pushID(ai);

                    ImVec2 start = ImGui::GetCursorScreenPos();
                    ImVec2 end = ImVec2(start.x + thumbSize, start.y + thumbSize);
                    ImDrawList* dl = ImGui::GetWindowDrawList();
                    dl->AddRectFilled(start, end, ImGui::getColorU32(ImGui::Color::FrameBg), 6.0f);
                    dl->AddRect(start, end, ImGui::getColorU32(ImGui::Color::Border), 6.0f);

                    if (imageCache)
                    {
                        String abs = editableMetadata.images[ai];
                        Path p(abs);

                        if (!p.isAbsolute() && !selectedExtensionPath.isEmpty())
                        {
                            abs = (Path(selectedExtensionPath) / abs).string();
                        }

                        if (CachedImage const* imageBuffer = imageCache->getImage(abs))
                        {
                            if (imageBuffer->textureId != 0)
                            {
                                dl->AddImage((void*)(intptr_t)imageBuffer->textureId, start, end);
                            }
                        }
                    }
                    ImVec2 btnMin(end.x - 18.0f, start.y);
                    ImVec2 btnMax(end.x, start.y + 18.0f);
                    ImGui::setCursorScreenPos(btnMin);
                    ImGui::invisibleButton("remove", ImVec2(btnMax.x - btnMin.x, btnMax.y - btnMin.y));
                    bool hovered = ImGui::isItemHovered();

                    if (ImGui::isItemClicked())
                    {
                        idxToRemove = ai;
                    }

                    String icon = String(UI::Codicon::X);
                    ImU32 col = ImGui::getColorU32(hovered ? ImGui::Color::Text : ImGui::Color::TextDisabled);
                    ImVec2 textSize = ImGui::measureText(icon);
                    ImVec2 iconPos(btnMax.x - textSize.x - 2.0f, btnMin.y + 1.0f);
                    dl->AddText(iconPos, col, icon.asPointer());
                    ImGui::setCursorScreenPos(ImVec2(end.x, end.y));

                    ImGui::popID();
                }

                if (idxToRemove >= 0 && idxToRemove < (int)editableMetadata.images.getCount())
                {
                    editableMetadata.images.removeAt(editableMetadata.images.begin() + idxToRemove);
                }

                // Attach button
                if (ImGui::button("🖼️ Attach Image"))
                {
                    if (SystemService* systemService = MOSAIC_SERVICE(SystemService))
                    {
                        String const imagePath = systemService->showOpenFileDialog("Select Image", "");
                        if (!imagePath.isEmpty())
                        {
                            // If selected path is inside the extension folder, store relative path
                            String toStore = imagePath;

                            if (!selectedExtensionPath.isEmpty())
                            {
                                auto extPath = FileUtilities::exists(selectedExtensionPath);
                                auto imageBufferPath = FileUtilities::exists(imagePath);

                                if (!extPath || !imageBufferPath)
                                {
                                    if (imagePath.findLast(selectedExtensionPath + "/", 0) == 0)
                                    {
                                        toStore = selectedExtensionPath.substring(imagePath.getCount() + 1);
                                    }
                                }
                            }

                            editableMetadata.images.append(toStore);

                            if (imageCache)
                            {
                                String abs = toStore;
                                Path pp(abs);
                                if (!pp.isAbsolute() && !selectedExtensionPath.isEmpty())
                                {
                                    abs = (Path(selectedExtensionPath) / abs).string();
                                }
                                imageCache->preloadImage(abs);
                            }
                        }
                    }
                }
            }

            ImGui::tableSetColumnIndex(2);
            renderValidationIcon(false, !editableMetadata.images.isEmpty());

            ImGui::endTable();
        }

        ImGui::spacing();
        ImGui::separator();
        ImGui::spacing();

        // Validation summary
        bool hasRequiredFields = (!editableMetadata.name.isEmpty() &&
                                  !editableMetadata.title.isEmpty() &&
                                  !editableMetadata.version.isEmpty());

        if (!hasRequiredFields)
        {
            ImGui::textColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "⚠️ Please fill in all required fields (marked with *)");
        }
        else
        {
            ImGui::textColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "✅ All required fields completed");
        }

        ImGui::spacing();

        // Auto-save note
        if (hasRequiredFields)
        {
            ImGui::textColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "✅ Ready to publish - marketplace.json will be created automatically");
        }
        else
        {
            ImGui::textColored(ImVec4(1.0f, 0.6f, 0.2f, 1.0f), "⚠️ Please fill in required fields to enable publishing");
        }
    }

    bool MarketplaceView::saveMarketplaceMetadata(String const& folderPath)
    {
        try
        {
            // Copy any images outside the extension folder into iter and convert to relative paths
            if (!editableMetadata.images.isEmpty())
            {
                ensureImagesMaterializedInExtensionFolder(editableMetadata.images, folderPath);
            }

            String filePath = folderPath + "/marketplace.json";

            // Create JSON object
            nlohmann::json jsonData;
            jsonData["name"] = editableMetadata.name;
            jsonData["title"] = editableMetadata.title;
            jsonData["version"] = editableMetadata.version;

            // Add optional fields only if they have content
            if (!editableMetadata.description.isEmpty())
            {
                jsonData["description"] = editableMetadata.description;
            }

            if (!editableMetadata.author.isEmpty())
            {
                jsonData["author"] = editableMetadata.author;
            }

            if (!editableMetadata.icon.isEmpty())
            {
                jsonData["icon"] = editableMetadata.icon;
            }

            // Parse and add array fields
            if (!editableMetadata.categoriesText.isEmpty())
            {
                jsonData["categories"] = parseCommaSeparatedString(editableMetadata.categoriesText);
            }

            if (!editableMetadata.tagsText.isEmpty())
            {
                jsonData["tags"] = parseCommaSeparatedString(editableMetadata.tagsText);
            }

            if (!editableMetadata.platformsText.isEmpty())
            {
                jsonData["platforms"] = parseCommaSeparatedString(editableMetadata.platformsText);
            }

            if (!editableMetadata.images.isEmpty())
            {
                jsonData["images"] = editableMetadata.images;
            }

            // Write to file with proper formatting
            std::ofstream file{std::string(filePath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Failed to create marketplace.json file at: {}", filePath);
                showNotification("Failed to create marketplace.json file", true);
                return false;
            }

            file << jsonData.dump(2) << '\n';
            file.close();

            MOSAIC_LOG_INFO("MarketplaceView", "Successfully created marketplace.json file at: {}", filePath);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Exception while saving marketplace.json: {}", e.what());
            showNotification("Error creating marketplace.json file: " + String(e.what()), true);
            return false;
        }
    }

    void MarketplaceView::resetEditableMetadata()
    {
        editableMetadata = {};
    }

    Vector<String> MarketplaceView::parseCommaSeparatedString(String const& text)
    {
        Vector<String> result;
        if (text.isEmpty())
            return result;

        std::stringstream ss{std::string(text)};
        std::string item;

        while (std::getline(ss, item, ','))
        {
            StringUtilities::trim(item);

            if (!item.empty())
            {
                result.append(item);
            }
        }

        return result;
    }

    void MarketplaceView::loadDataFromExtensionJson()
    {
        resetEditableMetadata();

        if (selectedExtensionPath.isEmpty())
            return;

        String extensionJsonPath = selectedExtensionPath + "/extension.json";

        try
        {
            if (!FileUtilities::exists(extensionJsonPath))
            {
                MOSAIC_LOG_INFO("MarketplaceView", "extension.json not found at: {}", extensionJsonPath);
                return;
            }

            std::ifstream file{std::string(extensionJsonPath)};
            if (!file.is_open())
            {
                MOSAIC_LOG_ERROR("MarketplaceView", "Cannot read extension.json from: {}", extensionJsonPath);
                return;
            }

            String content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            file.close();

            if (content.isEmpty())
            {
                MOSAIC_LOG_INFO("MarketplaceView", "extension.json file is empty");
                return;
            }

            // Parse JSON
            nlohmann::json json = nlohmann::json::parse(content);

            // Copy data from extension.json to editable metadata
            if (json.contains("name") && json["name"].is_string())
            {
                editableMetadata.name = json["name"].get<String>();
            }

            if (json.contains("title") && json["title"].is_string())
            {
                editableMetadata.title = json["title"].get<String>();
            }

            // Do not auto-fill title from name; title is provided by marketplace.json
            if (editableMetadata.title.isEmpty())
            {
                editableMetadata.title = editableMetadata.name;
            }

            if (json.contains("version") && json["version"].is_string())
            {
                editableMetadata.version = json["version"].get<String>();
            }

            if (json.contains("description") && json["description"].is_string())
            {
                editableMetadata.description = json["description"].get<String>();
            }

            if (json.contains("author") && json["author"].is_string())
            {
                editableMetadata.author = json["author"].get<String>();
            }

            if (json.contains("icon") && json["icon"].is_string())
            {
                editableMetadata.icon = json["icon"].get<String>();
            }

            // Handle categories array
            if (json.contains("categories") && json["categories"].is_array())
            {
                Vector<String> categories = json["categories"].get<Vector<String>>();
                String categoriesText;

                for (size_t i = 0; i < categories.getCount(); ++i)
                {
                    if (i > 0)
                    {
                        categoriesText += ", ";
                    }

                    categoriesText += categories[i];
                }

                editableMetadata.categoriesText = categoriesText;
            }

            // Handle tags array (if present)
            if (json.contains("tags") && json["tags"].is_array())
            {
                Vector<String> tags = json["tags"].get<Vector<String>>();
                String tagsText;
                for (size_t i = 0; i < tags.getCount(); ++i)
                {
                    if (i > 0)
                    {
                        tagsText += ", ";
                    }

                    tagsText += tags[i];
                }

                editableMetadata.tagsText = tagsText;
            }

            // Handle platforms array (if present)
            if (json.contains("platforms") && json["platforms"].is_array())
            {
                Vector<String> platforms = json["platforms"].get<Vector<String>>();
                String platformsText;
                for (size_t i = 0; i < platforms.getCount(); ++i)
                {
                    if (i > 0)
                    {
                        platformsText += ", ";
                    }

                    platformsText += platforms[i];
                }

                editableMetadata.platformsText = platformsText;
            }

            MOSAIC_LOG_INFO("MarketplaceView", "Successfully pre-populated metadata from extension.json");
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("MarketplaceView", "Failed to parse extension.json: {}", e.what());
        }
    }

    bool MarketplaceView::hasValidEditableMetadata()
    {
        return (!editableMetadata.name.isEmpty() &&
                !editableMetadata.title.isEmpty() &&
                !editableMetadata.version.isEmpty());
    }

    void MarketplaceView::ensureImagesMaterializedInExtensionFolder(Vector<String>& imagesList, String const& folderPath)
    {
        auto extRoot = FileUtilities::exists(folderPath);
        if (!extRoot)
        {
            return;
        }

        for (String& entry : imagesList)
        {
            Path p(entry);
            Path srcPath = p;

            if (!p.isAbsolute())
            {
                srcPath = Path(folderPath) / p;
            }

            auto srcCan = FileUtilities::exists(srcPath);
            if (!srcCan)
            {
                continue;
            }

            String srcStr = srcPath.string();
            String extStr = folderPath;

            if (srcStr.findLastOf(extStr + "/", 0) == 0)
            {
                entry = srcStr.substring(extStr.getCount() + 1);
                continue;
            }

            Path fileName = srcPath.filename();
            Path destPath = Path(folderPath) / fileName;

            int counter = 1;
            while (FileUtilities::exists(destPath))
            {
                String stem = fileName.stem();
                String ext = fileName.extension();
                destPath = Path(folderPath) / (stem + "_" + StringUtilities::toString(counter) + ext);
                ++counter;
            }

            if (FileUtilities::copyFile(srcPath, destPath, true))
            {
                auto destCan = FileUtilities::exists(destPath);
                if (!destCan)
                {
                    String destStr = destPath.string();

                    if (destStr.findLast(extStr + "/", 0) == 0)
                    {
                        entry = destStr.substring(extStr.getCount() + 1);
                    }
                }
            }
        }
    }
}
