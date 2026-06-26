#pragma once

#include "Mosaic/Core/String.hpp"

#include <deque>

namespace Mosaic
{
    class PythonConsoleView;

    void renderPythonEditorPanel(PythonConsoleView* owner, String& scriptText, std::deque<String>& lines);
}
