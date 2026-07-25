#include "SettingsView.hpp"
#include "SettingOrder.hpp"

#include "KeybindingsPanel.hpp"
#include "Mosaic/Commands/CommandService.hpp"
#include "Mosaic/Core/Color.hpp"
#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Core/SortedMap.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Platform/SystemService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/ColorConversion.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"
#include "Mosaic/UI/SettingsRendererRegistry.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"
#include "Mosaic/UI/Utilities.hpp"

namespace
{
    // App-lifetime memory of last selected settings category (not persisted to disk)
    static Ark::String s_lastSettingsCategoryId;
}

namespace Mosaic::UI
{
    String SettingsView::makeSelectedCategoryId(String const& extensionName, String const& rawCategoryId) const
    {
        if (extensionName.isEmpty())
        {
            return rawCategoryId;
        }

        if (rawCategoryId.findFirstOf('.') != String::InvalidIndex)
        {
            return rawCategoryId;
        }

        String const prefixed = extensionName + "_";
        if (rawCategoryId.startsWith(prefixed))
        {
            return extensionName + "." + rawCategoryId.substring(prefixed.getCount());
        }

        return extensionName + "." + rawCategoryId;
    }

    String SettingsView::getSelectedExtensionId() const
    {
        if (isExtensionCategorySelected())
        {
            Vector<ExtensionInfo> const allExtensions = extensionService.getExtensions();
            for (ExtensionInfo const& ext : allExtensions)
            {
                String const prefix = ext.name + ".";
                if (selectedCategory.startsWith(prefix))
                {
                    return ext.name;
                }
            }
            
            size_t const dotPos = selectedCategory.findFirstOf('.');
            if (dotPos != String::InvalidIndex)
            {
                return selectedCategory.substring(0, dotPos);
            }
        }

        return "";
    }

    String SettingsView::getSelectedCategoryId() const
    {
        if (isExtensionCategorySelected())
        {
            String const extensionName = getSelectedExtensionId();
            if (!extensionName.isEmpty())
            {
                String const prefix = extensionName + ".";
                if (selectedCategory.startsWith(prefix))
                {
                    return selectedCategory.substring(std::string(extensionName).length() + 1);
                }
            }
            
            size_t const dotPos = selectedCategory.findFirstOf('.');
            if (dotPos != String::InvalidIndex)
            {
                return selectedCategory.substring(dotPos + 1);
            }
        }

        return selectedCategory;
    }

    SettingsView::SettingsView()
        : systemService(getService<SystemService>())
        , settingsService(getService<SettingsService>())
        , extensionService(getService<ExtensionService>())
        , commandService(getService<CommandService>())
    {
    }

    SettingsView::~SettingsView()
    {
        finalize();
    }

    bool SettingsView::initialize()
    {
        keybindingsPanel.initialize();

        loadInitialCategorySelection();
        captureOriginalValues();

        extensionUnloadCallbackHandle = extensionService.addExtensionUnloadingCallback(
            [this](String const& extensionName)
            {
                onExtensionUnloaded(extensionName);
            });

        registerSearchBox(&globalSearchBox);

        return true;
    }

    void SettingsView::finalize()
    {
        keybindingsPanel.finalize();

        saveCurrentCategorySelection();

        if (extensionUnloadCallbackHandle != INVALID_CALLBACK_HANDLE)
        {
            extensionService.removeExtensionUnloadingCallback(extensionUnloadCallbackHandle);
            extensionUnloadCallbackHandle = INVALID_CALLBACK_HANDLE;
        }
    }

    void SettingsView::onExtensionUnloaded(String const& extensionName)
    {
        if (extensionName.isEmpty())
        {
            return;
        }

        // If the currently selected category belongs to this extension, clear selection
        if (isExtensionCategorySelected())
        {
            size_t const dotPos = selectedCategory.findLastOf('.');
            if (dotPos != String::InvalidIndex)
            {
                String const selectedExtension = selectedCategory.substring(0, dotPos);
                if (selectedExtension == extensionName)
                {
                    selectedCategory.removeAll();
                }
            }
        }

        // Remove expansion state for the unloaded extension
        expandedExtensions.remove(extensionName);
    }

    void SettingsView::renderContent()
    {
        renderToolBar();

        bool hasGlobalSearch = !globalSearchQuery.isEmpty();

        // Layout: left categories, right content with resizable splitter
        ImVec2 const avail = ImGui::getContentSize();
        float const splitterThickness = 4.0f;
        float const minLeft = 120.0f;
        float const minRight = 200.0f;

        if (leftPaneWidth < 0.0f)
        {
            leftPaneWidth = std::max(minLeft, std::min(avail.x * 0.20f, avail.x - minRight));
        }
        else
        {
            leftPaneWidth = std::max(minLeft, std::min(leftPaneWidth, avail.x - minRight));
        }

        // Left: categories tree
        ImGui::beginChild("SettingsCategories", ImVec2(leftPaneWidth, 0), ImGui::ChildFlags::None);
        {
            // Show application settings categories (non-extension settings)
            for (SettingsCategory const& category : extensionService.getAllSettingsCategories())
            {
                ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(category.id);

                // Only include application categories (extension == nullptr)
                if (extension != nullptr)
                {
                    continue; // Skip all extension categories - they're handled separately
                }

                // Filter based on global search
                if (hasGlobalSearch && !categoryMatchesSearch(category.id))
                {
                    continue;
                }

                // Filter hidden categories (only show in DEBUG builds when explicitly enabled)
#ifdef DEBUG
                if (category.hidden && !showHiddenSettings)
                {
                    continue;
                }
#else
                if (category.hidden)
                {
                    continue;
                }
#endif

                bool isSelected = selectedCategory == category.id;

                // Use tree node style for consistency with extensions, but as leaf node
                ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::Leaf |
                                                 ImGui::TreeNodeFlags::NoTreePushOnOpen |
                                                 ImGui::TreeNodeFlags::SpanFullWidth |
                                                 ImGui::TreeNodeFlags::SpanAvailWidth |
                                                 ImGui::TreeNodeFlags::FramePadding;

                if (isSelected)
                {
                    nodeFlags |= ImGui::TreeNodeFlags::Selected;
                }

                // Render icon + name with consistent alignment
                String displayText = category.name;

                if (!category.iconPath.isEmpty() || !category.description.isEmpty())
                {
                    displayText = "  " + category.name; // Add padding for icon alignment
                }

                if (ImGui::treeNodeEx(displayText, static_cast<ImGui::TreeNodeFlags>(nodeFlags)))
                {
                    if (ImGui::isItemClicked())
                    {
                        selectedCategory = category.id;
                    }
                }
            }

            // Helper to render a section (Built-ins or Extensions) using the same logic
            auto renderExtensionsSection = [&](StringView header, auto includePredicate)
            {
                if (!hasGlobalSearch)
                {
                    ImGui::separator();
                }
                ImGui::textDisabledFormat(header);

                // Build extension map filtered by predicate
                HashMap<String, Vector<SettingsCategory>> extensionMap;
                Vector<SettingsCategory> allCategories = extensionService.getAllSettingsCategories();
                for (SettingsCategory const& category : allCategories)
                {
                    ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(category.id);

                    if (includePredicate(extension))
                    {
                        extensionMap[extension->name].append(category);
                    }
                }

                // Group extensions by kit
                SortedMap<String, Vector<std::pair<String, Vector<SettingsCategory>>>> extensionsByKit;
                Vector<std::pair<String, Vector<SettingsCategory>>> extensionsWithoutKit;

                for (auto const& pair : extensionMap)
                {
                    String const& name = pair.first;
                    ExtensionInfo* extInfo = extensionService.getExtensionByName(name);

                    if (extInfo && !extInfo->kit.isEmpty())
                    {
                        extensionsByKit[extInfo->kit].append(pair);
                    }
                    else
                    {
                        extensionsWithoutKit.append(pair);
                    }
                }

                // Sort extensions without kit by display name (title fallback to name)
                std::sort(extensionsWithoutKit.begin(), extensionsWithoutKit.end(), [this](auto const& a, auto const& b)
                          {
                              String displayNameA = a.first;
                              String displayNameB = b.first;
                              if (ExtensionInfo* ea = extensionService.getExtensionByName(a.first))
                                  displayNameA = ea->title.isEmpty() ? ea->name : ea->title;
                              if (ExtensionInfo* eb = extensionService.getExtensionByName(b.first))
                                  displayNameB = eb->title.isEmpty() ? eb->name : eb->title;
                              return displayNameA < displayNameB;
                          });

                // Sort extensions within each kit
                for (auto& kitPair : extensionsByKit)
                {
                    std::sort(kitPair.second.begin(), kitPair.second.end(), [this](auto const& a, auto const& b)
                              {
                                  String displayNameA = a.first;
                                  String displayNameB = b.first;
                                  if (true)
                                  {
                                      if (ExtensionInfo* ea = extensionService.getExtensionByName(a.first))
                                          displayNameA = ea->title.isEmpty() ? ea->name : ea->title;
                                      if (ExtensionInfo* eb = extensionService.getExtensionByName(b.first))
                                          displayNameB = eb->title.isEmpty() ? eb->name : eb->title;
                                  }
                                  return displayNameA < displayNameB;
                              });
                }

                // Build unified list (kits + individual extensions)
                struct ExtensionOrKit
                {
                    String displayName;
                    bool isKit;
                    String kitName;
                    Vector<std::pair<String, Vector<SettingsCategory>>> kitExtensions;
                    String extensionName;
                    Vector<SettingsCategory> extensionCategories;
                };

                Vector<ExtensionOrKit> unifiedList;
                for (auto const& kitPair : extensionsByKit)
                {
                    ExtensionOrKit item;
                    item.displayName = kitPair.first;
                    item.isKit = true;
                    item.kitName = kitPair.first;
                    item.kitExtensions = kitPair.second;
                    unifiedList.append(item);
                }
                for (auto const& pair : extensionsWithoutKit)
                {
                    ExtensionOrKit item;
                    item.extensionName = pair.first;
                    item.extensionCategories = pair.second;
                    item.isKit = false;
                    item.displayName = pair.first;

                    if (ExtensionInfo* ei = extensionService.getExtensionByName(item.extensionName))
                    {
                        item.displayName = ei->title.isEmpty() ? ei->name : ei->title;
                    }
                    unifiedList.append(item);
                }

                std::sort(unifiedList.begin(), unifiedList.end(), [](ExtensionOrKit const& a, ExtensionOrKit const& b)
                          {
                              return a.displayName < b.displayName;
                          });

                if (unifiedList.isEmpty())
                {
                    ImGui::textDisabledFormat("  No {}", header);
                    return;
                }

                for (auto const& item : unifiedList)
                {
                    if (item.isKit)
                    {
#ifdef DEBUG
                        renderKitDebugMode(item.kitName, item.kitExtensions, hasGlobalSearch);
#else
                        renderKitMergedMode(item.kitName, item.kitExtensions, hasGlobalSearch);
#endif
                    }
                    else
                    {
                        bool extensionHasMatchingSettings = false;
                        if (hasGlobalSearch)
                        {
                            for (auto const& category : item.extensionCategories)
                            {
                                if (extensionCategoryMatchesSearch(item.displayName, category.id))
                                {
                                    extensionHasMatchingSettings = true;
                                    break;
                                }
                            }
                            if (!extensionHasMatchingSettings)
                                continue;
                        }

                        ImGui::pushID(item.extensionName);
                        renderExtensionNode(item.extensionName, item.extensionCategories, item.displayName);
                        ImGui::popID();
                    }
                }
            };

            // Built-ins section - appears before Extensions but only if setting is enabled
            bool showBuiltins = ExtensionSettings::get<bool>("ui/showBuiltinExtensions");

            if (showBuiltins)
            {
                renderExtensionsSection("Built-ins", [](ExtensionInfo const* ext)
                                        {
                                            return ext != nullptr && ext->isBuiltIn;
                                        });
            }

            // Visual separator before keyboard shortcuts
            if (!hasGlobalSearch || categoryMatchesSearch("keybindings"))
            {
                ImGui::separator();
            }

            // Keyboard Shortcuts
            if (!hasGlobalSearch || categoryMatchesSearch("keybindings"))
            {
                bool isSelected = isKeybindingsSelected();

                // Use tree node style for consistency, but as leaf node
                ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::SpanAvailWidth | ImGui::TreeNodeFlags::FramePadding;
                if (isSelected)
                {
                    nodeFlags |= ImGui::TreeNodeFlags::Selected;
                }

                if (ImGui::treeNodeEx("⌨️  Keyboard Shortcuts", static_cast<ImGui::TreeNodeFlags>(nodeFlags)))
                {
                    if (ImGui::isItemClicked())
                    {
                        selectedCategory = "keybindings";
                    }
                }
            }

            // Extension categories tree (builtin extensions are now excluded automatically)

            // Extensions section (non-builtins)
            renderExtensionsSection("Extensions", [](ExtensionInfo const* ext)
                                    {
                                        return ext != nullptr && !ext->isBuiltIn;
                                    });
        }
        ImGui::endChild();

        // Splitter
        ImGui::sameLine(0.0f, 0.0f);
        ImGui::invisibleButton("##settings_vsplit", ImVec2(splitterThickness, ImGui::getContentSize().y));
        if (ImGui::isItemActive())
        {
            leftPaneWidth += ImGui::GetIO().MouseDelta.x;
        }

        if (ImGui::isItemHovered())
        {
            ImGui::setMouseCursor(ImGui::MouseCursor::ResizeEW);
        }

        // Right: content
        ImGui::sameLine(0.0f, 0.0f);
        ImGui::beginChild("SettingsContent", ImVec2(0, 0), ImGui::ChildFlags::None);
        {
            if (isExtensionCategorySelected())
            {
                String extensionName = getSelectedExtensionId();
                String categoryId = getSelectedCategoryId();

                // Look up the category using the simple category ID
                SettingsCategory* category = extensionService.getSettingsCategory(categoryId);
                if (category != nullptr)
                {
                    // Verify this category belongs to the selected extension
                    ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(categoryId);

                    if (extension != nullptr && extension->name == extensionName)
                    {
                        renderExtensionSettings(*category, extensionName);
                    }
                }
                else
                {
                    // Try with fully qualified category ID as fallback
                    String fullyQualifiedId = selectedCategory;
                    SettingsCategory* qualifiedCategory = extensionService.getSettingsCategory(fullyQualifiedId);

                    if (qualifiedCategory != nullptr)
                    {
                        ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(fullyQualifiedId);
                        if (extension != nullptr && extension->name == extensionName)
                        {
                            renderExtensionSettings(*qualifiedCategory, extensionName);
                        }
                    }
                    else
                    {
#ifndef DEBUG
                        // Check if it's a merged kit category (NON-DEBUG mode only)
                        String mergedCategoryId = extensionName + "_" + categoryId;
                        renderMergedKitSettings(mergedCategoryId);
#endif
                    }
                }
            }
            else if (isKeybindingsSelected())
            {
                renderKeybindingSettings();
            }
            else if (!selectedCategory.isEmpty() && selectedCategory.findFirstOf('_') != String::InvalidIndex)
            {
                // Handle kit merged category (format: "KitName_CategoryName")
                if (!renderMergedKitSettings(selectedCategory))
                {
                    ImGui::textDisabledFormat("Kit merged category not found: {}", selectedCategory);
                }
            }
            else if (!selectedCategory.isEmpty() && !isExtensionCategorySelected() && !isKeybindingsSelected())
            {
                // Handle application settings categories (data-driven)
                SettingsCategory* category = extensionService.getSettingsCategory(selectedCategory);

                if (category != nullptr)
                {
                    renderExtensionSettings(*category);
                }
                else
                {
                    ImGui::textDisabledFormat("Application category not found: {}", selectedCategory);
                }
            }
            else
            {
                ImGui::textDisabledFormat("Extension service not available.");
            }
        }
        ImGui::endChild();
    }

