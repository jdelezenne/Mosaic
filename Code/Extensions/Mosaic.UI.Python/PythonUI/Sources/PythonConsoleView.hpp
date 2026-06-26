#pragma once

#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ToolView.hpp"

#include <deque>

namespace Mosaic
{
    class PythonConsoleView final : public UI::ToolView
    {
    private:
        std::deque<String> lines;
        String inputBuffer;
        String scriptText;
        bool panelsRegistered = false;

    public:
        PythonConsoleView();
        ~PythonConsoleView() override;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
    };
}
