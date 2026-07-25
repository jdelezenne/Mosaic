#include "ExtensionsView.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/Platform/SharedLibrary.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"
#include "Mosaic/UI/ViewService.hpp"

#include "Mosaic/Core/SortedSet.hpp"
#include <algorithm>
#include <filesystem>

namespace Mosaic::UI
{
    ExtensionsView::ExtensionsView(ExtensionService* service, SettingsService* settings)
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
        , extensionService(service)
        , settingsService(settings)
        , extensionsCacheDirty(true)
        , isLoadingExtensions(false)
        , loadingSpinner(SpinnerStyle::RotatingDots)
    {
        notificationService = MOSAIC_SERVICE(NotificationService);
    }

    ExtensionsView::~ExtensionsView()
    {
        // Ensure the loading thread is properly joined before destruction
        if (loadingThread.joinable())
        {
            loadingThread.join();
        }
    }

    bool ExtensionsView::initialize()
    {
        // Subscribe to available extensions refresh to invalidate icon caches
        if (extensionService != nullptr)
        {
            availableRefreshedCallbackHandle = extensionService->addAvailableExtensionsRefreshedCallback(
                [this]()
                {
                    // Defer GL resource deletion to render thread
                    invalidateIconCacheOnNextFrame.store(true);
                    // Mark data caches dirty so UI refreshes
                    extensionsCacheDirty.store(true);
                    categoryCacheDirty = true;
                });
        }
        registerSearchBox(&searchBox);
        return true;
    }

    void ExtensionsView::finalize()
    {
        // Join any background loading thread before cleanup
        if (loadingThread.joinable())
        {
            loadingThread.join();
        }

        if (extensionService != nullptr && availableRefreshedCallbackHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService->removeAvailableExtensionsRefreshedCallback(availableRefreshedCallbackHandle);
            availableRefreshedCallbackHandle = INVALID_CALLBACK_HANDLE;
        }

        extensionIconCache.removeAll();
        iconCacheDirty = true;

        // Clear icon loading state
        backgroundLoadedImages.removeAll();
        imageLoadComplete.removeAll();
        imageLoadStarted.removeAll();
        asyncImageList.clear();

        // Clear extensions cache
        cachedAvailableExtensions.removeAll();
        cachedLoadedExtensions.removeAll();
        cachedValidationResults.clear();
        extensionsCacheDirty = true;

        // Clear category cache
        allCategories.removeAll();
        categoryFilters.clear();
        categoryCacheDirty = true;
    }

    void ExtensionsView::update()
    {
        // Process deferred cache invalidation on the render thread
        if (invalidateIconCacheOnNextFrame.exchange(false))
        {
            extensionIconCache.removeAll();
            iconCacheDirty = true;
            backgroundLoadedImages.removeAll();
            imageLoadComplete.removeAll();
            imageLoadStarted.removeAll();
            asyncImageList.clear();
        }
    }

    void ExtensionsView::renderToolBar()
    {
        if (UI::Toolbar::ToolbarScope toolbar{"ExtensionsToolBar"})
        {
            UI::Toolbar::rowWithRightButtons(
                [this]()
                {
                    // Disable refresh button while loading to prevent rapid clicks
                    if (isLoadingExtensions.load())
                    {
                        ImGui::beginDisabled();
                    }

                    if (ImGui::button("$(refresh) Refresh"))
                    {
                        if (!isLoadingExtensions.load())
                        {
                            refresh();
                        }
                    }

                    ImGui::sameLine();

                    if (ImGui::button("📂 Import..."))
                    {
                        importExtensionFromFolder();
                    }

                    if (isLoadingExtensions.load())
                    {
                        ImGui::endDisabled();
                    }
                },
                [this](float stretchWidth)
                {
                    float minSearchWidth = 100.0f;
                    float searchWidth = std::max(minSearchWidth, stretchWidth);

                    ImGui::setNextItemWidth(searchWidth);

                    if (searchBox.render("##ExtensionsSearch", searchText, "Search extensions...", searchWidth))
                    {
                        selectedIndex = -1;
                        shouldResetScroll = true;
                    }
                },
                {"📋 Group By", "👁️ Filter By", "🏷️ Categories", "⚙️ Settings", Mosaic::UI::Codicon::ThreeBars},
                [this]()
                {
                    groupByDropdownButton.render("ExtensionsGroupByPopup",
                                                 // Button renderer
                                                 []() -> bool
                                                 {
                                                     return ImGui::button("📋 Group By");
                                                 },
                                                 // Dropdown renderer
                                                 [this]()
                                                 {
                                                     // Group by options (radio buttons)
                                                     bool groupChanged = false;

                                                     GroupByOption newGroupBy = currentGroupBy;

                                                     if (ImGui::radioButton("📝 Alphabetical", currentGroupBy == GroupByOption::Alphabetical))
                                                     {
                                                         newGroupBy = GroupByOption::Alphabetical;
                                                         groupChanged = true;
                                                     }

                                                     if (ImGui::radioButton("🏷️ Category", currentGroupBy == GroupByOption::Category))
                                                     {
                                                         newGroupBy = GroupByOption::Category;
                                                         groupChanged = true;
                                                     }

                                                     if (ImGui::radioButton("⚡ Status", currentGroupBy == GroupByOption::Status))
                                                     {
                                                         newGroupBy = GroupByOption::Status;
                                                         groupChanged = true;
                                                     }

                                                     if (ImGui::radioButton("📦 Type", currentGroupBy == GroupByOption::Type))
                                                     {
                                                         newGroupBy = GroupByOption::Type;
                                                         groupChanged = true;
                                                     }

                                                     if (ImGui::radioButton("👤 Author", currentGroupBy == GroupByOption::Author))
                                                     {
                                                         newGroupBy = GroupByOption::Author;
                                                         groupChanged = true;
                                                     }

                                                     if (groupChanged)
                                                     {
                                                         currentGroupBy = newGroupBy;
                                                         selectedIndex = -1; // Reset selection when grouping changes
                                                         shouldResetScroll = true;
                                                     }
                                                 });

                    ImGui::sameLine();
                    filterByDropdownButton.render("ExtensionsFilterByPopup",
                                                  // Button renderer
                                                  []() -> bool
                                                  {
                                                      return ImGui::button("👁️ Filter By");
                                                  },
                                                  // Dropdown renderer
                                                  [this]()
                                                  {
                                                      bool filterChanged = false;
                                                      float const comboWidth = 120.0f;

                                                      // Status filter combo
                                                      ImGui::text("Status");
                                                      ImGui::setNextItemWidth(comboWidth);

                                                      int currentStatus = static_cast<int>(statusFilter);
                                                      constexpr StringView statusItems[] = {"All", "$(check) Enabled", "$(circle-slash) Disabled"};
                                                      if (ImGui::combo("##StatusFilter", &currentStatus, statusItems))
                                                      {
                                                          statusFilter = static_cast<ExtensionStatus>(currentStatus);
                                                          filterChanged = true;
                                                      }

                                                      ImGui::spacing();

                                                      // Type filter combo
                                                      ImGui::text("Type");
                                                      ImGui::setNextItemWidth(comboWidth);

                                                      constexpr char const* typeItems[] = {"All", "🔧 Built-in", "📦 Release", "👤 User"};
                                                      int currentType = static_cast<int>(typeFilter);
                                                      if (ImGui::combo("##TypeFilter", &currentType, typeItems))
                                                      {
                                                          typeFilter = static_cast<ExtensionTypeFilter>(currentType);
                                                          filterChanged = true;
                                                      }

                                                      ImGui::spacing();

                                                      // Author filter combo
                                                      ImGui::text("Author");
                                                      ImGui::setNextItemWidth(comboWidth);

                                                      if (extensionsCacheDirty.load())
                                                      {
                                                          updateExtensionsCache();
                                                      }
                                                      auto const allAuthors = getAllAuthors(cachedAvailableExtensions);

                                                      Vector<String> authorItems;
                                                      authorItems.appendMake("All");
                                                      for (auto const& author : allAuthors)
                                                      {
                                                          authorItems.append(author);
                                                      }

                                                      // Find current selection
                                                      int currentAuthor = 0; // "All"
                                                      if (!authorFilter.isEmpty())
                                                      {
                                                          auto it = std::find(authorItems.begin() + 1, authorItems.end(), authorFilter);
                                                          if (it != authorItems.end())
                                                          {
                                                              currentAuthor = static_cast<int>(std::distance(authorItems.begin(), it));
                                                          }
                                                      }

                                                      if (ImGui::combo("##AuthorFilter", &currentAuthor, authorItems))
                                                      {
                                                          authorFilter = (currentAuthor == 0) ? "" : authorItems[currentAuthor];
                                                          filterChanged = true;
                                                      }

                                                      if (filterChanged)
                                                      {
                                                          selectedIndex = -1;
                                                          shouldResetScroll = true;
                                                      }
                                                  });

                    ImGui::sameLine();

                    // Update cache if needed
                    if (extensionsCacheDirty.load())
                    {
                        updateExtensionsCache();
                    }
                    updateCategoryCache();

                    // Use new FilterDropdownButton for categories
                    if (categoriesFilterDropdownButton.render(
                            "ExtensionsCategoriesPopup",
                            "🏷️ Categories",
                            // Items provider - get all available categories with icons
                            [this]() -> Vector<String>
                            {
                                Vector<String> categoriesWithIcons;
                                for (auto const& category : allCategories)
                                {
                                    String categoryIcon = getCategoryIcon(category);
                                    String displayName = categoryIcon + " " + category;
                                    categoriesWithIcons.append(displayName);
                                }
                                return categoriesWithIcons;
                            },
                            // Filter state - check if category is enabled
                            [this](String const& displayItem) -> bool
                            {
                                // Extract category name from display name (remove icon and space)
                                String categoryName = displayItem;
                                size_t spacePos = categoryName.findFirstOf(' ');
                                if (spacePos != String::InvalidIndex && spacePos < categoryName.getCount() - 1)
                                {
                                    categoryName = categoryName.substring(spacePos + 1);
                                }
                                return categoryFilters[categoryName];
                            },
                            // Filter change handler
                            [this](String const& displayItem, bool enabled)
                            {
                                // Extract category name from display name (remove icon and space)
                                String categoryName = displayItem;
                                size_t spacePos = categoryName.findFirstOf(' ');
                                if (spacePos != String::InvalidIndex && spacePos < categoryName.getCount() - 1)
                                {
                                    categoryName = categoryName.substring(spacePos + 1);
                                }
                                categoryFilters[categoryName] = enabled;
                                selectedIndex = -1;
                                shouldResetScroll = true;
                            },
                            // Action handler (All/None/Invert)
                            [this](String const& action, Vector<String> const&)
                            {
                                if (action == "all")
                                {
                                    for (auto& pair : categoryFilters)
                                    {
                                        pair.second = true;
                                    }
                                }
                                else if (action == "none")
                                {
                                    for (auto& pair : categoryFilters)
                                    {
                                        pair.second = false;
                                    }
                                }
                                else if (action == "invert")
                                {
                                    for (auto& pair : categoryFilters)
                                    {
                                        pair.second = !pair.second;
                                    }
                                }
                                selectedIndex = -1;
                                shouldResetScroll = true;
                            },
                            ImGui::GetIO().DisplaySize.y * 0.25f, // maxHeight: 25% of screen height
                            250.0f                                // width
                            ))
                    {
                        // Filter changed - any additional handling can go here if needed
                    }

                    ImGui::sameLine();
                    optionsDropdownButton.render("ExtensionsOptionsPopup",
                                                 // Button renderer
                                                 []() -> bool
                                                 {
                                                     return ImGui::button("$(tools) Options");
                                                 },
                                                 // Dropdown renderer
                                                 [this]()
                                                 {
                                                     if (ImGui::menuItem("$(check) Enable All"))
                                                     {
                                                         // Enable all visible non-builtin extensions
                                                         if (extensionsCacheDirty.load())
                                                         {
                                                             updateExtensionsCache();
                                                         }

                                                         auto const& availableExtensions = cachedAvailableExtensions;
                                                         auto const& loadedExtensions = cachedLoadedExtensions;

                                                         auto const isLoaded = [&](String const& name)
                                                         {
                                                             for (auto const& e : loadedExtensions)
                                                             {
                                                                 if (e.name == name)
                                                                 {
                                                                     return true;
                                                                 }
                                                             }
                                                             return false;
                                                         };

                                                         auto const visibleIndices = getFilteredExtensionIndices(availableExtensions, isLoaded);
                                                         for (size_t idx : visibleIndices)
                                                         {
                                                             auto const& extension = availableExtensions[idx];
                                                             if (!extension.isBuiltIn && !isLoaded(extension.name))
                                                             {
                                                                 if (extensionService != nullptr && extensionService->enableExtension(extension.name))
                                                                 {
                                                                     MOSAIC_LOG_INFO("Extensions", "Enabled extension: {}", extension.name);
                                                                 }
                                                                 extensionsCacheDirty.store(true);
                                                             }
                                                         }
                                                     }
                                                     if (ImGui::menuItem("$(circle-slash) Disable All"))
                                                     {
                                                         if (extensionsCacheDirty.load())
                                                         {
                                                             updateExtensionsCache();
                                                         }

                                                         auto const& availableExtensions = cachedAvailableExtensions;
                                                         auto const& loadedExtensions = cachedLoadedExtensions;

                                                         auto const isLoaded = [&](String const& name)
                                                         {
                                                             for (auto const& e : loadedExtensions)
                                                             {
                                                                 if (e.name == name)
                                                                 {
                                                                     return true;
                                                                 }
                                                             }
                                                             return false;
                                                         };

                                                         auto const visibleIndices = getFilteredExtensionIndices(availableExtensions, isLoaded);
                                                         for (size_t idx : visibleIndices)
                                                         {
                                                             auto const& extension = availableExtensions[idx];
                                                             if (!extension.isBuiltIn && isLoaded(extension.name))
                                                             {
                                                                 if (extensionService != nullptr && extensionService->disableExtension(extension.name))
                                                                 {
                                                                     MOSAIC_LOG_INFO("Extensions", "Disabled extension: {}", extension.name);
                                                                 }
                                                                 extensionsCacheDirty.store(true);
                                                             }
                                                         }
                                                     }
                                                 });

                    ImGui::sameLine();
                    viewOptionsButton.render(
                        getId(),
                        Mosaic::UI::Codicon::ThreeBars,
                        [](SettingsService* settingsService, String const& viewId) -> bool
                        {
                            String const base = String("ui/views/") + viewId + "/options/";
                            return settingsService->contains(base + "searchText") ||
                                   settingsService->contains(base + "currentGroupBy") ||
                                   settingsService->contains(base + "statusFilter") ||
                                   settingsService->contains(base + "typeFilter") ||
                                   settingsService->contains(base + "authorFilter") ||
                                   settingsService->contains(base + "disabledCategories");
                        });
                });
        }
    }