    void SettingsView::renderKeybindingSettings()
    {
        keybindingsPanel.render();
    }

    bool SettingsView::renderBindingEditor(char const* /*label*/, String const& /*commandId*/)
    {
        return false;
    }

    void SettingsView::openCategory(String const& categoryId)
    {
        // Simply set the category - validation happens during rendering
        selectedCategory = categoryId;

        // Handle tree expansion for different category types
        if (categoryId.findFirstOf('.') != String::InvalidIndex)
        {
            // Extension category like "Mosaic.UI.Log.display"
            size_t dotPos = categoryId.findLastOf('.');
            String extensionName = categoryId.substring(0, dotPos);
            expandedExtensions.insert(extensionName);
        }
        else if (categoryId.findFirstOf('_') != String::InvalidIndex)
        {
            // Kit merged category like "KitName_categoryName"
            size_t underscorePos = categoryId.findFirstOf('_');
            String kitName = categoryId.substring(0, underscorePos);
            expandedExtensions.insert(kitName); // Use kit name as expansion key
        }
    }

    void SettingsView::resetToDefaults()
    {
        // Reset application settings to their defaults
        for (SettingsCategory const& category : extensionService.getAllSettingsCategories())
        {
            // Only reset application settings (not extension settings)
            ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(category.id);
            if (extension == nullptr)
            {
                for (SettingDefinition const& setting : category.settings)
                {
                    String settingPath = getSettingPath("", setting.id);
                    // Remove the setting to revert to default
                    settingsService.remove(settingPath);
                }
            }
        }

        resetExtensionSettings();
        settingsService.save();
    }

    void SettingsView::resetExtensionSettings()
    {
        // Get all loaded extensions
        Vector<ExtensionInfo> extensions = extensionService.getExtensions();

        for (ExtensionInfo const& extension : extensions)
        {
            for (SettingsCategory const& category : extension.settingsCategories)
            {
                for (SettingDefinition const& setting : category.settings)
                {
                    // Build the settings path: "ExtensionName/settingId"
                    String const settingPath = getSettingPath(extension.name, setting.id);

                    // Set to default value based on type
                    switch (setting.type)
                    {
                        case SettingType::Boolean:
                            settingsService.set<bool>(settingPath, setting.defaultValue == "true");
                            break;

                        case SettingType::Integer:
                        {
                            int defaultVal = 0;
                            try
                            {
                                auto v = StringUtilities::tryParseInt32(setting.defaultValue);
                                if (v.hasValue())
                                {
                                    defaultVal = *v;
                                }
                            }
                            catch (...)
                            {
                            }
                            settingsService.set<int>(settingPath, defaultVal);
                            break;
                        }

                        case SettingType::Float:
                        {
                            float defaultVal = 0.0f;
                            try
                            {
                                auto v = StringUtilities::tryParseFloat(setting.defaultValue);
                                if (v.hasValue())
                                {
                                    defaultVal = *v;
                                }
                            }
                            catch (...)
                            {
                            }
                            settingsService.set<float>(settingPath, defaultVal);
                            break;
                        }

                        case SettingType::String:
                        case SettingType::Enum:
                        case SettingType::Color:
                            settingsService.set<String>(settingPath, setting.defaultValue);
                            break;
                        case SettingType::StringArray:
                        case SettingType::Unknown:
                            break;
                    }
                }
            }
        }

        // Save all the reset settings
        settingsService.save();

        // Update change tracking
        hasUnsavedChanges = false;
    }

    void SettingsView::resetCurrentCategory()
    {
#if 0
        // Handle keyboard shortcuts category specially
        if (isKeybindingsSelected())
        {
            if (keybindings != nullptr)
            {
                keybindings->resetAllToDefaults();
                keybindings->save(settingsService);
                hasUnsavedChanges = false;
            }

            return;
        }
#endif

        // Get the current category
        SettingsCategory* currentCategory = extensionService.getSettingsCategory(selectedCategory);
        if (currentCategory == nullptr)
            return;

        // Determine if this is an application or extension category
        ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(selectedCategory);
        String extensionName = extension ? extension->name : "";

        // Reset all settings in the current category
        for (SettingDefinition const& setting : currentCategory->settings)
        {
            String const settingPath = getSettingPath(extensionName, setting.id);
            settingsService.remove(settingPath);
        }

        // Save changes
        settingsService.save();

        // Recapture original values after reset
        captureOriginalValues();

        // Update change tracking
        hasUnsavedChanges = false;
    }

