#include "TypesView.hpp"

#include "Mosaic/Core/Assert.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/SortedSet.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/NotificationService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"

#include <format>

namespace Mosaic
{
    Ark::String getAttributeValue(Mosaic::AttributeCollection const& attributes, Ark::String const& key)
    {
        auto iter = attributes.find(key);
        return iter != attributes.end() ? iter->second.getValue<Ark::String>() : Ark::String{};
    }

    TypesView::TypesView()
        : ToolView(UI::ViewLayoutFlags::ToolBar | UI::ViewLayoutFlags::StatusBar)
        , systemService(getService<SystemService>())
        , typeRegistry(TypeRegistry::get())
        , extensionService(getService<ExtensionService>())
        , windowService(getService<UI::IWindowService>())
        , notificationService(getService<NotificationService>())
        , extensionLoadedHandle(INVALID_CALLBACK_HANDLE)
        , extensionUnloadingHandle(INVALID_CALLBACK_HANDLE)
    {
    }

    TypesView::~TypesView()
    {
        if (extensionLoadedHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService.removeExtensionLoadedCallback(extensionLoadedHandle);
        }

        if (extensionUnloadingHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService.removeExtensionUnloadingCallback(extensionUnloadingHandle);
        }
    }

    bool TypesView::initialize()
    {
        MOSAIC_LOG_DEBUG("TypesView", "Initializing Types view");

        // Subscribe to extension events for auto-refresh
        extensionLoadedHandle = extensionService.addExtensionLoadedCallback(
            [this](String const& extensionName)
            {
                MOSAIC_LOG_DEBUG("TypesView", "Extension loaded: {}", extensionName);
                cacheNeedsUpdate = true;
                traitCacheDirty = true;
                kindCacheDirty = true;
            });

        extensionUnloadingHandle = extensionService.addExtensionUnloadingCallback(
            [this](String const& extensionName)
            {
                MOSAIC_LOG_DEBUG("TypesView", "Extension unloading: {}", extensionName);
                cacheNeedsUpdate = true;
                traitCacheDirty = true;
                kindCacheDirty = true;
                selectedTypeIndex = -1; // Clear selection if extension unloaded
            });

        loadSettings();

        registerSearchBox(&searchBox);

        return true;
    }

    void TypesView::finalize()
    {
        MOSAIC_LOG_DEBUG("TypesView", "Finalizing Types view");

        // Ensure any active thenables are released and callbacks detached
        if (activeInputBox != nullptr)
        {
            activeInputBox->onResolve(std::function<void(String const&)>{});
            activeInputBox->onReject(std::function<void()>{});
            activeInputBox.reset();
        }

        // Unsubscribe from extension events
        if (extensionLoadedHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService.removeExtensionLoadedCallback(extensionLoadedHandle);
            extensionLoadedHandle = INVALID_CALLBACK_HANDLE;
        }

        if (extensionUnloadingHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService.removeExtensionUnloadingCallback(extensionUnloadingHandle);
            extensionUnloadingHandle = INVALID_CALLBACK_HANDLE;
        }

        saveSettings();
    }

    void TypesView::renderToolBar()
    {
        float const rightButtonsWidth = 200.0f; // Width for view and options buttons

        UI::Toolbar::rowWithRightWidth(
            // Left group: refresh, view mode, module filter
            [this]()
            {
                // Refresh button (leftmost)
                if (ImGui::button("$(refresh)"))
                {
                    refresh();
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Refresh type information");
                }

                ImGui::sameLine();

                // View mode toggle
                if (ImGui::button(viewMode == ViewMode::Hierarchical ? "$(list-tree) Hierarchical" : "$(list-flat) Flat"))
                {
                    viewMode = (viewMode == ViewMode::Hierarchical) ? ViewMode::Flat : ViewMode::Hierarchical;
                    String modeStr = (viewMode == ViewMode::Hierarchical) ? "hierarchical" : "flat";
                    ExtensionSettings::set("ui/viewMode", modeStr);
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Toggle between hierarchical tree and flat list view");
                }

                ImGui::sameLine();

                // Module filter dropdown
                bool moduleFilterChanged = moduleDropdownSearchBox.render(
                    "##ModuleFilter", moduleFilter, [this](String const& searchText) -> Vector<String>
                    {
                        return getFilteredModules(searchText);
                    },
                    "Filter by module...",
                    140);

                if (moduleFilterChanged)
                {
                    cacheNeedsUpdate = true;
                }

                ImGui::sameLine();

                traitsFilterDropdownButton.render(
                    "TypesTraitsPopup",
                    "🏷️ Traits",
                    [this]() -> Vector<String>
                    {
                        if (traitCacheDirty)
                        {
                            updateTraitCache();
                        }

                        return allTraits;
                    },
                    [this](String const& trait) -> bool
                    {
                        return traitFilters[trait];
                    },
                    [this](String const& trait, bool enabled)
                    {
                        traitFilters[trait] = enabled;
                        cacheNeedsUpdate = true;
                    },
                    [this](String const& action, Vector<String> const&)
                    {
                        if (action == "all")
                        {
                            for (auto& pair : traitFilters)
                            {
                                pair.second = true;
                            }
                        }
                        else if (action == "none")
                        {
                            for (auto& pair : traitFilters)
                            {
                                pair.second = false;
                            }
                        }
                        else if (action == "invert")
                        {
                            for (auto& pair : traitFilters)
                            {
                                pair.second = !pair.second;
                            }
                        }
                        cacheNeedsUpdate = true;
                    });

                ImGui::sameLine();

                // Kind filter dropdown - using new FilterDropdownButton
                kindFilterDropdownButton.render(
                    "TypesKindPopup",
                    "📋 Kind",
                    // Items provider
                    [this]() -> Vector<String>
                    {
                        if (kindCacheDirty)
                        {
                            updateKindCache();
                        }

                        return allKinds;
                    },
                    // Filter state
                    [this](String const& kind) -> bool
                    {
                        return kindFilters[kind];
                    },
                    // Filter change handler
                    [this](String const& kind, bool enabled)
                    {
                        kindFilters[kind] = enabled;
                        cacheNeedsUpdate = true;
                    },
                    // Action handler (All/None/Invert)
                    [this](String const& action, Vector<String> const&)
                    {
                        if (action == "all")
                        {
                            for (auto& pair : kindFilters)
                            {
                                pair.second = true;
                            }
                        }
                        else if (action == "none")
                        {
                            for (auto& pair : kindFilters)
                            {
                                pair.second = false;
                            }
                        }
                        else if (action == "invert")
                        {
                            for (auto& pair : kindFilters)
                            {
                                pair.second = !pair.second;
                            }
                        }
                        cacheNeedsUpdate = true;
                    });
            },
            // Stretch: search box
            [this](float availableWidth)
            {
                ImGui::text("$(search)");
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Search Types");
                }
                ImGui::sameLine();

                // Use most of available width for search, leaving some padding and Find button
                float searchWidth = std::max(100.0f, availableWidth - 120.0f);
                if (searchBox.render("##TypeSearch", searchText, "Search types...", searchWidth))
                {
                    // Search text updated automatically by reference
                }

                ImGui::sameLine();

                // Find By ID button
                if (ImGui::button("$(search-fuzzy) Find By ID"))
                {
                    showFindByIdDialog();
                }
                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Find type by TypeId (decimal or hexadecimal)");
                }
            },
            rightButtonsWidth,
            // Right: view and options dropdown buttons
            [this]()
            {
                // View dropdown (renamed from Settings, with eye icon)
                viewDropdownButton.render(
                    "TypesViewPopup", []() -> bool
                    {
                        return ImGui::button("$(eye) View");
                    },
                    [this]()
                    {
                        renderViewDropdown();
                    });

                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("View display options");
                }

                ImGui::sameLine();

