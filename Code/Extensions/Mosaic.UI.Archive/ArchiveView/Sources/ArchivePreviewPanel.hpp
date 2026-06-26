#pragma once

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/UI/PreviewProvider.hpp"

namespace Mosaic::UI
{
    class ArchivePreviewPanel final : public PreviewPanel
    {
    public:
        bool load(Data::DataHandle const& handle) override;
        void render(ImVec2 avail, UI::PreviewRenderMode renderMode, UI::PreviewBackgroundMode backgroundMode) override;

    private:
        SharedPtr<Data::Decoder> decoder;
        Data::Archive const* archive = nullptr;
        uint64 totalSize = 0;
        uint64 compressedSize = 0;
        int fileCount = 0;
        int folderCount = 0;
    };
}