    void SettingsView::renderExtensionSettings(SettingsCategory const& category, String const& extensionName)
    {
        // Category title should be largest - bigger than headers (1.2x)
        UI::textScaled(category.name, UI::Scale::Larger);
        ImGui::separator();

        if (!category.description.isEmpty())
        {
            ImGui::textDisabledFormat(category.description);
            ImGui::dummy(ImVec2(0, 6));
        }

        // Show search filter indicator if global search is active
        bool hasGlobalSearch = !globalSearchQuery.isEmpty();

        ExtensionInfo* extension = nullptr;
        String resolvedExtensionName = extensionName;

        if (!resolvedExtensionName.isEmpty())
        {
            extension = extensionService.getExtensionByName(resolvedExtensionName);
        }
        else
        {
            extension = extensionService.getExtensionForSettingsCategory(category.id);
            if (extension != nullptr)
            {
                resolvedExtensionName = extension->name;
            }
        }

        // Render settings controls (filter based on global search)
        int visibleSettings = 0;

        // Group settings by header, then by section within each header
        SortedMap<String, SortedMap<String, Vector<SettingDefinition>>> settingsByHeaderAndSection;
        for (SettingDefinition const& setting : category.settings)
        {
            // Check dependency first
            if (!shouldShowSetting(setting, resolvedExtensionName, category.settings))
                continue;

            // Filter based on global search
            if (hasGlobalSearch)
            {
                bool settingMatches = matchesGlobalSearch(setting.name) ||
                                      matchesGlobalSearch(setting.description) ||
                                      matchesGlobalSearch(setting.id) ||
                                      matchesGlobalSearch(setting.header) ||
                                      matchesGlobalSearch(setting.section);

                if (!settingMatches)
                {
                    continue;
                }
            }

            String header = setting.header.isEmpty() ? "" : setting.header;
            String section = setting.section.isEmpty() ? "" : setting.section;
            settingsByHeaderAndSection[header][section].append(setting);
            visibleSettings++;
        }

        // Sort settings within each section by priority and dependencies
        for (auto& [headerName, sectionMap] : settingsByHeaderAndSection)
        {
            for (auto& [sectionName, settings] : sectionMap)
            {
                std::sort(settings.begin(), settings.end(), [](SettingDefinition const& a, SettingDefinition const& b) -> bool
                          {
                              // First, sort by priority (lower priority numbers come first)
                              if (a.priority != b.priority)
                              {
                                  return a.priority < b.priority;
                              }

                              // Same priority: handle dependencies
                              // If B depends on A, A should come before B
                              if (!b.dependsOn.isEmpty() && b.dependsOn == a.id)
                              {
                                  return true; // A comes before B
                              }

                              // If A depends on B, B should come before A
                              if (!a.dependsOn.isEmpty() && a.dependsOn == b.id)
                              {
                                  return false; // B comes before A
                              }

                              // Same priority, no direct dependency - fall back to ID-based sorting for consistency
                              return a.id < b.id;
                          });
            }
        }

        // Show filter indicator with count if global search is active
        if (hasGlobalSearch)
        {
            if (visibleSettings > 0)
            {
                ImGui::textDisabledFormat("Showing {} of {} settings matching \"{}\"", visibleSettings, category.settings.getCount(), globalSearchQuery);
            }
            else
            {
                ImGui::textDisabledFormat("No settings match \"{}\"", globalSearchQuery);
            }
            ImGui::dummy(ImVec2(0, 6));
        }

        // Render each header and its sections in custom order
        // Convert to vector and sort by custom priority
        Vector<std::pair<String, SortedMap<String, Vector<SettingDefinition>>>> orderedHeaders;
        for (auto const& pair : settingsByHeaderAndSection)
        {
            orderedHeaders.append(pair);
        }

        // Sort by custom header order
        std::sort(orderedHeaders.begin(), orderedHeaders.end(), [&category](auto const& a, auto const& b)
                  {
                      auto orderA = SettingOrder::getHeaderOrder(category.id, a.first);
                      auto orderB = SettingOrder::getHeaderOrder(category.id, b.first);

                      // If both have defined orders, use them
                      if (orderA.hasValue() && orderB.hasValue())
                      {
                          return orderA.getValue() < orderB.getValue();
                      }

                      // Items with defined order come before items without
                      if (orderA.hasValue() && !orderB.hasValue())
                      {
                          return true;
                      }
                      if (!orderA.hasValue() && orderB.hasValue())
                      {
                          return false;
                      }

                      // Both have no defined order - fall back to alphabetical
                      return a.first < b.first;
                  });

        bool firstHeader = true;
        for (auto const& [headerName, settingsBySection] : orderedHeaders)
        {
            // Add header if we have a header name
            if (!headerName.isEmpty())
            {
                if (!firstHeader)
                {
                    ImGui::dummy(ImVec2(0, 16)); // Add larger spacing between headers
                }

                // Render header with larger, bold text like VS Code
                ImGui::pushStyleVar(ImGui::StyleVar::ItemSpacing, ImVec2(4, 8));
                UI::withFontScale(UI::Scale::Large, [&headerName]()
                                  {
                                      ImGui::textColored(ImVec4(1.0f, 1.0f, 1.0f, 0.9f), headerName);
                                  });
                ImGui::popStyleVar(); // Pop the single ItemSpacing style var
                ImGui::dummy(ImVec2(0, 4));
            }

            // Render each section within this header
            bool firstSection = true;

            for (auto const& [sectionName, sectionSettings] : settingsBySection)
            {
                // Add section header if we have a section name
                if (!sectionName.isEmpty())
                {
                    if (!firstSection || !headerName.isEmpty())
                    {
                        ImGui::dummy(ImVec2(0, 8)); // Add spacing between sections
                    }
                    UI::textScaled(sectionName, 1.1f);
                    ImGui::separator();
                }

                // Render settings in this section
                for (SettingDefinition const& setting : sectionSettings)
                {
                    if (renderSettingControl(setting, resolvedExtensionName, category.settings))
                    {
                        onSettingChanged();
                    }
                }

                firstSection = false;
            }

            firstHeader = false;
        }

        if (category.settings.isEmpty())
        {
            ImGui::textDisabledFormat("No settings defined for this category.");
        }
    }

    String SettingsView::getSettingPath(String const& extensionName, String const& settingId) const
    {
        if (extensionName.isEmpty())
        {
            // Application settings now include proper prefixes in their IDs
            return settingId;
        }
        else
        {
            // Extension settings: use extension ID as stable key
            return (std::filesystem::path(std::string(extensionName)) / std::string(settingId)).string();
        }
    }

    bool SettingsView::renderSettingControl(
        SettingDefinition const& setting,
        String const& extensionName,
        Vector<SettingDefinition> const& allSettings)
    {
        String const settingPath = getSettingPath(extensionName, setting.id);
        bool changed = false;

        ImGui::pushID(setting.id);

        // Left-aligned kebab button with transparent style and hover background
        {
            ImGui::pushStyleVar(ImGui::StyleVar::FramePadding, ImVec2(2.0f, 2.0f));
            ImGui::pushStyleVar(ImGui::StyleVar::FrameBorderSize, 0.0f);
            ImGui::pushStyleColor(ImGui::Color::Button, ImVec4(0, 0, 0, 0));

            String const popupId = String("SettingMenu##") + settingPath;
            if (ImGui::button(String(Codicon::KebabVertical)))
            {
                ImGui::openPopup(popupId);
            }

            ImGui::popStyleColor();
            ImGui::popStyleVar(2);

            if (ImGui::beginPopup(popupId))
            {
                // Compute enable states
                bool canUndo = false;
                auto it = originalValues.find(settingPath);
                if (it != originalValues.end())
                {
                    SettingValue const& originalValue = it->second;
                    canUndo = std::visit(
                        [&](auto const& value) -> bool
                        {
                            using T = std::decay_t<decltype(value)>;
                            T current = settingsService.get<T>(settingPath);
                            return current != value;
                        },
                        originalValue);
                }

                bool canReset = settingsService.contains(settingPath);

                // Undo
                if (ImGui::menuItem((String(Codicon::Discard) + " Undo"), "", false, canUndo))
                {
                    auto it = originalValues.find(settingPath);

                    if (it != originalValues.end())
                    {
                        SettingValue const& originalValue = it->second;
                        std::visit(
                            [&](auto const& value)
                            {
                                using T = std::decay_t<decltype(value)>;
                                settingsService.set<T>(settingPath, value);
                            },
                            originalValue);
                        changed = true;
                    }
                }

                if (ImGui::menuItem((String(Codicon::DebugRestart) + " Reset"), "", false, canReset))
                {
                    settingsService.reset(settingPath);
                    changed = true;
                }

                ImGui::endPopup();
            }

            ImGui::sameLine(0.0f, 6.0f);
        }

        // Custom renderer hook
        if (!setting.rendererId.isEmpty())
        {
            SettingsRendererRegistry& registry = SettingsRendererRegistry::get();
            if (registry.hasRenderer(setting.rendererId))
            {
                SettingRenderContext const context{
                    settingPath,
                    extensionName,
                };

                bool const customChanged = registry.render(setting.rendererId, setting, context);

                // Tooltip support for custom widgets
                if (!setting.description.isEmpty() && ImGui::isItemHovered())
                {
                    ImGui::setTooltip(setting.description);
                }

                ImGui::popID();
                return customChanged;
            }
        }

        switch (setting.type)
        {
            case SettingType::Boolean:
            {
                bool value = settingsService.get<bool>(settingPath);
                bool oldValue = value;
                if (ImGui::checkbox(setting.name, &value))
                {
                    settingsService.set<bool>(settingPath, value);

                    // Handle dependent enum settings
                    if (oldValue != value)
                    {
                        handleDependentEnumSettings(setting.id, extensionName, value, allSettings);
                    }

                    changed = true;
                }
                break;
            }

            case SettingType::Integer:
            {
                int value = settingsService.get<int>(settingPath);

                if (!setting.minValue.isEmpty() && !setting.maxValue.isEmpty())
                {
                    int minVal = StringUtilities::tryParseInt32(setting.minValue).getValueOr(0);
                    int maxVal = StringUtilities::tryParseInt32(setting.maxValue).getValueOr(0);

                    if (ImGui::sliderInt(setting.name, &value, minVal, maxVal))
                    {
                        settingsService.set<int>(settingPath, value);
                        changed = true;
                    }
                }
                else
                {
                    if (ImGui::inputInt(setting.name, &value))
                    {
                        settingsService.set<int>(settingPath, value);
                        changed = true;
                    }
                }
                break;
            }

            case SettingType::Float:
            {
                float value = settingsService.get<float>(settingPath);

                if (!setting.minValue.isEmpty() && !setting.maxValue.isEmpty())
                {
                    float minVal = StringUtilities::tryParseFloat(setting.minValue).getValueOr(0.0f);
                    float maxVal = StringUtilities::tryParseFloat(setting.maxValue).getValueOr(0.0f);

                    if (ImGui::sliderFloat(setting.name, &value, minVal, maxVal))
                    {
                        settingsService.set<float>(settingPath, value);
                        changed = true;
                    }
                }
                else
                {
                    if (ImGui::inputFloat(setting.name, &value))
                    {
                        settingsService.set<float>(settingPath, value);
                        changed = true;
                    }
                }
                break;
            }

            case SettingType::String:
            {
                String value = settingsService.get<String>(settingPath);

                if (ImGui::inputText(setting.name, value))
                {
                    settingsService.set<String>(settingPath, value);
                    changed = true;
                }
                break;
            }

            case SettingType::Enum:
            {
                if (!setting.enumValues.isEmpty())
                {
                    String currentValue = settingsService.get<String>(settingPath);

                    // Find current selection index
                    int currentIndex = 0;

                    for (size_t i = 0; i < setting.enumValues.getCount(); ++i)
                    {
                        if (setting.enumValues[i] == currentValue)
                        {
                            currentIndex = static_cast<int>(i);
                            break;
                        }
                    }

                    // Use labels if available, otherwise use values
                    Vector<String> displayItems;
                    bool hasLabels = setting.enumLabels.getCount() == setting.enumValues.getCount();

                    for (size_t i = 0; i < setting.enumValues.getCount(); ++i)
                    {
                        if (hasLabels)
                            displayItems.appendMake(setting.enumLabels[i]);
                        else
                            displayItems.appendMake(setting.enumValues[i]);
                    }

                    if (ImGui::combo(setting.name, &currentIndex, displayItems, static_cast<int>(displayItems.getCount())))
                    {
                        if (currentIndex >= 0 && currentIndex < static_cast<int>(setting.enumValues.getCount()))
                        {
                            settingsService.set<String>(settingPath, setting.enumValues[currentIndex]);
                            changed = true;
                        }
                    }
                }
                break;
            }

            case SettingType::Color:
            {
                Color color = settingsService.get(settingPath);
                ImVec4 imguiColor = UI::toImVec4(color);

                // Show color button that opens picker
                ImGui::text(setting.name);
                ImGui::sameLine();

                String buttonLabel = "##color_" + setting.id;
                if (ImGui::colorButton(buttonLabel.asPointer(), imguiColor, ImGui::ColorEditFlags::AlphaPreview, ImVec2(40, 20)))
                {
                    ImGui::openPopup(("picker_" + setting.id));
                }

                // Color picker popup
                if (ImGui::beginPopup(("picker_" + setting.id).asPointer()))
                {
                    if (ImGui::colorPicker4(("##picker_" + setting.id).asPointer(), (float*)&imguiColor, ImGui::ColorEditFlags::AlphaBar))
                    {
                        Color newColor = UI::fromImVec4(imguiColor);
                        settingsService.set(settingPath, newColor);
                        changed = true;
                    }
                    ImGui::endPopup();
                }
                break;
            }
            case SettingType::StringArray:
            case SettingType::Unknown:
                break;
        }

        // Show description as tooltip
        if (!setting.description.isEmpty() && ImGui::isItemHovered())
        {
            ImGui::setTooltip(setting.description);
        }

        ImGui::popID();

        return changed;
    }

