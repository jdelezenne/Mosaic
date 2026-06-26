#include "PythonEditorPanel.hpp"

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "PythonRuntime.hpp"

namespace Mosaic
{
    void renderPythonEditorPanel(PythonConsoleView*, String& scriptText, std::deque<String>& lines)
    {
        ImVec2 avail = ImGui::getContentSize();
        ImGui::inputTextMultiline("##script", scriptText, avail);
        if (ImGui::button("Run"))
        {
            if (!scriptText.isEmpty())
            {
                String outText;
                String errText;
                if (auto* rt = tryGetService<PythonRuntime>())
                {
                    if (rt->exec(scriptText, outText, errText))
                    {
                        if (!outText.isEmpty())
                        {
                            lines.push_back(outText);
                        }

                        if (!errText.isEmpty())
                        {
                            lines.push_back(errText);
                        }
                    }
                }
            }
        }
    }
}