    bool ExtensionsView::refresh()
    {
        if (extensionService == nullptr)
        {
            return false;
        }

        extensionService->refreshAvailableExtensions();
        iconCacheDirty = true;
        extensionsCacheDirty.store(true);
        categoryCacheDirty = true;
        clearSelection();
        backgroundLoadedImages.removeAll();
        imageLoadComplete.removeAll();
        imageLoadStarted.removeAll();
        return true;
    }

    void ExtensionsView::renderContent()
    {
        // Check for extension directory changes periodically
        bool wasExtensionsCacheDirty = extensionsCacheDirty.load();
        if (extensionService != nullptr)
        {
            extensionService->checkForExtensionChanges();
        }

        // If cache became dirty due to automatic refresh, clear selection
        if (!wasExtensionsCacheDirty && extensionsCacheDirty.load())
        {
            clearSelection();
        }

        // Start background loading if cache is dirty and not already loading
        if (extensionsCacheDirty.load() && !isLoadingExtensions.load())
        {
            isLoadingExtensions.store(true);

            if (loadingThread.joinable())
            {
                loadingThread.join();
            }

            loadingThread = std::thread(
                [this]()
                {
                    auto availableExtensions = extensionService->getAvailableExtensions();
                    auto loadedExtensions = extensionService->getExtensions();

                    // Update validation cache in background thread
                    std::map<String, ExtensionService::ValidationResult> newValidationResults;
                    for (auto const& extension : availableExtensions)
                    {
                        newValidationResults[extension.name] = extensionService->validateExtensionHealth(extension.name);
                    }
                    for (auto const& extension : loadedExtensions)
                    {
                        if (newValidationResults.find(extension.name) == newValidationResults.end())
                        {
                            newValidationResults[extension.name] = extensionService->validateExtensionHealth(extension.name);
                        }
                    }

                    // Only update cache if we're still the active loading thread
                    // Check if another refresh was triggered while we were loading
                    if (isLoadingExtensions.load())
                    {
                        // Update cache safely - copy instead of move to avoid double-free
                        cachedAvailableExtensions = availableExtensions;
                        cachedLoadedExtensions = loadedExtensions;
                        cachedValidationResults = newValidationResults;

                        // Mark loading complete
                        extensionsCacheDirty.store(false);

                        // Mark category cache as dirty so it gets updated on next render
                        categoryCacheDirty = true;
                    }

                    isLoadingExtensions.store(false);
                });
        }

        auto const& availableExtensions = cachedAvailableExtensions;
        auto const& loadedExtensions = cachedLoadedExtensions;

        // Validate selection after extensions are loaded - clear if no longer valid
        if (!isValidSelection())
        {
            selectedIndex = -1;
        }

        if (iconCacheDirty || extensionIconCache.getCount() != availableExtensions.getCount())
        {
            updateIconCache();
        }
        asyncImageList.resize(availableExtensions.getCount());

        // Update category cache if needed (but only if we have extension data)
        if (categoryCacheDirty && !availableExtensions.isEmpty())
        {
            updateCategoryCache();
        }
        else if (!availableExtensions.isEmpty() && allCategories.isEmpty())
        {
            // Force update if we have extensions but no categories discovered yet
            updateCategoryCache();
        }

        // Request background loads via utility
        for (size_t i = 0; i < availableExtensions.getCount(); ++i)
        {
            asyncImageList.requestLoad(i, availableExtensions[i].iconPath);
        }

        auto const isLoaded = [&](String const& name)
        {
            return std::any_of(loadedExtensions.begin(), loadedExtensions.end(), [&name](auto const& e)
                               {
                                   return e.name == name;
                               });
        };

        ImVec2 const availSize = ImGui::getContentSize();
        float const splitterThickness = 2.0f;
        float const minLeft = 50.0f;
        float const minRight = 300.0f;

        if (selectedIndex < 0)
        {
            leftPaneWidth = availSize.x;
        }
        else if (leftPaneWidth < 0.0f)
        {
            leftPaneWidth = availSize.x * 0.5f;
        }

        if (selectedIndex >= 0)
        {
            leftPaneWidth = std::max(minLeft, std::min(leftPaneWidth, availSize.x - minRight));
        }

        float const availYTotal = ImGui::getContentSize().y;
        float const statusH = UI::Toolbar::getHeight();
        float const paneHeight = std::max(0.0f, availYTotal - statusH);
        ImGui::beginChild("ExtensionsList", ImVec2(leftPaneWidth, paneHeight), ImGui::ChildFlags::Borders | ImGui::ChildFlags::AlwaysUseWindowPadding);

        // Reset scroll to top when filters change
        if (shouldResetScroll)
        {
            ImGui::SetScrollY(0.0f);
            shouldResetScroll = false;
        }

        auto const filteredIndices = getFilteredExtensionIndices(availableExtensions, isLoaded);

        // Show appropriate message when list is empty
        if (filteredIndices.isEmpty())
        {
            ImVec2 const centerPos = ImVec2(
                ImGui::GetWindowSize().x * 0.5f,
                ImGui::GetWindowSize().y * 0.3f);

            if (isLoadingExtensions.load())
            {
                // Show a subtle message while loading - spinner is in status bar
                ImGui::SetCursorPos({centerPos.x - 50, centerPos.y});
                ImGui::textDisabled("Loading...");
            }
            else if (!searchText.isEmpty())
            {
                // Show search empty state with spinner
                static LoadingSpinner searchSpinner(SpinnerStyle::SpinningArc);
                searchSpinner.update();
                searchSpinner.render(centerPos, 8.0f);

                ImGui::SetCursorPos({centerPos.x - 60, centerPos.y + 20});
                ImGui::textDisabled("No matching extensions");
            }
            else
            {
                // Show general empty state
                ImGui::SetCursorPos({centerPos.x - 70, centerPos.y});
                ImGui::textDisabled("No extensions available");
            }
        }

        if (currentGroupBy == GroupByOption::Alphabetical)
        {
            // Alphabetical view - no grouping headers, just list extensions
            auto const groupedIndices = getGroupedAndSortedIndices(availableExtensions, filteredIndices, isLoaded);

            for (size_t idx : groupedIndices)
            {
                renderExtensionRow(availableExtensions, static_cast<int>(idx), isLoaded);
            }
        }
        else
        {
            // Group view - show headers for each group
            auto const groups = getGroupedIndices(availableExtensions, filteredIndices, isLoaded);

            for (auto const& [groupName, indices] : groups)
            {
                // Initialize group state if not present (default to expanded)
                if (groupExpandedState.find(groupName) == groupExpandedState.end())
                {
                    groupExpandedState[groupName] = true;
                }

                // Create unique ID for the header
                String headerId = "##GroupHeader_" + groupName;

                // Use custom flags to control the expanded state
                ImGui::TreeNodeFlags flags = ImGui::TreeNodeFlags::CollapsingHeader;
                if (groupExpandedState[groupName])
                {
                    flags |= ImGui::TreeNodeFlags::DefaultOpen;
                }

                bool isOpen = ImGui::collapsingHeader(groupName, flags);

                // Update our state based on ImGui state
                groupExpandedState[groupName] = isOpen;

                // Check for right-click on header for context menu
                if (ImGui::beginPopupContextItem(("GroupContext_" + groupName), ImGui::PopupFlags::MouseButtonRight))
                {
                    if (ImGui::menuItem("🔽 Expand All Groups"))
                    {
                        // Expand all groups
                        for (auto& [name, expanded] : groupExpandedState)
                        {
                            expanded = true;
                        }
                        ImGui::closeCurrentPopup();
                    }

                    if (ImGui::menuItem("🔼 Collapse All Groups"))
                    {
                        // Collapse all groups
                        for (auto& [name, expanded] : groupExpandedState)
                        {
                            expanded = false;
                        }
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::endPopup();
                }

                if (isOpen)
                {
                    for (size_t idx : indices)
                    {
                        // Create unique ID for each extension instance
                        // Use combination of extension index and group name for uniqueness
                        ImGui::pushID(("Ext_" + StringUtilities::toString(idx) + "_in_" + groupName));
                        renderExtensionRow(availableExtensions, static_cast<int>(idx), isLoaded);
                        ImGui::popID();
                    }
                }
            }
        }

        ImGui::endChild();

        if (selectedIndex >= 0 && selectedIndex < static_cast<int>(availableExtensions.getCount()))
        {
            ImGui::sameLine(0.0f, 0.0f);
            ImGui::invisibleButton("##vsplit", ImVec2(splitterThickness, ImGui::getContentSize().y));

            if (ImGui::isItemActive())
            {
                leftPaneWidth += ImGui::GetIO().MouseDelta.x;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
            }

            ImGui::sameLine(0.0f, 0.0f);

            renderExtensionDetails(availableExtensions, selectedIndex, isLoaded);
        }
    }

    void ExtensionsView::renderStatusBar()
    {
        if (UI::Toolbar::ToolbarScope toolbar{"ExtensionsStatusBar"})
        {
            // Show loading indicator in status bar when loading
            if (isLoadingExtensions.load())
            {
                loadingSpinner.update();
                loadingSpinner.render({10.0f, ImGui::GetTextLineHeight() * 0.5f}, 8.0f);
                ImGui::sameLine();
                ImGui::text("Loading extensions...");
            }
            else
            {
                // Show normal status when not loading
                if (extensionsCacheDirty.load())
                {
                    updateExtensionsCache();
                }

                auto const& availableExtensions = cachedAvailableExtensions;
                auto const& loadedExtensions = cachedLoadedExtensions;

                auto const isLoaded = [&](String const& name)
                {
                    return std::any_of(loadedExtensions.begin(), loadedExtensions.end(), [&name](auto const& e)
                                       {
                                           return e.name == name;
                                       });
                };

                size_t const visibleCount = getFilteredExtensionIndices(availableExtensions, isLoaded).getCount();
                size_t enabledVisibleCount = 0;
                auto const filteredForCount = getFilteredExtensionIndices(availableExtensions, isLoaded);

                for (size_t idx : filteredForCount)
                {
                    if (idx < availableExtensions.getCount() && isLoaded(availableExtensions[idx].name))
                    {
                        ++enabledVisibleCount;
                    }
                }

                ImGui::textFormat("Visible: {}", visibleCount);
                ImGui::sameLine();
                ImGui::separator();
                ImGui::sameLine();
                ImGui::textFormat("Enabled: {}", enabledVisibleCount);
            }
        }
    }

    void ExtensionsView::renderExtensionRow(Vector<ExtensionInfo> const& availableExtensions, int extensionIndex, std::function<bool(String const&)> const& isLoaded)
    {
        if (extensionIndex < 0 || extensionIndex >= static_cast<int>(availableExtensions.getCount()))
        {
            return;
        }

        auto const& extension = availableExtensions[static_cast<size_t>(extensionIndex)];
        bool const loadedNow = isLoaded(extension.name);

        float const padding = 8.0f;
        float const lineH = ImGui::GetTextLineHeight();
        float const iconSize = lineH * 3.0f;
        float const rowHeight = std::max(iconSize + padding * 2.0f, 56.0f);
        float const rowWidth = ImGui::getContentSize().x;

        ImGui::pushID(extensionIndex);

        ImGui::SetNextItemAllowOverlap();
        if (ImGui::selectable("##row", selectedIndex == extensionIndex, ImGui::SelectableFlags::AllowDoubleClick | ImGui::SelectableFlags::AllowOverlap, ImVec2(rowWidth, rowHeight)))
        {
            selectedIndex = extensionIndex;
        }

        if (ImGui::isItemClicked(ImGui::MouseButton::Right))
        {
            if (selectedIndex != extensionIndex)
            {
                selectedIndex = extensionIndex;
            }

            String const popupId = String("ExtensionContext_") + StringUtilities::toString(extensionIndex);
            ImGui::openPopup(popupId);
        }

        ImVec2 const rectMin = ImGui::GetItemRectMin();
        ImVec2 const rectMax = ImGui::GetItemRectMax();

        ImGui::pushClipRect(rectMin, rectMax, true);

        float const toggleSize = ImGui::GetFrameHeight();
        ImGui::setCursorScreenPos(ImVec2(rectMin.x + padding, rectMin.y + (rowHeight - toggleSize) * 0.5f));
        bool newLoaded = loadedNow;

        bool const hasValidationErrors = hasValidationErrorsCached(extension.name);
        // Check if extension has active dependents (for loaded extensions only)
        bool hasActiveDependents = false;
        if (loadedNow && !extension.isBuiltIn)
        {
            hasActiveDependents = extensionService->hasActiveDependents(extension.name);
        }

        bool const shouldDisableCheckbox = extension.isBuiltIn || (!loadedNow && hasValidationErrors) || (loadedNow && hasActiveDependents);

        if (shouldDisableCheckbox)
        {
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));      // Gray text
            ImGui::pushStyleColor(ImGui::Color::FrameBg, ImVec4(0.3f, 0.3f, 0.3f, 0.5f));   // Gray background
            ImGui::pushStyleColor(ImGui::Color::CheckMark, ImVec4(0.6f, 0.6f, 0.6f, 1.0f)); // Gray checkmark
            ImGui::beginDisabled();
        }