    bool SettingsView::shouldShowSetting(SettingDefinition const& setting, String const& extensionName, Vector<SettingDefinition> const& allSettings) const
    {
        // Hidden settings are only shown in DEBUG builds when explicitly enabled
        if (setting.hidden)
        {
#ifdef DEBUG
            if (!showHiddenSettings)
                return false;
#else
            return false; // Hidden settings never shown in release builds
#endif
        }

        // Configuration validation - warn if both dependency types are set
        if (!setting.dependsOn.isEmpty() && setting.visibilityCallback)
        {
            MOSAIC_LOG_WARNING("SettingsView", "Setting '{}' has both dependsOn and visibilityCallback set. Using callback and ignoring dependsOn.", setting.id);
        }

        // Either use callback OR built-in dependency - callback takes precedence
        if (setting.visibilityCallback)
        {
            // Callback handles ALL visibility logic
            return setting.visibilityCallback();
        }
        else if (!setting.dependsOn.isEmpty())
        {
            // Use built-in dependency system
            SettingDefinition const* dependencySetting = nullptr;

            for (SettingDefinition const& s : allSettings)
            {
                if (s.id == setting.dependsOn)
                {
                    dependencySetting = &s;
                    break;
                }
            }

            if (dependencySetting == nullptr)
            {
                // Dependency not found, show the setting (fail-safe)
                return true;
            }

            // Get the current value of the dependency setting
            String const dependencyPath = getSettingPath(extensionName, setting.dependsOn);
            String currentValue;

            switch (dependencySetting->type)
            {
                case SettingType::Boolean:
                {
                    bool value = settingsService.get<bool>(dependencyPath);
                    currentValue = value ? "true" : "false";
                    break;
                }
                case SettingType::Integer:
                {
                    int value = settingsService.get<int>(dependencyPath);
                    currentValue = StringUtilities::toString(value);
                    break;
                }
                case SettingType::Float:
                {
                    float value = settingsService.get<float>(dependencyPath);
                    currentValue = StringUtilities::toString(value);
                    break;
                }
                case SettingType::String:
                case SettingType::Enum:
                case SettingType::Color:
                {
                    currentValue = settingsService.get<String>(dependencyPath);
                    break;
                }
                case SettingType::StringArray:
                case SettingType::Unknown:
                    break;
            }

            // Evaluate operator against required dependency value
            auto cmp = [&](String const& a, String const& b) -> int
            {
                int const ci = StringUtilities::compareIgnoreCase(a, b);
                return (ci < 0) ? -1 : (ci > 0 ? 1 : 0);
            };

            int const c = cmp(currentValue, setting.dependsOnValue);
            switch (setting.dependsOnOperator)
            {
                case DependencyOperator::Equal:
                    return c == 0;
                case DependencyOperator::NotEqual:
                    return c != 0;
                case DependencyOperator::GreaterThan:
                    return c > 0;
                case DependencyOperator::GreaterOrEqual:
                    return c >= 0;
                case DependencyOperator::LessThan:
                    return c < 0;
                case DependencyOperator::LessOrEqual:
                    return c <= 0;
            }
            return false;
        }

        // No dependencies - always show
        return true;
    }

    void SettingsView::handleDependentEnumSettings(String const& dependencyName, String const& extensionName, bool dependencyValue, Vector<SettingDefinition> const& allSettings)
    {
        String dependencyValueStr = dependencyValue ? "true" : "false";

        // Find all enum settings that depend on this setting (regardless of dependsOnValue)
        for (SettingDefinition const& setting : allSettings)
        {
            if (setting.type == SettingType::Enum && setting.dependsOn == dependencyName)
            {
                String settingPath = getSettingPath(extensionName, setting.id);

                // Check if the new dependency value matches what this setting requires
                bool dependencyMatches = (setting.dependsOnValue == dependencyValueStr);

                if (dependencyMatches)
                {
                    // Dependency now matches - set enum to first value if not already set
                    String currentValue = settingsService.get<String>(settingPath);

                    if (currentValue.isEmpty() && !setting.enumValues.isEmpty())
                    {
                        // Set to first available enum value
                        settingsService.set<String>(settingPath, setting.enumValues[0]);
                        MOSAIC_LOG_DEBUG("SettingsView", "Auto-assigned '{}' to '{}' when dependency '{}' became '{}'", setting.enumValues[0], setting.id, dependencyName, dependencyValueStr);
                    }
                }
                else
                {
                    // Dependency no longer matches - clear the enum setting
                    settingsService.remove(settingPath);
                    MOSAIC_LOG_DEBUG("SettingsView", "Cleared '{}' when dependency '{}' became '{}' (requires '{}')", setting.id, dependencyName, dependencyValueStr, setting.dependsOnValue);
                }
            }
        }
    }

    bool SettingsView::matchesGlobalSearch(String const& text) const
    {
        if (globalSearchQuery.isEmpty())
        {
            return true;
        }

        String textLower = text;
        String searchLower = globalSearchQuery;
        textLower = StringUtilities::toLower(textLower);
        searchLower = StringUtilities::toLower(searchLower);

        return textLower.findFirst(searchLower) != String::InvalidIndex;
    }

