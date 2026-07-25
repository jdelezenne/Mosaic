#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

namespace Mosaic::UI
{
    class TextPreviewPanel final : public PreviewPanel
    {
    public:
        bool load(Mosaic::Data::DataHandle const& handle) override;
        void render(ImVec2, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) override;

    private:
        String content;
    };
}
