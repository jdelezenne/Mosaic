#include "PalettePreviewPanel.hpp"

#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/UI/ImGui.hpp"

#include <cmath>

namespace Mosaic::UI
{
    bool PalettePreviewPanel::load(Data::DataHandle const& handle)
    {
        palette = Data::Palette{};
        loaded = false;

        if (handle.getType().typeId != MOSAIC_TYPE_ID(Data::Palette))
        {
            return false;
        }

        auto decoder = handle.getDecoder();
        if (decoder == nullptr)
        {
            return false;
        }

        void const* data = decoder->getData();
        if (data == nullptr)
        {
            return false;
        }

        palette = *static_cast<Data::Palette const*>(data);
        loaded = palette.isValid();

        return loaded;
    }

    void PalettePreviewPanel::render(ImVec2 availableSize, [[maybe_unused]] UI::PreviewRenderMode renderMode, [[maybe_unused]] UI::PreviewBackgroundMode backgroundMode)
    {
        if (!loaded || !palette.isValid())
        {
            ImGui::text("No palette");
            return;
        }

        usize const colorCount = palette.colorCount;
        if (colorCount == 0)
        {
            ImGui::text("Empty palette");
            return;
        }

        usize rows = 0;
        usize cols = 0;
        calculateSquareGridDimensions(colorCount, rows, cols);

        float const swatchSize = std::min(availableSize.x / static_cast<float>(cols), availableSize.y / static_cast<float>(rows));
        float const actualSwatchSize = std::max(4.0f, swatchSize);

        float const totalWidth = actualSwatchSize * static_cast<float>(cols);
        float const totalHeight = actualSwatchSize * static_cast<float>(rows);

        ImVec2 const startPos = ImGui::getCursorScreenPos();
        float const offsetX = (availableSize.x - totalWidth) * 0.5f;
        float const offsetY = (availableSize.y - totalHeight) * 0.5f;

        ImDrawList* drawList = ImGui::GetWindowDrawList();

        for (usize i = 0; i < colorCount; ++i)
        {
            auto colorOpt = palette.getColor(i);
            if (!colorOpt.hasValue())
            {
                continue;
            }

            Color const& color = colorOpt.getValue();

            usize const row = i / cols;
            usize const col = i % cols;

            float const x = startPos.x + offsetX + static_cast<float>(col) * actualSwatchSize;
            float const y = startPos.y + offsetY + static_cast<float>(row) * actualSwatchSize;

            ImVec2 const pMin(x, y);
            ImVec2 const pMax(x + actualSwatchSize, y + actualSwatchSize);

            ImU32 const colorU32 = IM_COL32(color.red, color.green, color.blue, color.alpha);
            drawList->AddRectFilled(pMin, pMax, colorU32);
        }

        ImGui::dummy(availableSize);
    }

    void PalettePreviewPanel::calculateSquareGridDimensions(usize colorCount, usize& outRows, usize& outCols) const
    {
        if (colorCount == 0)
        {
            outRows = 0;
            outCols = 0;
            return;
        }

        float const sqrtCount = std::sqrt(static_cast<float>(colorCount));
        usize const baseDim = static_cast<usize>(std::ceil(sqrtCount));

        outCols = baseDim;
        outRows = (colorCount + baseDim - 1) / baseDim;
    }
}