    bool SettingsView::categoryMatchesSearch(String const& categoryId) const
    {
        if (globalSearchQuery.isEmpty())
        {
            return true;
        }

        // Handle special keybindings category
        if (categoryId == "keybindings")
        {
            return matchesGlobalSearch("Keyboard") ||
                   matchesGlobalSearch("Shortcuts") ||
                   matchesGlobalSearch("Keys") ||
                   matchesGlobalSearch("Hotkeys") ||
                   matchesGlobalSearch("Bindings");
        }

        // For data-driven categories, search the category name and settings
        SettingsCategory* category = extensionService.getSettingsCategory(categoryId);
        if (category != nullptr)
        {
            // Check category name and description
            if (matchesGlobalSearch(category->name) ||
                matchesGlobalSearch(category->description) ||
                matchesGlobalSearch(category->id))
            {
                return true;
            }

            // Check if any settings in this category match
            for (SettingDefinition const& setting : category->settings)
            {
                if (matchesGlobalSearch(setting.name) ||
                    matchesGlobalSearch(setting.description) ||
                    matchesGlobalSearch(setting.id) ||
                    matchesGlobalSearch(setting.header) ||
                    matchesGlobalSearch(setting.section))
                {
                    return true;
                }
            }
        }

        return false;
    }

bool SettingsView::extensionCategoryMatchesSearch(String const& extensionName, String const& categoryId) const
{
    if (globalSearchQuery.isEmpty())
    {
        return true;
    }

    // Check extension name
    if (matchesGlobalSearch(extensionName))
    {
        return true;
    }

    Vector<SettingsCategory> allCategories = extensionService.getAllSettingsCategories();
    for (auto const& category : allCategories)
    {
        if (category.id == categoryId)
        {
            // Check category name and description
            if (matchesGlobalSearch(category.name) || matchesGlobalSearch(category.description))
                return true;

            // Check individual settings in this category
            for (auto const& setting : category.settings)
            {
                if (matchesGlobalSearch(setting.name) ||
                    matchesGlobalSearch(setting.description) ||
                    matchesGlobalSearch(setting.id) ||
                    matchesGlobalSearch(setting.header) ||
                    matchesGlobalSearch(setting.section))
                {
                    return true;
                }
            }
            break;
        }
    }

    return false;
}

void SettingsView::onKeyPressed(int /*key*/, int /*mods*/)
{
    if (isKeybindingsSelected())
    {
        // handleSearchFocus(key, mods, keybindingSearchBox);
    }
    else
    {
        // handleSearchFocus(key, mods, globalSearchBox);
    }
}

bool SettingsView::openContext(String const& context)
{
    // Check if context is an extension ID first
    if (ExtensionInfo* extension = extensionService.getExtensionByName(context))
    {
        // Check if this extension belongs to a kit
        if (!extension->kit.isEmpty())
        {
            // Extension is part of a kit - find the first merged category for this kit
            String kitName = extension->kit;

            // Build all categories for this kit to find the first one
            Vector<SettingsCategory> allCategories = extensionService.getAllSettingsCategories();
            SortedMap<String, MergedKitCategory> mergedCategories;

            // Collect all extensions in this kit
            for (SettingsCategory const& category : allCategories)
            {
                ExtensionInfo* categoryExtension = extensionService.getExtensionForSettingsCategory(category.id);

                if (categoryExtension && categoryExtension->kit == kitName)
                {
                    MergedKitCategory& merged = mergedCategories[category.name];
                    if (merged.name.isEmpty())
                    {
                        merged.name = category.name;
                        merged.priority = category.priority;
                        merged.mergedCategoryId = kitName + "_" + category.name;
                    }
                    else
                    {
                        merged.priority = std::min(merged.priority, category.priority);
                    }
                }
            }

            // Find the first (lowest priority) merged category
            MergedKitCategory const* firstMergedCategory = nullptr;
            for (auto const& pair : mergedCategories)
            {
                MergedKitCategory const& merged = pair.second;

                if (firstMergedCategory == nullptr || merged.priority < firstMergedCategory->priority)
                {
                    firstMergedCategory = &merged;
                }
            }

            if (firstMergedCategory != nullptr)
            {
                MOSAIC_LOG_DEBUG("SettingsView", "Extension '{}' belongs to kit '{}', opening merged category '{}'", context, kitName, firstMergedCategory->mergedCategoryId);
                openCategory(firstMergedCategory->mergedCategoryId);
                return true;
            }

            MOSAIC_LOG_WARNING("SettingsView", "Kit '{}' for extension '{}' has no merged categories", kitName, context);
            return false;
        }

        // Extension is not part of a kit - use individual extension logic
        if (!extension->settingsCategories.isEmpty())
        {
            SettingsCategory const* firstCategory = nullptr;
            for (SettingsCategory const& category : extension->settingsCategories)
            {
                if (!category.settings.isEmpty())
                {
                    if (firstCategory == nullptr || category.priority < firstCategory->priority)
                    {
                        firstCategory = &category;
                    }
                }
            }

            if (firstCategory != nullptr)
            {
                // Build fully qualified category ID
                openCategory(extension->name + "." + firstCategory->id);
                return true;
            }
        }

        MOSAIC_LOG_WARNING("SettingsView", "Extension {} has no categories with settings", context);
        return false;
    }

    // Context is not an extension ID, assume it's a category ID
    openCategory(context);
    return true;
}

void SettingsView::loadInitialCategorySelection()
{
    // Try to restore last selected category for this app session
    if (!s_lastSettingsCategoryId.isEmpty())
    {
        openCategory(s_lastSettingsCategoryId);
        return;
    }

    // Open the first available category from the unified tree
    Vector<SettingsCategory> allCategories = extensionService.getAllSettingsCategories();

    // First try application categories (lowest priority)
    SettingsCategory const* firstCategory = nullptr;

    for (SettingsCategory const& category : allCategories)
    {
        // Application categories have no associated extension
        if (extensionService.getExtensionForSettingsCategory(category.id) == nullptr)
        {
            if (firstCategory == nullptr || category.priority < firstCategory->priority)
            {
                firstCategory = &category;
            }
        }
    }

    if (firstCategory != nullptr)
    {
        openCategory(firstCategory->id);
        return;
    }

    // If no application categories, find first extension category
    for (SettingsCategory const& category : allCategories)
    {
        ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(category.id);
        if (extension != nullptr && !category.settings.isEmpty())
        {
            openCategory(category.id);
            return;
        }
    }

    // Final fallback: show Keyboard Shortcuts
    selectedCategory = "keybindings";
}

void SettingsView::saveCurrentCategorySelection() const
{
    String categoryId;
    if (isKeybindingsSelected())
    {
        categoryId = "keybindings";
    }
    else if (!selectedCategory.isEmpty())
    {
        categoryId = selectedCategory;
    }
    else
    {
        // As a safety, persist the first application category if none explicitly selected
        Vector<SettingsCategory> all = extensionService.getAllSettingsCategories();
        SettingsCategory const* bestApp = nullptr;
        for (SettingsCategory const& c : all)
        {
            if (extensionService.getExtensionForSettingsCategory(c.id) == nullptr)
            {
                if (bestApp == nullptr || c.priority < bestApp->priority)
                {
                    bestApp = &c;
                }
            }
        }
        if (bestApp != nullptr)
        {
            categoryId = bestApp->id;
        }
    }

    if (categoryId.isEmpty())
    {
        categoryId = "keybindings";
    }

    s_lastSettingsCategoryId = categoryId;
}

void SettingsView::renderToolBar()
{
    ImGuiStyle const& style = ImGui::getStyle();

    // Calculate right-side button widths like LogView does
    float const autoSaveWidth = UI::Toolbar::calcButtonWidth("Auto-save");
    float const saveWidth = UI::Toolbar::calcButtonWidth("🔄 Save");
    float const importWidth = UI::Toolbar::calcButtonWidth("📂 Import...");
    float const exportWidth = UI::Toolbar::calcButtonWidth("📦 Export...");

    // Calculate total right width with proper spacing
    float rightWidth = autoSaveWidth + importWidth + exportWidth + (style.ItemSpacing.x * 3);

    // Add save button width only if auto-save is off
    if (!getAutoSaveEnabled())
    {
        rightWidth += saveWidth + style.ItemSpacing.x;
    }

    // Add extra margin
    rightWidth += style.ItemSpacing.x;

    UI::Toolbar::rowWithRightWidth(
        // Left: Undo, Reset, and optional Reset Keys buttons
        [this]()
        {
            bool hasChangesToUndo = hasChanges();

            // Undo dropdown button
            if (!hasChangesToUndo)
            {
                ImGui::beginDisabled();
            }
            undoDropdownButton.render("UndoOptionsPopup",
                                      // Button renderer
                                      [this]() -> bool
                                      {
                                          // Main undo button
                                          ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove right rounding for seamless connection
                                          if (ImGui::button(String(Codicon::Discard) + " Undo All"))
                                          {
                                              undoChanges();
                                              ImGui::popStyleVar();
                                              return false; // Don't open dropdown when main action is clicked
                                          }
                                          ImGui::popStyleVar();
                                          if (ImGui::isItemHovered())
                                          {
                                              ImGui::setTooltip("Undo all changes in all categories");
                                          }

                                          // Arrow button for dropdown menu
                                          ImGui::sameLine(0, 0); // No spacing between buttons

                                          // Style the arrow button to integrate better
                                          ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove left rounding
                                          bool dropdownClicked = ImGui::ArrowButton("UndoDropdownArrow", ImGuiDir_Down);
                                          ImGui::popStyleVar();
                                          if (ImGui::isItemHovered())
                                          {
                                              ImGui::setTooltip("More undo options");
                                          }

                                          return dropdownClicked;
                                      },
                                      // Dropdown renderer
                                      [this]()
                                      {
                                          if (ImGui::selectable("🗂️ Undo Category"))
                                          {
                                              undoCurrentCategory();
                                          }
                                          if (ImGui::isItemHovered())
                                          {
                                              ImGui::setTooltip("Undo changes in the current category only");
                                          }
                                      });
            if (!hasChangesToUndo)
            {
                ImGui::endDisabled();
            }

            ImGui::sameLine();

            // Reset dropdown button
            resetDropdownButton.render("ResetOptionsPopup",
                                       // Button renderer
                                       [this]() -> bool
                                       {
                                           // Main reset button
                                           ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove right rounding for seamless connection
                                           if (ImGui::button(String(Codicon::DebugRestart) + " Reset All"))
                                           {
                                               resetToDefaults();
                                               captureOriginalValues();
                                               ImGui::popStyleVar();
                                               return false; // Don't open dropdown when main action is clicked
                                           }
                                           ImGui::popStyleVar();
                                           if (ImGui::isItemHovered())
                                           {
                                               ImGui::setTooltip("Reset all settings to default values");
                                           }

                                           // Arrow button for dropdown menu
                                           ImGui::sameLine(0, 0); // No spacing between buttons

                                           // Style the arrow button to integrate better
                                           ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f); // Remove left rounding
                                           bool dropdownClicked = ImGui::ArrowButton("ResetDropdownArrow", ImGuiDir_Down);
                                           ImGui::popStyleVar();
                                           if (ImGui::isItemHovered())
                                           {
                                               ImGui::setTooltip("More reset options");
                                           }

                                           return dropdownClicked;
                                       },
                                       // Dropdown renderer
                                       [this]()
                                       {
                                           if (ImGui::selectable("🗂️ Reset Category"))
                                           {
                                               resetCurrentCategory();
                                           }
                                           if (ImGui::isItemHovered())
                                           {
                                               ImGui::setTooltip("Reset settings in the current category to default values");
                                           }
                                       });

#if 0
                if (isKeybindingsSelected())
                {
                    ImGui::sameLine();

                    if (ImGui::button(String(Codicon::RecordKeys) + " Reset Keys"))
                    {
                        if (keybindings != nullptr)
                        {
                            keybindings->resetAllToDefaults();

                            keybindings->save(settingsService);
                        }
                    }
                }
#endif

#ifdef DEBUG
            ImGui::sameLine();
            if (ImGui::checkbox("🔍 Show Hidden", &showHiddenSettings))
            {
            }
#endif
        },
        // Stretch: Search box that expands to fill available space
        [this](float stretchWidth)
        {
            ImGui::setNextItemWidth(stretchWidth);
            globalSearchBox.render("##SettingsSearch", globalSearchQuery, "Search settings...", stretchWidth);
        },
        rightWidth,
        // Right: Settings management buttons
        [this]()
        {
            // Auto-save toggle
            bool autoSave = getAutoSaveEnabled();
            if (ImGui::checkbox("Auto-save", &autoSave))
            {
                setAutoSaveEnabled(autoSave);
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Automatically save settings when they change");
            }

            ImGui::sameLine();

            // Manual save button (only show if auto-save is off)
            if (!autoSave)
            {
                if (ImGui::button("🔄 Save"))
                {
                    saveSettingsToFile();
                }

                if (ImGui::isItemHovered())
                {
                    ImGui::setTooltip("Save current settings to file");
                }

                ImGui::sameLine();
            }

            // Import settings button
            if (ImGui::button("📂 Import..."))
            {
                importSettingsFromFile();
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Import settings from file");
            }

            ImGui::sameLine();

            // Export settings button
            if (ImGui::button("📦 Export..."))
            {
                exportSettingsToFile();
            }
            if (ImGui::isItemHovered())
            {
                ImGui::setTooltip("Export current settings to file");
            }
        });