                // Options dropdown (new, with gear icon)
                optionsDropdownButton.render(
                    "TypesOptionsPopup", []() -> bool
                    {
                        return ImGui::button("$(tools) Options");
                    },
                    [this]()
                    {
                        renderOptionsDropdown();
                    });

                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Tree expansion options");
                }
            });
    }

    void TypesView::renderStatusBar()
    {
        ImGui::separator();

        // Update cache to get accurate counts
        updateTypeCache();

        // Basic statistics
        String statsText = std::format("Types: {}", cachedTypes.getCount());

        // Show filtered count if different from total
        size_t filteredCount = 0;
        for (auto const& typeInfo : cachedTypes)
        {
            if (matchesSearchFilter(typeInfo))
            {
                filteredCount++;
            }
        }

        if (filteredCount != cachedTypes.getCount())
        {
            statsText += std::format(" | Filtered: {}", filteredCount);
        }

        // Show module filter if active
        if (!moduleFilter.isEmpty())
        {
            statsText += std::format(" | Module: {}", moduleFilter);
        }

        // Show selection info
        if (selectedTypeIndex >= 0 && selectedTypeIndex < static_cast<int>(cachedTypes.getCount()))
        {
            auto const& selectedType = cachedTypes[selectedTypeIndex];
            statsText += std::format(" | Selected: {}", selectedType.typeName);
        }

        // Show current view mode
        statsText += std::format(" | View: {}",
                                 viewMode == ViewMode::Hierarchical ? "Hierarchical" : "Flat");

        ImGui::text(statsText);
    }

    void TypesView::renderContent()
    {
        updateTypeCache();

        // Calculate available space, accounting for status bar
        ImVec2 const availSize = ImGui::getContentSize();
        float const statusHeight = ImGui::GetTextLineHeightWithSpacing() + ImGui::getStyle().WindowPadding.y;
        float const contentHeight = std::max(0.0f, availSize.y - statusHeight);

        // Initialize left pane width if not set
        float const minLeft = 200.0f;
        float const minRight = 300.0f;

        if (selectedTypeIndex < 0)
        {
            leftPaneWidth = availSize.x;
        }
        else if (leftPaneWidth < 0.0f)
        {
            leftPaneWidth = availSize.x * 0.6f; // 60% for left pane initially
        }

        if (selectedTypeIndex >= 0)
        {
            leftPaneWidth = std::max(minLeft, std::min(leftPaneWidth, availSize.x - minRight));
        }

        // Left pane with types list
        ImGui::beginChild("TypesList", ImVec2(leftPaneWidth, contentHeight), ImGui::ChildFlags::Borders);

        if (viewMode == ViewMode::Hierarchical)
        {
            renderHierarchicalView();
        }
        else
        {
            renderFlatView();
        }

        ImGui::endChild();

        // Render split view if a type is selected
        if (selectedTypeIndex >= 0 && selectedTypeIndex < static_cast<int>(cachedTypes.getCount()))
        {
            ImGui::sameLine(0.0f, 0.0f);
            ImGui::invisibleButton("##vsplit", ImVec2(splitterThickness, contentHeight));

            if (ImGui::isItemActive())
            {
                leftPaneWidth += ImGui::GetIO().MouseDelta.x;
            }

            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
            }

            ImGui::sameLine(0.0f, 0.0f);

            // Right pane with type details
            ImGui::beginChild("TypeDetails", ImVec2(0, contentHeight), ImGui::ChildFlags::Borders);

            auto const& selectedType = cachedTypes[selectedTypeIndex];
            renderTypeDetailsPanel(selectedType);

            ImGui::endChild();
        }
    }

    bool TypesView::refresh()
    {
        cacheNeedsUpdate = true;
        traitCacheDirty = true;
        kindCacheDirty = true;
        return true;
    }

    void TypesView::renderFlatView()
    {
        // Filter for flat display
        Vector<size_t> filteredIndices;
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            if (matchesSearchFilter(cachedTypes[i]))
            {
                filteredIndices.append(i);
            }
        }

        if (filteredIndices.isEmpty())
        {
            ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "No types match the current filters");
            return;
        }

        // Table setup
        ImGui::TableFlags flags = ImGui::TableFlags::Resizable |
                                  ImGui::TableFlags::Sortable |
                                  ImGui::TableFlags::ScrollY |
                                  ImGui::TableFlags::RowBg |
                                  ImGui::TableFlags::BordersOuter |
                                  ImGui::TableFlags::BordersV;

        if (ImGui::beginTable("TypesTable", 5, flags))
        {
            // Setup columns
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Module", ImGui::TableColumnFlags::WidthFixed, 150.0f, static_cast<ImGuiID>(SortColumn::Module));
            ImGui::tableSetupColumn("TypeId", ImGui::TableColumnFlags::WidthFixed, 120.0f, static_cast<ImGuiID>(SortColumn::TypeId));
            ImGui::tableSetupColumn("Kind", ImGui::TableColumnFlags::WidthFixed, 80.0f, static_cast<ImGuiID>(SortColumn::Kind));
            ImGui::tableSetupColumn("Traits", ImGui::TableColumnFlags::WidthFixed, 200.0f, static_cast<ImGuiID>(SortColumn::Module));

            // Freeze header row
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::tableHeadersRow();

            // Handle column header clicks for sorting
            if (ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs())
            {
                if (sortSpecs->SpecsDirty)
                {
                    if (sortSpecs->SpecsCount > 0)
                    {
                        ImGuiTableColumnSortSpecs const& spec = sortSpecs->Specs[0];
                        handleColumnHeaderClick(static_cast<SortColumn>(spec.ColumnUserID));
                        sortAscending = (spec.SortDirection == ImGuiSortDirection_Ascending);
                    }
                    sortSpecs->SpecsDirty = false;
                }
            }

            // Render table rows
            for (size_t i : filteredIndices)
            {
                auto const& typeInfo = cachedTypes[i];
                bool const isSelected = (selectedTypeIndex == static_cast<int>(i));

                ImGui::tableNextRow();

                // Make row selectable
                ImGui::tableSetColumnIndex(0);
                ImGui::pushID(static_cast<int>(i));

                String displayName = showNamespace ? typeInfo.fullName : typeInfo.typeName;
                if (ImGui::selectable(std::format("{} {}", getTypeIcon(typeInfo), displayName),
                                      isSelected,
                                      ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap))
                {
                    selectedTypeIndex = static_cast<int>(i);
                }

                // Scroll to selected if requested
                if (shouldScrollToSelected && isSelected)
                {
                    ImGui::SetScrollHereY(0.5f);
                    shouldScrollToSelected = false;
                }

                // Handle right-click selection before context menu
                if (ImGui::isItemClicked(ImGui::MouseButton::Right))
                {
                    selectedTypeIndex = static_cast<int>(i);
                }

                // Handle double-click navigation
                if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                {
                    navigateToType(typeInfo.typeId);
                }

                // Show tooltip
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    ImGui::setTooltip(getTypeTooltip(typeInfo));
                }

                // Context menu for this row
                if (ImGui::beginPopupContextItem(std::format("TableRowContextMenu_{}", i)))
                {
                    contextMenuType = &typeInfo;
                    renderContextMenu();
                    ImGui::endPopup();
                }

                // Fill remaining columns
                ImGui::tableSetColumnIndex(1);
                ImGui::text(typeInfo.moduleName);

                ImGui::tableSetColumnIndex(2);
                ImGui::text(formatTypeId(typeInfo.typeId));

                ImGui::tableSetColumnIndex(3);
                ImGui::text(typeInfo.kind);

                ImGui::tableSetColumnIndex(4);
                // Build traits string
                Vector<String> traits;
                if (typeInfo.isEnum)
                    traits.append("Enum");
                if (typeInfo.isAbstract)
                    traits.append("Abstract");
                if (typeInfo.isPolymorphic)
                    traits.append("Polymorphic");
                if (typeInfo.descriptor && typeInfo.descriptor->constructor)
                    traits.append("Default Constructible");

                String traitsText;
                for (size_t j = 0; j < traits.getCount(); ++j)
                {
                    if (j > 0)
                        traitsText += ", ";
                    traitsText += traits[j];
                }
                ImGui::text(traitsText);

                ImGui::popID();
            }

            ImGui::endTable();
        }
    }

    void TypesView::renderContextMenu()
    {
        if (!contextMenuType)
            return;

        if (ImGui::menuItem("$(symbol-text) Copy Name"))
        {
            copyToClipboard(contextMenuType->typeName);
        }

        if (ImGui::menuItem("$(symbol-numeric) Copy ID"))
        {
            copyToClipboard(formatTypeId(contextMenuType->typeId));
        }
    }

    void TypesView::renderHierarchicalView()
    {
        if (groupByModule)
        {
            auto modules = getUniqueModules();

            for (auto const& module : modules)
            {
                auto it = typesByModule.find(module);
                if (it != typesByModule.end() && !it->second.isEmpty())
                {
                    // Filter the type indices based on search criteria
                    Vector<size_t> filteredIndices;

                    for (size_t index : it->second)
                    {
                        if (index < cachedTypes.getCount() && matchesSearchFilter(cachedTypes[index]))
                        {
                            filteredIndices.append(index);
                        }
                    }

                    // Only show modules that have filtered types
                    if (!filteredIndices.isEmpty())
                    {
                        renderTypeTree(module, filteredIndices);
                    }
                }
            }
        }
        else
        {
            // When not grouping by module, show all types directly without a parent group
            for (size_t i = 0; i < cachedTypes.getCount(); ++i)
            {
                if (matchesSearchFilter(cachedTypes[i]))
                {
                    renderTypeNode(cachedTypes[i], 0);
                }
            }
        }
    }

    void TypesView::renderTypeTree(String const& moduleName, Vector<size_t> const& typeIndices, int depth)
    {
        String moduleIcon = getModuleIcon(moduleName);
        String nodeId = moduleName + "##" + StringUtilities::toString(depth);

        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        if (depth == 0)
        {
            isExpanded = ImGui::collapsingHeader(
                std::format("{} {} ({})",
                            moduleIcon,
                            moduleName,
                            typeIndices.getCount()),
                isExpanded ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None);

            // Show tooltip with module details including file path
            if (ImGui::isItemHovered())
            {
                String modulePath = moduleName;
                String tooltip = std::format("Module: {}", moduleName);
                if (!modulePath.isEmpty())
                {
                    tooltip += std::format("\nFile: {}", modulePath);
                }
                tooltip += std::format("\nTypes: {}", typeIndices.getCount());
                ImGui::setTooltip(tooltip);
            }
        }
        else
        {
            String nodeLabel = std::format(
                "{} {} ({})",
                moduleIcon,
                moduleName,
                typeIndices.getCount());

            isExpanded = ImGui::treeNodeEx(
                nodeId,
                isExpanded ? ImGui::TreeNodeFlags::DefaultOpen : ImGui::TreeNodeFlags::None,
                nodeLabel);

            // Show tooltip with module details including file path
            if (ImGui::isItemHovered())
            {
                String modulePath = moduleName;
                String tooltip = std::format("Module: {}", moduleName);
                if (!modulePath.isEmpty())
                {
                    tooltip += std::format("\nFile: {}", modulePath);
                }
                tooltip += std::format("\nTypes: {}", typeIndices.getCount());
                ImGui::setTooltip(tooltip);
            }
        }

        if (isExpanded)
        {
            expandedNodes.insert(nodeId);

            for (size_t index : typeIndices)
            {
                if (index < cachedTypes.getCount())
                {
                    renderTypeNode(cachedTypes[index], depth + 1);
                }
            }

            if (depth > 0)
            {
                ImGui::TreePop();
            }
        }
        else
        {
            expandedNodes.remove(nodeId);
        }
    }

    void TypesView::renderTypeNode(TypeDisplayInfo const& typeInfo, int depth)
    {
        String icon = getTypeIcon(typeInfo);
        String displayName = showNamespace ? typeInfo.fullName : typeInfo.typeName;
        String nodeId = typeInfo.fullName + "##" + StringUtilities::toString(depth);

        bool hasChildren = showMembers && (!typeInfo.baseTypes.isEmpty() ||
                                           !typeInfo.derivedTypes.isEmpty() ||
                                           (typeInfo.isEnum && typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty()) ||
                                           !typeInfo.fields.isEmpty() ||
                                           !typeInfo.properties.isEmpty());

        // Find the index of this type in cachedTypes for selection
        int typeIndex = -1;
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            if (cachedTypes[i].typeId == typeInfo.typeId)
            {
                typeIndex = static_cast<int>(i);
                break;
            }
        }

        bool isSelected = (typeIndex == selectedTypeIndex);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::pushID(nodeId);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isSelected)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Selected;
        }

        if (isExpanded)
        {
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;
        }

        if (!hasChildren)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen;
        }

        // Render tree node with proper ImGui tree functionality
        String nodeLabel = std::format("{} {}", icon, displayName);
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Handle selection on click (both left and right)
        if ((ImGui::isItemClicked(ImGui::MouseButton::Left) || ImGui::isItemClicked(ImGui::MouseButton::Right)) && typeIndex != -1)
        {
            selectType(typeIndex);
        }

        // Handle double-click navigation
        if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left) && typeIndex != -1)
        {
            navigateToType(typeInfo.typeId);
        }

        // Handle tooltip
        if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
        {
            ImGui::setTooltip(getTypeTooltip(typeInfo));
        }

        // Context menu for this tree node
        if (ImGui::beginPopupContextItem(std::format("TreeTypeContextMenu_{}", typeIndex)))
        {
            contextMenuType = &typeInfo;
            renderContextMenu();
            ImGui::endPopup();
        }

        // Update expansion state
        if (nodeOpen && hasChildren)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }
        }
        else if (!nodeOpen && hasChildren)
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }

        bool shouldShowChildren = nodeOpen;

        // Show children if node is expanded
        if (shouldShowChildren && hasChildren && showMembers)
        {
            // Show base types if any
            if (!typeInfo.baseTypes.isEmpty())
            {
                renderTypeRelationshipGroup("Base Types", typeInfo.baseTypes, "$(symbol-class)", depth + 1);
            }

            // Show derived types if any
            if (!typeInfo.derivedTypes.isEmpty())
            {
                renderTypeRelationshipGroup("Derived Types", typeInfo.derivedTypes, "$(symbol-class)", depth + 1);
            }

            // Show enum values if it's an enum
            if (typeInfo.isEnum && typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty())
            {
                renderEnumValuesGroup(typeInfo, depth + 1);
            }

            // Show fields if any
            if (!typeInfo.fields.isEmpty())
            {
                renderFieldsGroup(typeInfo, depth + 1);
            }

            // Show properties if any
            if (!typeInfo.properties.isEmpty())
            {
                renderPropertiesGroup(typeInfo, depth + 1);
            }
        }

        // Properly close tree node if it was opened and has children
        if (shouldShowChildren && hasChildren)
        {
            ImGui::treePop();
        }

        ImGui::popID();
    }

    void TypesView::renderTypeRelationshipGroup(String const& title, Vector<TypeId> const& typeIds, String const& icon, int depth)
    {
        String nodeId = title + "##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isExpanded)
        {
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;
        }

        // Create tree node label
        String nodeLabel = std::format("{} {} ({})", icon, title, typeIds.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }

        if (nodeOpen)
        {
            // Show individual type entries
            for (TypeId typeId : typeIds)
            {
                String typeName = typeRegistry.getTypeNameFromId(typeId);

                // Make leaf nodes selectable and show details
                String leafId = typeName + "##leaf_" + StringUtilities::toString(depth);
                ImGui::pushID(leafId);

                // Check if this leaf node would be selected (same type as main selection)
                bool leafSelected = false;
                int leafTypeIndex = -1;
                for (size_t i = 0; i < cachedTypes.getCount(); ++i)
                {
                    if (cachedTypes[i].typeId == typeId)
                    {
                        leafTypeIndex = static_cast<int>(i);
                        leafSelected = (selectedTypeIndex == leafTypeIndex);
                        break;
                    }
                }

                // Use TreeNodeEx for leaf nodes with NoTreePushOnOpen flag
                ImGui::TreeNodeFlags leafFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                if (leafSelected)
                {
                    leafFlags |= ImGui::TreeNodeFlags::Selected;
                }

                String leafLabel = std::format("{} {}", icon, typeName);
                if (ImGui::treeNodeEx(leafId, leafFlags, leafLabel))
                {
                    // Handle selection
                    if (ImGui::isItemClicked() && leafTypeIndex != -1)
                    {
                        selectType(leafTypeIndex);
                    }

                    // Handle double-click for navigation to main type
                    if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left))
                    {
                        navigateToType(typeId);
                    }

                    // Context menu for this related type leaf node
                    if (leafTypeIndex != -1 && ImGui::beginPopupContextItem(std::format("RelatedTypeContextMenu_{}", leafTypeIndex)))
                    {
                        contextMenuType = &cachedTypes[leafTypeIndex];
                        renderContextMenu();
                        ImGui::endPopup();
                    }
                }

                ImGui::popID();
            }

            ImGui::treePop();
        }
    }

    void TypesView::renderEnumValuesGroup(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "EnumValues##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        // Create tree node label
        String nodeLabel = std::format("$(symbol-enum) Enum Values ({})", typeInfo.descriptor->enumValues.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }

        if (nodeOpen)
        {
            // Show individual enum values
            for (auto const& enumValue : typeInfo.descriptor->enumValues)
            {
                // Use TreeNodeEx for enum value leaf nodes
                String enumId = enumValue.name + "##enumval_" + StringUtilities::toString(depth);
                String enumLabel = std::format("{} = {}", enumValue.name, static_cast<long long>(enumValue.value));

                ImGui::TreeNodeFlags enumFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(enumId, enumFlags, enumLabel);
            }

            ImGui::TreePop();
        }
    }

    void TypesView::renderFieldsGroup(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "Fields##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        // Create tree node label
        String nodeLabel = std::format("$(symbol-field) Fields ({})", typeInfo.fields.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }

        if (nodeOpen)
        {
            // Show individual fields (sorted by offset by default)
            Vector<FieldDescriptor const*> fieldRows;
            fieldRows.reserve(typeInfo.fields.getCount());

            for (auto const& f : typeInfo.fields)
                fieldRows.append(&f);
            std::sort(fieldRows.begin(), fieldRows.end(), [](auto a, auto b)
                      {
                          return a->offset < b->offset;
                      });

            for (size_t rowIndex = 0; rowIndex < fieldRows.getCount(); ++rowIndex)
            {
                FieldDescriptor const* fieldPtr = fieldRows[rowIndex];
                auto const& field = *fieldPtr;
                // Use TreeNodeEx for field leaf nodes
                String fieldId = field.name + "##field_" + StringUtilities::toString(depth);
                String fieldTypeName = typeRegistry.getTypeNameFromId(field.fieldTypeId);
                String fieldLabel = std::format("$(symbol-field) {} : {}", field.name, fieldTypeName.isEmpty() ? "Unknown" : fieldTypeName);

                ImGui::TreeNodeFlags fieldFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(fieldId, fieldFlags, fieldLabel);
                if (!fieldTypeName.isEmpty())
                {
                    if (ImGui::isItemHovered())
                    {
                        ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                    }

                    if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                    {
                        selectAndScrollToType(field.fieldTypeId);
                    }
                }

                // Show tooltip with field details (unified with tables)
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tooltip = std::format("Field: {}\nType: {}", field.name, fieldTypeName.isEmpty() ? "Unknown" : fieldTypeName);
                    tooltip += formatAttributesTooltip(field.attributes, field.fieldTypeId, fieldTypeName);
                    ImGui::setTooltip(tooltip);
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::renderPropertiesGroup(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "Properties##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        // Create tree node label
        String nodeLabel = std::format("$(symbol-property) Properties ({})", typeInfo.properties.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }

        if (nodeOpen)
        {
            // Show individual properties
            for (auto const& property : typeInfo.properties)
            {
                String propId = property.name + "##prop_" + StringUtilities::toString(depth);
                String typeName = typeRegistry.getTypeNameFromId(property.propertyTypeId);
                String label = std::format("$(symbol-property) {} : {}", property.name, typeName.isEmpty() ? "Unknown" : typeName);
                ImGui::TreeNodeFlags propertyFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(propId, propertyFlags, label);
                if (!typeName.isEmpty())
                {
                    if (ImGui::isItemHovered())
                    {
                        ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                    }

                    if (ImGui::isItemClicked(ImGui::MouseButton::Left))
                    {
                        selectAndScrollToType(property.propertyTypeId);
                    }
                }
                // Show tooltip with property details (unified with tables)
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tooltip = std::format("Property: {}\nType: {}", property.name, typeName.isEmpty() ? "Unknown" : typeName);
                    tooltip += formatAttributesTooltip(property.attributes, property.propertyTypeId, typeName, false);
                    ImGui::setTooltip(tooltip);
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::updateTypeCache() const
    {
        if (!cacheNeedsUpdate)
        {
            return;
        }

        cachedTypes.removeAll();

        typesByModule.removeAll();

        auto allTypes = typeRegistry.getAllTypes();
        cachedTypes.reserve(allTypes.getCount());

        for (auto const& typeDescriptor : allTypes)
        {
            TypeId typeId = typeDescriptor->typeId;
            if (!typeId.isValid())
            {
                continue;
            }

            TypeDisplayInfo info;
            info.typeId = typeId;
            info.typeName = typeDescriptor->name;
            info.fullName = typeDescriptor->qualifiedName;

            // Get module information from ExtensionService
            auto moduleResult = extensionService.getModuleForType(typeId);
            info.moduleName = moduleResult.getValueOr("Builtin");
            info.modulePath = info.moduleName;

            // Apply module filter if set (moduleFilter now contains display name)
            if (!moduleFilter.isEmpty())
            {
                if (info.moduleName != moduleFilter)
                {
                    continue;
                }
            }

            auto storedInfo = typeDescriptor;
            if (storedInfo)
            {
                info.descriptor = storedInfo;
                info.isEnum = storedInfo->hasTraits(TypeTraits::Enum);
                info.isAbstract = storedInfo->hasTraits(TypeTraits::Abstract);
                info.isPolymorphic = storedInfo->hasTraits(TypeTraits::Polymorphic);
                info.typeSize = storedInfo->size;

                // Determine kind: pointer/reference, primitive, enum, class, struct
                if (storedInfo->isPointer())
                {
                    info.kind = "pointer";
                }
                else if (storedInfo->isLValueReference())
                {
                    info.kind = "lvalue-ref";
                }
                else if (storedInfo->isRValueReference())
                {
                    info.kind = "rvalue-ref";
                }
                else if (storedInfo->isFunction())
                {
                    info.kind = "function";
                }
                else if (storedInfo->hasTraits(TypeTraits::Template))
                {
                    info.kind = "template";
                }
                else if (info.isEnum)
                {
                    info.kind = "enum";
                }
                else if (storedInfo->hasTraits(TypeTraits::Primitive))
                {
                    info.kind = "primitive";
                }
                else if (info.isPolymorphic)
                {
                    info.kind = "class";
                }
                else
                {
                    info.kind = "struct";
                }

                // Get derived types
                auto derivedTypes = typeRegistry.getDerivedTypes(typeId);
                for (auto const& derived : derivedTypes)
                {
                    info.derivedTypes.append(derived->typeId);
                }

                // Get base types by finding types that have this type as a derived type
                info.baseTypes = getBaseTypesForType(typeId);
            }

            // Get field and property information
            info.fields = getFieldsForType(info.typeId);
            info.properties = getPropertiesForType(info.typeId);

            cachedTypes.append(std::move(info));
        }

        // Sort types using current sort settings
        const_cast<TypesView*>(this)->sortCachedTypes();

        // Group by module
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            typesByModule[cachedTypes[i].moduleName].append(i);
        }

        cacheNeedsUpdate = false;
        MOSAIC_LOG_DEBUG("TypesView", "Updated type cache: {} types", cachedTypes.getCount());
    }

    String TypesView::getTypeIcon(TypeDisplayInfo const& typeInfo) const
    {
        // Unify with member icons by using the same codicon text mappings
        if (typeInfo.descriptor)
        {
            if (typeInfo.descriptor->isPointer())
                return "$(link)";
            if (typeInfo.descriptor->isLValueReference() || typeInfo.descriptor->isRValueReference())
                return "$(references)";
        }

        if (typeInfo.isEnum)
            return "$(symbol-enum)";
        if (typeInfo.kind == "function")
            return "$(symbol-method-arrow)";
        if (typeInfo.kind == "template")
            return "$(symbol-type-parameter)";
        if (typeInfo.kind == "primitive")
            return "$(symbol-numeric)";
        // Fallback to class/struct distinction
        return typeInfo.isAbstract ? "$(symbol-struct)" : "$(symbol-class)";
    }

    String TypesView::getTypeTooltip(TypeDisplayInfo const& typeInfo) const
    {
        String tooltip = typeInfo.fullName;

        // Add TypeId and Kind
        tooltip += std::format("\nID: {}", formatTypeId(typeInfo.typeId));
        tooltip += std::format("\nKind: {}", typeInfo.kind);

        if (typeInfo.descriptor)
        {
            tooltip += std::format("\nSize: {} bytes", typeInfo.typeSize);

            if (!typeInfo.descriptor->attributes.isEmpty())
            {
                tooltip += "\nMetadata:";
                for (auto const& [key, attr] : typeInfo.descriptor->attributes)
                {
                    tooltip += std::format("\n  {} = {}", key, attr.getValueAsString());
                }
            }
        }

        // Add field information
        if (!typeInfo.fields.isEmpty())
        {
            tooltip += std::format("\nFields ({})", typeInfo.fields.getCount());
        }

        // Add property information
        if (!typeInfo.properties.isEmpty())
        {
            tooltip += std::format("\nProperties ({})", typeInfo.properties.getCount());
        }

        return tooltip;
    }

    bool TypesView::matchesSearchFilter(TypeDisplayInfo const& typeInfo) const
    {
        // Check text search filter
        if (!searchText.isEmpty())
        {
            String searchLower = StringUtilities::toLower(searchText);
            if (!(StringUtilities::containsIgnoreCase(typeInfo.typeName, searchLower) ||
                  StringUtilities::containsIgnoreCase(typeInfo.fullName, searchLower) ||
                  StringUtilities::containsIgnoreCase(typeInfo.moduleName, searchLower)))
            {
                return false;
            }
        }

        // Check trait filters
        if (!traitFilters.isEmpty() && typeInfo.descriptor != nullptr)
        {
            auto const& info = typeInfo;

            // If any trait is enabled in filters and the type has that trait, it should pass
            bool anyTraitEnabled = std::any_of(traitFilters.begin(), traitFilters.end(), [](auto const& pair)
                                               {
                                                   return pair.second;
                                               });

            // If no traits are enabled, filter out everything
            if (!anyTraitEnabled)
            {
                return false;
            }

            // Check if type has any of the enabled traits
            bool hasEnabledTrait = false;

            // Check for "None" trait (types with no special traits)
            if (traitFilters.getCount("None") && traitFilters.getAt("None"))
            {
                // Type matches "None" if it has no special traits (excluding default_constructible as it's common)
                bool hasNoSpecialTraits = !info.isAbstract && !info.isPolymorphic && !info.isEnum;
                if (hasNoSpecialTraits)
                {
                    hasEnabledTrait = true;
                }
            }

            // Check specific traits
            if (traitFilters.getCount("abstract") && traitFilters.getAt("abstract") && info.isAbstract)
                hasEnabledTrait = true;
            if (traitFilters.getCount("polymorphic") && traitFilters.getAt("polymorphic") && info.isPolymorphic)
                hasEnabledTrait = true;
            if (traitFilters.getCount("enum") && traitFilters.getAt("enum") && info.isEnum)
                hasEnabledTrait = true;
            if (traitFilters.getCount("default_constructible") && traitFilters.getAt("default_constructible") && info.isDefaultConstructible)
                hasEnabledTrait = true;

            if (!hasEnabledTrait)
            {
                return false;
            }
        }

        // Check kind filters
        if (!kindFilters.isEmpty())
        {
            // If any kind is enabled in filters and the type has that kind, it should pass
            bool anyKindEnabled = std::any_of(kindFilters.begin(), kindFilters.end(), [](auto const& pair)
                                              {
                                                  return pair.second;
                                              });

            // If no kinds are enabled, filter out everything
            if (!anyKindEnabled)
            {
                return false;
            }

            // Check if type has the enabled kind
            bool hasEnabledKind = false;

            if (kindFilters.getCount(typeInfo.kind) && kindFilters.getAt(typeInfo.kind))
            {
                hasEnabledKind = true;
            }

            if (!hasEnabledKind)
            {
                return false;
            }
        }

        return true;
    }

    String TypesView::formatTypeSize(size_t size) const
    {
        if (size == 0)
        {
            return "Unknown";
        }
        else if (size < 1024)
        {
            return std::format("{} B", size);
        }
        else if (size < 1024 * 1024)
        {
            return std::format("{:.1f} KB", size / 1024.0);
        }
        else
        {
            return std::format("{:.1f} MB", size / (1024.0 * 1024.0));
        }
    }

    String TypesView::formatTypeId(TypeId typeId) const
    {
        return std::format("0x{:08X}", typeId.value);
    }

    String TypesView::getMemberTypeCodicon(TypeId typeId) const
    {
        if (typeRegistry.isEnum(typeId))
        {
            return "$(symbol-enum)";
        }
        String name = typeRegistry.getTypeNameFromId(typeId);
        auto td = typeRegistry.findType(typeId);
        if (td)
        {
            if (td->isPointer())
                return "$(link)";
            if (td->isLValueReference() || td->isRValueReference())
                return "$(references)";
        }

        if (name.isEmpty())
        {
            return "$(question)";
        }

        if (name == "bool")
            return "$(symbol-boolean)";
        if (name == "char" || name == "wchar_t" || name.findFirst("char") != String::InvalidIndex)
            return "$(symbol-text)";
        if (name == "String")
            return "$(symbol-string)";
        if (name == "int" || name == "int32_t" || name == "uint32_t" || name == "int64_t" || name == "uint64_t" || name == "float" || name == "double")
            return "$(symbol-numeric)";
        // std::function and other callable wrappers
        if (name.findFirst("function<") != String::InvalidIndex)
            return "$(symbol-function)";
        return "$(symbol-field)";
    }

    Vector<String> TypesView::getUniqueModules() const
    {
        SortedSet<String> uniqueModules;

        for (auto const& [moduleKey, _] : typesByModule)
        {
            uniqueModules.insert(moduleKey);
        }

        Vector<String> modules;
        modules.reserve(uniqueModules.getCount());

        for (auto const& name : uniqueModules)
        {
            modules.append(name);
        }

        return modules;
    }

    Vector<String> TypesView::getFilteredModules(String const& searchText) const
    {
        auto modules = getUniqueModules();

        if (searchText.isEmpty())
        {
            return modules;
        }

        Vector<String> filtered;
        String searchLower = StringUtilities::toLower(searchText);
        for (auto const& name : modules)
        {
            if (StringUtilities::containsIgnoreCase(name, searchLower))
            {
                filtered.append(name);
            }
        }

        return filtered;
    }

    String TypesView::getModuleIcon(String const& module) const
    {
        if (module == "Builtin")
        {
            return UI::Codicon::Settings;
        }
        else
        {
            return UI::Codicon::Package;
        }
    }

    void TypesView::loadSettings()
    {
        String mode = ExtensionSettings::get<String>("ui/viewMode");
        viewMode = (mode == "flat") ? ViewMode::Flat : ViewMode::Hierarchical;

        showNamespace = ExtensionSettings::get<bool>("ui/showNamespace");
        showTypeInfo = ExtensionSettings::get<bool>("ui/showTypeInfo");
        showMembers = ExtensionSettings::get<bool>("ui/showMembers");
        showInheritedMembers = ExtensionSettings::get<bool>("ui/showInheritedMembers");
        groupByModule = ExtensionSettings::get<bool>("ui/groupByModule");

        cacheNeedsUpdate = true;
        traitCacheDirty = true;
        kindCacheDirty = true;
    }

    void TypesView::saveSettings()
    {
        String mode = (viewMode == ViewMode::Flat) ? "flat" : "hierarchical";
        ExtensionSettings::set("ui/viewMode", mode);
        ExtensionSettings::set("ui/showNamespace", showNamespace);
        ExtensionSettings::set("ui/showTypeInfo", showTypeInfo);
        ExtensionSettings::set("ui/showMembers", showMembers);
        ExtensionSettings::set("ui/showInheritedMembers", showInheritedMembers);
        ExtensionSettings::set("groupByModule", groupByModule);
    }

    void TypesView::refreshFromSettings()
    {
        loadSettings();
    }

    void TypesView::renderViewDropdown()
    {
        bool changed = false;

        if (ImGui::checkbox("Show Namespace", &showNamespace))
        {
            ExtensionSettings::set("ui/showNamespace", showNamespace);
            changed = true;
        }

        if (ImGui::checkbox("Show Type Info", &showTypeInfo))
        {
            ExtensionSettings::set("ui/showTypeInfo", showTypeInfo);
            changed = true;
        }

        if (ImGui::checkbox("Show Members", &showMembers))
        {
            ExtensionSettings::set("ui/showMembers", showMembers);
            changed = true;
        }

        // Only show group by module option in hierarchical mode
        if (viewMode == ViewMode::Hierarchical)
        {
            if (ImGui::checkbox("Group by Module", &groupByModule))
            {
                ExtensionSettings::set("groupByModule", groupByModule);
                changed = true;
            }
        }
        else
        {
            // In flat mode, always disable grouping
            ImGui::beginDisabled();
            bool tempGroupBy = false;
            ImGui::checkbox("Group by Module", &tempGroupBy);
            ImGui::endDisabled();
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Grouping is only available in hierarchical view mode");
            }
        }

        ImGui::beginDisabled(!showMembers);
        if (ImGui::checkbox("Show Inherited Members", &showInheritedMembers))
        {
            ExtensionSettings::set("ui/showInheritedMembers", showInheritedMembers);
            changed = true;
        }
        ImGui::endDisabled();

        if (changed)
        {
            cacheNeedsUpdate = true;
        }
    }

    void TypesView::renderOptionsDropdown()
    {
        if (ImGui::menuItem("$(unfold) Expand All"))
        {
            expandAllNodes();
        }

        if (ImGui::menuItem("$(fold) Collapse All"))
        {
            collapseAllNodes();
        }
    }

    void TypesView::renderTypeDetailsPanel(TypeDisplayInfo const& typeInfo)
    {
        // Header with type name and icon
        String icon = getTypeIcon(typeInfo);
        String displayName = showNamespace ? typeInfo.fullName : typeInfo.typeName;

        ImGui::textFormat("{} {}", icon, displayName);
        ImGui::separator();
        ImGui::beginChild("TypeDetailsScrollable", ImVec2(0, 0), ImGui::ChildFlags::Borders | ImGui::ChildFlags::AutoResizeY);

        // Basic information table
        renderDetailsTable(typeInfo);

        // Enum values table - show for any type that might be an enum
        if (typeInfo.isEnum || (typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty()) || typeInfo.kind == "enum")
        {
            ImGui::spacing();
            renderEnumValuesTable(typeInfo);
        }

        // Inheritance information
        if (!typeInfo.baseTypes.isEmpty() || !typeInfo.derivedTypes.isEmpty())
        {
            ImGui::spacing();
            renderInheritanceTable(typeInfo);
        }

        // Fields table if applicable
        if (!typeInfo.fields.isEmpty())
        {
            ImGui::spacing();
            renderFieldsTable(typeInfo);
        }

        // Properties table if applicable
        if (!typeInfo.properties.isEmpty())
        {
            ImGui::spacing();
            renderPropertiesTable(typeInfo);
        }
        ImGui::endChild();
    }

    void TypesView::renderDetailsTable(TypeDisplayInfo const& typeInfo)
    {
        ImGui::TableFlags flags = ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders;

        if (ImGui::beginTable("TypeDetailsTable", 2, flags))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableHeadersRow();

            // Full name
            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            ImGui::text("Full Name");
            ImGui::tableSetColumnIndex(1);
            ImGui::text(typeInfo.fullName);

            // Module
            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            ImGui::text("Module");
            ImGui::tableSetColumnIndex(1);
            ImGui::text(typeInfo.modulePath);
            if (ImGui::isItemHovered() && !typeInfo.modulePath.isEmpty())
            {
                ImGui::setTooltip(typeInfo.modulePath);
            }

            // TypeId
            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            ImGui::text("ID");
            ImGui::tableSetColumnIndex(1);
            ImGui::text(formatTypeId(typeInfo.typeId));

            // Kind
            ImGui::tableNextRow();
            ImGui::tableSetColumnIndex(0);
            ImGui::text("Kind");
            ImGui::tableSetColumnIndex(1);
            ImGui::text(typeInfo.kind);

            if (typeInfo.descriptor)
            {
                auto const& info = typeInfo;

                // Size
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text("Size");
                ImGui::tableSetColumnIndex(1);
                ImGui::text(formatTypeSize(info.typeSize));

                // Alignment
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text("Alignment");
                ImGui::tableSetColumnIndex(1);
                ImGui::textFormat("{} bytes", typeInfo.descriptor ? typeInfo.descriptor->alignment : 0);

                // Type traits (each on its own row with header)
                Vector<String> traits;
                if (typeInfo.isEnum)
                    traits.append("Enum");
                if (typeInfo.isAbstract)
                    traits.append("Abstract");
                if (typeInfo.isPolymorphic)
                    traits.append("Polymorphic");
                if (typeInfo.isDefaultConstructible)
                    traits.append("Default Constructible");

                if (!traits.isEmpty())
                {
                    // Traits header
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::text("Traits");
                    ImGui::tableSetColumnIndex(1);
                    ImGui::text(""); // Empty for header row

                    // Each trait on its own row with appropriate codicon
                    for (String const& trait : traits)
                    {
                        ImGui::tableNextRow();
                        ImGui::tableSetColumnIndex(0);

                        // Add appropriate codicon based on trait type
                        String icon = "$(symbol-misc)"; // default icon
                        String tooltip = trait;

                        if (trait == "Enum")
                        {
                            icon = "$(symbol-enum)";
                            tooltip = "This type is an enumeration";
                        }
                        else if (trait == "Abstract")
                        {
                            icon = "$(symbol-interface)";
                            tooltip = "This type is abstract and cannot be instantiated";
                        }
                        else if (trait == "Polymorphic")
                        {
                            icon = "$(type-hierarchy)";
                            tooltip = "This type supports polymorphism (virtual functions)";
                        }
                        else if (trait == "Default Constructible")
                        {
                            icon = "$(symbol-constructor)";
                            tooltip = "This type can be constructed without arguments";
                        }

                        ImGui::textFormat("    {} {}", icon, trait);
                        if (ImGui::isItemHovered())
                        {
                            ImGui::setTooltip(tooltip);
                        }

                        ImGui::tableSetColumnIndex(1);
                        ImGui::text(""); // Empty - we already only show traits that are present
                    }
                }

                // Display user-defined attributes if any
                if (typeInfo.descriptor && !typeInfo.descriptor->attributes.isEmpty())
                {
                    // Attributes header
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::text("Attributes");
                    ImGui::tableSetColumnIndex(1);
                    ImGui::text(""); // Empty for header row

                    // Custom attributes with smart codicons
                    for (auto const& [key, value] : typeInfo.descriptor->attributes)
                    {
                        ImGui::tableNextRow();
                        ImGui::tableSetColumnIndex(0);

                        String icon = "$(symbol-misc)";
                        String tooltip = std::format("Attribute: {}", key);

                        // Try to detect value type and assign appropriate icon
                        if (!value.getValue<Ark::String>().isEmpty())
                        {
                            // Check for boolean values
                            if (value.getValue<Ark::String>() == "true" || value.getValue<Ark::String>() == "false")
                            {
                                icon = "$(symbol-boolean)";
                                tooltip += " (boolean value)";
                            }

                            // Check for numeric values (int)
                            else if (auto const& s = value.getValue<Ark::String>(); !s.isEmpty() && s.findFirstNotOf("0123456789-+") == String::InvalidIndex)
                            {
                                icon = "$(symbol-numeric)";
                                tooltip += " (integer value)";
                            }

                            // Check for float values
                            else if (auto const& s = value.getValue<Ark::String>(); !s.isEmpty() && s.findFirstNotOf("0123456789-+.eE") == String::InvalidIndex && s.findFirstOf('.') != String::InvalidIndex)
                            {
                                icon = "$(symbol-operator)";
                                tooltip += " (floating point value)";
                            }
                            // Default to string
                            else
                            {
                                icon = "$(symbol-string)";
                                tooltip += " (string value)";
                            }
                        }

                        ImGui::textFormat("    {} {}", icon, key);
                        if (ImGui::isItemHovered())
                        {
                            ImGui::setTooltip(tooltip);
                        }

                        ImGui::tableSetColumnIndex(1);
                        ImGui::text(value.getValue<Ark::String>());
                    }
                }
            }

            ImGui::endTable();
        }
    }

    void TypesView::renderEnumValuesTable(TypeDisplayInfo const& typeInfo)
    {
        ImGui::text("$(symbol-enum) Enum Values");

        ImGui::TableFlags flags = ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders;

        if (ImGui::beginTable("EnumValuesTable", 2, flags))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableSetupColumn("Value", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::TableSetupScrollFreeze(0, 1); // Freeze header row
            ImGui::tableHeadersRow();

            // Check if we have enum values to display
            if (typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty())
            {
                for (auto const& enumValue : typeInfo.descriptor->enumValues)
                {
                    ImGui::tableNextRow();
                    ImGui::tableSetColumnIndex(0);
                    ImGui::text(enumValue.name);
                    ImGui::tableSetColumnIndex(1);
                    ImGui::textFormat("{}", static_cast<long long>(enumValue.value));
                }
            }
            else
            {
                // Show a message when no enum values are available
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::textColored(ImVec4(0.6f, 0.6f, 0.6f, 1.0f), "No enum values available");
                ImGui::tableSetColumnIndex(1);
                ImGui::text("-");
            }

            ImGui::endTable();
        }
    }

    void TypesView::renderInheritanceTable(TypeDisplayInfo const& typeInfo)
    {
        ImGui::text("$(type-hierarchy) Inheritance Hierarchy");

        ImGui::TableFlags flags = ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders;

        if (ImGui::beginTable("InheritanceTable", 2, flags))
        {
            ImGui::tableSetupColumn("Relationship", ImGui::TableColumnFlags::WidthFixed, 100.0f);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthStretch);
            ImGui::tableHeadersRow();

            // Base types
            for (TypeId baseId : typeInfo.baseTypes)
            {
                String baseName = typeRegistry.getTypeNameFromId(baseId);
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text("Base");
                ImGui::tableSetColumnIndex(1);

                // Make base type clickable for navigation
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getColorU32(ImGui::Color::ButtonHovered));
                if (ImGui::selectable(std::format(
                                          "$(symbol-class) {}", baseName),
                                      false,
                                      ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap))
                {
                    selectAndScrollToType(baseId);
                }
                ImGui::popStyleColor();

                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                    ImGui::setTooltipFormat("Click to navigate to {}", baseName);
                }
            }

            // Derived types
            for (TypeId derivedId : typeInfo.derivedTypes)
            {
                String derivedName = typeRegistry.getTypeNameFromId(derivedId);
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);
                ImGui::text("Derived");
                ImGui::tableSetColumnIndex(1);

                // Make derived type clickable for navigation
                ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getColorU32(ImGui::Color::ButtonHovered));
                if (ImGui::selectable(std::format("$(symbol-class) {}", derivedName), false, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap))
                {
                    selectAndScrollToType(derivedId);
                }
                ImGui::popStyleColor();

                if (ImGui::isItemHovered())
                {
                    ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
                    ImGui::setTooltipFormat("Click to navigate to {}", derivedName);
                }
            }

            ImGui::endTable();
        }
    }

    void TypesView::renderFieldsTable(TypeDisplayInfo const& typeInfo)
    {
        ImGui::text("$(symbol-field) Fields");

        ImGui::TableFlags flags = ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders;

        static String fieldsFilter;
        renderMemberFilter("##FieldsFilter", fieldsFilter, "Filter fields...");

        Vector<MemberRow> rows = buildFieldRows(typeInfo, fieldsFilter);

        // Enable clickable column sorting
        flags |= ImGui::TableFlags::Sortable;

        if (ImGui::beginTable("FieldsTable", showInheritedMembers ? 6 : 5, flags))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthFixed, 120.0f);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            if (showInheritedMembers)
            {
                ImGui::tableSetupColumn("Owner", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            }
            ImGui::tableSetupColumn("Offset", ImGui::TableColumnFlags::WidthFixed | ImGui::TableColumnFlags::DefaultSort, 80.0f);
            ImGui::tableSetupColumn("Size", ImGui::TableColumnFlags::WidthFixed, 60.0f);
            ImGui::tableSetupColumn("Access", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::tableHeadersRow();

            if (ImGuiTableSortSpecs const* sortSpecs = ImGui::TableGetSortSpecs())
            {
                if (sortSpecs->SpecsCount > 0)
                {
                    auto const& spec = sortSpecs->Specs[0];
                    bool const asc = spec.SortDirection == ImGuiSortDirection_Ascending;
                    switch (spec.ColumnIndex)
                    {
                        case 0: // Name
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          if (asc)
                                              return a.displayName < b.displayName;
                                          else
                                              return a.displayName > b.displayName;
                                      });
                            break;
                        case 1: // Type
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          if (asc)
                                              return a.memberTypeName < b.memberTypeName;
                                          else
                                              return a.memberTypeName > b.memberTypeName;
                                      });
                            break;
                        case 2: // Owner or Offset depending on showInheritedMembers
                            if (showInheritedMembers)
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.ownerName < b.ownerName;
                                              else
                                                  return a.ownerName > b.ownerName;
                                          });
                            }
                            else
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.offset < b.offset;
                                              else
                                                  return a.offset > b.offset;
                                          });
                            }
                            break;
                        case 3: // Offset or Size depending on showInheritedMembers
                            if (showInheritedMembers)
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.offset < b.offset;
                                              else
                                                  return a.offset > b.offset;
                                          });
                            }
                            else
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.size < b.size;
                                              else
                                                  return a.size > b.size;
                                          });
                            }
                            break;
                        case 4: // Size or Access depending on showInheritedMembers
                            if (showInheritedMembers)
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.size < b.size;
                                              else
                                                  return a.size > b.size;
                                          });
                            }
                            else
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              auto accessRank = [](MemberRow const& m)
                                              {
                                                  return m.canRead && m.canWrite ? 2 : m.canRead ? 1
                                                                                                 : 0;
                                              };
                                              int ra = accessRank(a), rb = accessRank(b);
                                              if (asc)
                                                  return ra < rb;
                                              else
                                                  return ra > rb;
                                          });
                            }
                            break;
                        case 5: // Access (only when showInheritedMembers)
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          auto accessRank = [](MemberRow const& m)
                                          {
                                              return m.canRead && m.canWrite ? 2 : m.canRead ? 1
                                                                                             : 0;
                                          };
                                          int ra = accessRank(a), rb = accessRank(b);
                                          if (asc)
                                              return ra < rb;
                                          else
                                              return ra > rb;
                                      });
                            break;
                    }
                }
            }

            for (size_t i = 0; i < rows.getCount(); ++i)
            {
                auto const& field = rows[i];
                ImGui::tableNextRow();
                ImGui::pushID(static_cast<int>(i));

                ImGui::tableSetColumnIndex(0);
                ImGui::textFormat("{} {}", field.icon, field.displayName);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tip = std::format("Field: {}", field.displayName);
                    tip += formatAttributesTooltip(field.attributes, field.memberTypeId, field.memberTypeName.isEmpty() ? field.memberTypePrettyName : field.memberTypeName);
                    ImGui::setTooltip(tip);
                }

                ImGui::tableSetColumnIndex(1);
                // Use prettified fallback if unknown (carry from field attribute)
                renderTypeNameCell(field.memberTypeId, field.memberTypePrettyName, i);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tip = std::format("Type: {}", field.memberTypeName.isEmpty() ? field.memberTypePrettyName : field.memberTypeName);
                    tip += formatAttributesTooltip(field.attributes, field.memberTypeId, field.memberTypeName.isEmpty() ? field.memberTypePrettyName : field.memberTypeName);
                    ImGui::setTooltip(tip);
                }

                int col = 2;
                if (showInheritedMembers)
                {
                    ImGui::tableSetColumnIndex(col++);
                    ImGui::text(field.ownerName.isEmpty() ? "(unknown)" : field.ownerName);
                }

                ImGui::tableSetColumnIndex(col++);
                ImGui::textFormat("{}", static_cast<long long>(field.offset));

                ImGui::tableSetColumnIndex(col++);
                ImGui::textFormat("{}", static_cast<long long>(field.size));

                ImGui::tableSetColumnIndex(col++);
                ImGui::text(getAccessString(field.canRead, field.canWrite));
                ImGui::popID();
            }

            ImGui::endTable();
        }
    }

    void TypesView::renderPropertiesTable(TypeDisplayInfo const& typeInfo)
    {
        ImGui::text("$(symbol-property) Properties");

        ImGui::TableFlags flags = ImGui::TableFlags::RowBg | ImGui::TableFlags::Borders;

        static String propertiesFilter;
        renderMemberFilter("##PropertiesFilter", propertiesFilter, "Filter properties...");

        Vector<MemberRow> rows = buildPropertyRows(typeInfo, propertiesFilter);
        flags |= ImGui::TableFlags::Sortable;

        if (ImGui::beginTable("PropertiesTable", showInheritedMembers ? 4 : 3, flags))
        {
            ImGui::tableSetupColumn("Name", ImGui::TableColumnFlags::WidthFixed | ImGui::TableColumnFlags::DefaultSort, 120.0f);
            ImGui::tableSetupColumn("Type", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            if (showInheritedMembers)
            {
                ImGui::tableSetupColumn("Owner", ImGui::TableColumnFlags::WidthFixed, 140.0f);
            }
            ImGui::tableSetupColumn("Access", ImGui::TableColumnFlags::WidthFixed, 80.0f);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::tableHeadersRow();

            if (ImGuiTableSortSpecs const* sortSpecs = ImGui::TableGetSortSpecs())
            {
                if (sortSpecs->SpecsCount > 0)
                {
                    auto const& spec = sortSpecs->Specs[0];
                    bool const asc = spec.SortDirection == ImGuiSortDirection_Ascending;
                    switch (spec.ColumnIndex)
                    {
                        case 0: // Name
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          if (asc)
                                              return a.displayName < b.displayName;
                                          else
                                              return a.displayName > b.displayName;
                                      });
                            break;
                        case 1: // Type
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          if (asc)
                                              return a.memberTypeName < b.memberTypeName;
                                          else
                                              return a.memberTypeName > b.memberTypeName;
                                      });
                            break;
                        case 2: // Owner or Access depending on showInheritedMembers
                            if (showInheritedMembers)
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              if (asc)
                                                  return a.ownerName < b.ownerName;
                                              else
                                                  return a.ownerName > b.ownerName;
                                          });
                            }
                            else
                            {
                                std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                          {
                                              auto accessRank = [](MemberRow const& m)
                                              {
                                                  return m.canRead && m.canWrite ? 2 : m.canRead ? 1
                                                                                                 : 0;
                                              };
                                              int ra = accessRank(a), rb = accessRank(b);
                                              if (asc)
                                                  return ra < rb;
                                              else
                                                  return ra > rb;
                                          });
                            }
                            break;
                        case 3: // Access (only when showInheritedMembers)
                            std::sort(rows.begin(), rows.end(), [asc](MemberRow const& a, MemberRow const& b)
                                      {
                                          auto accessRank = [](MemberRow const& m)
                                          {
                                              return m.canRead && m.canWrite ? 2 : m.canRead ? 1
                                                                                             : 0;
                                          };
                                          int ra = accessRank(a), rb = accessRank(b);
                                          if (asc)
                                              return ra < rb;
                                          else
                                              return ra > rb;
                                      });
                            break;
                    }
                }
            }

            for (size_t i = 0; i < rows.getCount(); ++i)
            {
                auto const& row = rows[i];
                ImGui::tableNextRow();
                ImGui::pushID(static_cast<int>(i));

                ImGui::tableSetColumnIndex(0);
                ImGui::textFormat("{} {}", row.icon, row.displayName);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tip = std::format("Property: {}", row.displayName);

                    if (!row.attributes.isEmpty())
                    {
                        tip += "\nAttributes:";
                        for (auto const& [k, a] : row.attributes)
                        {
                            String val = a.hasType<Ark::String>() ? std::format("\"{}\"", a.getValue<Ark::String>()) : a.getValueAsString();
                            tip += std::format("\n  {} = {}", k, val);
                        }
                    }
                    ImGui::setTooltip(tip);
                }

                ImGui::tableSetColumnIndex(1);
                renderTypeNameCell(row.memberTypeId, row.memberTypePrettyName, i);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tip = std::format("Type: {}", row.memberTypeName.isEmpty() ? row.memberTypePrettyName : row.memberTypeName);

                    if (!row.attributes.isEmpty())
                    {
                        tip += "\nAttributes:";
                        for (auto const& [k, a] : row.attributes)
                        {
                            String val = a.hasType<Ark::String>() ? std::format("\"{}\"", a.getValue<Ark::String>()) : a.getValueAsString();
                            tip += std::format("\n  {} = {}", k, val);
                        }
                    }
                    ImGui::setTooltip(tip);
                }

                int colIndex = 2;
                if (showInheritedMembers)
                {
                    ImGui::tableSetColumnIndex(colIndex++);
                    ImGui::text(row.ownerName.isEmpty() ? "(unknown)" : row.ownerName);
                }

                ImGui::tableSetColumnIndex(colIndex);
                ImGui::text(getAccessString(row.canRead, row.canWrite));

                ImGui::popID();
            }

            ImGui::endTable();
        }
    }

    bool TypesView::renderMemberFilter(char const* id, String& filterText, char const* placeholder)
    {
        float width = 220.0f;
        ImGui::setNextItemWidth(width);
        return searchBox.render(id, filterText, placeholder, width);
    }

    Vector<TypesView::MemberRow> TypesView::buildFieldRows(TypeDisplayInfo const& typeInfo, String const& filter) const
    {
        Vector<MemberRow> out;
        out.reserve(typeInfo.fields.getCount());
        for (auto const& f : typeInfo.fields)
        {
            if (!filter.isEmpty() && !StringUtilities::containsIgnoreCase(f.name, filter))
                continue;
            MemberRow row;
            row.kind = MemberKind::Field;
            row.displayName = getDisplayNameOrFallback(f.attributes, f.name);
            row.memberTypeId = f.fieldTypeId;
            row.memberTypeName = typeRegistry.getTypeNameFromId(f.fieldTypeId);
            // Derive prettified name directly; fall back to registry-provided name if needed
            if (row.memberTypeName.isEmpty())
            {
                row.memberTypePrettyName = Mosaic::getPrettyTypeNameString<void>(); // placeholder, will be replaced below
            }
            {
                // Prefer prettified qualified name for display
                row.memberTypePrettyName = row.memberTypeName.isEmpty() ? typeRegistry.getTypeNameFromId(f.fieldTypeId) : row.memberTypeName;
            }
            row.ownerTypeId = f.ownerTypeId;
            row.ownerName = typeRegistry.getTypeNameFromId(f.ownerTypeId);
            row.offset = f.offset;
            row.size = f.size;
            row.canRead = f.canRead();
            row.canWrite = f.canWrite();
            row.icon = getMemberTypeCodicon(f.fieldTypeId);
            row.attributes = f.attributes;
            out.append(std::move(row));
        }
        return out;
    }

    Vector<TypesView::MemberRow> TypesView::buildPropertyRows(TypeDisplayInfo const& typeInfo, String const& filter) const
    {
        Vector<MemberRow> out;
        out.reserve(typeInfo.properties.getCount());
        for (auto const& p : typeInfo.properties)
        {
            if (!filter.isEmpty() && !StringUtilities::containsIgnoreCase(p.name, filter))
                continue;
            MemberRow row;
            row.kind = MemberKind::Property;
            row.displayName = getDisplayNameOrFallback(p.attributes, p.name);
            row.memberTypeId = p.propertyTypeId;
            row.memberTypeName = typeRegistry.getTypeNameFromId(p.propertyTypeId);
            // Derive prettified name directly; fall back to registry-provided name if needed
            if (row.memberTypeName.isEmpty())
            {
                row.memberTypePrettyName = Mosaic::getPrettyTypeNameString<void>(); // placeholder, will be replaced below
            }
            {
                // Prefer prettified qualified name for display
                row.memberTypePrettyName = row.memberTypeName.isEmpty() ? typeRegistry.getTypeNameFromId(p.propertyTypeId) : row.memberTypeName;
            }
            row.ownerTypeId = p.ownerTypeId;
            row.ownerName = typeRegistry.getTypeNameFromId(p.ownerTypeId);
            row.canRead = p.canRead();
            row.canWrite = p.canWrite();
            row.icon = getMemberTypeCodicon(p.propertyTypeId);
            row.attributes = p.attributes;
            out.append(std::move(row));
        }
        return out;
    }

    void TypesView::sortCachedTypes()
    {
        std::sort(cachedTypes.begin(), cachedTypes.end(), [this](TypeDisplayInfo const& a, TypeDisplayInfo const& b)
                  {
                      int comparison = 0;

                      switch (sortColumn)
                      {
                          case SortColumn::Name:
                              comparison = static_cast<int>(a.typeName.compare(b.typeName));
                              break;
                          case SortColumn::Module:
                              comparison = static_cast<int>(a.modulePath.compare(b.modulePath));
                              break;
                          case SortColumn::TypeId:
                              comparison = (a.typeId.value < b.typeId.value) ? -1 : (a.typeId.value > b.typeId.value) ? 1
                                                                                                                      : 0;
                              break;
                          case SortColumn::Kind:
                              comparison = static_cast<int>(a.kind.compare(b.kind));
                              break;
                          case SortColumn::Info:
                          {
                              // Sort by type info (enum, abstract, etc.)
                              String aInfo = a.isEnum ? "Enum" : (a.isAbstract ? "Abstract" : "Class");
                              String bInfo = b.isEnum ? "Enum" : (b.isAbstract ? "Abstract" : "Class");
                              comparison = static_cast<int>(aInfo.compare(bInfo));
                          }
                          break;
                          case SortColumn::Size:
                              comparison = (a.typeSize < b.typeSize) ? -1 : (a.typeSize > b.typeSize) ? 1
                                                                                                      : 0;
                              break;
                      }

                      return sortAscending ? (comparison < 0) : (comparison > 0);
                  });
    }

    void TypesView::selectType(int typeIndex)
    {
        if (typeIndex != selectedTypeIndex)
        {
            selectedTypeIndex = typeIndex;
            MOSAIC_LOG_DEBUG("TypesView", "Selected type index: {}", typeIndex);
        }
    }

    void TypesView::navigateToType(TypeId typeId)
    {
        selectAndScrollToType(typeId);
    }

    Vector<TypeId> TypesView::getBaseTypesForType(TypeId targetTypeId) const
    {
        Vector<TypeId> baseTypes;

        // Go through all registered types and check if they have targetTypeId as a derived type
        auto allTypes = typeRegistry.getAllTypes();

        for (auto const& typeDescriptor : allTypes)
        {
            TypeId typeId = typeDescriptor->typeId;
            if (!typeId.isValid() || typeId == targetTypeId)
            {
                continue;
            }

            // Check if this type has our target type as a derived type
            auto derivedTypes = typeRegistry.getDerivedTypes(typeId);

            for (auto const& derived : derivedTypes)
            {
                TypeId derivedId = derived->typeId;
                if (derivedId == targetTypeId)
                {
                    baseTypes.append(typeId);
                    break;
                }
            }
        }

        return baseTypes;
    }

    void TypesView::updateTraitCache() const
    {
        // Collect all unique traits from all types
        SortedSet<String> uniqueTraits;

        for (auto const& typeInfo : cachedTypes)
        {
            if (typeInfo.descriptor)
            {
                if (typeInfo.isAbstract)
                    uniqueTraits.insert("abstract");
                if (typeInfo.isPolymorphic)
                    uniqueTraits.insert("polymorphic");
                if (typeInfo.isEnum)
                    uniqueTraits.insert("enum");
                if (typeInfo.isDefaultConstructible)
                    uniqueTraits.insert("default_constructible");
            }
        }

        allTraits.removeAll();

        // Add "None" as the first entry for types with no special traits
        allTraits.append("None");

        // Add other traits alphabetically
        Vector<String> sortedTraits(uniqueTraits.begin(), uniqueTraits.end());
        std::sort(sortedTraits.begin(), sortedTraits.end());
        allTraits.insert(allTraits.end(), sortedTraits.begin(), sortedTraits.end());

        // Add new traits to filter map (default enabled)
        for (auto const& trait : allTraits)
        {
            if (traitFilters.find(trait) == traitFilters.end())
            {
                traitFilters[trait] = true;
            }
        }

        // Remove traits that no longer exist
        auto iter = traitFilters.begin();
        while (iter != traitFilters.end())
        {
            if (std::find(allTraits.begin(), allTraits.end(), iter->first) == allTraits.end())
            {
                iter = traitFilters.remove(iter);
            }
            else
            {
                ++iter;
            }
        }

        traitCacheDirty = false;
    }

    void TypesView::updateKindCache() const
    {
        // Collect all unique kinds from all types
        SortedSet<String> uniqueKinds;

        for (auto const& typeInfo : cachedTypes)
        {
            if (!typeInfo.kind.isEmpty())
            {
                uniqueKinds.insert(typeInfo.kind);
            }
        }

        allKinds.removeAll();
        allKinds.replaceAll(uniqueKinds.begin(), uniqueKinds.end());

        // Sort kinds alphabetically
        std::sort(allKinds.begin(), allKinds.end());

        // Add new kinds to filter map (default enabled)
        for (auto const& kind : allKinds)
        {
            if (kindFilters.find(kind) == kindFilters.end())
            {
                kindFilters[kind] = true;
            }
        }

        // Remove kinds that no longer exist
        auto it = kindFilters.begin();
        while (it != kindFilters.end())
        {
            if (std::find(allKinds.begin(), allKinds.end(), it->first) == allKinds.end())
            {
                it = kindFilters.remove(it);
            }
            else
            {
                ++it;
            }
        }

        kindCacheDirty = false;
    }

    Vector<FieldDescriptor> TypesView::getFieldsForType(TypeId typeId) const
    {
        if (!typeId.isValid())
        {
            return {};
        }

        if (!showInheritedMembers)
        {
            auto td = typeRegistry.findType(typeId);
            return td ? td->getAllFields() : Vector<FieldDescriptor>{};
        }

        Vector<FieldDescriptor> result;
        TypeId current = typeId;
        while (current.isValid())
        {
            auto td = typeRegistry.findType(current);
            if (!td)
                break;
            auto const& fs = td->getAllFields();
            result.insert(result.end(), fs.begin(), fs.end());
            current = td->baseTypeId;
        }
        return result;
    }

    Vector<PropertyDescriptor> TypesView::getPropertiesForType(TypeId typeId) const
    {
        Vector<PropertyDescriptor> result;
        if (!typeId.isValid())
        {
            return result;
        }

        if (!showInheritedMembers)
        {
            auto td = typeRegistry.findType(typeId);
            if (td)
            {
                auto const& props = td->getAllProperties();
                result.insert(result.end(), props.begin(), props.end());
            }

            return result;
        }

        // Walk the inheritance chain: own properties first, then base types
        TypeId currentId = typeId;
        while (currentId.isValid())
        {
            auto td = typeRegistry.findType(currentId);
            if (!td)
            {
                break;
            }

            auto const& props = td->getAllProperties();
            result.insert(result.end(), props.begin(), props.end());

            // Move to base type if any
            currentId = td->baseTypeId;
        }

        return result;
    }

    void TypesView::renderTypeTreeWithColumns(String const& moduleName, Vector<size_t> const& typeIndices)
    {
        // Module header row
        String moduleIcon = "$(file-directory)";
        String modulePath = moduleName;
        String nodeId = moduleName + "##module";

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Module tree node
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;
        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        String moduleLabel = std::format("{} {} ({})", moduleIcon, moduleName, typeIndices.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, moduleLabel);

        // Show tooltip with module details
        if (ImGui::isItemHovered())
        {
            String tooltip = std::format("Module: {}", moduleName);
            if (!modulePath.isEmpty())
            {
                tooltip += std::format("\nFile: {}", modulePath);
            }
            tooltip += std::format("\nTypes: {}", typeIndices.getCount());
            ImGui::setTooltip(tooltip);
        }

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show module info in other columns
            ImGui::tableSetColumnIndex(1);
            ImGui::text("-"); // Module doesn't have a module parent

            ImGui::tableSetColumnIndex(2);
            ImGui::text("-"); // Module doesn't have a TypeId

            ImGui::tableSetColumnIndex(3);
            ImGui::text("Module"); // Kind

            if (showTypeInfo)
            {
                ImGui::tableSetColumnIndex(4);
                ImGui::text("-"); // Traits

                ImGui::tableSetColumnIndex(5);
                ImGui::text("-"); // Size
            }

            // Render child types
            for (size_t index : typeIndices)
            {
                if (index < cachedTypes.getCount())
                {
                    renderTypeNodeWithColumns(cachedTypes[index], 1);
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }

            // Still show module info in other columns even when collapsed
            ImGui::tableSetColumnIndex(1);
            ImGui::text("-");

            ImGui::tableSetColumnIndex(2);
            ImGui::text("-");

            ImGui::tableSetColumnIndex(3);
            ImGui::text("Module");

            if (showTypeInfo)
            {
                ImGui::tableSetColumnIndex(4);
                ImGui::text("-");

                ImGui::tableSetColumnIndex(5);
                ImGui::text("-");
            }
        }
    }

    void TypesView::renderTypeNodeWithColumns(TypeDisplayInfo const& typeInfo, int depth)
    {
        String icon = getTypeIcon(typeInfo);
        String displayName = showNamespace ? typeInfo.fullName : typeInfo.typeName;
        String nodeId = typeInfo.fullName + "##" + StringUtilities::toString(depth);

        bool hasChildren = showMembers && (!typeInfo.baseTypes.isEmpty() ||
                                           !typeInfo.derivedTypes.isEmpty() ||
                                           (typeInfo.isEnum && typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty()) ||
                                           !typeInfo.fields.isEmpty() ||
                                           !typeInfo.properties.isEmpty());

        // Find the index of this type in cachedTypes for selection
        int typeIndex = -1;
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            if (cachedTypes[i].typeId == typeInfo.typeId)
            {
                typeIndex = static_cast<int>(i);
                break;
            }
        }

        bool isSelected = (typeIndex == selectedTypeIndex);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;

        if (isSelected)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Selected;
        }

        if (isExpanded)
        {
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;
        }

        if (!hasChildren)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen;
        }
        // Render tree node with proper ImGui tree functionality
        String nodeLabel = std::format("{} {}", icon, displayName);
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Handle selection on click (both left and right)
        if ((ImGui::isItemClicked(ImGui::MouseButton::Left) || ImGui::isItemClicked(ImGui::MouseButton::Right)) && typeIndex != -1)
        {
            selectType(typeIndex);
        }

        // Handle double-click navigation
        if (ImGui::isItemHovered() && ImGui::isMouseDoubleClicked(ImGui::MouseButton::Left) && typeIndex != -1)
        {
            navigateToType(typeInfo.typeId);
        }

        // Scroll to selected if requested
        if (shouldScrollToSelected && isSelected)
        {
            ImGui::SetScrollHereY(0.5f);
            shouldScrollToSelected = false;
        }

        // Scroll to selected if requested
        if (shouldScrollToSelected && isSelected)
        {
            ImGui::SetScrollHereY(0.5f);
            shouldScrollToSelected = false;
        }

        // Show tooltip
        if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
        {
            ImGui::setTooltip(getTypeTooltip(typeInfo));
        }

        // Context menu for this type
        if (ImGui::beginPopupContextItem(std::format("TreeTypeContextMenu_{}", typeIndex)))
        {
            contextMenuType = &typeInfo;
            renderContextMenu();
            ImGui::endPopup();
        }

        // Show type data in other columns
        ImGui::tableSetColumnIndex(1);
        ImGui::text(typeInfo.modulePath);
        if (ImGui::isItemHovered() && !typeInfo.modulePath.isEmpty())
        {
            ImGui::setTooltip(typeInfo.modulePath);
        }

        ImGui::tableSetColumnIndex(2);
        ImGui::text(formatTypeId(typeInfo.typeId));

        ImGui::tableSetColumnIndex(3);
        ImGui::text(typeInfo.kind);

        if (showTypeInfo)
        {
            ImGui::tableSetColumnIndex(4);
            // Show traits
            Vector<String> traits;
            if (typeInfo.isEnum)
                traits.append("Enum");
            if (typeInfo.isAbstract)
                traits.append("Abstract");
            if (typeInfo.isPolymorphic)
                traits.append("Polymorphic");
            if (typeInfo.descriptor && typeInfo.descriptor->constructor != nullptr)
                traits.append("DefaultConstructible");

            String traitsText;

            for (size_t i = 0; i < traits.getCount(); ++i)
            {
                if (i > 0)
                    traitsText += ", ";
                traitsText += traits[i];
            }
            ImGui::text(traitsText);

            ImGui::tableSetColumnIndex(5);
            ImGui::text(formatTypeSize(typeInfo.typeSize));
        }

        // Update expansion state and show children
        if (nodeOpen && hasChildren)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show base types if any
            if (!typeInfo.baseTypes.isEmpty())
            {
                renderTypeRelationshipGroupWithColumns("Base Types", typeInfo.baseTypes, "$(symbol-class)", depth + 1);
            }

            // Show derived types if any
            if (!typeInfo.derivedTypes.isEmpty())
            {
                renderTypeRelationshipGroupWithColumns("Derived Types", typeInfo.derivedTypes, "$(symbol-class)", depth + 1);
            }

            // Show enum values if it's an enum
            if (typeInfo.isEnum && typeInfo.descriptor && !typeInfo.descriptor->enumValues.isEmpty())
            {
                renderEnumValuesGroupWithColumns(typeInfo, depth + 1);
            }

            // Show fields if any
            if (!typeInfo.fields.isEmpty())
            {
                renderFieldsGroupWithColumns(typeInfo, depth + 1);
            }

            // Show properties if any
            if (!typeInfo.properties.isEmpty())
            {
                renderPropertiesGroupWithColumns(typeInfo, depth + 1);
            }

            ImGui::TreePop();
        }
        else if (hasChildren)
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::renderTypeRelationshipGroupWithColumns(String const& title, Vector<TypeId> const& typeIds, String const& icon, int depth)
    {
        String nodeId = title + "##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;
        if (isExpanded)
        {
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;
        }

        // Create tree node label
        String nodeLabel = std::format("{} {} ({})", icon, title, typeIds.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Show group info in other columns
        ImGui::tableSetColumnIndex(1);
        ImGui::text("-");

        ImGui::tableSetColumnIndex(2);
        ImGui::text("-");

        ImGui::tableSetColumnIndex(3);
        ImGui::text("Group");

        if (showTypeInfo)
        {
            ImGui::tableSetColumnIndex(4);
            ImGui::text("-");

            ImGui::tableSetColumnIndex(5);
            ImGui::text("-");
        }

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show individual types
            for (TypeId relatedId : typeIds)
            {
                String relatedName = typeRegistry.getTypeNameFromId(relatedId);
                if (!relatedName.isEmpty())
                {
                    // Find the type info for this related type
                    auto it = std::find_if(cachedTypes.begin(), cachedTypes.end(), [relatedId](TypeDisplayInfo const& info)
                                           {
                                               return info.typeId == relatedId;
                                           });

                    if (it != cachedTypes.end())
                    {
                        renderTypeNodeWithColumns(*it, depth + 1);
                    }
                    else
                    {
                        // If not in cache, show basic info
                        ImGui::tableNextRow();
                        ImGui::tableSetColumnIndex(0);

                        String relatedNodeId = relatedName + "##related_" + StringUtilities::toString(depth);
                        ImGui::TreeNodeFlags leafFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                        String leafLabel = std::format("$(symbol-class) {}", relatedName);
                        ImGui::treeNodeEx(relatedNodeId, leafFlags, leafLabel);

                        ImGui::tableSetColumnIndex(1);
                        ImGui::text("Unknown");

                        ImGui::tableSetColumnIndex(2);
                        ImGui::text(formatTypeId(relatedId));

                        ImGui::tableSetColumnIndex(3);
                        ImGui::text("Unknown");

                        if (showTypeInfo)
                        {
                            ImGui::tableSetColumnIndex(4);
                            ImGui::text("-");

                            ImGui::tableSetColumnIndex(5);
                            ImGui::text("-");
                        }
                    }
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::renderEnumValuesGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "EnumValues##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;
        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        // Create tree node label
        String nodeLabel = std::format("$(symbol-enum) Enum Values ({})", typeInfo.descriptor->enumValues.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Show group info in other columns
        ImGui::tableSetColumnIndex(1);
        ImGui::text("-");

        ImGui::tableSetColumnIndex(2);
        ImGui::text("-");

        ImGui::tableSetColumnIndex(3);
        ImGui::text("Values");

        if (showTypeInfo)
        {
            ImGui::tableSetColumnIndex(4);
            ImGui::text("-");

            ImGui::tableSetColumnIndex(5);
            ImGui::text("-");
        }

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show individual enum values
            for (auto const& enumValue : typeInfo.descriptor->enumValues)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);

                String enumId = enumValue.name + "##enum_" + StringUtilities::toString(depth);
                String enumLabel = std::format("$(symbol-enum-member) {} = {}", enumValue.name, enumValue.value);

                ImGui::TreeNodeFlags enumFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(enumId, enumFlags, enumLabel);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tip = std::format("{} = {}", enumValue.name, static_cast<long long>(enumValue.value));

                    if (!enumValue.attributes.isEmpty())
                    {
                        tip += "\nAttributes:";
                        for (auto const& [k, a] : enumValue.attributes)
                        {
                            tip += std::format("\n  {} = {}", k, a.getValueAsString());
                        }
                    }
                    ImGui::setTooltip(tip);
                }

                ImGui::tableSetColumnIndex(1);
                ImGui::text("-");

                ImGui::tableSetColumnIndex(2);
                ImGui::text(StringUtilities::toString(enumValue.value));

                ImGui::tableSetColumnIndex(3);
                ImGui::text("Value");

                if (showTypeInfo)
                {
                    ImGui::tableSetColumnIndex(4);
                    ImGui::text("-");

                    ImGui::tableSetColumnIndex(5);
                    ImGui::text("-");
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::renderFieldsGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "Fields##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;
        if (isExpanded)
        {
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;
        }

        // Create tree node label
        String nodeLabel = std::format("$(symbol-field) Fields ({})", typeInfo.fields.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Clear extra columns for group header row to avoid shifting
        for (int col = 1; col <= (showTypeInfo ? 5 : 3); ++col)
        {
            ImGui::tableSetColumnIndex(col);
            ImGui::text("");
        }

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show individual fields
            for (auto const& field : typeInfo.fields)
            {
                ImGui::tableNextRow();
                ImGui::tableSetColumnIndex(0);

                String fieldId = field.name + "##field_" + StringUtilities::toString(depth);
                String fieldTypeName = typeRegistry.getTypeNameFromId(field.fieldTypeId);
                String fieldLabel = std::format("$(symbol-field) {} : {}", field.name, fieldTypeName.isEmpty() ? "Unknown" : fieldTypeName);

                ImGui::TreeNodeFlags fieldFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(fieldId, fieldFlags, fieldLabel);

                // Show tooltip with field details and all attributes (use unified formatter)
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tooltip = std::format("Field: {}\nType: {}", field.name, fieldTypeName.isEmpty() ? "Unknown" : fieldTypeName);
                    tooltip += std::format("\nAccess: {}",
                                           field.canRead() && field.canWrite() ? "ReadWrite" : field.canRead() ? "ReadOnly"
                                                                                                               : "WriteOnly");
                    tooltip += formatAttributesTooltip(field.attributes, field.fieldTypeId, fieldTypeName);
                    ImGui::setTooltip(tooltip);
                }

                // Do not populate other columns for leaf rows to keep a single-line leaf display
                for (int col = 1; col <= (showTypeInfo ? 5 : 3); ++col)
                {
                    ImGui::tableSetColumnIndex(col);
                    ImGui::text("");
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::renderPropertiesGroupWithColumns(TypeDisplayInfo const& typeInfo, int depth)
    {
        String nodeId = "Properties##" + StringUtilities::toString(depth);
        bool isExpanded = expandedNodes.getCount(nodeId) > 0;

        ImGui::tableNextRow();
        ImGui::tableSetColumnIndex(0);

        // Setup tree node flags
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::SpanFullWidth;
        if (isExpanded)
            nodeFlags |= ImGui::TreeNodeFlags::DefaultOpen;

        // Create tree node label
        String nodeLabel = std::format("$(symbol-property) Properties ({})", typeInfo.properties.getCount());
        bool nodeOpen = ImGui::treeNodeEx(nodeId, nodeFlags, nodeLabel);

        // Clear extra columns for group header row
        for (int col = 1; col <= (showTypeInfo ? 5 : 3); ++col)
        {
            ImGui::tableSetColumnIndex(col);
            ImGui::text("");
        }

        // Update expansion state
        if (nodeOpen)
        {
            if (!isExpanded)
            {
                expandedNodes.insert(nodeId);
            }

            // Show individual properties
            for (auto const& property : typeInfo.properties)
            {
                String propId = property.name + "##prop_" + StringUtilities::toString(depth);
                String typeName = typeRegistry.getTypeNameFromId(property.propertyTypeId);
                String label = std::format("$(symbol-property) {} : {}", property.name, typeName.isEmpty() ? "Unknown" : typeName);
                ImGui::TreeNodeFlags propertyFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth;
                ImGui::treeNodeEx(propId, propertyFlags, label);
                if (ImGui::isItemHovered(ImGui::HoveredFlags::DelayShort))
                {
                    String tooltip = std::format("Property: {}\nType: {}", property.name, typeName.isEmpty() ? "Unknown" : typeName);

                    if (!property.attributes.isEmpty())
                    {
                        tooltip += "\nAttributes:";
                        for (auto const& [k, a] : property.attributes)
                        {
                            tooltip += std::format("\n  {} = {}", k, a.getValueAsString());
                        }
                    }
                    ImGui::setTooltip(tooltip);
                }
                // Clear other columns for leaf rows
                for (int col = 1; col <= (showTypeInfo ? 5 : 3); ++col)
                {
                    ImGui::tableSetColumnIndex(col);
                    ImGui::text("");
                }
            }

            ImGui::TreePop();
        }
        else
        {
            if (isExpanded)
            {
                expandedNodes.remove(nodeId);
            }
        }
    }

    void TypesView::expandAllNodes()
    {
        // Add all possible node IDs to the expanded set
        for (auto const& [moduleName, typeIndices] : typesByModule)
        {
            for (int depth = 0; depth < 5; ++depth) // Reasonable depth limit
            {
                String nodeId = moduleName + "##" + StringUtilities::toString(depth);
                expandedNodes.insert(nodeId);
            }
        }

        // Add type-specific nodes if needed (for member expansion, etc.)
        for (auto const& typeInfo : cachedTypes)
        {
            String nodeId = typeInfo.typeName + "_members";
            expandedNodes.insert(nodeId);
        }
    }

    void TypesView::collapseAllNodes()
    {
        expandedNodes.removeAll();
    }

    void TypesView::handleColumnHeaderClick(SortColumn column)
    {
        if (sortColumn == column)
        {
            // Same column clicked - toggle sort direction
            sortAscending = !sortAscending;
        }
        else
        {
            // Different column clicked - set new column and default to ascending
            sortColumn = column;
            sortAscending = true;
        }

        // Resort the cached types
        sortCachedTypes();
    }

    void TypesView::selectAndScrollToType(TypeId typeId)
    {
        // Find the type in cached types and select it
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            if (cachedTypes[i].typeId == typeId)
            {
                selectedTypeIndex = static_cast<int>(i);
                shouldScrollToSelected = true;

                // If in hierarchical view, make sure parent modules are expanded
                if (viewMode == ViewMode::Hierarchical && groupByModule)
                {
                    String moduleNodeId = cachedTypes[i].moduleName + "##module";
                    expandedNodes.insert(moduleNodeId);
                }

                return;
            }
        }
    }

    void TypesView::showFindByIdDialog()
    {
        // Check if clipboard contains a valid TypeId and use it as initial value
        String initialValue;
        String clipboardText = systemService.getClipboardText();
        if (!clipboardText.isEmpty())
        {
            String clipboardStr(clipboardText);
            if (isValidTypeId(clipboardStr))
            {
                initialValue = clipboardStr;
            }
        }

        UI::InputBoxOptions options = {
            .title = "Find Type By ID",
            .prompt = "Enter TypeId (decimal or hexadecimal):",
            .placeHolder = "e.g. 123456 or 0x1E240",
            .value = initialValue,
            .modal = true,
        };

        activeInputBox = windowService.showInputBox(options);
        activeInputBox->onResolve(
            [this](String const& result)
            {
                if (!result.isEmpty())
                {
                    MOSAIC_LOG_INFO("TypesView", "Find dialog result: '{}'", result);

                    if (findAndSelectTypeById(result))
                    {
                        MOSAIC_LOG_INFO("TypesView", "Type found and selected!");
                    }
                    else
                    {
                        MOSAIC_LOG_INFO("TypesView", "Type not found");
                        notificationService.showTemporaryInfo(std::format("Type with ID '{}' not found", result));
                    }
                }

                if (activeInputBox)
                {
                    activeInputBox->onResolve(std::function<void(String const&)>{});
                    activeInputBox->onReject(std::function<void()>{});
                    activeInputBox.reset();
                }
            });
        activeInputBox->onReject(
            [this]()
            {
                if (activeInputBox)
                {
                    activeInputBox->onResolve(std::function<void(String const&)>{});
                    activeInputBox->onReject(std::function<void()>{});
                    activeInputBox.reset();
                }
            });
    }

    bool TypesView::findAndSelectTypeById(String const& idStr)
    {
        if (idStr.isEmpty())
        {
            return false;
        }

        // Parse the ID string (decimal or hex with 0x prefix)
        uint64_t targetId = 0;

        try
        {
            if (idStr.getCount() >= 2 && idStr.substring(0, 2) == "0x")
            {
                // Hexadecimal
                auto parsed = StringUtilities::tryParseUInt64(idStr.substring(2), 16);
                if (!parsed.hasValue())
                {
                    return false;
                }
                targetId = parsed.getValue();
            }
            else
            {
                // Decimal
                auto parsed = StringUtilities::tryParseUInt64(idStr);
                if (!parsed.hasValue())
                {
                    return false;
                }
                targetId = parsed.getValue();
            }
        }
        catch (std::exception const&)
        {
            return false; // Invalid format
        }

        TypeId searchId(targetId);

        // Find the type in cached types
        for (size_t i = 0; i < cachedTypes.getCount(); ++i)
        {
            if (cachedTypes[i].typeId == searchId)
            {
                // Select the type
                selectedTypeIndex = static_cast<int>(i);

                // If in hierarchical view, make sure the parent module is expanded
                if (viewMode == ViewMode::Hierarchical)
                {
                    String moduleNodeId = cachedTypes[i].moduleName + "##module";
                    expandedNodes.insert(moduleNodeId);
                }

                return true;
            }
        }

        return false; // Not found
    }

    void TypesView::copyToClipboard(String const& text)
    {
        systemService.copyToClipboard(text);
    }

    bool TypesView::isValidTypeId(String const& str) const
    {
        if (str.isEmpty())
            return false;

        // Trim whitespace
        String idStr = str;
        idStr = StringUtilities::trimmed(idStr);

        if (idStr.isEmpty())
        {
            return false;
        }

        try
        {
            if (idStr.getCount() >= 2 && idStr.substring(0, 2) == "0x")
            {
                // Hexadecimal - must have at least one hex digit after 0x
                if (idStr.getCount() <= 2)
                {
                    return false;
                }

                if (!StringUtilities::tryParseUInt64(idStr.substring(2), 16).hasValue())
                {
                    return false;
                }
            }
            else
            {
                if (!StringUtilities::tryParseUInt64(idStr).hasValue())
                {
                    return false;
                }
            }

            // TypeId is uint64, so any value that parses successfully is valid
            return true;
        }
        catch (std::exception const&)
        {
            return false;
        }
    }
}

namespace Mosaic
{
    String TypesView::getDisplayNameOrFallback(AttributeCollection const& attributes, String const& fallback) const
    {
        auto it = attributes.find("DisplayName");
        if (it != attributes.end())
        {
            String v = it->second.getValue<String>();
            if (!v.isEmpty())
            {
                return v;
            }
        }

        return fallback;
    }

    String TypesView::getAccessString(bool canRead, bool canWrite) const
    {
        if (canRead && canWrite)
        {
            return "ReadWrite";
        }

        if (canRead)
        {
            return "Read";
        }

        return "Write";
    }

    void TypesView::renderTypeLinkCell(TypeId typeId, size_t uniqueIndex) const
    {
        String typeName = typeRegistry.getTypeNameFromId(typeId);
        bool isLink = !typeName.isEmpty() || typeRegistry.isEnum(typeId);

        if (isLink)
        {
            ImGui::pushStyleColor(ImGui::Color::Text, ImGui::getColorU32(ImGui::Color::ButtonHovered));

            String uniqueLabel = std::format("{}##tlink_{}_{}", typeName, static_cast<uint64>(typeId.value), uniqueIndex);
            if (ImGui::selectable(uniqueLabel, false, ImGui::SelectableFlags::SpanAllColumns | ImGui::SelectableFlags::AllowOverlap))
            {
                const_cast<TypesView*>(this)->selectAndScrollToType(typeId);
            }

            ImGui::popStyleColor();

            if (ImGui::isItemHovered())
            {
                ImGui::setMouseCursor(ImGui::MouseCursor::Hand);
            }
        }
        else
        {
            // Fallback: show prettified type name from attribute if available
            ImGui::text("$(question) Unknown");

            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip(formatTypeId(typeId));
            }
        }
    }

    void TypesView::renderTypeNameCell(TypeId typeId, String const& fallbackName, size_t uniqueIndex) const
    {
        String typeName = typeRegistry.getTypeNameFromId(typeId);

        if (typeName.isEmpty())
        {
            // Show fallback prettified name (e.g., from field/property attribute)
            ImGui::text(fallbackName.isEmpty() ? "$(question) Unknown" : fallbackName);
            return;
        }

        renderTypeLinkCell(typeId, uniqueIndex);
    }

    String TypesView::formatAttributesTooltip(AttributeCollection const& attributes, TypeId valueTypeId, String const& memberTypeName, bool synthesizeDefault) const
    {
        String out = "\nAttributes:";
        bool hasDefault = (Mosaic::AttributeHelpers::findAttribute(attributes, "Default") != nullptr);

        for (auto const& [k, a] : attributes)
        {
            String val;
            if (k == "Default" && valueTypeId.isValid() && typeRegistry.isEnum(valueTypeId) && a.hasType<Mosaic::int64>())
            {
                String enumName = typeRegistry.enumValueToString(valueTypeId, a.getValue<Mosaic::int64>());
                size_t pos = memberTypeName.findLast("::");
                String simpleType = (pos == String::InvalidIndex) ? memberTypeName : String(memberTypeName.substring(pos + 2));
                val = enumName.isEmpty() ? a.getValueAsString() : std::format("{}::{}", simpleType, enumName);
            }
            else if (k == "Default" && a.hasType<Ark::String>())
            {
                val = std::format("\"{}\"", a.getValue<Ark::String>());
            }
            else
            {
                // Non-default attributes: do not quote strings
                val = a.getValueAsString();
            }

            out += std::format("\n  {} = {}", k, val);
        }

        if (synthesizeDefault && !hasDefault)
        {
            // Provide a sensible zero-default when not explicitly captured
            String defVal;
            if (valueTypeId.isValid() && typeRegistry.isEnum(valueTypeId))
            {
                String enumName = typeRegistry.enumValueToString(valueTypeId, 0);
                if (!enumName.isEmpty())
                {
                    size_t pos = memberTypeName.findLast("::");
                    String simpleType = (pos == String::InvalidIndex) ? memberTypeName : String(memberTypeName.substring(pos + 2));
                    defVal = std::format("{}::{}", simpleType, enumName);
                }
                else
                {
                    defVal = "0";
                }
            }
            else
            {
                // Only show fallback for primitives (not containers/structs/classes)
                defVal.removeAll();

                if (valueTypeId.isValid())
                {
                    if (auto* td = typeRegistry.findType(valueTypeId))
                    {
                        if (td->hasTraits(TypeTraits::Primitive))
                        {
                            String lower = StringUtilities::toLower(memberTypeName);

                            if (lower.findFirst("bool") != String::InvalidIndex)
                            {
                                defVal = "false";
                            }
                            else if (lower.findFirst("string") != String::InvalidIndex)
                            {
                                defVal = "\"\"";
                            }
                            else
                            {
                                defVal = "0";
                            }
                        }
                    }
                }
            }

            if (!defVal.isEmpty())
            {
                out += std::format("\n  Default = {}", defVal);
            }
        }

        return out;
    }
}