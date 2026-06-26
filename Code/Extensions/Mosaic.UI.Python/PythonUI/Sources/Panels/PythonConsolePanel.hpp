#pragma once

#include "Mosaic/Core/String.hpp"

#include <deque>

namespace Mosaic
{
    class PythonConsoleView;

    void renderPythonConsolePanel(PythonConsoleView* owner, std::deque<String>& lines, String& inputBuffer);
}
