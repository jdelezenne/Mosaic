#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/ToolView.hpp"

namespace Mosaic
{
    class PythonScriptEditorView final : public UI::ToolView
    {
    private:
        String scriptText;
        bool panelsRegistered = false;

    public:
        PythonScriptEditorView();
        ~PythonScriptEditorView() override;

        bool initialize() override;
        void finalize() override;
        protected:
        void renderContent() override;
    };
}