        if (ImGui::checkbox("##loadedExtensions", &newLoaded))
        {
            if (newLoaded && !loadedNow)
            {
                loadExtensionWithNotification(extension.name);
                extensionsCacheDirty.store(true);
            }

            if (!newLoaded && loadedNow && !hasActiveDependents)
            {
                unloadExtensionWithNotification(extension.name);
                extensionsCacheDirty.store(true);
            }
        }

        if (shouldDisableCheckbox)
        {
            ImGui::endDisabled();
            ImGui::popStyleColor(3);

            // Show tooltip explaining why checkbox is disabled
            if (ImGui::isItemHovered(ImGui::HoveredFlags::AllowWhenDisabled))
            {
                ImGui::beginTooltip();
                if (extension.isBuiltIn)
                {
                    ImGui::text("Built-in extensions cannot be disabled.");
                }
                else if (hasValidationErrors)
                {
                    ImGui::text("Cannot enable extension due to validation errors.");
                    ImGui::text("Check extension details for more information.");
                }
                else if (hasActiveDependents)
                {
                    ImGui::text("Cannot disable extension - other extensions depend on it:");
                    auto dependents = extensionService->getActiveDependents(extension.name);

                    for (auto const& dependent : dependents)
                    {
                        ImGui::textFormat("  • {}", dependent);
                    }
                }
                ImGui::endTooltip();
            }
        }

        // Per-row context menu
        {
            String const popupId = String("ExtensionContext_") + StringUtilities::toString(extensionIndex);

            if (ImGui::beginPopup(popupId))
            {
                bool const isBuiltin = extension.isBuiltIn;
                bool const isEnabled = loadedNow;

                if (!isEnabled)
                {
                    bool const hasValidationErrors = hasValidationErrorsCached(extension.name);
                    bool const canEnable = !isBuiltin && !hasValidationErrors;

                    if (ImGui::menuItem("✅ Enable", "", false, canEnable))
                    {
                        if (!isBuiltin && !hasValidationErrors)
                        {
                            if (extensionService != nullptr && extensionService->enableExtension(extension.name))
                            {
                                MOSAIC_LOG_INFO("Extensions", "Enabled extension: {}", extension.name);
                            }
                            extensionsCacheDirty.store(true);
                        }
                    }

                    // Show tooltip for disabled context menu item
                    if (!canEnable && ImGui::isItemHovered())
                    {
                        ImGui::beginTooltip();
                        if (isBuiltin)
                        {
                            ImGui::text("Built-in extensions cannot be enabled/disabled.");
                        }
                        else if (hasValidationErrors)
                        {
                            ImGui::text("Cannot enable extension due to validation errors.");
                            ImGui::text("Check extension details for more information.");
                        }
                        ImGui::endTooltip();
                    }
                }
                else
                {
                    bool hasActiveDependents = !isBuiltin && extensionService->hasActiveDependents(extension.name);
                    bool const canDisable = !isBuiltin && !hasActiveDependents;

                    if (ImGui::menuItem("$(circle-slash) Disable", "", false, canDisable))
                    {
                        if (canDisable)
                        {
                            // Use centralized helper function
                            unloadExtensionWithNotification(extension.name);
                            extensionsCacheDirty.store(true);
                        }
                    }

                    // Reload command (deferred unload + load)
                    if (ImGui::menuItem("$(refresh) Reload"))
                    {
                        if (extensionService != nullptr)
                        {
                            extensionService->requestDeferredUnload(extension.name);
                            extensionService->requestDeferredLoad(extension.name);
                            extensionsCacheDirty.store(true);
                        }
                    }

                    // Show tooltip for disabled context menu item
                    if (!canDisable && ImGui::isItemHovered())
                    {
                        ImGui::beginTooltip();
                        if (hasActiveDependents)
                        {
                            ImGui::text("Cannot disable extension - other extensions depend on it:");
                            auto dependents = extensionService->getActiveDependents(extension.name);
                            for (auto const& dependent : dependents)
                            {
                                ImGui::textFormat("  • {}", dependent);
                            }
                        }
                        ImGui::endTooltip();
                    }
                }

                ImGui::separator();

                if (ImGui::menuItem("📋 Copy Name"))
                {
                    String const& nameToCopy = extension.name;
                    if (auto* service = MOSAIC_SERVICE(SystemService))
                    {
                        service->copyToClipboard(nameToCopy);
                    }
                }

                // Add uninstall option for user extensions
                if (isUserExtension(extension))
                {
                    ImGui::separator();

                    if (ImGui::menuItem("🗑️ Uninstall"))
                    {
                        // First unload the extension if it's loaded
                        if (isEnabled)
                        {
                            unloadExtensionWithNotification(extension.name);
                            extensionsCacheDirty.store(true);
                        }

                        // Remove the extension from user directory
                        if (extensionService->removeUserExtension(extension.name))
                        {
                            // Refresh the extensions view
                            extensionService->refreshAvailableExtensions();
                            iconCacheDirty = true;
                            extensionsCacheDirty.store(true);
                            categoryCacheDirty = true;
                            clearSelection(); // Clear selection after removing extension

                            // Reset icon loading state
                            backgroundLoadedImages.removeAll();
                            imageLoadComplete.removeAll();
                            imageLoadStarted.removeAll();

                            selectedIndex = -1; // Clear selection since extension is gone
                        }
                    }
                }

                if (!extension.settingsCategories.isEmpty())
                {
                    ImGui::separator();

                    if (ImGui::menuItem("⚙️ Settings"))
                    {
                        ViewService* viewService = MOSAIC_SERVICE(ViewService);

                        if (!viewService->isViewOpen("tool.settings"))
                        {
                            viewService->createView("tool.settings");
                        }

                        auto views = viewService->getViewsByType("tool.settings");
                        if (!views.isEmpty())
                        {
                            if (auto* service = MOSAIC_SERVICE(UI::ViewService))
                            {
                                service->openViewWith("tool.settings", "Mosaic.UI.Extensions");
                            }
                        }
                    }
                }

                // Marketplace entry if extension provides marketplace.json
                if (extension.hasMarketplaceManifest)
                {
                    ImGui::separator();

                    if (ImGui::menuItem("$(extensions) Open in Marketplace"))
                    {
                        if (auto* service = MOSAIC_SERVICE(UI::ViewService))
                        {
                            service->openViewWith("tool.marketplace", String("name:") + extension.name);
                        }
                    }
                }

#ifndef NDEBUG
                // Debug-only: Reveal in Finder/Explorer
                if (!extension.path.isEmpty())
                {
                    ImGui::separator();

#if defined(MOSAIC_PLATFORM_WINDOWS)
                    String revealLabel = "📁 Reveal in Explorer";
#elif defined(MOSAIC_PLATFORM_MACOS)
                    String revealLabel = "📁 Reveal in Finder";
#else
                    String revealLabel = "📁 Reveal in File Manager";
#endif

                    if (ImGui::menuItem(revealLabel))
                    {
                        SystemService* systemService = MOSAIC_SERVICE(SystemService);
                        if (systemService != nullptr)
                        {
                            systemService->showInFileExplorer(extension.path);
                        }
                    }
                }
#endif

                ImGui::endPopup();
            }
        }

