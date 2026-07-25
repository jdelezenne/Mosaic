#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <deque>

namespace Mosaic
{
    class PythonConsoleView;

    void renderPythonEditorPanel(PythonConsoleView* owner, String& scriptText, std::deque<String>& lines);
}
