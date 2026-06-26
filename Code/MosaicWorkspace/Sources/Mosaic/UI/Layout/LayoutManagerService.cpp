#include "Mosaic/UI/Layout/LayoutManagerService.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"

#include <algorithm>
#include <sstream>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace Mosaic::UI
{
    bool LayoutManagerService::initialize()
    {
        if (initialized)
        {
            return true;
        }

        viewService = tryGetService<ViewService>();
        if (!viewService)
        {
            MOSAIC_LOG_ERROR("LayoutManagerService", "Failed to get ViewService");
            return false;
        }

        loadSavedLayouts();

        // Load current active layout from settings
        auto settingsService = tryGetService<SettingsService>();
        if (settingsService)
        {
            settingsService->registerSetting("ui/currentActiveLayout");
            currentActiveLayoutName = settingsService->get<String>("ui/currentActiveLayout");

            // Verify the active layout still exists
            if (!currentActiveLayoutName.isEmpty() && !hasLayout(currentActiveLayoutName))
            {
                MOSAIC_LOG_WARNING("LayoutManagerService",
                                   "Current active layout '{}' no longer exists, resetting to undefined",
                                   currentActiveLayoutName);
                currentActiveLayoutName.removeAll();
            }
        }

        initialized = true;
        MOSAIC_LOG_INFO("LayoutManagerService", "Layout manager initialized with active layout: '{}'", currentActiveLayoutName.isEmpty() ? "(undefined)" : currentActiveLayoutName);
        return true;
    }

    void LayoutManagerService::finalize()
    {
        if (initialized)
        {
            saveSavedLayouts();
            initialized = false;
        }
    }

    bool LayoutManagerService::saveLayout(String const& name)
    {
        if (!initialized || name.isEmpty())
        {
            return false;
        }

        try
        {
            SavedLayout layout = captureCurrentLayout(name);

            // Remove existing layout with same name
            auto iter = std::find_if(
                savedLayouts.begin(), savedLayouts.end(), [&name](const SavedLayout& l)
                {
                    return l.name == name;
                });
            if (iter != savedLayouts.end())
            {
                savedLayouts.removeAt(iter);
            }

            // Add the new layout
            savedLayouts.append(layout);
            saveSavedLayouts();

            MOSAIC_LOG_INFO("LayoutManagerService", "Saved layout '{}'", name);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("LayoutManagerService", "Failed to save layout '{}': {}", name, e.what());
            return false;
        }
    }

    bool LayoutManagerService::loadLayout(String const& name)
    {
        if (!initialized || name.isEmpty())
        {
            return false;
        }

        auto iter = std::find_if(savedLayouts.begin(), savedLayouts.end(), [&name](const SavedLayout& l)
                                 {
                                     return l.name == name;
                                 });

        if (iter == savedLayouts.end())
        {
            MOSAIC_LOG_WARNING("LayoutManagerService", "Layout '{}' not found", name);
            return false;
        }

        try
        {
            applyLayout(*iter);
            lastAppliedLayoutName = name; // Track the last applied layout
            setCurrentActiveLayout(name); // Make this the active layout
            MOSAIC_LOG_INFO("LayoutManagerService", "Loaded layout '{}'", name);
            return true;
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("LayoutManagerService", "Failed to load layout '{}': {}", name, e.what());
            return false;
        }
    }

    bool LayoutManagerService::deleteLayout(String const& name)
    {
        if (!initialized || name.isEmpty())
        {
            return false;
        }

        auto iter = std::find_if(
            savedLayouts.begin(), savedLayouts.end(), [&name](const SavedLayout& l)
            {
                return l.name == name;
            });

        if (iter == savedLayouts.end())
        {
            return false;
        }

        savedLayouts.removeAt(iter);
        saveSavedLayouts();

        // If we just deleted the active layout, reset to undefined
        if (currentActiveLayoutName == name)
        {
            setCurrentActiveLayout(""); // Reset to undefined
            MOSAIC_LOG_INFO("LayoutManagerService", "Deleted active layout '{}', reset to undefined state", name);
        }
        else
        {
            MOSAIC_LOG_INFO("LayoutManagerService", "Deleted layout '{}'", name);
        }
        return true;
    }

    bool LayoutManagerService::renameLayout(String const& oldName, String const& newName)
    {
        if (!initialized || oldName.isEmpty() || newName.isEmpty())
        {
            return false;
        }

        // Check if new name already exists
        if (hasLayout(newName))
        {
            return false;
        }

        auto iter = std::find_if(savedLayouts.begin(), savedLayouts.end(), [&oldName](const SavedLayout& l)
                                 {
                                     return l.name == oldName;
                                 });

        if (iter == savedLayouts.end())
        {
            return false;
        }

        iter->name = newName;
        saveSavedLayouts();

        // If we just renamed the active layout, update the reference
        if (currentActiveLayoutName == oldName)
        {
            setCurrentActiveLayout(newName);
            MOSAIC_LOG_INFO("LayoutManagerService", "Renamed active layout '{}' to '{}'", oldName, newName);
        }
        else
        {
            MOSAIC_LOG_INFO("LayoutManagerService", "Renamed layout '{}' to '{}'", oldName, newName);
        }
        return true;
    }

    Vector<String> LayoutManagerService::getLayoutNames() const
    {
        Vector<String> names;
        names.reserve(savedLayouts.getCount());

        for (const auto& layout : savedLayouts)
        {
            names.append(layout.name);
        }

        std::sort(names.begin(), names.end());
        return names;
    }

    bool LayoutManagerService::hasLayout(String const& name) const
    {
        return std::find_if(savedLayouts.begin(), savedLayouts.end(), [&name](const SavedLayout& l)
                            {
                                return l.name == name;
                            }) != savedLayouts.end();
    }

    void LayoutManagerService::setCurrentActiveLayout(String const& name)
    {
        currentActiveLayoutName = name;

        // Save the current active layout to settings for persistence
        auto settingsService = tryGetService<SettingsService>();
        if (settingsService)
        {
            settingsService->set("ui/currentActiveLayout", currentActiveLayoutName);
        }

        MOSAIC_LOG_INFO("LayoutManagerService", "Set current active layout to '{}'", name.isEmpty() ? "(undefined)" : name);
    }

    void LayoutManagerService::loadSavedLayouts()
    {
        auto settingsService = tryGetService<SettingsService>();
        if (settingsService == nullptr)
        {
            MOSAIC_LOG_WARNING("LayoutManagerService", "SettingsService not available");
            return;
        }

        try
        {
            // Register the setting
            settingsService->registerSetting("ui/layouts");

            // Load layouts from settings
            json layoutsJson = settingsService->get<json>("ui/layouts");

            savedLayouts.removeAll();

            for (const auto& layoutJson : layoutsJson)
            {
                if (!layoutJson.is_object())
                    continue;

                SavedLayout layout;
                layout.name = layoutJson.value("name", "");
                layout.openViewTypes = layoutJson.value("openViewTypes", Vector<String>{});
                layout.openViewInstanceIds = layoutJson.value("openViewInstanceIds", Vector<String>{});
                layout.imguiIniData = layoutJson.value("imguiIniData", "");

                // Load window state
                if (layoutJson.contains("windowState") && layoutJson["windowState"].is_object())
                {
                    const auto& wsJson = layoutJson["windowState"];
                    layout.windowState.positionX = wsJson.value("positionX", 100);
                    layout.windowState.positionY = wsJson.value("positionY", 100);
                    layout.windowState.width = wsJson.value("width", 1200);
                    layout.windowState.height = wsJson.value("height", 800);
                    layout.windowState.isMaximized = wsJson.value("isMaximized", false);
                    layout.windowState.isFullScreen = wsJson.value("isFullScreen", false);
                }

                if (!layout.name.isEmpty())
                {
                    savedLayouts.append(layout);
                }
            }

            MOSAIC_LOG_DEBUG("LayoutManagerService", "Loaded {} saved layouts", savedLayouts.getCount());
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("LayoutManagerService", "Failed to load saved layouts: {}", e.what());
        }
    }

    void LayoutManagerService::saveSavedLayouts()
    {
        auto settingsService = tryGetService<SettingsService>();
        if (settingsService == nullptr)
        {
            MOSAIC_LOG_WARNING("LayoutManagerService", "SettingsService not available");
            return;
        }

        try
        {
            json layoutsJson = json::array();

            for (const auto& layout : savedLayouts)
            {
                json layoutJson = json::object();
                layoutJson["name"] = layout.name;
                layoutJson["openViewTypes"] = layout.openViewTypes;
                layoutJson["openViewInstanceIds"] = layout.openViewInstanceIds;
                layoutJson["imguiIniData"] = layout.imguiIniData;

                // Save window state
                json windowStateJson = json::object();
                windowStateJson["positionX"] = layout.windowState.positionX;
                windowStateJson["positionY"] = layout.windowState.positionY;
                windowStateJson["width"] = layout.windowState.width;
                windowStateJson["height"] = layout.windowState.height;
                windowStateJson["isMaximized"] = layout.windowState.isMaximized;
                windowStateJson["isFullScreen"] = layout.windowState.isFullScreen;
                layoutJson["windowState"] = windowStateJson;

                layoutsJson.push_back(layoutJson);
            }

            settingsService->set<json>("ui/layouts", layoutsJson);
            settingsService->save();

            MOSAIC_LOG_DEBUG("LayoutManagerService", "Saved {} layouts to settings", savedLayouts.getCount());
        }
        catch (const std::exception& e)
        {
            MOSAIC_LOG_ERROR("LayoutManagerService", "Failed to save layouts: {}", e.what());
        }
    }

    SavedLayout LayoutManagerService::captureCurrentLayout(String const& name)
    {
        SavedLayout layout;
        layout.name = name;

        // Get current view state from ViewService
        auto allViews = viewService->getAllViews();
        for (auto* view : allViews)
        {
            if (view && view->isVisible())
            {
                String viewType = view->getViewTypeId();
                String viewId = view->getId();

                layout.openViewTypes.append(viewType);
                layout.openViewInstanceIds.append(viewId);
            }
        }

        // Capture ImGui docking state
        size_t iniSize;
        const char* iniData = ImGui::SaveIniSettingsToMemory(&iniSize);
        if (iniData && iniSize > 0)
        {
            String iniString(iniData, iniSize);
            layout.imguiIniData = iniString;
        }

        // Capture current window state (we'll need to add this method to ViewService or access iter differently)
        // For now, we'll leave iter with default values - this can be enhanced later
        layout.windowState = WindowState{};

        return layout;
    }

    void LayoutManagerService::applyLayout(const SavedLayout& layout)
    {
        // Close all current views first (including tool views, not just documents)
        viewService->closeAllDocuments();

        // Recreate views from the saved layout
        size_t viewCount = std::min(layout.openViewTypes.getCount(), layout.openViewInstanceIds.getCount());
        for (size_t i = 0; i < viewCount; ++i)
        {
            String const& viewType = layout.openViewTypes[i];
            viewService->openView(viewType);
        }

        // Restore ImGui docking state
        if (!layout.imguiIniData.isEmpty())
        {
            ImGui::LoadIniSettingsFromMemory(layout.imguiIniData.asPointer(), layout.imguiIniData.getCount());
        }

        // Note: Window state restoration would need to be coordinated with the main window
        // This is a limitation for now, but the core layout (docking + views) will work
    }
}
