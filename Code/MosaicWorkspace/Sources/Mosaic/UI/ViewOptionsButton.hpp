#pragma once

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/Services/ViewSettingsService.hpp"
#include "Mosaic/UI/DropdownButton.hpp"
#include "Mosaic/UI/ViewService.hpp"

namespace Mosaic::UI
{
    class ViewOptionsButton final
    {
    private:
        UI::DropdownButton dropdownButton;

    public:
        // Alias for callback used to determine if a view has saved settings
        using HasSavedSettingsCallback = std::function<bool(SettingsService*, String const&)>;

        bool render(String const& viewId, char const* label, HasSavedSettingsCallback hasSavedSettings)
        {
            return dropdownButton.render(
                (String("WorkspaceViewOptionsPopup_") + viewId).asPointer(),
                [label]() -> bool
                {
                    return ImGui::button(label);
                },
                [viewId, hasSavedSettings]()
                {
                    UI::ViewService* viewService = MOSAIC_SERVICE(UI::ViewService);
                    SettingsService* settingsService = MOSAIC_SERVICE(ViewSettingsService) ? MOSAIC_SERVICE(ViewSettingsService)->getStore() : MOSAIC_SERVICE(SettingsService);

                    if (viewService == nullptr)
                    {
                        return;
                    }

                    auto* view = viewService->getView(viewId);

                    if (view == nullptr)
                    {
                        return;
                    }

                    if (ImGui::menuItem("$(save) Save View"))
                    {
                        UI::ViewSettings vs(settingsService, String("ui/views/") + viewId + "/");
                        view->registerViewSettings(vs);
                        view->saveViewState(vs);
                    }

                    bool const canRestore = hasSavedSettings ? hasSavedSettings(settingsService, viewId) : false;

                    if (ImGui::menuItem("$(debug-reverse-continue) Restore View", "", false, canRestore))
                    {
                        UI::ViewSettings vs(settingsService, String("ui/views/") + viewId + "/");
                        view->loadViewState(vs);
                    }

                    ImGui::separator();

                    if (ImGui::menuItem("$(debug-restart) Reset View"))
                    {
                        // Clear persisted settings for this view (options subtree) so defaults apply
                        if (settingsService)
                        {
                            settingsService->remove(String("ui/views/") + viewId + "/options/");
                        }

                        UI::ViewSettings vs(settingsService, String("ui/views/") + viewId + "/");
                        view->registerViewSettings(vs);
                        view->loadViewState(vs);
                    }
                });
        }
    };
}