    // Search results indicator
    bool hasGlobalSearch = !globalSearchQuery.isEmpty();
    if (hasGlobalSearch)
    {
        ImGui::textDisabledFormat("Filtering settings containing: \"{}\"", globalSearchQuery);
        ImGui::dummy(ImVec2(0, 4));
    }
}

void SettingsView::captureOriginalValues()
{
    originalValues.removeAll();
    hasUnsavedChanges = false;

    // Capture all settings categories (both application and extension)
    auto allCategories = extensionService.getAllSettingsCategories();
    for (auto const& category : allCategories)
    {
        ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(category.id);

        for (auto const& setting : category.settings)
        {
            String settingPath;
            if (extension != nullptr)
            {
                // Extension setting
                settingPath = getSettingPath(extension->name, setting.id);
            }
            else
            {
                // Application setting - use getSettingPath for consistency
                settingPath = getSettingPath("", setting.id);
            }

            switch (setting.type)
            {
                case SettingType::Boolean:
                    originalValues[settingPath] = settingsService.get<bool>(settingPath);
                    break;
                case SettingType::Integer:
                {
                    originalValues[settingPath] = settingsService.get<int>(settingPath);
                }
                break;
                case SettingType::Float:
                {
                    originalValues[settingPath] = settingsService.get<float>(settingPath);
                }
                break;
                case SettingType::String:
                case SettingType::Enum:
                    originalValues[settingPath] = settingsService.get<String>(settingPath);
                    break;
                case SettingType::Color:
                    originalValues[settingPath] = settingsService.get<String>(settingPath);
                    break;
                case SettingType::StringArray:
                case SettingType::Unknown:
                    break;
            }
        }
    }
}

void SettingsView::undoChanges()
{
    // Restore all original values
    for (auto const& pair : originalValues)
    {
        String const& settingPath = pair.first;
        SettingValue const& originalValue = pair.second;

        std::visit([&](auto const& value)
                   {
                       using T = std::decay_t<decltype(value)>;
                       settingsService.set<T>(settingPath, value);
                   },
                   originalValue);
    }

    hasUnsavedChanges = false;

    settingsService.save();
}

void SettingsView::undoCurrentCategory()
{
    if (isKeybindingsSelected())
    {
        return;
    }

    // Get the current category
    SettingsCategory* currentCategory = extensionService.getSettingsCategory(selectedCategory);
    if (currentCategory == nullptr)
        return;

    // Determine if this is an application or extension category
    ExtensionInfo* extension = extensionService.getExtensionForSettingsCategory(selectedCategory);
    String extensionName = extension ? extension->name : "";

    // Collect setting paths that belong to the current category
    Vector<String> categorySettingPaths;
    for (SettingDefinition const& setting : currentCategory->settings)
    {
        String const settingPath = getSettingPath(extensionName, setting.id);
        categorySettingPaths.append(settingPath);
    }

    // Restore original values for settings in this category only
    Vector<String> restoredPaths;
    for (String const& settingPath : categorySettingPaths)
    {
        auto it = originalValues.find(settingPath);
        if (it != originalValues.end())
        {
            SettingValue const& originalValue = it->second;
            std::visit([&](auto const& value)
                       {
                           using T = std::decay_t<decltype(value)>;
                           settingsService.set<T>(settingPath, value);
                       },
                       originalValue);
            restoredPaths.append(settingPath);
        }
    }

    // Update the original values for restored settings to be their restored values
    // This ensures future changes to these same settings can still be tracked
    for (String const& path : restoredPaths)
    {
        // The restored value becomes the new baseline - update the original value
        originalValues[path] = std::visit([&](auto const& value) -> SettingValue
                                          {
                                              using T = std::decay_t<decltype(value)>;
                                              return settingsService.get<T>(path);
                                          },
                                          originalValues[path]);
    }

    // Update unsaved changes flag - only settings with changes remain tracked
    hasUnsavedChanges = false;
    for (auto const& [path, originalValue] : originalValues)
    {
        bool hasChange = std::visit([&](auto const& origValue) -> bool
                                    {
                                        using T = std::decay_t<decltype(origValue)>;
                                        T currentValue = settingsService.get<T>(path);
                                        return currentValue != origValue;
                                    },
                                    originalValue);

        if (hasChange)
        {
            hasUnsavedChanges = true;
            break; // No need to check further once we find any change
        }
    }

    // Save the restored values to disk
    settingsService.save();
}

bool SettingsView::hasChanges() const
{
    // Check if any current values differ from original values
    for (auto const& pair : originalValues)
    {
        String const& settingPath = pair.first;
        SettingValue const& originalValue = pair.second;

        bool hasChanged = std::visit([&](auto const& originalVal) -> bool
                                     {
                                         using T = std::decay_t<decltype(originalVal)>;
                                         T currentVal = settingsService.get<T>(settingPath);
                                         return currentVal != originalVal;
                                     },
                                     originalValue);

        if (hasChanged)
            return true;
    }

    return false;
}

