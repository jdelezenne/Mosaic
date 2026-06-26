#include "PythonScriptEditorView.hpp"

#include "Mosaic/UI/ImGui.hpp"
#include "Panels/PythonEditorPanel.hpp"

namespace Mosaic
{
    PythonScriptEditorView::PythonScriptEditorView()
        : ToolView(UI::ViewLayoutFlags::None) = default;
    PythonScriptEditorView::~PythonScriptEditorView() = default;

    bool PythonScriptEditorView::initialize()
    {
        return true;
    }

    void PythonScriptEditorView::finalize()
    {
    }

    void PythonScriptEditorView::renderContent()
    {
        if (!panelsRegistered)
        {
            registerLocalPanel(UI::LocalPanelDefinition{
                .id = "editor",
                .title = "Editor",
                .icon = "📝",
                .preferredDock = UI::DockPosition::Center,
                .togglable = false,
                .visibleByDefault = true,
                .renderer = [this]()
                {
                    renderPythonEditorPanel(this, scriptText);
                },
            });
            panelsRegistered = true;
        }

        renderLocalViewsButton();
        renderLocalDockspaceAndPanels();
    }
}