        ImVec2 const iconPos(
            rectMin.x + padding + toggleSize + padding,
            rectMin.y + padding + (rowHeight - padding * 2.0f - iconSize) * 0.5f);
        ImGui::setCursorScreenPos(iconPos);
        // Draw icon using async image utility with fallback
        {
            String fallback = "🧩";
            if (extension.iconEmoji.getCount() > 0)
            {
                fallback = extension.iconEmoji;
            }
            else if (!extension.categories.isEmpty())
            {
                fallback = getCategoryIcon(extension.categories[0]);
            }
            asyncImageList.draw(static_cast<size_t>(extensionIndex), iconSize, fallback);
        }

        ImGui::setCursorScreenPos(ImVec2(rectMin.x + padding + toggleSize + padding + iconSize + padding, rectMin.y + padding));
        UI::textBold((!extension.title.isEmpty() ? extension.title : extension.name));
        if (ImGui::isItemHovered() && !extension.name.isEmpty())
        {
            ImGui::beginTooltip();
            ImGui::textFormat("Name: {}", extension.name);
            ImGui::endTooltip();
        }

        // Show type codicon (User or Package) next to the title
        {
            ExtensionType const extType = getExtensionType(extension);
            const char* typeIcon = nullptr;
            const char* typeTooltip = nullptr;
            switch (extType)
            {
                case ExtensionType::User:
                    typeIcon = Mosaic::UI::Codicon::Account;
                    typeTooltip = "User extension";
                    break;
                case ExtensionType::Release:
                    typeIcon = Mosaic::UI::Codicon::Package;
                    typeTooltip = "Package";
                    break;
                default:
                    break;
            }

            if (typeIcon != nullptr)
            {
                ImGui::sameLine();
                ImGui::textDisabled(typeIcon);
                if (ImGui::isItemHovered())
                {
                    ImGui::beginTooltip();
                    ImGui::text(typeTooltip);
                    ImGui::endTooltip();
                }
            }
        }