void SettingsView::renderExtensionNode(String const& extensionName, Vector<SettingsCategory> const& categories, String const& displayName)
{
    // Get search query status
    bool hasGlobalSearch = !globalSearchQuery.isEmpty();

    // Extension node
    bool extensionSelected = (getSelectedExtensionId() == extensionName);

    // If extension has only one category, make it a leaf node
    if (categories.getCount() == 1)
    {
        // Check if single category matches search (already checked above, but being explicit)
        if (hasGlobalSearch && !extensionCategoryMatchesSearch(displayName, categories[0].id))
        {
            return;
        }

        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::Leaf | ImGui::TreeNodeFlags::NoTreePushOnOpen | ImGui::TreeNodeFlags::FramePadding;

        bool selected = isCategorySelected(extensionName, categories[0].id);
        if (selected)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Selected;
        }

        // Prepare display name and ID label (draw icon between arrow and text)
        String displayText;
        ExtensionInfo* extInfo = extensionService.getExtensionByName(extensionName);
        if (!extInfo)
        {
            // Try by name as fallback
            extInfo = extensionService.getExtensionByName(extensionName);
        }

        String const titleText = (extInfo && !extInfo->title.isEmpty()) ? extInfo->title : displayName;
        String labelText;
        int imageSpacerSpaces = 0;
        float const spaceWidth = ImGui::measureText(" ").x;
        if (extInfo && !extInfo->iconEmoji.isEmpty())
        {
            labelText = extInfo->iconEmoji + String(" ") + titleText;
        }
        else if (extInfo && !extInfo->iconPath.isEmpty())
        {
            float const predictedLineH = ImGui::GetFrameHeight();
            float const desiredIcon = std::max(12.0f, predictedLineH - ImGui::getStyle().FramePadding.y * 2.0f);
            float const afterGap = ImGui::getStyle().ItemInnerSpacing.x;
            imageSpacerSpaces = std::max(2, (int)std::ceil((desiredIcon + afterGap) / std::max(1e-3f, spaceWidth)));
            labelText = String((size_t)imageSpacerSpaces, ' ') + titleText; // Reserve space matching icon size
        }
        else
        {
            labelText = titleText;
        }

        String const label = labelText + String("##") + extensionName;
        if (ImGui::treeNodeEx(label, static_cast<ImGui::TreeNodeFlags>(nodeFlags)))
        {
            if (ImGui::isItemClicked())
            {
                selectedCategory = makeSelectedCategoryId(extensionName, categories[0].id);
            }
        }

        // Overlay image icon inside the tree row so the built-in selection/hover visuals apply
        if (extInfo && !extInfo->iconPath.isEmpty())
        {
            ImVec2 min = ImGui::GetItemRectMin();
            ImVec2 max = ImGui::GetItemRectMax();
            float const lineH = max.y - min.y;
            auto& iconData = extensionIconCache[extensionName];
            ImageUtilities::ensureTextureLoaded(iconData, extInfo->iconPath);
            float iconSize = std::max(12.0f, lineH - ImGui::getStyle().FramePadding.y * 2.0f);
            float const labelStartX = min.x + ImGui::GetTreeNodeToLabelSpacing();
            ImVec2 pos(labelStartX + ImGui::getStyle().FramePadding.x * 0.25f,
                       min.y + (lineH - iconSize) * 0.5f);
            ImGui::GetWindowDrawList()->AddImage((void*)(intptr_t)iconData.getId(), pos, ImVec2(pos.x + iconSize, pos.y + iconSize));
        }

        // Show tooltip with category description
        if (!categories[0].description.isEmpty() && ImGui::isItemHovered())
        {
            ImGui::setTooltip(categories[0].description);
        }
    }
    else
    {
        // Multi-category extension - show as expandable tree
        ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::FramePadding;

        if (extensionSelected)
        {
            nodeFlags |= ImGui::TreeNodeFlags::Selected;
        }

        // Prepare display name and ID label (draw icon between arrow and text)
        String displayText;
        ExtensionInfo* extInfo = extensionService.getExtensionByName(extensionName);
        if (!extInfo)
        {
            // Try by name as fallback
            extInfo = extensionService.getExtensionByName(extensionName);
        }

        String const titleText = (extInfo && !extInfo->title.isEmpty()) ? extInfo->title : displayName;
        String labelText;
        int imageSpacerSpaces = 0;
        float const spaceWidth = ImGui::measureText(" ").x;
        if (extInfo && !extInfo->iconEmoji.isEmpty())
        {
            labelText = extInfo->iconEmoji + String(" ") + titleText;
        }
        else if (extInfo && !extInfo->iconPath.isEmpty())
        {
            float const predictedLineH = ImGui::GetFrameHeight();
            float const desiredIcon = std::max(12.0f, predictedLineH - ImGui::getStyle().FramePadding.y * 2.0f);
            float const afterGap = ImGui::getStyle().ItemInnerSpacing.x;
            imageSpacerSpaces = std::max(2, (int)std::ceil((desiredIcon + afterGap) / std::max(1e-3f, spaceWidth)));
            labelText = String((size_t)imageSpacerSpaces, ' ') + titleText; // Reserve space matching icon size
        }
        else
        {
            labelText = titleText;
        }

        String const idLabel = labelText + String("##") + extensionName;

        // Force expansion if this extension should be expanded
        if (expandedExtensions.find(extensionName) != expandedExtensions.end())
        {
            ImGui::setNextItemOpen(true);
        }

        bool nodeOpen = ImGui::treeNodeEx(idLabel, nodeFlags);
        bool justOpened = ImGui::isItemToggledOpen() && nodeOpen;

        // Track manual expansion/collapse by user
        bool justClosed = ImGui::isItemToggledOpen() && !nodeOpen;
        if (justClosed)
        {
            // User manually collapsed this node - remove from auto-expansion set
            expandedExtensions.remove(extensionName);
        }

        if (ImGui::isItemClicked() && !categories.isEmpty())
        {
            selectedCategory = makeSelectedCategoryId(extensionName, categories[0].id);
        }

        // Overlay image icon inside the tree row so the built-in selection/hover visuals apply
        if (extInfo && !extInfo->iconPath.isEmpty())
        {
            ImVec2 min = ImGui::GetItemRectMin();
            ImVec2 max = ImGui::GetItemRectMax();
            float const lineH2 = max.y - min.y;
            auto& iconData = extensionIconCache[extensionName];
            ImageUtilities::ensureTextureLoaded(iconData, extInfo->iconPath);
            float iconSize = std::max(12.0f, lineH2 - ImGui::getStyle().FramePadding.y * 2.0f);
            float const labelStartX = min.x + ImGui::GetTreeNodeToLabelSpacing();
            ImVec2 pos(labelStartX + ImGui::getStyle().FramePadding.x * 0.25f,
                       min.y + (lineH2 - iconSize) * 0.5f);
            ImGui::GetWindowDrawList()->AddImage((void*)(intptr_t)iconData.getId(), pos, ImVec2(pos.x + iconSize, pos.y + iconSize));
        }

        // If node was just opened and no category is selected, select the first child
        if (justOpened && getSelectedExtensionId() != extensionName && !categories.isEmpty())
        {
            selectedCategory = makeSelectedCategoryId(extensionName, categories[0].id);
        }

        if (nodeOpen)
        {
            // Show categories as child nodes (filter based on search)
            for (SettingsCategory const& category : categories)
            {
                if (hasGlobalSearch && !extensionCategoryMatchesSearch(displayName, category.id))
                {
                    continue;
                }

                // Filter hidden categories (only show in DEBUG builds when explicitly enabled)
#ifdef DEBUG
                if (category.hidden && !showHiddenSettings)
                {
                    continue;
                }
#else
                if (category.hidden)
                {
                    continue;
                }
#endif

                ImGui::pushID(category.id);

                ImGui::TreeNodeFlags categoryNodeFlags = ImGui::TreeNodeFlags::Leaf |
                                                         ImGui::TreeNodeFlags::NoTreePushOnOpen |
                                                         ImGui::TreeNodeFlags::SpanFullWidth |
                                                         ImGui::TreeNodeFlags::SpanAvailWidth |
                                                         ImGui::TreeNodeFlags::FramePadding;

                bool categorySelected = isCategorySelected(extensionName, category.id);

                if (categorySelected)
                {
                    categoryNodeFlags |= ImGui::TreeNodeFlags::Selected;
                }

                // Render category with icon if available
                String categoryDisplayText;

                if (!category.iconPath.isEmpty())
                {
                    categoryDisplayText = "🔧 " + category.name; // Default category icon
                }
                else
                {
                    categoryDisplayText = "   " + category.name; // Padding for alignment
                }

                if (ImGui::treeNodeEx(categoryDisplayText, categoryNodeFlags))
                {
                    if (ImGui::isItemClicked())
                    {
                        selectedCategory = makeSelectedCategoryId(extensionName, category.id);
                    }
                }

                if (!category.description.isEmpty() && ImGui::isItemHovered())
                {
                    ImGui::setTooltip(category.description);
                }

                ImGui::popID();
            }

            ImGui::TreePop();
        }
    }
}

void SettingsView::renderKitDebugMode(String const& kitName, Vector<std::pair<String, Vector<SettingsCategory>>> const& kitExtensions, bool hasGlobalSearch)
{
    // Check if any extension in this kit matches search
    bool kitHasMatchingSettings = false;
    if (hasGlobalSearch)
    {
        for (auto const& extPair : kitExtensions)
        {
            String displayName = extPair.first;
            if (ExtensionInfo* extInfo = extensionService.getExtensionByName(extPair.first))
            {
                displayName = extInfo->name;
            }

            for (auto const& category : extPair.second)
            {
                if (extensionCategoryMatchesSearch(displayName, category.id))
                {
                    kitHasMatchingSettings = true;
                    break;
                }
            }
            if (kitHasMatchingSettings)
                break;
        }

        if (!kitHasMatchingSettings)
            return;
    }

    ImGui::pushID(kitName);

    // Get icon from first extension in the kit
    String kitDisplayText = "🔧 " + kitName; // Default kit icon
    if (!kitExtensions.isEmpty())
    {
        ExtensionInfo* firstExtInfo = extensionService.getExtensionByName(kitExtensions[0].first);
        if (firstExtInfo && !firstExtInfo->iconEmoji.isEmpty())
        {
            kitDisplayText = firstExtInfo->iconEmoji + " " + kitName;
        }
        else if (firstExtInfo && !firstExtInfo->iconPath.isEmpty())
        {
            kitDisplayText = "📦 " + kitName;
        }
    }

    // Check if any extension in this kit is selected
    bool kitHasSelectedExtension = false;
    for (auto const& extPair : kitExtensions)
    {
        if (getSelectedExtensionId() == extPair.first)
        {
            kitHasSelectedExtension = true;
            break;
        }
    }

    ImGui::TreeNodeFlags kitNodeFlags = ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::SpanAvailWidth | ImGui::TreeNodeFlags::FramePadding;
    if (kitHasSelectedExtension)
    {
        kitNodeFlags |= ImGui::TreeNodeFlags::Selected;
    }

    // Force expansion if this kit should be expanded
    if (expandedExtensions.find(kitName) != expandedExtensions.end())
    {
        ImGui::setNextItemOpen(true);
    }

    bool kitNodeOpen = ImGui::treeNodeEx(kitDisplayText, static_cast<ImGui::TreeNodeFlags>(kitNodeFlags));

    // Handle clicking on kit root node text (debug mode)
    if (ImGui::isItemClicked() && !kitExtensions.isEmpty() && !kitExtensions[0].second.isEmpty())
    {
        // Select first category from first extension in the kit
        selectedCategory = kitExtensions[0].second[0].id;
    }

    // Track manual expansion/collapse by user
    bool justClosed = ImGui::isItemToggledOpen() && !kitNodeOpen;
    if (justClosed)
    {
        // User manually collapsed this kit - remove from auto-expansion set
        expandedExtensions.remove(kitName);
    }

    if (kitNodeOpen)
    {
        // Render extensions within the kit
        for (auto const& extPair : kitExtensions)
        {
            String const& extensionName = extPair.first;
            Vector<SettingsCategory> const& categories = extPair.second;

            // Resolve display name for UI
            String displayName = extensionName;
            if (ExtensionInfo* extInfo = extensionService.getExtensionByName(extensionName))
            {
                displayName = extInfo->name;
            }

            // Check if this extension matches search
            bool extensionHasMatchingSettings = false;
            if (hasGlobalSearch)
            {
                for (auto const& category : categories)
                {
                    if (extensionCategoryMatchesSearch(displayName, category.id))
                    {
                        extensionHasMatchingSettings = true;
                        break;
                    }
                }

                if (!extensionHasMatchingSettings)
                {
                    continue;
                }
            }

            ImGui::pushID(extensionName);
            renderExtensionNode(extensionName, categories, displayName);
            ImGui::popID();
        }

        ImGui::TreePop();
    }

    ImGui::popID();
}

