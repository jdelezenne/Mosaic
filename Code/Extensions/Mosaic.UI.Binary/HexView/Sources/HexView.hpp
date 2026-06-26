#pragma once

#include "HexWidget.hpp"

#include "Mosaic/Builtins/Decoders/BinaryDecoder.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/UI/DocumentView.hpp"

#include "Mosaic/Core/Pointers.hpp"

namespace Mosaic
{
    class HexView final : public UI::DocumentView
    {
    private:
        UI::HexWidget hexWidget;
        BinaryDecoder* decoder = nullptr;
        Vector<uint8> viewBuffer;
        bool isLargeFile = false;
        int64 fileSize = 0;
        int64 currentViewOffset = 0;
        static constexpr usize viewBufferSize = 1024ULL * 1024ULL;

        bool inspectorVisible = false;
        float inspectorWidth = 280.0f;
        static constexpr float splitterWidth = 6.0f;
        bool inspectorHasFocus = false;
        int inspectorSelectedRow = -1;

        struct InspectorRow
        {
            String type;
            String value;
        };
        Vector<InspectorRow> inspectorRows;

        void updateViewBuffer(int64 offset);
        void renderInspector();

    public:
        HexView();

        bool initialize() override;
        void finalize() override;
        bool load() override;
        void onKeyPressed(int key, int mods) override;

    protected:
        void renderToolBar() override;
        void renderStatusBar() override;
        void renderContent() override;
    };
}