        // Show error indicator if extension has validation errors
        if (hasValidationErrorsCached(extension.name))
        {
            ImGui::sameLine();
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.8f, 0.2f, 0.2f, 1.0f)); // Red color
            ImGui::text("⚠");
            ImGui::popStyleColor();
            if (ImGui::isItemHovered())
            {
                auto validationResult = getValidationResultCached(extension.name);
                if (!validationResult.errors.isEmpty())
                {
                    ImGui::beginTooltip();
                    ImGui::text("Extension has validation errors:");

                    for (auto const& error : validationResult.errors)
                    {
                        ImGui::textColoredFormat(ImVec4(0.8f, 0.2f, 0.2f, 1.0f), "• {}", error.message);
                    }
                    ImGui::endTooltip();
                }
            }
        }

        ImGui::setCursorScreenPos(ImVec2(rectMin.x + padding + toggleSize + padding + iconSize + padding, rectMin.y + padding + lineH + 2.0f));
        ImGui::textDisabled(extension.description.isEmpty() ? "" : extension.description);

        ImGui::setCursorScreenPos(ImVec2(rectMin.x + padding + toggleSize + padding + iconSize + padding, rectMin.y + padding + (lineH + 2.0f) * 2.0f));
        ImGui::textFormat("by {}", extension.author.isEmpty() ? "Unknown" : extension.author);

        // Render category badges on the right side
        if (!extension.categories.isEmpty())
        {
            ImVec2 const badgeStartPos(rectMax.x - padding, rectMin.y + padding);
            float currentX = badgeStartPos.x;
            float const badgeSpacing = 4.0f;

            for (auto it = extension.categories.rbegin(); it != extension.categories.rend(); ++it)
            {
                auto const& category = *it;
                String categoryIcon = getCategoryIcon(category);

                // Measure text to position from right
                ImVec2 textSize = ImGui::measureText(categoryIcon);
                currentX -= textSize.x;

                ImGui::setCursorScreenPos(ImVec2(currentX, badgeStartPos.y));
                ImGui::textDisabled(categoryIcon);

                // Add tooltip for category icon
                if (ImGui::isItemHovered())
                {
                    ImGui::beginTooltip();
                    ImGui::text(category);
                    ImGui::endTooltip();
                }

                currentX -= badgeSpacing;
            }
        }

        ImGui::popClipRect();
        ImGui::setCursorScreenPos(ImVec2(rectMin.x, rectMax.y));
        ImGui::dummy(ImVec2(0.0f, 0.0f));
        ImGui::popID();
    }

    // Helper class to manage button wrapping layout
    class ButtonWrapper
    {
    private:
        float availableWidth;
        float currentLineWidth = 0.0f;
        bool isFirstButton = true;

    public:
        ButtonWrapper()
            : availableWidth(ImGui::getContentSize().x)
        {
        }

        bool shouldStartNewLine(String const& buttonText)
        {
            if (isFirstButton)
                return false;

            ImVec2 buttonSize = ImGui::measureText(buttonText);
            buttonSize.x += ImGui::getStyle().FramePadding.x * 2.0f;

            return currentLineWidth + buttonSize.x + ImGui::getStyle().ItemSpacing.x > availableWidth;
        }

        void prepareButton(String const& buttonText)
        {
            if (shouldStartNewLine(buttonText))
            {
                currentLineWidth = 0.0f;
            }
            else if (!isFirstButton)
            {
                ImGui::sameLine();
            }
        }

        void finishButton(String const& buttonText)
        {
            ImVec2 buttonSize = ImGui::measureText(buttonText);
            buttonSize.x += ImGui::getStyle().FramePadding.x * 2.0f;

            currentLineWidth += buttonSize.x + (isFirstButton ? 0.0f : ImGui::getStyle().ItemSpacing.x);
            isFirstButton = false;
        }
    };

    void ExtensionsView::renderExtensionDetails(Vector<ExtensionInfo> const& availableExtensions, int, std::function<bool(String const&)> const& isLoaded)
    {
        ImGui::beginChild("ExtensionDetails", ImVec2(0, 0), ImGui::ChildFlags::Borders);

        // Safety check: ensure selectedIndex is valid
        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(availableExtensions.getCount()))
        {
            ImGui::text("No extension selected");
            ImGui::endChild();
            return;
        }

        auto const& extension = availableExtensions[static_cast<size_t>(selectedIndex)];
        bool const extensionLoaded = isLoaded(extension.name);

        // Header section with icon and basic info
        float const detailIconSize = ImGui::GetTextLineHeight() * 4.0f;
        {
            String fallback = "🧩";
            if (selectedIndex >= 0 && selectedIndex < static_cast<int>(cachedAvailableExtensions.getCount()))
            {
                auto const& ext = cachedAvailableExtensions[static_cast<size_t>(selectedIndex)];
                if (!ext.iconEmoji.isEmpty())
                {
                    fallback = ext.iconEmoji;
                }
                else if (!ext.categories.isEmpty())
                {
                    fallback = getCategoryIcon(ext.categories[0]);
                }
            }
            asyncImageList.draw(static_cast<size_t>(selectedIndex), detailIconSize, fallback);
        }

        ImGui::sameLine();
        ImGui::spacing(); // More spacing between icon and text
        ImGui::sameLine();

        float const lineHeight = ImGui::GetTextLineHeight();
        float const reducedSpacing = 2.0f; // Less spacing between text items

        int lineCount = 1;
        if (!extension.author.isEmpty())
        {
            lineCount++;
        }

        if (!extension.version.isEmpty())
        {
            lineCount++;
        }

        if (!extension.kit.isEmpty())
        {
            lineCount++;
        }

        float const textGroupHeight = lineCount * lineHeight + (lineCount - 1) * reducedSpacing;
        float const verticalOffset = (detailIconSize - textGroupHeight) * 0.5f;

        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::max(0.0f, verticalOffset));

        ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(ImGui::getStyle().ItemSpacing.x, reducedSpacing));
        ImGui::beginGroup();
        {
            UI::textBold((!extension.title.isEmpty() ? extension.title : extension.name));

            // Tooltip shows the extension name
            if (ImGui::isItemHovered() && !extension.name.isEmpty())
            {
                ImGui::beginTooltip();
                ImGui::textFormat("Name: {}", extension.name);
                ImGui::endTooltip();
            }

            if (!extension.author.isEmpty())
            {
                ImGui::textFormat("by {}", extension.author);
            }

            if (!extension.version.isEmpty())
            {
                ImGui::textFormat("Version {}", extension.version);
            }

            if (!extension.kit.isEmpty())
            {
                ImGui::textFormat("Kit: {}", extension.kit);
            }
        }
        ImGui::endGroup();
        ImGui::popStyleVar();

        ImGui::spacing();

        // Description
        if (!extension.description.isEmpty())
        {
            ImGui::textWrapped(extension.description);
            ImGui::spacing();
        }

        // Categories section
        UI::textBold("Categories");
        ImGui::spacing();

        ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);

        ButtonWrapper wrapper;

        // Use actual categories if available, otherwise fallback to "Other"
        Vector<String> const categoriesToShow = extension.categories.isEmpty()
                                                  ? Vector<String>{"Other"}
                                                  : extension.categories;

        for (auto const& category : categoriesToShow)
        {
            String categoryIcon = getCategoryIcon(category);
            String buttonLabel = categoryIcon + " " + category;

            wrapper.prepareButton(buttonLabel);

            if (ImGui::button(buttonLabel))
            {
                // Filter to show only this category
                for (auto& pair : categoryFilters)
                {
                    pair.second = (pair.first == category);
                }
                selectedIndex = -1; // Reset selection when filters change
                shouldResetScroll = true;
            }

            wrapper.finishButton(buttonLabel);
        }

        ImGui::popStyleVar();
        ImGui::spacing();

        // Find dependent extensions (extensions that depend on this one)
        Vector<String> dependentExtensions;
        for (auto const& ext : availableExtensions)
        {
            if (ext.name != extension.name && ext.name != extension.name)
            {
                for (auto const& dep : ext.dependencies)
                {
                    if (dep == extension.name || dep == extension.name)
                    {
                        dependentExtensions.append(ext.name);
                        break;
                    }
                }
            }
        }

        // Lambda to render extension navigation buttons (dependencies and dependents)
        auto renderExtensionButtons = [&](String const& sectionTitle, Vector<String> const& extensionNames)
        {
            if (extensionNames.isEmpty())
                return;

            UI::textBold(sectionTitle);
            ImGui::spacing();

            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);

            ButtonWrapper wrapper;

            for (auto const& extName : extensionNames)
            {
                // Find the extension to get its icon
                String extIcon = "🧩"; // Default fallback
                for (auto const& ext : availableExtensions)
                {
                    if (ext.name == extName || ext.name == extName)
                    {
                        if (!ext.iconEmoji.isEmpty())
                        {
                            extIcon = ext.iconEmoji;
                        }
                        else if (!ext.categories.isEmpty())
                        {
                            extIcon = getCategoryIcon(ext.categories[0]);
                        }
                        break;
                    }
                }

                String buttonLabel = extIcon + " " + extName;

                wrapper.prepareButton(buttonLabel);

                if (ImGui::button(buttonLabel))
                {
                    // Find and select the target extension
                    for (size_t i = 0; i < availableExtensions.getCount(); ++i)
                    {
                        if (availableExtensions[i].name == extName || availableExtensions[i].name == extName)
                        {
                            auto const& targetExt = availableExtensions[i];

                            // Check if target extension would be visible with current filters
                            bool needsClearFilters = false;

                            // Check search filter
                            if (!searchText.isEmpty() && !matchesSearchFilter(targetExt))
                            {
                                needsClearFilters = true;
                            }

                            // Check status filter
                            if (statusFilter != ExtensionStatus::All)
                            {
                                bool const extensionEnabled = isLoaded(targetExt.name);
                                if ((statusFilter == ExtensionStatus::Enabled && !extensionEnabled) ||
                                    (statusFilter == ExtensionStatus::Disabled && extensionEnabled))
                                {
                                    needsClearFilters = true;
                                }
                            }

                            // Check type filter
                            if (typeFilter != ExtensionTypeFilter::All)
                            {
                                ExtensionType const extType = getExtensionType(targetExt);
                                if ((typeFilter == ExtensionTypeFilter::BuiltIn && extType != ExtensionType::BuiltIn) ||
                                    (typeFilter == ExtensionTypeFilter::Release && extType != ExtensionType::Release) ||
                                    (typeFilter == ExtensionTypeFilter::User && extType != ExtensionType::User))
                                {
                                    needsClearFilters = true;
                                }
                            }

                            // Check author filter
                            if (!authorFilter.isEmpty())
                            {
                                if (authorFilter == "Unknown Author")
                                {
                                    if (!targetExt.author.isEmpty())
                                    {
                                        needsClearFilters = true;
                                    }
                                }
                                else if (targetExt.author != authorFilter)
                                {
                                    needsClearFilters = true;
                                }
                            }

                            // Check category filter
                            if (!matchesCategoryFilter(targetExt))
                            {
                                needsClearFilters = true;
                            }

                            // Only clear filters if necessary
                            if (needsClearFilters)
                            {
                                searchText.removeAll();
                                statusFilter = ExtensionStatus::All;
                                typeFilter = ExtensionTypeFilter::All;
                                authorFilter.removeAll();

                                // Reset category filters to show all categories
                                for (auto& pair : categoryFilters)
                                {
                                    pair.second = true;
                                }
                            }

                            selectedIndex = static_cast<int>(i);
                            break;
                        }
                    }
                }

                wrapper.finishButton(buttonLabel);
            }

            ImGui::popStyleVar();
            ImGui::spacing();
        };

        // Use lambda for both sections
        renderExtensionButtons("Dependencies", extension.dependencies);
        renderExtensionButtons("Dependent Extensions", dependentExtensions);

        // Modules section with consistent header
        if (!extension.modules.isEmpty())
        {
            UI::textBold("Modules");
            ImGui::spacing();

            ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 4.0f);

            // Make buttons look disabled with no highlight - all states same color
            ImVec4 disabledColor = ImGui::getStyleColorVec4(ImGui::Color::FrameBg);
            ImGui::pushStyleColor(ImGui::Color::Button, disabledColor);
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, disabledColor); // Same as button - no highlight
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, disabledColor);  // Same as button - no click effect

            float const availableWidth = ImGui::getContentSize().x;
            float currentLineWidth = 0.0f;
            bool isFirstButton = true;

            for (auto const& m : extension.modules)
            {
                String buttonLabel = "🧩 " + m.name;

                ImVec2 buttonSize = ImGui::measureText(buttonLabel);
                buttonSize.x += ImGui::getStyle().FramePadding.x * 2.0f;
                buttonSize.y = ImGui::GetFrameHeight();

                // Check if button fits on current line
                if (!isFirstButton && currentLineWidth + buttonSize.x + ImGui::getStyle().ItemSpacing.x > availableWidth)
                {
                    // Start new line
                    currentLineWidth = 0.0f;
                }
                else if (!isFirstButton)
                {
                    ImGui::sameLine();
                }

                ImGui::button(buttonLabel); // Don't handle click - just ignore it

                // Show tooltip on hover - show actual module filename with extension
                if (ImGui::isItemHovered())
                {
                    String tooltipText;

                    // Helper function to determine actual module filename using ExtensionService logic
                    auto getModuleFilename = [&extension, &m]() -> String
                    {
                        if (!m.path.isEmpty())
                        {
                            // Try to extract filename from path first
                            std::filesystem::path filePath{std::string(m.path)};
                            String pathFilename = filePath.filename().string().c_str();

                            // If path ends with an extension, use it as-is
                            if (pathFilename.findFirstOf('.') != String::InvalidIndex)
                            {
                                return pathFilename;
                            }
                        }

                        // Use the same logic as ExtensionService to determine actual filename
                        std::filesystem::path const basePath{std::string(extension.path)};
                        String const extension_suffix = Platform::getSharedLibraryExtension();

                        // Try the naming conventions in order of preference (same as ExtensionService)
                        String const fullPathNestedPrefixed = (basePath / std::string(m.name) / std::string((String("Mosaic.") + m.name))).string().c_str() + extension_suffix;
                        String const fullPathNested = (basePath / std::string(m.name) / std::string(m.name)).string().c_str() + extension_suffix;
                        String const fullPathFlat = (basePath / std::string(m.name)).string().c_str() + extension_suffix;

                        // Check which file actually exists and return its filename
                        if (FileUtilities::exists(fullPathNestedPrefixed))
                        {
                            return std::filesystem::path(std::string(fullPathNestedPrefixed)).filename().string().c_str();
                        }
                        else if (FileUtilities::exists(fullPathNested))
                        {
                            return std::filesystem::path(std::string(fullPathNested)).filename().string().c_str();
                        }
                        else if (FileUtilities::exists(fullPathFlat))
                        {
                            return std::filesystem::path(std::string(fullPathFlat)).filename().string().c_str();
                        }

                        // Fallback to expected prefixed naming convention
                        return "Mosaic." + m.name + extension_suffix;
                    };

                    tooltipText = getModuleFilename();

                    ImGui::beginTooltip();
                    ImGui::text(tooltipText);
                    ImGui::endTooltip();
                }

                currentLineWidth += buttonSize.x + (isFirstButton ? 0.0f : ImGui::getStyle().ItemSpacing.x);
                isFirstButton = false;
            }

            ImGui::popStyleColor(3); // Pop all 3 style colors
            ImGui::popStyleVar();
            ImGui::spacing();
        }

        ImGui::separator();

        // Validation errors section (only show if there are errors)
        auto validationResult = getValidationResultCached(extension.name);
        if (!validationResult.isValid && !validationResult.errors.isEmpty())
        {
            ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.8f, 0.2f, 0.2f, 1.0f)); // Red color

            if (ImGui::treeNodeEx("⚠ Validation Errors", ImGui::TreeNodeFlags::DefaultOpen))
            {
                ImGui::popStyleColor();

                for (auto const& error : validationResult.errors)
                {
                    ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.8f, 0.4f, 0.4f, 1.0f)); // Lighter red
                    ImGui::Bullet();
                    ImGui::sameLine();
                    ImGui::textWrapped(error.message);

                    if (!error.details.isEmpty())
                    {
                        ImGui::pushStyleColor(ImGui::Color::Text, ImVec4(0.6f, 0.6f, 0.6f, 1.0f)); // Gray
                        ImGui::Indent();
                        ImGui::textWrappedFormat("Details: {}", error.details);
                        ImGui::Unindent();
                        ImGui::popStyleColor();
                    }
                    ImGui::popStyleColor();
                }

                ImGui::TreePop();
            }
            else
            {
                ImGui::popStyleColor();
            }

            ImGui::spacing();
            ImGui::separator();
        }

        // Commands section
        UI::textBold("Commands");
        ImGui::spacing();

        // Action buttons section
        float const buttonHeight = ImGui::GetFrameHeight();
        bool const isBuiltin = extension.isBuiltIn;
        bool const isEnabled = extensionLoaded;
        bool const hasSettings = !extension.settingsCategories.isEmpty();
        bool const isUserExt = isUserExtension(extension);

        ImGui::beginGroup();

        // Enable/Disable button
        if (!isBuiltin)
        {
            if (isEnabled)
            {
                // Check if extension has active dependents
                bool hasActiveDependents = extensionService->hasActiveDependents(extension.name);

                if (hasActiveDependents)
                {
                    ImGui::beginDisabled();
                }

                if (ImGui::button("$(circle-slash) Disable", ImVec2(150, buttonHeight)))
                {
                    if (!hasActiveDependents)
                    {
                        // Use centralized helper function
                        unloadExtensionWithNotification(extension.name);
                        extensionsCacheDirty.store(true);
                    }
                }

                // Reload button when enabled
                if (ImGui::button("$(refresh) Reload", ImVec2(150, buttonHeight)))
                {
                    if (extensionService != nullptr)
                    {
                        extensionService->requestDeferredUnload(extension.name);
                        extensionService->requestDeferredLoad(extension.name);
                        extensionsCacheDirty.store(true);
                    }
                }

                if (hasActiveDependents)
                {
                    ImGui::endDisabled();

                    // Show tooltip explaining why it's disabled
                    if (ImGui::isItemHovered(ImGui::HoveredFlags::AllowWhenDisabled))
                    {
                        ImGui::beginTooltip();
                        ImGui::text("Cannot disable extension - other extensions depend on it:");
                        auto dependents = extensionService->getActiveDependents(extension.name);
                        for (auto const& dependent : dependents)
                        {
                            ImGui::textFormat("  • {}", dependent);
                        }
                        ImGui::endTooltip();
                    }
                }
            }
            else
            {
                // Check if extension has validation errors
                bool const hasValidationErrors = hasValidationErrorsCached(extension.name);

                // Disable button if there are validation errors
                if (hasValidationErrors)
                {
                    ImGui::beginDisabled();
                }

                if (ImGui::button("$(check) Enable", ImVec2(150, buttonHeight)))
                {
                    loadExtensionWithNotification(extension.name);
                    extensionsCacheDirty.store(true);
                    // Extensions now handle their own persistence automatically
                }

                if (hasValidationErrors)
                {
                    ImGui::endDisabled();

                    // Show tooltip explaining why it's disabled
                    if (ImGui::isItemHovered(ImGui::HoveredFlags::AllowWhenDisabled))
                    {
                        ImGui::beginTooltip();
                        ImGui::text("Cannot enable extension due to validation errors.");
                        ImGui::text("See validation errors section below for details.");
                        ImGui::endTooltip();
                    }
                }
            }
        }

        // Copy Name button
        if (ImGui::button("📋 Copy Name", ImVec2(150, buttonHeight)))
        {
            String const& nameToCopy = extension.name;
            if (auto* service = MOSAIC_SERVICE(SystemService))
            {
                service->copyToClipboard(nameToCopy);
            }
        }

        // Settings button
        if (hasSettings)
        {
            if (ImGui::button("⚙️ Settings", ImVec2(150, buttonHeight)))
            {
                UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);

                if (!viewService->isViewOpen("tool.settings"))
                {
                    viewService->createView("tool.settings");
                }

                auto views = viewService->getViewsByType("tool.settings");
                if (!views.isEmpty())
                {
                    if (auto* service = MOSAIC_SERVICE(UI::ViewService))
                    {
                        service->openViewWith("tool.settings", "Mosaic.UI.Extensions");
                    }
                }
            }
        }

        // Uninstall button for user extensions
        if (isUserExt)
        {
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0.8f, 0.3f, 0.3f, 0.8f));
            ImGui::pushStyleColor(ImGui::Color::ButtonHovered, ImVec4(0.9f, 0.4f, 0.4f, 1.0f));
            ImGui::pushStyleColor(ImGui::Color::ButtonActive, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));

            if (ImGui::button("🗑️ Uninstall", ImVec2(150, buttonHeight)))
            {
                // First unload the extension if it's loaded
                if (isEnabled)
                {
                    unloadExtensionWithNotification(extension.name);
                    extensionsCacheDirty.store(true);
                }

                // Remove the extension from user directory
                if (extensionService->removeUserExtension(extension.name))
                {
                    // Refresh the extensions view
                    extensionService->refreshAvailableExtensions();
                    iconCacheDirty = true;
                    extensionsCacheDirty.store(true);
                    categoryCacheDirty = true;
                    clearSelection(); // Clear selection after removing extension

                    // Reset icon loading state
                    backgroundLoadedImages.removeAll();
                    imageLoadComplete.removeAll();
                    imageLoadStarted.removeAll();
                    asyncImageList.clear();

                    selectedIndex = -1; // Clear selection since extension is gone
                }
            }

            ImGui::popStyleColor(3);
        }

        // Open in Marketplace button if marketplace.json is present
        if (extension.hasMarketplaceManifest)
        {
            if (ImGui::button("$(extensions) Open in Marketplace", ImVec2(150, buttonHeight)))
            {
                if (auto* service = MOSAIC_SERVICE(UI::ViewService))
                {
                    service->openViewWith("tool.marketplace", String("name:") + extension.name);
                }
            }
        }

