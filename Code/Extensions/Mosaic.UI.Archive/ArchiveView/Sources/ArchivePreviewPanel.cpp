#include "ArchivePreviewPanel.hpp"

#include "Mosaic/Builtins/Data/Archive.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/Decoder.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"

namespace Mosaic::UI
{
    bool ArchivePreviewPanel::load(Data::DataHandle const& handle)
    {
        decoder = handle.getDecoder();

        totalSize = 0;
        compressedSize = 0;
        fileCount = 0;
        folderCount = 0;

        if (handle.getType().typeId == MOSAIC_TYPE_ID(Data::Archive))
        {
            archive = (decoder != nullptr) ? static_cast<Data::Archive const*>(decoder->getData()) : nullptr;

            if (archive == nullptr)
            {
                return false;
            }

            for (auto const& entry : archive->entries)
            {
                if (entry.isDirectory)
                {
                    folderCount++;
                }
                else
                {
                    fileCount++;
                    totalSize += entry.size;
                    compressedSize += entry.compressedSize;
                }
            }

            return true;
        }

        return false;
    }

    void ArchivePreviewPanel::render(ImVec2 avail, UI::PreviewRenderMode renderMode, [[maybe_unused]] UI::PreviewBackgroundMode backgroundMode)
    {
        bool const isThumbnail = (renderMode == UI::PreviewRenderMode::Thumbnail) ||
                                 (renderMode == UI::PreviewRenderMode::ThumbnailLive);

        if (isThumbnail)
        {
            return;
        }

        if (totalSize == 0)
        {
            ImGui::text("Empty archive");
            return;
        }

        float const chartDiameter = std::max(160.0f, std::min(avail.x, std::max(160.0f, avail.y * 0.6f)));
        float const radius = std::max(8.0f, (chartDiameter * 0.5f) - 8.0f);
        ImVec2 const pos = ImGui::GetCursorScreenPos();

        auto draw = ImGui::getWindowDrawContext();

        float const compressedRatio = totalSize > 0 ? static_cast<float>(compressedSize) / static_cast<float>(totalSize) : 0.0f;

        ImU32 const compressedColor = IM_COL32(236, 64, 122, 255);
        ImU32 const savedColor = IM_COL32(80, 80, 80, 255);
        ImU32 const borderColor = IM_COL32(60, 60, 60, 255);

        ImVec2 const center(pos.x + (avail.x * 0.5f), pos.y + chartDiameter * 0.5f);

        draw.addCircleFilled(center, radius, savedColor);

        if (compressedRatio > 0.0f)
        {
            float const startAngle = -IM_PI * 0.5f;
            float const endAngle = startAngle + compressedRatio * 2.0f * IM_PI;
            int const segments = std::max(6, static_cast<int>(64 * compressedRatio));

            Vector<ImVec2> points;
            points.reserve(static_cast<size_t>(segments) + static_cast<size_t>(2));
            points.append(center);

            for (int i = 0; i <= segments; ++i)
            {
                float const t = static_cast<float>(i) / static_cast<float>(segments);
                float const a = startAngle + t * (endAngle - startAngle);
                points.emplaceLast(center.x + std::cos(a) * radius, center.y + std::sin(a) * radius);
            }

            if (!points.isEmpty())
            {
                draw.addConvexPolyFilled(points, compressedColor);
            }
        }

        draw.addCircle(center, radius, borderColor, 64, 1.0f);

        ImGui::invisibleButton("##archive-preview", ImVec2(avail.x, chartDiameter));

        ImVec2 const labelStart = ImGui::GetCursorScreenPos();
        float y = labelStart.y;
        float const box = 10.0f;
        float const line = ImGui::GetTextLineHeight();

        String compressedText = std::format("Compressed: {} ({:.0f}%)",
                                            FileUtilities::formatFileSize(compressedSize),
                                            compressedRatio * 100.0f);
        String originalText = std::format("Original: {}",
                                          FileUtilities::formatFileSize(totalSize));

        String totalText = std::format("Total: {}", FileUtilities::formatFileSize(totalSize));
        if (fileCount > 0 || folderCount > 0)
        {
            totalText += " (";
            if (fileCount > 0)
            {
                totalText += StringUtilities::toString(fileCount) + " file";
                if (fileCount != 1)
                {
                    totalText += "s";
                }
            }
            if (folderCount > 0)
            {
                if (fileCount > 0)
                {
                    totalText += ", ";
                }
                totalText += StringUtilities::toString(folderCount) + " folder";
                if (folderCount != 1)
                {
                    totalText += "s";
                }
            }
            totalText += ")";
        }

        float const compressedWidth = box + 6.0f + ImGui::measureText(compressedText).x;
        float const originalWidth = box + 6.0f + ImGui::measureText(originalText).x;
        float const totalWidth = box + 6.0f + ImGui::measureText(totalText).x;
        float const maxWidth = std::max(compressedWidth, std::max(originalWidth, totalWidth));
        float const baseX = pos.x + (avail.x - maxWidth) * 0.5f;

        draw.addRectFilled(ImVec2(baseX, y + 2), ImVec2(baseX + box, y + 2 + box), compressedColor, 2.0f);
        ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
        ImGui::text(compressedText);
        y += line + 4.0f;

        draw.addRectFilled(ImVec2(baseX, y + 2), ImVec2(baseX + box, y + 2 + box), savedColor, 2.0f);
        ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
        ImGui::text(originalText);
        y += line + 4.0f;

        ImGui::setCursorScreenPos(ImVec2(baseX + box + 6.0f, y));
        ImGui::text(totalText);
    }
}
