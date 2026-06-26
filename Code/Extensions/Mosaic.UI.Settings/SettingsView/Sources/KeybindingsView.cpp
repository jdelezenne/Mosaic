#include "KeybindingsView.hpp"

#include "Mosaic/Services/SettingsService.hpp"
#include "Mosaic/UI/KeybindingService.hpp"
#include "Mosaic/UI/ToolBarLayout.hpp"

namespace Mosaic::UI
{
    KeybindingsView::KeybindingsView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
        registerSearchBox(keybindingsPanel.getSearchBox());
    }

    bool KeybindingsView::initialize()
    {
        keybindingService = MOSAIC_SERVICE(KeybindingService);

        keybindingsPanel.initialize();
        return true;
    }

    void KeybindingsView::finalize()
    {
        keybindingsPanel.finalize();
    }

    void KeybindingsView::renderContent()
    {
        renderToolBar();

        keybindingsPanel.render();
    }

    void KeybindingsView::renderToolBar()
    {
        bool const canUndo = false;
        if (!canUndo)
        {
            ImGui::beginDisabled();
        }

        ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f);
        if (ImGui::button(String(Codicon::Discard) + " Undo Keys"))
        {
        }
        ImGui::popStyleVar();

        if (!canUndo)
        {
            ImGui::endDisabled();
        }

        ImGui::sameLine();

        ImGui::pushStyleVar(ImGui::StyleVar::FrameRounding, 0.0f);
        if (ImGui::button(String(Codicon::DebugRestart) + " Reset Keys"))
        {
        }
        ImGui::popStyleVar();
    }
}