#ifndef NDEBUG
        // Debug-only: Reveal in Finder/Explorer
        if (!extension.path.isEmpty())
        {
#if defined(MOSAIC_PLATFORM_WINDOWS)
            String revealLabel = "📁 Reveal in Explorer";
#elif defined(MOSAIC_PLATFORM_MACOS)
            String revealLabel = "📁 Reveal in Finder";
#else
            String revealLabel = "📁 Reveal in File Manager";
#endif

            if (ImGui::button(revealLabel, ImVec2(150, buttonHeight)))
            {
                SystemService* systemService = MOSAIC_SERVICE(SystemService);
                if (systemService != nullptr)
                {
                    systemService->showInFileExplorer(extension.path);
                }
            }
        }
#endif

        ImGui::endGroup();

        ImGui::endChild();
    }

    Vector<size_t> ExtensionsView::getFilteredExtensionIndices(Vector<ExtensionInfo> const& availableExtensions, std::function<bool(String const&)> const& isLoaded) const
    {
        Vector<size_t> indices;
        indices.reserve(availableExtensions.getCount());

        for (size_t i = 0; i < availableExtensions.getCount(); ++i)
        {
            auto const& extension = availableExtensions[i];

            // Status filter
            if (statusFilter != ExtensionStatus::All)
            {
                bool const extensionEnabled = isLoaded(extension.name);
                if ((statusFilter == ExtensionStatus::Enabled && !extensionEnabled) ||
                    (statusFilter == ExtensionStatus::Disabled && extensionEnabled))
                {
                    continue;
                }
            }

            // Type filter
            if (typeFilter != ExtensionTypeFilter::All)
            {
                ExtensionType const extType = getExtensionType(extension);
                if ((typeFilter == ExtensionTypeFilter::BuiltIn && extType != ExtensionType::BuiltIn) ||
                    (typeFilter == ExtensionTypeFilter::Release && extType != ExtensionType::Release) ||
                    (typeFilter == ExtensionTypeFilter::User && extType != ExtensionType::User))
                {
                    continue;
                }
            }

            // Author filter
            if (!authorFilter.isEmpty())
            {
                if (authorFilter == "Unknown Author")
                {
                    if (!extension.author.isEmpty())
                    {
                        continue;
                    }
                }
                else if (extension.author != authorFilter)
                {
                    continue;
                }
            }

            // Search filter
            if (!searchText.isEmpty() && !matchesSearchFilter(extension))
            {
                continue;
            }

            // Category filter
            if (!matchesCategoryFilter(extension))
            {
                continue;
            }

            indices.append(i);
        }

        std::sort(indices.begin(), indices.end(), [&availableExtensions](size_t a, size_t b)
                  {
                      return StringUtilities::compareIgnoreCase(availableExtensions[a].title, availableExtensions[b].title) < 0;
                  });

        return indices;
    }

    bool ExtensionsView::matchesSearchFilter(ExtensionInfo const& extension) const
    {
        if (searchText.isEmpty())
        {
            return true;
        }

        return StringUtilities::containsIgnoreCase(extension.name, searchText) ||
               StringUtilities::containsIgnoreCase(extension.author, searchText) ||
               StringUtilities::containsIgnoreCase(extension.description, searchText);
    }

    bool ExtensionsView::isUserExtension(ExtensionInfo const& extension) const
    {
        return getExtensionType(extension) == ExtensionType::User;
    }

    ExtensionType ExtensionsView::getExtensionType(ExtensionInfo const& ext) const
    {
        if (ext.isBuiltIn)
        {
            return ExtensionType::BuiltIn;
        }

        if (!extensionService)
        {
            return ExtensionType::Release; // Default fallback
        }

        // Check if it's a user extension (in app support directory)
        Vector<ExtensionInfo> const userExts = extensionService->getUserExtensions();
        bool const isUser = std::find_if(userExts.begin(), userExts.end(), [&ext](ExtensionInfo const& userExt)
                                         {
                                             return userExt.name == ext.name || userExt.name == ext.name;
                                         }) != userExts.end();

        return isUser ? ExtensionType::User : ExtensionType::Release;
    }

    Vector<String> ExtensionsView::getAllAuthors(Vector<ExtensionInfo> const& available) const
    {
        SortedSet<String> uniqueAuthors;

        for (auto const& ext : available)
        {
            if (!ext.author.isEmpty())
            {
                uniqueAuthors.insert(ext.author);
            }
        }

        Vector<String> authors(uniqueAuthors.begin(), uniqueAuthors.end());

        // Sort alphabetically, but ensure "Unknown Author" is last
        std::sort(authors.begin(), authors.end());

        // Add "Unknown Author" at the end if there are extensions without authors
        bool hasExtensionsWithoutAuthor = false;
        for (auto const& ext : available)
        {
            if (ext.author.isEmpty())
            {
                hasExtensionsWithoutAuthor = true;
                break;
            }
        }

        if (hasExtensionsWithoutAuthor)
        {
            authors.append("Unknown Author");
        }

        return authors;
    }

    void ExtensionsView::updateIconCache() const
    {
        if (extensionsCacheDirty.load())
        {
            return;
        }

        auto const& availableExtensions = cachedAvailableExtensions;
        size_t const extensionCount = availableExtensions.getCount();

        // Resize all caches to match extension count
        extensionIconCache.resize(extensionCount);
        asyncImageList.resize(extensionCount);

        iconCacheDirty = false;
    }

    void ExtensionsView::updateExtensionsCache() const
    {
        // Only update cache if not currently loading in background to avoid race conditions
        if (!isLoadingExtensions.load())
        {
            cachedAvailableExtensions = extensionService->getAvailableExtensions();
            cachedLoadedExtensions = extensionService->getExtensions();
            // Update validation cache inline since we're not in background loading
            updateValidationCache();
            extensionsCacheDirty.store(false);
        }
    }

    void ExtensionsView::updateValidationCache() const
    {
        cachedValidationResults.clear();

        // Validate all available extensions
        for (auto const& extension : cachedAvailableExtensions)
        {
            cachedValidationResults[extension.name] = extensionService->validateExtensionHealth(extension.name);
        }

        // Also validate loaded extensions (in case they weren't in available list)
        for (auto const& extension : cachedLoadedExtensions)
        {
            if (cachedValidationResults.find(extension.name) == cachedValidationResults.end())
            {
                cachedValidationResults[extension.name] = extensionService->validateExtensionHealth(extension.name);
            }
        }
    }

    bool ExtensionsView::hasValidationErrorsCached(String const& extensionName) const
    {
        auto it = cachedValidationResults.find(extensionName);
        if (it != cachedValidationResults.end())
        {
            return !it->second.isValid;
        }
        return false; // No validation result means no known errors
    }

    ExtensionService::ValidationResult ExtensionsView::getValidationResultCached(String const& extensionName) const
    {
        auto it = cachedValidationResults.find(extensionName);
        if (it != cachedValidationResults.end())
        {
            return it->second;
        }

        // Return empty validation result if not found
        ExtensionService::ValidationResult emptyResult;
        return emptyResult;
    }

    bool ExtensionsView::drawExtensionIcon(int extensionIndex, float iconSize) const
    {
        if (extensionIndex < 0 || extensionIndex >= static_cast<int>(extensionIconCache.getCount()))
        {
            return ImageUtilities::drawImageWithFallback(0, 0, 0, iconSize, "🧩");
        }

        size_t const idx = static_cast<size_t>(extensionIndex);
        auto& cachedIcon = extensionIconCache[idx];

        // Get fallback emoji
        String fallback = "🧩";
        if (extensionsCacheDirty.load())
        {
            return ImageUtilities::drawImageWithFallback(0, 0, 0, iconSize, fallback);
        }

        auto const& availableExtensions = cachedAvailableExtensions;
        if (extensionIndex < static_cast<int>(availableExtensions.getCount()))
        {
            auto const& extension = availableExtensions[idx];
            if (!extension.iconEmoji.isEmpty())
            {
                fallback = extension.iconEmoji;
            }
            else if (!extension.categories.isEmpty())
            {
                // Use the well-known icon of the first category as fallback
                fallback = getCategoryIcon(extension.categories[0]);
            }

            // Check if we have a loaded texture already
            if (cachedIcon.isLoaded())
            {
                return ImageUtilities::drawImageWithFallback(cachedIcon.getId(), cachedIcon.getWidth(), cachedIcon.getHeight(), iconSize, fallback);
            }

            // Check if background loading completed and create texture on main thread
            if (imageLoadComplete[idx] && !backgroundLoadedImages[idx].pixels.isEmpty())
            {
                // Create OpenGL texture from loaded image data (main thread only)
                uint32 textureId = ImageUtilities::createGLTexture(backgroundLoadedImages[idx]);
                if (textureId != 0)
                {
                    // Use the existing ensureTextureLoaded mechanism for proper TextureData management
                    // This will recreate the texture from file but it should be fast since we already confirmed it exists
                    ImageUtilities::ensureTextureLoaded(cachedIcon, extension.iconPath);

                    // Clear the background loaded data to free memory
                    backgroundLoadedImages[idx] = ImageUtilities::ImageData{};

                    // Return the loaded texture
                    if (cachedIcon.isLoaded())
                    {
                        return ImageUtilities::drawImageWithFallback(cachedIcon.getId(), cachedIcon.getWidth(), cachedIcon.getHeight(), iconSize, fallback);
                    }
                }
            }
        }

        // Use fallback while loading or if no image
        return ImageUtilities::drawImageWithFallback(0, 0, 0, iconSize, fallback);
    }

    void ExtensionsView::updateCategoryCache() const
    {
        auto const& availableExtensions = cachedAvailableExtensions;

        // Collect all unique categories from all extensions
        SortedSet<String> uniqueCategories;
        for (auto const& extension : availableExtensions)
        {
            for (auto const& category : extension.categories)
            {
                if (!category.isEmpty())
                {
                    uniqueCategories.insert(category);
                }
            }
        }

        allCategories.removeAll();
        allCategories.replaceAll(uniqueCategories.begin(), uniqueCategories.end());

        // Sort categories alphabetically
        std::sort(allCategories.begin(), allCategories.end());

        // Add "Other" category for extensions without categories (at the end)
        bool hasExtensionsWithoutCategories = false;
        for (auto const& extension : availableExtensions)
        {
            if (extension.categories.isEmpty())
            {
                hasExtensionsWithoutCategories = true;
                break;
            }
        }

        if (hasExtensionsWithoutCategories)
        {
            allCategories.append("Other");
        }

        // Add new categories to filter map (default enabled)
        for (auto const& category : allCategories)
        {
            if (categoryFilters.find(category) == categoryFilters.end())
            {
                categoryFilters[category] = true;
            }
        }

        // Remove categories that no longer exist
        auto it = categoryFilters.begin();
        while (it != categoryFilters.end())
        {
            if (uniqueCategories.find(it->first) == uniqueCategories.end())
            {
                it = categoryFilters.erase(it);
            }
            else
            {
                ++it;
            }
        }

        categoryCacheDirty = false;
    }

    bool ExtensionsView::matchesCategoryFilter(ExtensionInfo const& extension) const
    {
        // If no categories are defined in the system, show everything
        if (allCategories.isEmpty())
        {
            return true;
        }

        // Check if any categories are enabled
        bool anyEnabled = false;
        for (auto const& pair : categoryFilters)
        {
            if (pair.second)
            {
                anyEnabled = true;
                break;
            }
        }

        // If no categories are enabled, show nothing
        if (!anyEnabled)
        {
            return false;
        }

        // If extension has no categories, show only if "Other" is enabled
        if (extension.categories.isEmpty())
        {
            auto it = categoryFilters.find("Other");
            return (it != categoryFilters.end() && it->second);
        }

        // Extension has categories - show if any of its categories are enabled
        for (auto const& category : extension.categories)
        {
            auto it = categoryFilters.find(category);
            if (it != categoryFilters.end() && it->second)
            {
                return true;
            }
        }

        return false;
    }

    void ExtensionsView::loadCategoryFilterSettings() const
    {
        if (settingsService == nullptr)
        {
            return;
        }

        // Load disabled categories from array setting (inverted semantics)
        Vector<String> disabledCategories = settingsService->get<Vector<String>>("ui/extensions/categories");

        // If setting is empty (first time), default to all categories enabled (no disabled)
        if (disabledCategories.isEmpty())
        {
            // Do not prefill; empty means none disabled
        }

        // Update categoryFilters map: enabled unless explicitly disabled
        for (auto const& category : allCategories)
        {
            bool disabled = std::find(disabledCategories.begin(), disabledCategories.end(), category) != disabledCategories.end();
            categoryFilters[category] = !disabled;
        }
    }

    std::map<String, String> const& ExtensionsView::getWellKnownCategories()
    {
        static std::map<String, String> wellKnownCategories = {
            {"AI", "🤖"},
            {"Archive", "📦"},
            {"Disk", "💾"},
            {"Document", "📄"},
            {"Executable", "⚙️"},
            {"Font", "🔤"},
            {"Game", "🎮"},
            {"Image", "🖼️"},
            {"Music", "🎵"},
            {"Scene", "🌟"},
            {"Sound", "🔊"},
            {"Text", "📝"},
            {"Text-to-Speech", "🗣️"},
            {"Tool", "🔧"},
            {"UI", "🎨"},
            {"Utility", "⚡"},
            {"Version Control", "📚"},
            {"Video", "🎬"},
            {"Other", "🧩"}};
        return wellKnownCategories;
    }

    String ExtensionsView::getCategoryIcon(String const& category) const
    {
        auto const& wellKnown = getWellKnownCategories();
        auto it = wellKnown.find(category);
        return it != wellKnown.end() ? it->second : "🧩";
    }

    void ExtensionsView::saveCategoryFilterSettings() const
    {
        if (settingsService == nullptr)
        {
            return;
        }

        // Collect disabled categories into array (inverted semantics)
        Vector<String> disabledCategories;
        for (auto const& pair : categoryFilters)
        {
            if (!pair.second)
            {
                disabledCategories.append(pair.first);
            }
        }

        // Save as single array setting
        settingsService->set("ui/extensions/categories", disabledCategories);
        settingsService->save();
    }

    void ExtensionsView::importExtensionFromFolder()
    {
        if (auto* systemService = MOSAIC_SERVICE(SystemService))
        {
            String const folderPath = systemService->showSelectDirectoryDialog("Select Extension Folder");

            if (!folderPath.isEmpty())
            {
                // Try to import the extension (returns extension ID on success, empty on failure)
                String extensionId = extensionService->importExtension(folderPath);

                if (!extensionId.isEmpty())
                {
                    // Refresh the extensions view to show the new extension
                    extensionService->refreshAvailableExtensions();
                    iconCacheDirty = true;
                    extensionsCacheDirty.store(true);
                    categoryCacheDirty = true;
                    clearSelection(); // Clear selection after importing extension

                    // Reset icon loading state
                    backgroundLoadedImages.removeAll();
                    imageLoadComplete.removeAll();
                    imageLoadStarted.removeAll();
                    asyncImageList.clear();

                    // Automatically enable the imported extension
                    if (loadExtensionWithNotification(extensionId))
                    {
                        // Extensions now handle their own persistence automatically
                        MOSAIC_LOG_INFO("Extensions", "Extension imported and enabled successfully: {} from {}", extensionId, folderPath);
                    }
                    else
                    {
                        MOSAIC_LOG_WARNING("Extensions", "Extension imported but could not be automatically enabled: {} from {}", extensionId, folderPath);
                    }

                    // Could add a toast notification here if available
                }
                else
                {
                    // Show error feedback
                    MOSAIC_LOG_ERROR("Extensions", "Failed to import extension from: {}", folderPath);

                    // Could show an error dialog here
                }
            }
        }
    }

    ExtensionsView::ViewSettings ExtensionsView::getCurrentViewSettings() const
    {
        ViewSettings current;
        current.searchText = searchText;
        current.currentGroupBy = currentGroupBy;
        current.statusFilter = statusFilter;
        current.typeFilter = typeFilter;
        current.authorFilter = authorFilter;
        current.categoryFilters = categoryFilters;
        current.leftPaneWidth = leftPaneWidth;
        return current;
    }

    void ExtensionsView::applyViewSettings(ViewSettings const& settings) const
    {
        // Cast away const for member modification
        auto* mutableThis = const_cast<ExtensionsView*>(this);

        mutableThis->searchText = settings.searchText;
        mutableThis->currentGroupBy = settings.currentGroupBy;
        mutableThis->statusFilter = settings.statusFilter;
        mutableThis->typeFilter = settings.typeFilter;
        mutableThis->authorFilter = settings.authorFilter;
        categoryFilters = settings.categoryFilters;
        mutableThis->leftPaneWidth = settings.leftPaneWidth;

        // Search box will automatically reflect the updated searchText on next render

        // Reset selection when view changes
        mutableThis->selectedIndex = -1;
    }

    bool ExtensionsView::checkForUnsavedChanges() const
    {
        ViewSettings current = getCurrentViewSettings();

        return (current.searchText != savedViewSettings.searchText ||
                current.currentGroupBy != savedViewSettings.currentGroupBy ||
                current.statusFilter != savedViewSettings.statusFilter ||
                current.typeFilter != savedViewSettings.typeFilter ||
                current.authorFilter != savedViewSettings.authorFilter ||
                current.categoryFilters != savedViewSettings.categoryFilters ||
                std::abs(current.leftPaneWidth - savedViewSettings.leftPaneWidth) > 1.0f);
    }

    void ExtensionsView::saveViewSettings() const
    {
        if (settingsService == nullptr)
            return;

        ViewSettings current = getCurrentViewSettings();

        String const base = String("ui/views/") + getId() + "/options/";

        settingsService->set(base + "searchText", current.searchText);
        settingsService->set(base + "currentGroupBy", static_cast<int>(current.currentGroupBy));
        settingsService->set(base + "statusFilter", static_cast<int>(current.statusFilter));
        settingsService->set(base + "typeFilter", static_cast<int>(current.typeFilter));
        settingsService->set(base + "authorFilter", current.authorFilter);

        Vector<String> enabledCategories;
        for (auto const& [category, enabled] : current.categoryFilters)
        {
            if (enabled)
            {
                enabledCategories.append(category);
            }
        }
        settingsService->set(base + "enabledCategories", enabledCategories);

        settingsService->save();

        // Update our saved state
        savedViewSettings = current;
        hasUnsavedChanges = false;
    }

    void ExtensionsView::restoreViewSettings() const
    {
        if (settingsService == nullptr)
            return;

        ViewSettings restored;

        String const base = String("ui/views/") + getId() + "/options/";

        restored.searchText = settingsService->get<String>(base + "searchText");
        restored.currentGroupBy = static_cast<GroupByOption>(settingsService->get<int>(base + "currentGroupBy"));
        restored.statusFilter = static_cast<ExtensionStatus>(settingsService->get<int>(base + "statusFilter"));
        restored.typeFilter = static_cast<ExtensionTypeFilter>(settingsService->get<int>(base + "typeFilter"));
        restored.authorFilter = settingsService->get<String>(base + "authorFilter");

        auto enabledCategories = settingsService->get<Vector<String>>(base + "enabledCategories");

        // Initialize all categories as disabled first, then enable the saved ones
        for (auto& [category, enabled] : categoryFilters)
        {
            enabled = false;
        }

        for (auto const& category : enabledCategories)
        {
            categoryFilters[category] = true;
        }

        restored.categoryFilters = categoryFilters;

        // Apply the restored settings
        applyViewSettings(restored);

        // Update our saved state
        savedViewSettings = restored;
        hasUnsavedChanges = false;
    }

    void ExtensionsView::resetViewSettings() const
    {
        // Update extensions cache and category cache to ensure we have current categories
        if (extensionsCacheDirty.load())
        {
            updateExtensionsCache();
        }
        updateCategoryCache();

        ViewSettings defaults; // All members initialized to defaults in struct

        // Set all categories to enabled for defaults
        for (auto& [category, enabled] : categoryFilters)
        {
            enabled = true;
            defaults.categoryFilters[category] = true;
        }

        // Apply default settings
        applyViewSettings(defaults);

        if (settingsService)
        {
            String const base = String("ui/views/") + getId() + "/options/";
            settingsService->remove(base + "searchText");
            settingsService->remove(base + "currentGroupBy");
            settingsService->remove(base + "statusFilter");
            settingsService->remove(base + "typeFilter");
            settingsService->remove(base + "authorFilter");
            settingsService->remove(base + "enabledCategories");
            settingsService->save();
        }

        // Reset our saved state
        savedViewSettings = defaults;
        hasUnsavedChanges = false;
        shouldResetScroll = true;
    }

    Vector<size_t> ExtensionsView::getGroupedAndSortedIndices(Vector<ExtensionInfo> const& available, Vector<size_t> const& filteredIndices, std::function<bool(String const&)> const& isLoaded) const
    {
        if (currentGroupBy == GroupByOption::Alphabetical)
        {
            // Already sorted alphabetically in getFilteredExtensionIndices
            return filteredIndices;
        }

        // Special handling for category grouping (extensions can appear multiple times)
        if (currentGroupBy == GroupByOption::Category)
        {
            std::map<String, Vector<size_t>> groups;

            for (size_t idx : filteredIndices)
            {
                auto const& ext = available[idx];
                if (!ext.categories.isEmpty())
                {
                    // Add extension to each of its categories
                    for (auto const& category : ext.categories)
                    {
                        groups[category].append(idx);
                    }
                }
                else
                {
                    // Extensions without categories go to "Other"
                    groups["Other"].append(idx);
                }
            }

            // Sort each group alphabetically
            for (auto& [groupName, indices] : groups)
            {
                std::sort(indices.begin(), indices.end(), [&available](size_t a, size_t b)
                          {
                              return StringUtilities::compareIgnoreCase(available[a].title, available[b].title) < 0;
                          });
            }

            // Flatten groups back into a single vector, maintaining alphabetical group order
            // except "Other" which should be last
            Vector<size_t> result;

            for (auto const& [groupName, indices] : groups)
            {
                if (groupName != "Other")
                {
                    result.insert(result.end(), indices.begin(), indices.end());
                }
            }

            // Add "Other" category last
            if (groups.find("Other") != groups.end())
            {
                auto const& otherIndices = groups["Other"];
                result.insert(result.end(), otherIndices.begin(), otherIndices.end());
            }

            return result;
        }

        // Standard grouping for other types
        std::map<String, Vector<size_t>> groups;
        for (size_t idx : filteredIndices)
        {
            String groupName = getGroupNameForIndex(available, idx, isLoaded);
            groups[groupName].append(idx);
        }

        // Sort each group alphabetically
        for (auto& [groupName, indices] : groups)
        {
            std::sort(indices.begin(), indices.end(), [&available](size_t a, size_t b)
                      {
                          return StringUtilities::compareIgnoreCase(available[a].title, available[b].title) < 0;
                      });
        }

        // Flatten groups back into a single vector with custom ordering
        Vector<size_t> result;

        if (currentGroupBy == GroupByOption::Status)
        {
            // Enabled before Disabled
            if (groups.find("$(check) Enabled") != groups.end())
            {
                auto const& enabledIndices = groups["$(check) Enabled"];
                result.insert(result.end(), enabledIndices.begin(), enabledIndices.end());
            }

            if (groups.find("$(circle-slash) Disabled") != groups.end())
            {
                auto const& disabledIndices = groups["$(circle-slash) Disabled"];
                result.insert(result.end(), disabledIndices.begin(), disabledIndices.end());
            }
        }
        else if (currentGroupBy == GroupByOption::Author)
        {
            // All authors alphabetically, then "Unknown Author" last
            for (auto const& [groupName, indices] : groups)
            {
                if (groupName != "Unknown Author")
                {
                    result.insert(result.end(), indices.begin(), indices.end());
                }
            }

            // Add "Unknown Author" last
            if (groups.find("Unknown Author") != groups.end())
            {
                auto const& unknownIndices = groups["Unknown Author"];
                result.insert(result.end(), unknownIndices.begin(), unknownIndices.end());
            }
        }
        else
        {
            // Default ordering for Type and other groupings
            for (auto const& [groupName, indices] : groups)
            {
                result.insert(result.end(), indices.begin(), indices.end());
            }
        }

        return result;
    }

    std::map<String, Vector<size_t>> ExtensionsView::getGroupedIndices(Vector<ExtensionInfo> const& available, Vector<size_t> const& filteredIndices, std::function<bool(String const&)> const& isLoaded) const
    {
        std::map<String, Vector<size_t>> groups;

        if (currentGroupBy == GroupByOption::Alphabetical)
        {
            // This shouldn't be called for alphabetical grouping
            return groups;
        }

        // Special handling for category grouping (extensions can appear multiple times)
        if (currentGroupBy == GroupByOption::Category)
        {
            for (size_t idx : filteredIndices)
            {
                auto const& ext = available[idx];
                if (!ext.categories.isEmpty())
                {
                    // Add extension to each of its categories
                    for (auto const& category : ext.categories)
                    {
                        groups[category].append(idx);
                    }
                }
                else
                {
                    // Extensions without categories go to "Other"
                    groups["Other"].append(idx);
                }
            }

            // Sort each group alphabetically
            for (auto& [groupName, indices] : groups)
            {
                std::sort(indices.begin(), indices.end(), [&available](size_t a, size_t b)
                          {
                              return StringUtilities::compareIgnoreCase(available[a].title, available[b].title) < 0;
                          });
            }

            return groups;
        }

        // Standard grouping for other types (no duplicates)
        for (size_t idx : filteredIndices)
        {
            String groupName = getGroupNameForIndex(available, idx, isLoaded);
            groups[groupName].append(idx);
        }

        // Sort each group alphabetically
        for (auto& [groupName, indices] : groups)
        {
            std::sort(indices.begin(), indices.end(), [&available](size_t a, size_t b)
                      {
                          return StringUtilities::compareIgnoreCase(available[a].title, available[b].title) < 0;
                      });
        }

        // Custom ordering for specific group types
        if (currentGroupBy == GroupByOption::Status)
        {
            // Return in the order: Enabled, Disabled
            std::map<String, Vector<size_t>> orderedGroups;
            if (groups.find("$(check) Enabled") != groups.end())
            {
                orderedGroups["$(check) Enabled"] = groups["$(check) Enabled"];
            }

            if (groups.find("$(circle-slash) Disabled") != groups.end())
            {
                orderedGroups["$(circle-slash) Disabled"] = groups["$(circle-slash) Disabled"];
            }

            return orderedGroups;
        }
        else if (currentGroupBy == GroupByOption::Author)
        {
            // Return with "Unknown Author" last
            std::map<String, Vector<size_t>> orderedGroups;

            for (auto const& [groupName, indices] : groups)
            {
                if (groupName != "Unknown Author")
                {
                    orderedGroups[groupName] = indices;
                }
            }
            // Add "Unknown Author" last
            if (groups.find("Unknown Author") != groups.end())
            {
                orderedGroups["Unknown Author"] = groups["Unknown Author"];
            }

            return orderedGroups;
        }

        return groups;
    }

    String ExtensionsView::getGroupNameForIndex(Vector<ExtensionInfo> const& available, size_t index, std::function<bool(String const&)> const& isLoaded) const
    {
        if (index >= available.getCount())
            return "";

        auto const& ext = available[index];

        switch (currentGroupBy)
        {
            case GroupByOption::Alphabetical:
                return ""; // No grouping for alphabetical

            case GroupByOption::Category:
                if (!ext.categories.isEmpty())
                {
                    return ext.categories[0]; // Use first category (will be handled specially for multi-category)
                }
                return "Other";

            case GroupByOption::Status:
                return isLoaded(ext.name) ? "$(check) Enabled" : "$(circle-slash) Disabled";

            case GroupByOption::Type:
            {
                ExtensionType extType = getExtensionType(ext);
                switch (extType)
                {
                    case ExtensionType::BuiltIn:
                        return "🔧 Built-in";
                        
                    case ExtensionType::Release:
                        return "📦 Release";
                        
                    case ExtensionType::User:
                        return "👤 User";
                        
                    default:
                        MOSAIC_UNREACHABLE("UI");
                        return "";
                }
            }

            case GroupByOption::Author:
                return ext.author.isEmpty() ? "Unknown Author" : ext.author;

            default:
                MOSAIC_UNREACHABLE("UI");
                return "";
        }
    }

    void ExtensionsView::clearSelection()
    {
        selectedIndex = -1;
    }

    bool ExtensionsView::isValidSelection() const
    {
        if (selectedIndex < 0 || selectedIndex >= static_cast<int>(cachedAvailableExtensions.getCount()))
        {
            return false;
        }

        return true;
    }

    bool ExtensionsView::loadExtensionWithNotification(String const& extensionName)
    {
        if (extensionService->enableExtension(extensionName))
        {
            if (auto* notificationService = MOSAIC_SERVICE(NotificationService))
            {
                notificationService->showInfo(std::format("Enabled {}", extensionName));
            }

            return true;
        }

        if (auto* notificationService = MOSAIC_SERVICE(NotificationService))
        {
            notificationService->showError(std::format("Failed to enable {}", extensionName));
        }
        return false;
    }

    bool ExtensionsView::unloadExtensionWithNotification(String const& extensionName)
    {
        auto* extensionBefore = extensionService->getExtensionByName(extensionName);
        bool wasBuiltIn = extensionBefore != nullptr && extensionBefore->isBuiltIn;

        if (extensionService->disableExtension(extensionName))
        {
            // If extension was built-in, re-load it to allow reverting configuration-only unloads
            if (wasBuiltIn)
            {
                extensionService->enableExtension(extensionName);
            }

            if (auto* notificationService = MOSAIC_SERVICE(NotificationService))
            {
                notificationService->showInfo(std::format("Disabled {}", extensionName));
            }

            return true;
        }

        if (auto* notificationService = MOSAIC_SERVICE(NotificationService))
        {
            notificationService->showError(std::format("Failed to disable {}", extensionName));
        }
        return false;
    }

    void ExtensionsView::updateExtensionSettings()
    {
    }

    void ExtensionsView::registerViewSettings(Mosaic::UI::ViewSettings& vs)
    {
        if (settingsService == nullptr)
        {
            return;
        }
        vs.registerKey<String>("options/searchText");
        vs.registerKey<int>("options/currentGroupBy", static_cast<int>(GroupByOption::Alphabetical));
        vs.registerKey<int>("options/statusFilter", static_cast<int>(ExtensionStatus::All));
        vs.registerKey<int>("options/typeFilter", static_cast<int>(ExtensionTypeFilter::All));
        vs.registerKey<String>("options/authorFilter");
        vs.registerKey<Vector<String>>("options/disabledCategories");
    }

    void ExtensionsView::saveViewState(Mosaic::UI::ViewSettings const& vs) const
    {
        if (settingsService == nullptr)
        {
            return;
        }
        vs.set<String>("options/searchText", searchText);
        vs.set<int>("options/currentGroupBy", static_cast<int>(currentGroupBy));
        vs.set<int>("options/statusFilter", static_cast<int>(statusFilter));
        vs.set<int>("options/typeFilter", static_cast<int>(typeFilter));
        vs.set<String>("options/authorFilter", authorFilter);

        Vector<String> disabledCategories;
        for (auto const& [category, enabled] : categoryFilters)
        {
            if (!enabled)
            {
                disabledCategories.append(category);
            }
        }
        vs.set<Vector<String>>("options/disabledCategories", disabledCategories);
    }

    void ExtensionsView::loadViewState(Mosaic::UI::ViewSettings const& vs)
    {
        if (settingsService == nullptr)
        {
            return;
        }
        searchText = vs.get<String>("options/searchText");
        currentGroupBy = static_cast<GroupByOption>(vs.get<int>("options/currentGroupBy"));
        statusFilter = static_cast<ExtensionStatus>(vs.get<int>("options/statusFilter"));

        typeFilter = static_cast<ExtensionTypeFilter>(vs.get<int>("options/typeFilter"));
        authorFilter = vs.get<String>("options/authorFilter");

        auto disabledCategories = vs.get<Vector<String>>("options/disabledCategories");
        for (auto& [category, enabled] : categoryFilters)
        {
            enabled = true;
        }
        for (auto const& category : disabledCategories)
        {
            categoryFilters[category] = false;
        }
        savedViewSettings = getCurrentViewSettings();
        hasUnsavedChanges = false;
    }
}
