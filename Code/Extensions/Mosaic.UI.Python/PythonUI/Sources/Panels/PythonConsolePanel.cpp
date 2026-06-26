#include "PythonConsolePanel.hpp"

#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "PythonRuntime.hpp"

namespace Mosaic
{
    void renderPythonConsolePanel(PythonConsoleView*, std::deque<String>& lines, String& inputBuffer)
    {
        ImVec2 const avail = ImGui::getContentSize();
        float const inputHeight = 28.0f;
        ImVec2 const logSize = ImVec2(0, ImMax(0.0f, avail.y - inputHeight));

        if (ImGui::beginChild("pyLogChild", logSize, ImGui::ChildFlags::None, ImGui::WindowFlags::HorizontalScrollbar))
        {
            bool stickToBottom = (ImGui::GetScrollY() >= (ImGui::GetScrollMaxY() - 2.0f));

            for (auto const& l : lines)
            {
                ImGui::text(l);
            }

            if (stickToBottom)
            {
                ImGui::SetScrollHereY(1.0f);
            }
            ImGui::endChild();
        }

        ImGui::pushItemWidth(-1.0f);
        if (ImGui::inputText("##consoleInput", inputBuffer, ImGui::InputTextFlags::EnterReturnsTrue))
        {
            if (!inputBuffer.isEmpty())
            {
                lines.push_back(String("> ") + inputBuffer);

                String outText;
                String errText;
                if (auto* rt = tryGetService<PythonRuntime>())
                {
                    bool ok = rt->exec(inputBuffer, outText, errText);

                    if (!outText.isEmpty())
                    {
                        lines.push_back(outText);
                    }

                    if (!errText.isEmpty())
                    {
                        lines.push_back(errText);
                    }

                    if (!ok && outText.isEmpty() && errText.isEmpty())
                    {
                        lines.push_back("<error>");
                    }

                    if (ok && outText.isEmpty() && errText.isEmpty())
                    {
                        lines.push_back("<ok>");
                    }
                }
                inputBuffer.removeAll();
            }
        }
        ImGui::popItemWidth();
    }
}
