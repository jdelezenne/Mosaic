#include "PythonConsoleView.hpp"

#include "Mosaic/UI/ImGui.hpp"
#include "Panels/PythonConsolePanel.hpp"
#include "Panels/PythonEditorPanel.hpp"

namespace Mosaic
{
    PythonConsoleView::PythonConsoleView()
        : ToolView(UI::ViewLayoutFlags::None)
    {
    }

    PythonConsoleView::~PythonConsoleView() = default;

    bool PythonConsoleView::initialize()
    {
        return true;
    }

    void PythonConsoleView::finalize()
    {
    }

    void PythonConsoleView::renderContent()
    {
        if (!panelsRegistered)
        {
            registerLocalPanel(UI::LocalPanelDefinition{
                .id = "console",
                .title = "Console",
                .icon = ">_",
                .preferredDock = UI::DockPosition::Center,
                .togglable = false,
                .visibleByDefault = true,
                .renderer = [this]()
                {
                    renderPythonConsolePanel(this, lines, inputBuffer);
                },
            });

            registerLocalPanel(UI::LocalPanelDefinition{
                .id = "editor",
                .title = "Editor",
                .icon = "📝",
                .preferredDock = UI::DockPosition::Right,
                .togglable = true,
                .visibleByDefault = true,
                .renderer = [this]()
                {
                    renderPythonEditorPanel(this, scriptText, lines);
                },
            });

            panelsRegistered = true;
        }

        renderLocalViewsButton();
        renderLocalDockspaceAndPanels();
    }
}