void SettingsView::renderKitMergedMode(String const& kitName, Vector<std::pair<String, Vector<SettingsCategory>>> const& kitExtensions, bool hasGlobalSearch)
{
    // Merge categories by name
    SortedMap<String, MergedKitCategory> mergedCategories;

    for (auto const& extPair : kitExtensions)
    {
        String const& extensionName = extPair.first;
        Vector<SettingsCategory> const& categories = extPair.second;

        for (auto const& category : categories)
        {
            MergedKitCategory& merged = mergedCategories[category.name];

            if (merged.name.isEmpty())
            {
                // First time seeing this category name
                merged.name = category.name;
                merged.description = category.description;
                merged.iconPath = category.iconPath;
                merged.priority = category.priority;
                merged.mergedCategoryId = kitName + "_" + category.name; // Generate unique ID
            }
            else
            {
                // Merge with existing category
                if (merged.description.isEmpty() && !category.description.isEmpty())
                    merged.description = category.description;

                if (merged.iconPath.isEmpty() && !category.iconPath.isEmpty())
                    merged.iconPath = category.iconPath;
                merged.priority = std::min(merged.priority, category.priority);
            }

            // Add all settings from this category
            for (auto const& setting : category.settings)
            {
                merged.settings.appendMake(extensionName, setting);
            }
        }
    }

    // Check if any merged category matches search
    bool kitHasMatchingSettings = false;
    if (hasGlobalSearch)
    {
        for (auto const& mergedPair : mergedCategories)
        {
            auto const& merged = mergedPair.second;
            if (matchesGlobalSearch(merged.name) || matchesGlobalSearch(merged.description))
            {
                kitHasMatchingSettings = true;
                break;
            }

            for (auto const& settingPair : merged.settings)
            {
                auto const& setting = settingPair.second;

                if (matchesGlobalSearch(setting.name) || matchesGlobalSearch(setting.description))
                {
                    kitHasMatchingSettings = true;
                    break;
                }
            }
            if (kitHasMatchingSettings)
                break;
        }

        if (!kitHasMatchingSettings)
            return;
    }

    ImGui::pushID(kitName);

    // Get icon from first extension in the kit
    String kitDisplayText = "🔧 " + kitName; // Default kit icon
    if (!kitExtensions.isEmpty())
    {
        ExtensionInfo* firstExtInfo = extensionService.getExtensionByName(kitExtensions[0].first);
        if (firstExtInfo && !firstExtInfo->iconEmoji.isEmpty())
        {
            kitDisplayText = firstExtInfo->iconEmoji + " " + kitName;
        }
        else if (firstExtInfo && !firstExtInfo->iconPath.isEmpty())
        {
            kitDisplayText = "📦 " + kitName;
        }
    }

    // Check if any merged category is selected
    bool kitHasSelectedCategory = false;
    for (auto const& mergedPair : mergedCategories)
    {
        if (selectedCategory == mergedPair.second.mergedCategoryId)
        {
            kitHasSelectedCategory = true;
            break;
        }
    }

    ImGui::TreeNodeFlags kitNodeFlags = ImGui::TreeNodeFlags::SpanFullWidth | ImGui::TreeNodeFlags::SpanAvailWidth | ImGui::TreeNodeFlags::FramePadding;
    if (kitHasSelectedCategory)
    {
        kitNodeFlags |= ImGui::TreeNodeFlags::Selected;
    }

    // Force expansion if this kit should be expanded
    if (expandedExtensions.find(kitName) != expandedExtensions.end())
    {
        ImGui::setNextItemOpen(true);
    }

    bool kitNodeOpen = ImGui::treeNodeEx(kitDisplayText, static_cast<ImGui::TreeNodeFlags>(kitNodeFlags));

    // Handle clicking on kit root node text (merged mode)
    if (ImGui::isItemClicked() && !mergedCategories.isEmpty())
    {
        // Find the first (lowest priority) merged category
        MergedKitCategory const* firstMergedCategory = nullptr;

        for (auto const& pair : mergedCategories)
        {
            MergedKitCategory const& merged = pair.second;
            if (firstMergedCategory == nullptr || merged.priority < firstMergedCategory->priority)
            {
                firstMergedCategory = &merged;
            }
        }

        if (firstMergedCategory != nullptr)
        {
            selectedCategory = firstMergedCategory->mergedCategoryId;
        }
    }

    // Track manual expansion/collapse by user
    bool justClosed = ImGui::isItemToggledOpen() && !kitNodeOpen;
    if (justClosed)
    {
        // User manually collapsed this kit - remove from auto-expansion set
        expandedExtensions.remove(kitName);
    }

    if (kitNodeOpen)
    {
        // Convert merged categories to vector and sort by priority then name
        Vector<std::pair<String, MergedKitCategory>> sortedMerged;

        for (auto const& pair : mergedCategories)
        {
            sortedMerged.append(pair);
        }
        std::sort(sortedMerged.begin(), sortedMerged.end(), [](auto const& a, auto const& b)
                  {
                      return a.first < b.first; // Sort alphabetically by category name
                  });

        // Render merged categories as child nodes
        for (auto const& mergedPair : sortedMerged)
        {
            auto const& merged = mergedPair.second;

            // Filter based on search
            bool categoryMatches = true;
            if (hasGlobalSearch)
            {
                categoryMatches = matchesGlobalSearch(merged.name) || matchesGlobalSearch(merged.description);

                if (!categoryMatches)
                {
                    // Check if any settings match
                    for (auto const& settingPair : merged.settings)
                    {
                        auto const& setting = settingPair.second;

                        if (matchesGlobalSearch(setting.name) || matchesGlobalSearch(setting.description))
                        {
                            categoryMatches = true;
                            break;
                        }
                    }
                }

                if (!categoryMatches)
                    continue;
            }

            ImGui::pushID(merged.mergedCategoryId);

            ImGui::TreeNodeFlags nodeFlags = ImGui::TreeNodeFlags::Leaf |
                                             ImGui::TreeNodeFlags::NoTreePushOnOpen |
                                             ImGui::TreeNodeFlags::SpanFullWidth |
                                             ImGui::TreeNodeFlags::SpanAvailWidth |
                                             ImGui::TreeNodeFlags::FramePadding;

            bool categorySelected = (selectedCategory == merged.mergedCategoryId);
            if (categorySelected)
            {
                nodeFlags |= ImGui::TreeNodeFlags::Selected;
            }

            // Render category with icon if available
            String displayText;
            if (!merged.iconPath.isEmpty())
            {
                displayText = "🔧 " + merged.name; // Default category icon
            }
            else
            {
                displayText = "   " + merged.name; // Padding for alignment
            }

            if (ImGui::treeNodeEx(displayText, static_cast<ImGui::TreeNodeFlags>(nodeFlags)))
            {
                if (ImGui::isItemClicked())
                {
                    selectedCategory = merged.mergedCategoryId;
                }
            }

            if (!merged.description.isEmpty() && ImGui::isItemHovered())
            {
                ImGui::setTooltip(merged.description);
            }

            ImGui::popID();
        }

        ImGui::TreePop();
    }

    ImGui::popID();
}

bool SettingsView::renderMergedKitSettings(String const& mergedCategoryId)
{
    // Parse kit name and category name from mergedCategoryId (format: "KitName_CategoryName")
    size_t underscorePos = mergedCategoryId.findFirstOf('_');
    if (underscorePos == String::InvalidIndex)
    {
        return false;
    }

    String kitName = mergedCategoryId.substring(0, underscorePos);
    String categoryName = mergedCategoryId.substring(underscorePos + 1);

    // Build merged category from all extensions in this kit
    Vector<SettingsCategory> allCategories = extensionService.getAllSettingsCategories();
    MergedKitCategory mergedCategory;
    mergedCategory.mergedCategoryId = mergedCategoryId;

    // Collect categories from all extensions in this kit with matching category name
    for (SettingsCategory const& category : allCategories)
    {
        if (category.name != categoryName)
        {
            continue;
        }

        ExtensionInfo* categoryExtension = extensionService.getExtensionForSettingsCategory(category.id);
        if (categoryExtension == nullptr || categoryExtension->kit != kitName)
        {
            continue;
        }

        // This category belongs to our kit - merge it
        if (mergedCategory.name.isEmpty())
        {
            // First category with this name
            mergedCategory.name = category.name;
            mergedCategory.description = category.description;
            mergedCategory.iconPath = category.iconPath;
            mergedCategory.priority = category.priority;
            mergedCategory.hidden = category.hidden;
        }
        else
        {
            // Merge with existing
            if (mergedCategory.description.isEmpty() && !category.description.isEmpty())
                mergedCategory.description = category.description;
            if (mergedCategory.iconPath.isEmpty() && !category.iconPath.isEmpty())
                mergedCategory.iconPath = category.iconPath;

            mergedCategory.priority = std::min(mergedCategory.priority, category.priority);
            mergedCategory.hidden = mergedCategory.hidden || category.hidden;
        }

        // Add all settings from this category
        for (SettingDefinition const& setting : category.settings)
        {
            mergedCategory.settings.append(std::make_pair(categoryExtension->name, setting));
        }
    }

    if (mergedCategory.settings.isEmpty())
    {
        MOSAIC_LOG_WARNING("SettingsView", "No settings found for merged category '{}'", mergedCategoryId);
        return false;
    }

    // Render the merged category title
    ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[1]); // Use header font
    ImGui::text(mergedCategory.name);
    ImGui::PopFont();

    if (!mergedCategory.description.isEmpty())
    {
        ImGui::textWrapped(mergedCategory.description);
        ImGui::spacing();
    }

    // Group settings by extension for better organization
    SortedMap<String, Vector<SettingDefinition>> settingsByExtension;
    for (auto const& settingPair : mergedCategory.settings)
    {
        settingsByExtension[settingPair.first].append(settingPair.second);
    }

    // Render settings grouped by extension
    for (auto const& extPair : settingsByExtension)
    {
        String const& extensionName = extPair.first;
        Vector<SettingDefinition> const& settings = extPair.second;

        ExtensionInfo* extension = extensionService.getExtensionByName(extensionName);
        String extensionDisplayName = extension ? extension->name : extensionName;

        ImGui::separatorText(extensionDisplayName);

        // Render settings for this extension
        for (SettingDefinition const& setting : settings)
        {
            if (shouldShowSetting(setting, extensionName, settings))
            {
                if (renderSettingControl(setting, extensionName, settings))
                {
                    onSettingChanged();
                }
            }
        }

        ImGui::spacing();
    }

    return true;
}

bool SettingsView::getAutoSaveEnabled() const
{
    return ExtensionSettings::get<bool>("autoSave");
}

void SettingsView::setAutoSaveEnabled(bool enabled)
{
    autoSaveEnabled = enabled;
    ExtensionSettings::set<bool>("autoSave", enabled);
    settingsService.setAutoSave(enabled);
    settingsService.save();
}

void SettingsView::saveSettingsToFile()
{
    if (!settingsService.save())
    {
        MOSAIC_LOG_ERROR("SettingsView", "Failed to save settings to file");
    }
    else
    {
        MOSAIC_LOG_DEBUG("SettingsView", "Settings saved successfully");
    }
}

void SettingsView::importSettingsFromFile()
{

    String const filePath = systemService.showOpenFileDialog(
        "Import Settings",
        "");

    if (filePath.isEmpty())
    {
        return;
    }

    if (settingsService.load(filePath))
    {
        MOSAIC_LOG_INFO("SettingsView", "Settings imported successfully from: {}", filePath);
        captureOriginalValues();
    }
    else
    {
        MOSAIC_LOG_ERROR("SettingsView", "Failed to import settings from: {}", filePath);
    }
}

void SettingsView::exportSettingsToFile()
{

    String const filePath = systemService.showSaveFileDialog(
        "Export Settings",
        "settings.json");

    if (filePath.isEmpty())
    {
        return;
    }

    if (settingsService.save(filePath))
    {
        MOSAIC_LOG_INFO("SettingsView", "Settings exported successfully to: {}", filePath);
    }
    else
    {
        MOSAIC_LOG_ERROR("SettingsView", "Failed to export settings to: {}", filePath);
    }
}

void SettingsView::onSettingChanged()
{
    hasUnsavedChanges = true;
}
}
